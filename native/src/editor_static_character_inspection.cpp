#include "editor_static_character_inspection.h"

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
bool EditorStaticCharacterInspection::Enter(const NativeEditSession& edit,bool busy,
    std::unique_ptr<SceneRenderer>& ordinary,std::string& error)
{
    if(phase_!=Phase::PendingEnter){error="Static inspection is not pending entry.";return false;}
    try{
        if(!ordinary||!OrdinaryRenderer(*ordinary)||!SameSession(edit)||!Eligible(edit,busy,error)){
            Clear();error="Original clean workspace changed or is no longer ready; static inspection cancelled.";return false;
        }
        if(revision_owner_){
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
        renderer_=std::make_unique<SceneRenderer>();
        if(!renderer_->InitializeStaticCharacterInspection(*Asset(),error)){
            DropStatic();return false;
        }
        renderer_->ApplyFidelity(*style_);
        if(renderer_->SetCharacterPose({})||renderer_->SetCharacterExpressionMix({})||
           renderer_->SetCharacterGarmentSimulation(0,{})||renderer_->SnapshotCharacterPublishedPose()||
           renderer_->character_.HasFaceLayers()||renderer_->character_.HasEyeOverlayStacks()||
           renderer_->character_.SupportsCastShadow()||renderer_->character_.ReadyForTrioMonoDiagnostic()||
           renderer_->SceneShadowsActive()||renderer_->ActorShadowActive()){
            error="Static inspection acquired unexpected pose or shadow authority.";DropStatic();return false;
        }
        raster_=std::make_unique<SceneViewportTarget>();logical_=std::make_unique<SceneViewportTarget>();
        phase_=Phase::Active;error.clear();return true;
    }catch(const std::exception& e){
        if(ordinary)Clear();else{DropStatic();phase_=Phase::PendingRestore;}
        error=e.what();return false;
    }
}
void EditorStaticCharacterInspection::DropStatic()noexcept
{
    renderer_.reset();logical_.reset();raster_.reset();
}
void EditorStaticCharacterInspection::Clear()noexcept
{
    DropStatic();style_.reset();asset_.reset();revision_owner_.reset();revision_metadata_.reset();std::string{}.swap(source_bytes_);
    edit_=nullptr;project_.clear();source_.clear();recipe_sha_.clear();scene_sha_.clear();
    selected_.reset();phase_=Phase::Idle;
}
void EditorStaticCharacterInspection::RequestReturn()noexcept
{
    if(phase_==Phase::PendingEnter)Clear();
    else if(phase_==Phase::Active)phase_=Phase::PendingRestore;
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
    if(phase_!=Phase::Active||!renderer_||!raster_||!logical_||!width||!height||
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
    for(const auto& s:Asset()->Surfaces())for(const auto& v:s.vertices){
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
