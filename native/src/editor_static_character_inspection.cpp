#include "editor_static_character_inspection.h"

#include <algorithm>
#include <cmath>
#include <exception>

namespace static_source=fate::static_character_inspection;

bool EditorStaticCharacterInspection::OrdinaryRenderer(const SceneRenderer& renderer)noexcept
{
    return renderer.scene_registration_&&bgfx::isValid(renderer.program_)&&!renderer.draw_character_&&
        !renderer.additional_actor_&&!renderer.owned_trio_mode_&&!renderer.trio_diagnostic_;
}
bool EditorStaticCharacterInspection::Eligible(const NativeEditSession& edit,bool busy,std::string& error)
{
    if(busy||!edit.HasSource()||edit.IsDirty()||edit.Project().character||
       !edit.Project().additional_actors.empty()){
        error="Static inspection requires a clean saved character-free workspace with no other authoring, preview or export operation.";
        return false;
    }
    return true;
}
bool EditorStaticCharacterInspection::SameSession(const NativeEditSession& edit)const
{
    return edit_==&edit&&edit.ProjectFile()==project_&&edit.GeometryRevision()==revision_&&
        edit.SelectedStep()==selected_&&edit.Project().recipe_sha256==recipe_sha_&&
        edit.Project().scene_runtime_sha256==scene_sha_&&!edit.IsDirty()&&!edit.Project().character&&
        edit.Project().additional_actors.empty();
}
bool EditorStaticCharacterInspection::Request(const NativeEditSession& edit,bool busy,
    const std::filesystem::path& source,std::string_view sha,const std::array<std::string,3>& names,
    std::array<float,3> pivot,float radius,std::string_view front,std::string& error)
{
    if(Busy()){error="Return from the current static inspection before opening another.";return false;}
    if(!Eligible(edit,busy,error))return false;
    try{
        auto bytes=static_source::Read(source);
        auto asset=DecodeNativeStaticCharacterInspection(bytes,sha,names,error);
        if(!asset)return false;
        auto frame=static_source::ValidateFrame(*asset,pivot,radius,front);
        auto style=static_source::Fidelity(frame.front);
        // All data checks precede any ordinary renderer lifetime change.
        edit_=&edit;project_=edit.ProjectFile();revision_=edit.GeometryRevision();selected_=edit.SelectedStep();
        recipe_sha_=edit.Project().recipe_sha256;scene_sha_=edit.Project().scene_runtime_sha256;
        source_=source;source_bytes_=std::move(bytes);framing_=frame;
        asset_=std::move(asset);style_=std::move(style);phase_=Phase::PendingEnter;
        error.clear();return true;
    }catch(const std::exception& e){Clear();error=e.what();return false;}
}
bool EditorStaticCharacterInspection::RequestRevision(const NativeEditSession& edit,bool busy,
    const NativeStaticCharacterRevisionMetadata::Ptr& selected,std::string& error)
{
    if(Busy()){error="Return from the current static inspection before opening another.";return false;}
    if(!Eligible(edit,busy,error))return false;
    try{
        auto verified=VerifyNativeStaticCharacterRevision(selected,error);
        if(!verified)return false;
        const auto frame=verified->Framing();
        auto style=static_source::Fidelity(frame.front);
        edit_=&edit;project_=edit.ProjectFile();revision_=edit.GeometryRevision();selected_=edit.SelectedStep();
        recipe_sha_=edit.Project().recipe_sha256;scene_sha_=edit.Project().scene_runtime_sha256;
        source_=verified->Metadata().Marker().parent_path()/"inspection.glb";
        framing_=frame;style_=std::move(style);
        revision_metadata_=selected;revision_owner_=std::move(verified);
        phase_=Phase::PendingEnter;error.clear();return true;
    }catch(const std::exception& e){Clear();error=e.what();return false;}
}
bool EditorStaticCharacterInspection::RequestSculptComparison(const NativeEditSession& edit,bool busy,
    const NativeStaticSculptComparisonMetadata::Ptr& metadata,std::string_view approved,std::string& error)
{
    if(Busy()){error="Return from current static inspection before selecting a sculpt pair.";return false;}
    if(!Eligible(edit,busy,error))return false;
    try{
        auto verified=VerifyNativeStaticSculptComparison(metadata,approved,error);if(!verified)return false;
        framing_=verified->NeutralFrame();style_=static_source::Fidelity(framing_.front);
        edit_=&edit;project_=edit.ProjectFile();revision_=edit.GeometryRevision();selected_=edit.SelectedStep();
        recipe_sha_=edit.Project().recipe_sha256;scene_sha_=edit.Project().scene_runtime_sha256;
        const auto root=verified->Metadata().Marker().parent_path();
        sculpt_paths_={root/"neutral/inspection.glb",root/"posed/inspection.glb"};
        sculpt_metadata_=metadata;sculpt_approved_=approved;sculpt_owner_=std::move(verified);
        sculpt_posed_=sculpt_target_posed_=false;sculpt_first_frame_=true;phase_=Phase::PendingEnter;error.clear();return true;
    }catch(const std::exception& e){Clear();error=e.what();return false;}
}
const NativeStaticCharacterInspectionAsset* EditorStaticCharacterInspection::SculptAsset(bool posed)const noexcept
{
    return sculpt_owner_?(posed?&sculpt_owner_->Posed():&sculpt_owner_->Neutral()):nullptr;
}
bool EditorStaticCharacterInspection::RequestSculptSlot(const NativeEditSession& edit,bool posed,float azimuth,unsigned scale,std::string& error)
{
    if(phase_!=Phase::Active||!sculpt_owner_||sculpt_first_frame_||posed==sculpt_posed_||!SameSession(edit)||!MatchesCurrentFrame(azimuth,scale)){
        error="Show an accepted sculpt snapshot at the exact current camera and raster before switching.";comparison_status_=error;return false;
    }
    sculpt_target_posed_=posed;recovering_=false;switch_frame_=last_frame_;comparison_status_.clear();phase_=Phase::PendingCompareSwitch;error.clear();return true;
}
void EditorStaticCharacterInspection::PrepareSculptSwitch(const NativeEditSession& edit,std::string& error)
{
    const bool recovery=phase_==Phase::PendingCompareRecovery;
    if(!SameSession(edit)||!switch_frame_){error="Original ordinary workspace changed; sculpt switch refused.";comparison_status_=error;
        phase_=recovery?Phase::CompareRecoveryBlocked:Phase::Active;if(!recovery)switch_frame_.reset();return;}
    bool retired=false;
    try{
        if(recovery){sculpt_target_posed_=sculpt_posed_;recovering_=true;}
        const auto* target=SculptAsset(sculpt_target_posed_);
        if(!target){error="Retained sculpt comparison target unavailable.";if(recovery)ComparisonFailed(error);else{comparison_status_=error;phase_=Phase::Active;switch_frame_.reset();}return;}
        // Both immutable exact snapshots were independently verified and
        // rechecked before initial ordinary retirement. Like A/B, later
        // switches use only these retained owners, not live disk bytes.
        DropStatic();retired=true;phase_=recovery?Phase::CompareRecoveryBlocked:Phase::PendingCompareRecovery;
        if(!PrepareRenderer(*target,error)){ComparisonFailed(error);return;}
        phase_=Phase::CompareCandidate;error.clear();
    }catch(const std::exception& e){error=e.what();if(recovery||retired)ComparisonFailed(error);else{comparison_status_=error;phase_=Phase::Active;switch_frame_.reset();}}
}
bool EditorStaticCharacterInspection::Enter(const NativeEditSession& edit,bool busy,
    std::unique_ptr<SceneRenderer>& ordinary,std::string& error)
{
    if(phase_!=Phase::PendingEnter){error="Static inspection is not pending entry.";return false;}
    try{
        if(!ordinary||!OrdinaryRenderer(*ordinary)||!SameSession(edit)||!Eligible(edit,busy,error)){
            Clear();error="Original clean workspace changed or is no longer ready; static inspection cancelled.";return false;
        }
        if(sculpt_owner_){
            // Recheck the complete pair before ordinary retirement; no
            // single-GLB fallback or unverified second snapshot.
            sculpt_owner_.reset();auto fresh=VerifyNativeStaticSculptComparison(sculpt_metadata_,sculpt_approved_,error);
            if(!fresh){Clear();return false;}
            sculpt_owner_=std::move(fresh);sculpt_metadata_.reset();sculpt_approved_.clear();
        }else if(revision_owner_){
            // Re-derive the full typed closure from the same independently
            // pinned marker immediately before retiring ordinary ownership.
            // Never fall back to importing just its referenced GLB.
            auto fresh=VerifyNativeStaticCharacterRevision(revision_metadata_,error);
            if(!fresh){Clear();return false;}
            revision_owner_=std::move(fresh);
        }else if(static_source::Read(source_)!=source_bytes_){
            Clear();error="Static source bytes changed before renderer entry; select and verify again.";return false;
        }
        // Never weaken InitializeStaticCharacterInspection's global exclusive
        // registration guard. No ordinary scene may coexist with this owner.
        ordinary.reset();
        phase_=Phase::PendingRestore; // any subsequent failure requires restore
        if(!PrepareRenderer(*Asset(),error))return false;
        phase_=Phase::Active;error.clear();return true;
    }catch(const std::exception& e){
        if(ordinary)Clear();else{DropStatic();phase_=Phase::PendingRestore;}
        error=e.what();return false;
    }
}
bool EditorStaticCharacterInspection::PrepareRenderer(const NativeStaticCharacterInspectionAsset& asset,std::string& error,const std::optional<NativeFaceKey>& key)
{
    renderer_=std::make_unique<SceneRenderer>();
    if(!renderer_->InitializeStaticCharacterInspection(asset,error)){
        DropStatic();return false;
    }
    renderer_->ApplyFidelity(*style_);
    if((key&&(!asset.AuthoredFaceOwnership()||!renderer_->SetFaceKeyLight(key)||!renderer_->face_key_))||
       (!key&&renderer_->face_key_)){
        error="Static inspection explicit FaceKey state refused; no implicit lighting.";DropStatic();return false;
    }
    if(renderer_->SetCharacterPose({})||renderer_->SetCharacterExpressionMix({})||
       renderer_->SetCharacterGarmentSimulation(0,{})||renderer_->SnapshotCharacterPublishedPose()||
       renderer_->character_.HasFaceLayers()||renderer_->character_.HasEyeOverlayStacks()||
       renderer_->character_.SupportsCastShadow()||renderer_->character_.ReadyForTrioMonoDiagnostic()||
       renderer_->SceneShadowsActive()||renderer_->ActorShadowActive()){
        error="Static inspection acquired unexpected pose or shadow authority.";DropStatic();return false;
    }
    raster_=std::make_unique<SceneViewportTarget>();logical_=std::make_unique<SceneViewportTarget>();
    return true;
}
bool EditorStaticCharacterInspection::MatchesMetric(const NativeStaticCharacterRevisionMetadata& m)const noexcept
{
    return m.Pivot()==framing_.pivot&&m.Radius()==framing_.radius&&m.Front()==(framing_.front>0.F?"+z":"-z");
}
bool EditorStaticCharacterInspection::MatchesCurrentFrame(float azimuth,unsigned scale)const noexcept
{
    return last_frame_&&last_frame_->azimuth==azimuth&&last_frame_->scale==scale;
}
bool EditorStaticCharacterInspection::RequestComparison(const NativeEditSession& edit,
    const NativeStaticCharacterRevisionMetadata::Ptr& metadata,float azimuth,unsigned scale,std::string& error)
{
    if(phase_!=Phase::Active||!revision_owner_||active_b_||comparison_owner_||companion_owner_||!metadata||
       !SameSession(edit)||!MatchesCurrentFrame(azimuth,scale)){
        error="Show the accepted artist revision A at the requested camera/raster before selecting a new B.";return false;
    }
    if(metadata->MarkerSha256()==revision_owner_->Metadata().MarkerSha256()||!MatchesMetric(*metadata)){
        error="Comparison B requires a distinct revision and exactly the same native metric pivot, radius and front as A.";return false;
    }
    try{
        auto b=VerifyNativeStaticCharacterRevision(metadata,error);if(!b)return false;
        comparison_source_=b->Metadata().Marker().parent_path()/"inspection.glb";
        comparison_metadata_=metadata;comparison_owner_=std::move(b);
        target_b_=true;recovering_=false;switch_frame_=last_frame_;comparison_status_.clear();
        phase_=Phase::PendingCompareSwitch;error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
bool EditorStaticCharacterInspection::RequestCompareSlot(const NativeEditSession& edit,bool show_b,float azimuth,unsigned scale,std::string& error)
{
    if(phase_!=Phase::Active||!revision_owner_||!comparison_owner_||companion_owner_||show_b==active_b_||
       !SameSession(edit)||!MatchesCurrentFrame(azimuth,scale)){
        error="Render the current retained revision at the requested camera/raster before switching.";comparison_status_=error;return false;
    }
    target_b_=show_b;recovering_=false;switch_frame_=last_frame_;comparison_status_.clear();
    phase_=Phase::PendingCompareSwitch;error.clear();return true;
}
bool EditorStaticCharacterInspection::ClearComparison(std::string& error)
{
    if(phase_!=Phase::Active||active_b_||!comparison_owner_){
        error="Show revision A before clearing retained comparison B.";comparison_status_=error;return false;
    }
    comparison_owner_.reset();comparison_metadata_.reset();comparison_source_.clear();
    comparison_status_="Comparison B released; retained revision A unchanged.";error.clear();return true;
}
bool EditorStaticCharacterInspection::CompanionMatchesBase(const NativeVerifiedStaticFaceCompanion& companion)const noexcept
{
    if(!revision_owner_)return false;
    const auto& base=companion.Base();const auto& active=*revision_owner_;
    return base.Metadata().MarkerSha256()==active.Metadata().MarkerSha256()&&
        base.Metadata().Marker()==active.Metadata().Marker()&&base.Metadata().Source().sha256==active.Metadata().Source().sha256&&
        base.Asset().SourceSha256()==active.Asset().SourceSha256()&&MatchesMetric(base.Metadata())&&
        companion.MarkedAsset().AuthoredFaceOwnership().has_value();
}
const NativeStaticCharacterInspectionAsset* EditorStaticCharacterInspection::CompanionAsset(CompanionDisplay display)const noexcept
{
    if(display==CompanionDisplay::Base)return revision_owner_?&revision_owner_->Asset():nullptr;
    if(!companion_owner_||(display==CompanionDisplay::MarkedKey&&!companion_owner_->FaceKey()))return nullptr;
    return &companion_owner_->MarkedAsset();
}
void EditorStaticCharacterInspection::DropCompanion()noexcept
{
    companion_owner_.reset();companion_metadata_.reset();companion_source_.clear();companion_approved_.clear();
    active_companion_=target_companion_=CompanionDisplay::Base;companion_switch_=false;
}
bool EditorStaticCharacterInspection::RequestCompanion(const NativeEditSession& edit,
    const NativeStaticFaceCompanionMetadata::Ptr& metadata,std::string_view approved,std::string& error)
{
    if(phase_!=Phase::Active||!revision_owner_||active_b_||comparison_owner_||companion_owner_||
       active_companion_!=CompanionDisplay::Base||!SameSession(edit)||!last_frame_||!metadata||
       metadata->Base().MarkerSha256()!=revision_owner_->Metadata().MarkerSha256()||approved!=metadata->MarkerSha256()){
        error="Show retained typed revision A without B/companion and explicitly consent to its exact companion marker first.";return false;
    }
    try{
        // Complete explicit local verification before any renderer change.
        auto owner=VerifyNativeStaticFaceCompanion(metadata,approved,error);
        if(!owner)return false;
        if(!CompanionMatchesBase(*owner)){error="Verified companion is not for the exact accepted revision A.";return false;}
        const auto& deps=owner->Metadata().ScalarDependencies();
        const auto marked=std::ranges::find_if(deps,[](const auto& d){return d.role=="marked_glb";});
        if(marked==deps.end()){error="Verified companion marked source missing.";return false;}
        companion_source_=marked->path;companion_approved_=approved;companion_metadata_=metadata;companion_owner_=std::move(owner);
        companion_status_="Verified local companion retained. Unmarked A stays visible until explicit Show marked off.";
        error.clear();return true;
    }catch(const std::exception& e){DropCompanion();error=e.what();return false;}
}
bool EditorStaticCharacterInspection::RequestCompanionDisplay(const NativeEditSession& edit,CompanionDisplay display,
    float azimuth,unsigned scale,std::string& error)
{
    if(phase_!=Phase::Active||!revision_owner_||active_b_||comparison_owner_||!companion_owner_||
       !SameSession(edit)||!MatchesCurrentFrame(azimuth,scale)||display==active_companion_||
       (display!=CompanionDisplay::Base&&display!=CompanionDisplay::MarkedOff&&display!=CompanionDisplay::MarkedKey)||
       (display==CompanionDisplay::MarkedKey&&(active_companion_!=CompanionDisplay::MarkedOff||!companion_owner_->FaceKey()))){
        error="Companion display requires retained A at the exact camera/raster, explicit marked off before authored key, and no B.";companion_status_=error;return false;
    }
    target_companion_=display;companion_switch_=true;recovering_=false;switch_frame_=last_frame_;companion_status_.clear();phase_=Phase::PendingCompareSwitch;error.clear();return true;
}
bool EditorStaticCharacterInspection::ClearCompanion(std::string& error)
{
    if(phase_!=Phase::Active||active_companion_!=CompanionDisplay::Base||!companion_owner_){error="Show retained unmarked A before clearing its companion.";companion_status_=error;return false;}
    DropCompanion();companion_status_="Companion released; retained unmarked revision A unchanged.";error.clear();return true;
}
void EditorStaticCharacterInspection::PrepareCompanionSwitch(const NativeEditSession& edit,std::string& error)
{
    const bool recovery=phase_==Phase::PendingCompareRecovery;
    const auto before_retire=[&](std::string_view why){
        // New first-load companion is not an accepted display if its closure
        // changed. Already accepted retained snapshots do not reread disk.
        if(companion_metadata_)DropCompanion();
        companion_status_="Companion refused before retiring current display: "+std::string(why);
        companion_switch_=false;phase_=Phase::Active;switch_frame_.reset();
    };
    if(!SameSession(edit)||!switch_frame_){error="Original ordinary workspace changed; companion cannot continue.";if(recovery){companion_status_=error;phase_=Phase::CompareRecoveryBlocked;}else before_retire(error);return;}
    bool retired=false;
    try{
        if(!recovery&&companion_metadata_){
            // First Show marked off: old Base A renderer and owner stay alive
            // while exact companion closure is rechecked on this next Draw.
            // Drop only pending duplicate CPU snapshot before re-verification.
            if(active_companion_!=CompanionDisplay::Base){error="Pending companion has no accepted marked frame.";before_retire(error);return;}
            companion_owner_.reset();auto fresh=VerifyNativeStaticFaceCompanion(companion_metadata_,companion_approved_,error);
            if(!fresh||!CompanionMatchesBase(*fresh)){if(error.empty())error="Companion base identity changed before entry.";before_retire(error);return;}
            companion_owner_=std::move(fresh);
        }
        if(recovery){target_companion_=active_companion_;recovering_=true;}
        const auto* asset=CompanionAsset(target_companion_);
        if(!asset){error="Retained companion display asset missing.";if(recovery)ComparisonFailed(error);else before_retire(error);return;}
        const auto key=target_companion_==CompanionDisplay::MarkedKey?companion_owner_->FaceKey():std::optional<NativeFaceKey>{};
        // Next Draw only: previous producer and targets retired, immutable
        // CPU owners remain alive and exact locked camera/raster retained.
        DropStatic();retired=true;phase_=recovery?Phase::CompareRecoveryBlocked:Phase::PendingCompareRecovery;
        if(!PrepareRenderer(*asset,error,key)){ComparisonFailed(error);return;}
        phase_=Phase::CompareCandidate;error.clear();
    }catch(const std::exception& e){error=e.what();if(!recovery&&!retired)before_retire(error);else ComparisonFailed(error);}
}
void EditorStaticCharacterInspection::PrepareComparison(const NativeEditSession& edit,std::string& error)
{
    if(phase_!=Phase::PendingCompareSwitch&&phase_!=Phase::PendingCompareRecovery)return;
    if(sculpt_owner_){PrepareSculptSwitch(edit,error);return;}
    if(companion_switch_){PrepareCompanionSwitch(edit,error);return;}
    const bool recovery=phase_==Phase::PendingCompareRecovery;
    if(!SameSession(edit)||!switch_frame_){
        error="Original ordinary workspace changed; comparison cannot continue.";
        comparison_status_=error;
        if(!recovery&&comparison_metadata_){comparison_owner_.reset();comparison_metadata_.reset();comparison_source_.clear();}
        phase_=recovery?Phase::CompareRecoveryBlocked:Phase::Active;
        if(!recovery)switch_frame_.reset();
        return;
    }
    bool retired=false;
    const auto refuse_before_retire=[&](std::string_view reason){
        if(comparison_metadata_){comparison_owner_.reset();comparison_metadata_.reset();comparison_source_.clear();}
        comparison_status_="Comparison refused before retiring current revision: "+std::string(reason);
        phase_=Phase::Active;switch_frame_.reset();
    };
    try{
        if(!recovery&&comparison_metadata_){
            // The initial B source must still match its reviewed bytes. Drop
            // pending CPU B before re-decoding to bound owner memory. The
            // accepted A renderer and its owner remain alive throughout.
            comparison_owner_.reset();
            auto fresh=VerifyNativeStaticCharacterRevision(comparison_metadata_,error);
            if(!fresh||!MatchesMetric(fresh->Metadata())){
                if(error.empty())error="Comparison B metric changed before entry.";
                comparison_metadata_.reset();comparison_source_.clear();
                comparison_status_="Comparison B refused before retiring A: "+error;
                phase_=Phase::Active;switch_frame_.reset();return;
            }
            comparison_owner_=std::move(fresh);comparison_metadata_.reset();
        }
        if(recovery){target_b_=active_b_;recovering_=true;}
        const auto* target=target_b_?comparison_owner_.get():revision_owner_.get();
        if(!target){
            error="Retained comparison target missing.";
            if(recovery)ComparisonFailed(error);else refuse_before_retire(error);
            return;
        }
        // No submitted texture survives this Draw boundary. Exactly one
        // registered SceneRenderer; immutable CPU owners remain live.
        DropStatic();retired=true;
        phase_=recovery?Phase::CompareRecoveryBlocked:Phase::PendingCompareRecovery;
        if(!PrepareRenderer(target->Asset(),error)){ComparisonFailed(error);return;}
        phase_=Phase::CompareCandidate;error.clear();
    }catch(const std::exception& e){
        error=e.what();
        if(!recovery&&!retired)refuse_before_retire(error);
        else ComparisonFailed(error);
    }
}
void EditorStaticCharacterInspection::ComparisonFailed(std::string_view error)
{
    if(companion_switch_)companion_status_=std::string(recovering_?"Could not restore retained companion display: ":"Companion switch refused: ")+std::string(error);
    else comparison_status_=std::string(recovering_?"Could not restore retained revision: ":"Comparison switch refused: ")+std::string(error);
    // Submit may have queued partial passes. No destruction inside that
    // Draw: next transition runs only after the outer frame has drained.
    phase_=recovering_?Phase::CompareRecoveryBlocked:Phase::PendingCompareRecovery;
}
void EditorStaticCharacterInspection::RetryComparison()noexcept
{
    if(phase_==Phase::CompareRecoveryBlocked)phase_=Phase::PendingCompareRecovery;
}
void EditorStaticCharacterInspection::DropStatic()noexcept
{
    renderer_.reset();logical_.reset();raster_.reset();
}
void EditorStaticCharacterInspection::Clear()noexcept
{
    DropStatic();style_.reset();asset_.reset();revision_owner_.reset();revision_metadata_.reset();
    comparison_owner_.reset();comparison_metadata_.reset();comparison_source_.clear();comparison_status_.clear();
    DropCompanion();companion_status_.clear();
    sculpt_owner_.reset();sculpt_metadata_.reset();sculpt_approved_.clear();sculpt_paths_={};sculpt_posed_=sculpt_target_posed_=sculpt_first_frame_=false;
    active_b_=target_b_=recovering_=false;last_frame_.reset();switch_frame_.reset();std::string{}.swap(source_bytes_);
    edit_=nullptr;project_.clear();source_.clear();recipe_sha_.clear();scene_sha_.clear();
    selected_.reset();phase_=Phase::Idle;
}
void EditorStaticCharacterInspection::RequestReturn()noexcept
{
    if(phase_==Phase::PendingEnter)Clear();
    else if(phase_==Phase::Active||phase_==Phase::PendingCompareSwitch||phase_==Phase::CompareCandidate||
            phase_==Phase::PendingCompareRecovery||phase_==Phase::CompareRecoveryBlocked)phase_=Phase::PendingRestore;
}
bool EditorStaticCharacterInspection::Restore(const NativeEditSession& edit,
    std::unique_ptr<SceneRenderer>& ordinary,const RestoreOrdinary& prepare,std::string& error)
{
    if(phase_!=Phase::PendingRestore&&phase_!=Phase::RestoreBlocked){
        error="Static inspection does not own an ordinary restore transition.";return false;
    }
    DropStatic();phase_=Phase::RestoreBlocked;
    if(ordinary||!SameSession(edit)||!prepare){
        error="Ordinary workspace changed or restore preparation unavailable; no Project was replaced.";return false;
    }
    try{
        auto restored=prepare(error);
        if(!restored||!OrdinaryRenderer(*restored)){
            if(error.empty())error="Could not rebuild the original ordinary viewport; retry restore.";return false;
        }
        if(!SameSession(edit)){error="Original workspace changed during restore; no prepared renderer adopted.";return false;}
        ordinary=std::move(restored);
        Clear();error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
std::optional<EditorStaticCharacterInspection::Frame> EditorStaticCharacterInspection::Submit(
    std::uint16_t width,std::uint16_t height,float degrees,unsigned scale,std::string& error)
{
    const bool candidate=phase_==Phase::CompareCandidate;
    if(phase_!=Phase::Active&&!candidate){error="Static inspection renderer is not ready to submit.";return {};}
    const auto* candidate_owner=target_b_?comparison_owner_.get():revision_owner_.get();
    const auto* target=candidate?(sculpt_owner_?SculptAsset(sculpt_target_posed_):companion_switch_?CompanionAsset(target_companion_):(candidate_owner?&candidate_owner->Asset():nullptr)):Asset();
    if(!target){error="Retained static asset unavailable.";if(candidate)ComparisonFailed(error);return {}; }
    if(candidate&&(!switch_frame_||switch_frame_->width!=width||switch_frame_->height!=height||
        switch_frame_->azimuth!=degrees||switch_frame_->scale!=scale)){
        error="Comparison requires the exact retained camera and raster frame.";ComparisonFailed(error);return {};
    }
    std::optional<Frame> frame;
    try{frame=SubmitFrame(*target,width,height,degrees,scale,error);}
    catch(const std::exception& e){error=e.what();}
    if(!frame){
        last_frame_.reset();if(candidate)ComparisonFailed(error);else if(sculpt_owner_&&sculpt_first_frame_)phase_=Phase::PendingRestore;return {};
    }
    last_frame_=ComparisonFrame{width,height,degrees,scale};
    if(sculpt_owner_)sculpt_first_frame_=false;
    if(candidate){
        phase_=Phase::Active;switch_frame_.reset();
        if(sculpt_owner_){
            sculpt_posed_=sculpt_target_posed_;
            if(recovering_)comparison_status_="Prior retained sculpt snapshot restored. "+comparison_status_;
            else comparison_status_=sculpt_posed_?"Showing retained saved-weight sculpt snapshot.":"Showing retained neutral sculpt snapshot.";
        }else if(companion_switch_){
            active_companion_=target_companion_;
            if(recovering_)companion_status_="Prior retained companion display restored. "+companion_status_;
            else if(active_companion_==CompanionDisplay::Base)companion_status_="Showing retained unmarked revision A.";
            else{
                companion_metadata_.reset();companion_approved_.clear(); // first marked frame accepted, snapshot no longer live disk
                companion_status_=active_companion_==CompanionDisplay::MarkedKey?"Showing marked revision with explicitly applied artist FaceLight.":"Showing retained marked revision, FaceLight off.";
            }
            companion_switch_=false;
        }else{
            active_b_=target_b_;
            if(recovering_)comparison_status_="Prior retained revision restored. "+comparison_status_;
            else comparison_status_=active_b_?"Showing retained revision B.":"Showing retained revision A.";
        }
        recovering_=false;
    }
    return frame;
}
std::optional<EditorStaticCharacterInspection::Frame> EditorStaticCharacterInspection::SubmitFrame(
    const NativeStaticCharacterInspectionAsset& asset,std::uint16_t width,std::uint16_t height,float degrees,unsigned scale,std::string& error)
{
    if(!renderer_||!raster_||!logical_||!width||!height||
       width>1280||height>800||!std::isfinite(degrees)||std::abs(degrees)>180.F||(scale!=1&&scale!=2)){
        error="Active static inspection requires bounded dimensions, angle and explicit 1x or 2x raster.";return {};
    }
    const auto limit=bgfx::getCaps()->limits.maxTextureSize;
    if(unsigned(width)*scale>limit||unsigned(height)*scale>limit){
        error="Requested static raster exceeds native texture limits.";return {};
    }
    const auto direction=static_source::OrbitDirection(degrees);
    const auto& p=framing_.pivot;
    const CameraPlacement camera{{p[0]+framing_.radius*direction[0],p[1],
        p[2]+framing_.radius*framing_.front*direction[1]},p,true};
    renderer_->SetCamera(camera);
    for(const auto& s:asset.Surfaces())for(const auto& v:s.vertices){
        const auto q=renderer_->ProjectViewport(width,height,v.position);
        if(!q||!((*q)[0]>0.F&&(*q)[0]<1.F&&(*q)[1]>0.F&&(*q)[1]<1.F)){
            error="Actual static camera clips source vertices at this aspect; resize or select a wider metric frame.";return {};
        }
    }
    const auto color=scale==2?renderer_->SubmitResolvedViewport(*raster_,*logical_,width,height):
        renderer_->SubmitViewport(*raster_,width,height,false);
    if(!bgfx::isValid(color)||raster_->Width()!=unsigned(width)*scale||raster_->Height()!=unsigned(height)*scale||
       raster_->Samples()!=1||!raster_->HasStencil()||
       (scale==1&&color.idx!=raster_->Color().idx)||
       (scale==2&&(logical_->Width()!=width||logical_->Height()!=height||color.idx!=logical_->Color().idx))||
       renderer_->SceneShadowsActive()||renderer_->ActorShadowActive()){
        error="Actual requested static NPR viewport unavailable; no lower-resolution fallback.";return {};
    }
    error.clear();return Frame{color,raster_->Color(),width,height,raster_->Width(),raster_->Height(),scale};
}
