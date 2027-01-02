#include "editor_generic_creator_inspection.h"
#include "editor_imgui_renderer.h"
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
#include "editor_generic_scale_layer_panel.h"
#include "editor_environment_revision_frame.h"
#include <imgui_internal.h>
#include <numeric>
#endif
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
#include "native_generic_feature_composition.h"
#include "editor_environment_revision_frame.h"
#include <imgui_internal.h>
#include <numeric>
#endif
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <exception>
#include <cstdio>
#include <filesystem>

namespace {
constexpr double pi=3.14159265358979323846;
constexpr auto panel_flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
    ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings;
}
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
struct EditorGenericCreatorInspection::ScaleReviewState
{
    explicit ScaleReviewState(std::shared_ptr<const NativeVerifiedGenericCreator> source,
        const NativeGenericDisplayScaleDraft::Evaluation& e,int k,unsigned w,unsigned h)
        :owner(std::move(source)),evaluation(e),key(k),width(w),height(h){}
    // Independently retain the exact borrowed asset until both private
    // renderer/target owners have been destroyed (reverse member order).
    std::shared_ptr<const NativeVerifiedGenericCreator> owner;
    NativeGenericDisplayScaleDraft::Evaluation evaluation;
    int key;
    unsigned width,height;
    std::array<std::unique_ptr<SceneRenderer>,2> renderers;
    std::array<SceneViewportTarget,2> targets;
    std::array<std::vector<std::array<float,3>>,2> actual_skin;
};
#endif
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
struct EditorGenericCreatorInspection::FeatureReviewPanel
{
    struct Form {std::array<char,129> group{};std::array<char,4097> path{};std::array<char,65> sha{};float seconds{};};
    struct Accepted {
        // Actual borrowed renderer asset is held until renderer destruction.
        std::shared_ptr<const NativeVerifiedGenericCreator> owner;
        NativeGenericFeatureComposition composition;
        std::unique_ptr<SceneRenderer> renderer;
        SceneViewportTarget target;
        std::vector<std::array<float,3>> actual_skin;
    };
    std::array<Form,3> rows{};
    unsigned count=1,width{},height{};
    CameraPlacement camera{};
    std::shared_ptr<Accepted> accepted;
    bool pending{},clear{},outer_close{};
    std::string error;
};
#endif
bool EditorGenericCreatorInspection::FeatureReviewAccepted()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    return feature_review_&&bool(feature_review_->accepted);
#else
    return false;
#endif
}
std::size_t EditorGenericCreatorInspection::FeatureReviewCount()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    if(FeatureReviewAccepted())return feature_review_->accepted->composition.Sources().size();
#endif
    return 0;
}
std::optional<float> EditorGenericCreatorInspection::FeatureReviewElapsed(std::string_view group)const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    if(FeatureReviewAccepted()){
        const auto* frame=feature_review_->accepted->composition.Current();
        if(frame)for(const auto& clock:frame->clocks)if(clock.group==group)return clock.seconds;
    }
#else
    (void)group;
#endif
    return std::nullopt;
}
std::span<const std::array<float,3>> EditorGenericCreatorInspection::FeatureReviewPublishedSkin()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    if(FeatureReviewAccepted())return feature_review_->accepted->actual_skin;
#endif
    return {};
}
void EditorGenericCreatorInspection::RequestFeatureOuterClose()
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    if(feature_review_){feature_review_->pending=false;feature_review_->clear=true;feature_review_->outer_close=true;}
#endif
}
void EditorGenericCreatorInspection::DrawFeatureReview(bool close)
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    const bool can_open=!close&&!fatal_&&owner_&&renderer_&&!feature_review_&&!scale_review_&&!scale_review_pending_&&
        !scale_review_clear_&&!HasUnsavedScaleLayer()&&bgfx::isValid(viewport_.Color())&&
        fate::editor_environment_frame::Supports(viewport_.Width(),viewport_.Height());
    ImGui::BeginDisabled(!can_open);
    if(ImGui::Button("Review independent feature motion...")){
        try{
            auto draft=std::make_shared<FeatureReviewPanel>();
            draft->width=viewport_.Width();draft->height=viewport_.Height();
            draft->camera=renderer_->CurrentCamera();
            feature_review_=std::move(draft);ImGui::OpenPopup("Independent generic feature motion");
        }catch(const std::exception& e){error_=e.what();}
    }
    ImGui::EndDisabled();
    if(!feature_review_||feature_review_->clear||close)return;
    const auto* main=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({main->WorkPos.x+std::max(0.F,main->WorkSize.x-540.F),main->WorkPos.y+32.F},ImGuiCond_Appearing);
    if(!ImGui::BeginPopupModal("Independent generic feature motion",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        feature_review_->pending=false;feature_review_->clear=true;return;
    }
    auto& f=*feature_review_;
    ImGui::TextWrapped("One to three explicit complete reviewed semantic branches. Each has an exact Project SHA and independent elapsed seconds. Fixed current camera, raw nonphysical pose review only.");
    std::string group_ids="Reviewed group IDs:";
    for(const auto& group:owner_->Semantics().groups)group_ids+=" "+group.id;
    ImGui::TextWrapped("%s",group_ids.c_str());
    ImGui::BeginDisabled(f.pending);
    for(unsigned n=1;n<=3;++n){
        if(n!=1)ImGui::SameLine();
        const auto label=std::to_string(n)+(n==1?" feature":" features");
        if(ImGui::RadioButton(label.c_str(),f.count==n))f.count=n;
    }
    for(unsigned i=0;i<f.count;++i){
        auto& row=f.rows[i];const auto n=std::to_string(i+1);
        ImGui::SeparatorText(("Feature "+n).c_str());
        ImGui::SetNextItemWidth(350.F);ImGui::InputText(("Group "+n).c_str(),row.group.data(),row.group.size());
        ImGui::SetNextItemWidth(350.F);ImGui::InputText(("Project "+n).c_str(),row.path.data(),row.path.size());
        ImGui::SetNextItemWidth(350.F);ImGui::InputText(("Reviewed SHA "+n).c_str(),row.sha.data(),row.sha.size());
        ImGui::SetNextItemWidth(180.F);ImGui::InputFloat(("Elapsed seconds "+n).c_str(),&row.seconds,0.F,0.F,"%.3f");
    }
    if(ImGui::Button("Apply feature preview")){f.pending=true;f.error.clear();}
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(ImGui::Button("Close feature preview")){
        f.pending=false;f.clear=true;ImGui::CloseCurrentPopup();
    }
    if(f.pending)ImGui::TextUnformatted("Waiting for completed host frame and actual pose/readback.");
    if(f.accepted&&!f.clear){
        ImGui::TextUnformatted("Accepted actual feature frame (not current unreviewed form):");
        for(const auto& clock:f.accepted->composition.Current()->clocks)
            ImGui::Text("%s | %.3f elapsed seconds",clock.group.c_str(),clock.seconds);
    }
    if(!f.error.empty())ImGui::TextWrapped("%s",f.error.c_str());
    ImGui::EndPopup();
#else
    (void)close;
#endif
}
void EditorGenericCreatorInspection::ProcessFeatureReviewAfterFrame(std::uint32_t completed_frame)
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    if(!feature_review_)return;
    auto& f=*feature_review_;
    if(!f.clear&&!f.pending)return;
    const auto* context=ImGui::GetCurrentContext();
    if(!context||context->WithinFrameScope){f.pending=false;f.error="Feature preview requires a completed host frame.";return;}
    if(f.clear){const bool close=f.outer_close;feature_review_.reset();feature_finish_outer_close_=close;return;}
    f.pending=false;
    try{
        if(!owner_||!renderer_||scale_review_||scale_review_pending_||scale_review_clear_||HasUnsavedScaleLayer()||
            f.count<1||f.count>3||f.width!=viewport_.Width()||f.height!=viewport_.Height()||
            !fate::editor_environment_frame::Supports(f.width,f.height)){
            f.error="The fixed reviewed viewport or feature input changed. Close and reopen feature review.";return;
        }
        const auto& retained_camera=renderer_->CurrentCamera();
        if(retained_camera.eye!=f.camera.eye||retained_camera.target!=f.camera.target||
            retained_camera.follow!=f.camera.follow||retained_camera.stereo||f.camera.stereo){
            f.error="The retained ordinary inspection camera changed; close and reopen review.";return;
        }
        std::vector<NativeGenericFeatureComposition::Selection> selections;
        std::vector<NativeGenericFeatureComposition::Clock> clocks;
        for(unsigned i=0;i<f.count;++i){
            const auto& row=f.rows[i];
            selections.push_back({row.group.data(),std::filesystem::u8path(row.path.data()),row.sha.data()});
            clocks.push_back({row.group.data(),row.seconds});
        }
        const auto active_before=OpenReviewedGenericCreatorV2(path_.data(),digest_.data(),f.error);
        if(!active_before||active_before->Source().dependency_sha256!=owner_->Source().dependency_sha256){
            if(f.error.empty())f.error="Exact active reviewed source changed before candidate.";return;
        }
        auto candidate=std::make_shared<FeatureReviewPanel::Accepted>();candidate->owner=owner_;
        auto& composition=candidate->composition;
        if(!composition.Configure(selections,f.error))return;
        if(!composition.MatchesInspectionSource(*active_before)||!composition.MatchesInspectionSource(*owner_)||!composition.Current()){f.error="Feature source does not match the exact active reviewed rig.";return;}
        const auto zero=*composition.Current();
        if(!composition.Sample(clocks,f.error))return;
        const auto& frame=*composition.Current();
        const auto& asset=candidate->owner->Asset();const auto& semantics=candidate->owner->Semantics();
        if(asset.primitives.size()!=1||asset.skins.size()!=1||asset.vertex_streams.size()!=1||
            !asset.garment_contacts.empty()||!asset.expressions.empty()||frame.skin.size()!=1||zero.skin.size()!=1||
            frame.skin[0].stream!=0||frame.skin[0].skin!=0||zero.skin[0].stream!=0||zero.skin[0].skin!=0||
            frame.pose.size()!=asset.node_names.size()||zero.pose.size()!=frame.pose.size()||
            frame.skin[0].positions.size()!=asset.vertex_streams[0].size()||zero.skin[0].positions.size()!=asset.vertex_streams[0].size()||
            asset.vertex_streams[0].size()>4096){
            f.error="Exact generic one-stream feature preview scope refused.";return;
        }
        std::vector<bool> affected(frame.pose.size());
        for(const auto& s:composition.Sources()){
            const auto group=std::ranges::find(semantics.groups,s.group,&NativeGenericRigSemantics::Group::id);
            if(group==semantics.groups.end()){f.error="Explicit active semantic branch absent.";return;}
            for(auto n:group->nodes){if(n>=affected.size()||affected[n]){f.error="Invalid feature subtree overlap.";return;}affected[n]=true;}
        }
        for(std::size_t i=0;i<affected.size();++i)
            if(!affected[i]&&frame.pose[i]!=zero.pose[i]){f.error="Protected feature pose differs.";return;}
        for(std::size_t j=0;j<asset.vertex_streams[0].size();++j){
            const auto& v=asset.vertex_streams[0][j];bool related=false;
            for(std::size_t i=0;i<v.weights.size();++i)if(v.weights[i]>0)related=related||affected.at(asset.skins[0].at(v.joints[i]).node);
            if(!related&&frame.skin[0].positions[j]!=zero.skin[0].positions[j]){f.error="Protected feature skin differs.";return;}
        }
        auto r=std::make_unique<SceneRenderer>();
        if(!r->Initialize(stage_,false,true)||!r->SetSceneShadowStyle(std::nullopt)||
            !r->SetCharacter(asset,{0,0,0},false)||!r->SetCharacterPose(frame.pose)){
            f.error="Actual feature candidate renderer refused.";return;
        }
        r->SetViewportSamples(1);r->SetCamera(f.camera);
        // The same actual user-chosen camera/raster is held for every
        // independent clock combination. Reject rather than auto-refit.
        for(const auto& row:frame.skin)for(const auto& point:row.positions){
            const auto uv=r->ProjectViewport(f.width,f.height,point);
            if(!uv||(*uv)[0]<=0||(*uv)[0]>=1||(*uv)[1]<=0||(*uv)[1]>=1){
                f.error="Actual feature skin is outside the fixed camera. Close review and zoom out.";return;
            }
        }
        const auto pose=r->SnapshotCharacterPublishedPose();const auto& gpu=r->character_;const auto& primitive=asset.primitives.front();
        if(!pose||*pose!=frame.pose||gpu.asset_!=&asset||gpu.expression_weights_.size()!=1||!gpu.expression_weights_[0].empty()||
            !primitive.camera_morphs.empty()||gpu.draws_.size()!=1||gpu.draws_[0].primitive!=0||gpu.draws_[0].stream!=0||
            gpu.draws_[0].expression_stream||gpu.draws_[0].camera_correction||gpu.streams_.size()!=1||!bgfx::isValid(gpu.streams_[0])){
            f.error="Actual feature renderer pose/base stream differs.";return;
        }
        std::vector<std::uint32_t> indices(asset.vertex_streams[0].size());std::iota(indices.begin(),indices.end(),0U);
        const auto points=gpu.ReadPublishedBaseSkinPositions(0,indices);
        if(!points||*points!=frame.skin[0].positions){f.error="Actual feature renderer base-skin kernel differs.";return;}
        candidate->actual_skin=*points;
        auto& out=candidate->target;
        const auto distinct=[&](const SceneViewportTarget& other){
            return out.Color().idx!=other.Color().idx&&out.Framebuffer().idx!=other.Framebuffer().idx&&out.DepthAttachment().idx!=other.DepthAttachment().idx;
        };
        if(!fate::editor_environment_frame::Submit(*r,out,f.width,f.height,completed_frame,f.error)||
            out.Width()!=f.width||out.Height()!=f.height||out.Samples()!=1||!bgfx::isValid(out.Framebuffer())||!bgfx::isValid(out.DepthAttachment())||
            out.HasStencil()!=viewport_.HasStencil()||out.DepthFormat()!=viewport_.DepthFormat()||
            !distinct(viewport_)||(f.accepted&&!distinct(f.accepted->target))||
            !fate::editor_environment_frame::Read(*r,out,completed_frame,f.error)){
            if(f.error.empty())f.error="Actual isolated feature target refused.";return;
        }
        // Reopen every exact reviewed clip and the active source after the
        // completed native frame. No stale source is adopted as a new image.
        NativeGenericFeatureComposition fresh;
        const auto active=OpenReviewedGenericCreatorV2(path_.data(),digest_.data(),f.error);
        if(!active||active->Source().dependency_sha256!=owner_->Source().dependency_sha256||
            !fresh.Configure(selections,f.error)||!fresh.MatchesInspectionSource(*active)||!fresh.MatchesInspectionSource(*owner_)||
            !fresh.Sample(clocks,f.error)){
            if(f.error.empty())f.error="Exact active or selected reviewed source changed.";return;
        }
        const auto& check=*fresh.Current();
        if(!std::ranges::equal(fresh.Sources(),composition.Sources())||check.clocks!=frame.clocks||
            check.pose!=frame.pose||check.skin.size()!=1||check.skin[0].stream!=frame.skin[0].stream||
            check.skin[0].skin!=frame.skin[0].skin||check.skin[0].positions!=frame.skin[0].positions){
            f.error="Fresh reviewed feature pose/skin differs; candidate refused.";return;
        }
        candidate->renderer=std::move(r);f.accepted=std::move(candidate);f.error.clear();
    }catch(const std::exception& e){f.error=e.what();}
#else
    (void)completed_frame;
#endif
}
const SceneRenderer* EditorGenericCreatorInspection::Renderer()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    if(FeatureReviewAccepted())return feature_review_->accepted->renderer.get();
#endif
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    if(scale_review_)return scale_review_->renderers[scale_review_show_scaled_?1:0].get();
#endif
    return renderer_.get();
}
const SceneViewportTarget& EditorGenericCreatorInspection::Target()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
    if(FeatureReviewAccepted())return feature_review_->accepted->target;
#endif
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    if(scale_review_)return scale_review_->targets[scale_review_show_scaled_?1:0];
#endif
    return viewport_;
}
std::span<const std::array<float,3>> EditorGenericCreatorInspection::ScaleReviewPublishedSkin()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    if(scale_review_)return scale_review_->actual_skin[scale_review_show_scaled_?1:0];
#endif
    return {};
}
bool EditorGenericCreatorInspection::CanReviewScale()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    return owner_&&renderer_&&scale_layer_&&!fatal_&&!FeatureReviewBusy()&&!scale_review_&&!scale_review_pending_&&!scale_review_clear_&&
        selected_>=0&&selected_<static_cast<int>(owner_->Keys().size())&&
        scale_layer_->CurrentValidatedEvaluation()&&
        viewport_.Width()&&viewport_.Height()&&bgfx::isValid(viewport_.Color())&&viewport_.Samples()==1;
#else
    return false;
#endif
}
void EditorGenericCreatorInspection::RequestScaleReview()
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    if(!CanReviewScale())return;
    try{
        scale_review_pending_=std::make_shared<ScaleReviewState>(owner_,*scale_layer_->CurrentValidatedEvaluation(),selected_,
            viewport_.Width(),viewport_.Height());
        scale_review_error_.clear();
    }catch(const std::exception& e){scale_review_error_=e.what();}
#endif
}
void EditorGenericCreatorInspection::ProcessScaleReviewAfterFrame(std::uint32_t completed_frame)
{
    if(FeatureReviewBusy()){ProcessFeatureReviewAfterFrame(completed_frame);return;}
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    if(!scale_review_pending_&&!scale_review_clear_)return;
    const auto* context=ImGui::GetCurrentContext();
    if(!context||context->WithinFrameScope){scale_review_pending_.reset();scale_review_error_="Scale review requires completed host frame.";return;}
    if(scale_review_clear_){
        scale_review_pending_.reset();scale_review_.reset();scale_review_clear_=false;scale_review_show_scaled_=false;
        if(scale_review_close_after_){scale_review_close_after_=false;scale_review_finish_outer_close_=true;}
        return;
    }
    auto candidate=std::move(scale_review_pending_);
    try{
        const auto* current=scale_layer_?scale_layer_->CurrentValidatedEvaluation():nullptr;
        if(!owner_||candidate->owner!=owner_||!renderer_||!current||selected_!=candidate->key||current->group_id!=candidate->evaluation.group_id||
            current->scales!=candidate->evaluation.scales||candidate->width!=viewport_.Width()||candidate->height!=viewport_.Height()||
            !fate::editor_environment_frame::Supports(candidate->width,candidate->height)){
            scale_review_error_="Current validated scale layer, selected key or unscaled target changed; review refused.";return;
        }
        const auto exact_source=[&](){
            const auto fresh=OpenReviewedGenericCreatorV2(path_.data(),digest_.data(),scale_review_error_);
            return fresh&&fresh->Source().project_sha256==owner_->Source().project_sha256&&
                fresh->Source().dependency_sha256==owner_->Source().dependency_sha256&&fresh->Semantics()==owner_->Semantics();
        };
        if(!exact_source()){if(scale_review_error_.empty())scale_review_error_="Current reviewed source differs.";return;}
        const auto& e=candidate->evaluation;
        const auto& asset=candidate->owner->Asset();const auto& semantics=candidate->owner->Semantics();
        const auto group=std::ranges::find(semantics.groups,e.group_id,&NativeGenericRigSemantics::Group::id);
        const auto& a=owner_->Keys()[static_cast<std::size_t>(selected_)];
        const auto& b=e.frames[static_cast<std::size_t>(selected_)];
        if(group==semantics.groups.end()||asset.primitives.size()!=1||asset.vertex_streams.size()!=1||asset.skins.size()!=1||
            !asset.garment_contacts.empty()||!asset.expressions.empty()||a.skin.size()!=1||b.skin.size()!=1||
            a.skin[0].stream!=0||b.skin[0].stream!=0||a.skin[0].skin!=0||b.skin[0].skin!=0||
            a.skin[0].positions.size()!=asset.vertex_streams[0].size()||b.skin[0].positions.size()!=asset.vertex_streams[0].size()||
            asset.vertex_streams[0].size()>4096||a.pose.size()!=asset.node_names.size()||b.pose.size()!=a.pose.size()||
            a.seconds!=b.seconds){
            scale_review_error_="Exact generic one-stream scale review scope refused.";return;
        }
        for(auto node:group->protected_nodes)if(node>=a.pose.size()||a.pose[node]!=b.pose[node]){
            scale_review_error_="Protected actual branch pose differs.";return;
        }
        // Same explicit camera fitted to the union of bind, all old reviewed
        // keys and all validated scaled keys. Do not edit ordinary camera.
        const auto fit=e.bounds.FitDistance(double(candidate->width)/candidate->height);
        if(!fit||(119.-e.bounds.radius)/ *fit<1.){scale_review_error_="Union scale review bounds cannot fit.";return;}
        const double distance=*fit*std::clamp(zoom_,1.,(119.-e.bounds.radius)/ *fit),horizontal=distance*std::cos(pitch_);
        std::array<float,3> eye{},target{};
        const std::array<double,3> offset{horizontal*std::sin(yaw_),distance*std::sin(pitch_),horizontal*std::cos(yaw_)};
        for(unsigned i=0;i<3;++i){target[i]=static_cast<float>(e.bounds.center[i]);eye[i]=static_cast<float>(e.bounds.center[i]+offset[i]);}
        const double separation=std::hypot(double(eye[0])-target[0],double(eye[1])-target[1],double(eye[2])-target[2]);
        if(!std::isfinite(separation)||separation-e.bounds.radius<=.05||separation+e.bounds.radius>=120.){
            scale_review_error_="Union actual camera clip range refused.";return;
        }
        std::vector<std::uint32_t> indices(asset.vertex_streams[0].size());
        std::iota(indices.begin(),indices.end(),0U);
        for(unsigned i=0;i<2;++i){
            auto r=std::make_unique<SceneRenderer>();const auto& frame=i?b:a;
            auto& out=candidate->targets[i];
            if(!r->Initialize(stage_,false,true)||!r->SetSceneShadowStyle(std::nullopt)||
                !r->SetCharacter(asset,{0,0,0},false)||!r->SetCharacterPose(frame.pose)){
                scale_review_error_="Actual scale review candidate renderer refused.";return;
            }
            r->SetViewportSamples(1);r->SetCamera({eye,target,true});
            const auto matches=[&](const auto& f){
                for(const auto& row:f.skin)for(const auto& p:row.positions){
                    const auto uv=r->ProjectViewport(candidate->width,candidate->height,p);
                    if(!uv||(*uv)[0]<=0||(*uv)[0]>=1||(*uv)[1]<=0||(*uv)[1]>=1)return false;
                }
                return true;
            };
            if(!matches(owner_->Bind())||!std::ranges::all_of(owner_->Keys(),matches)||!std::ranges::all_of(e.frames,matches)){
                scale_review_error_="Actual union camera clips reviewed skin.";return;
            }
            const auto pose=r->SnapshotCharacterPublishedPose();
            const auto& gpu=r->character_;const auto& primitive=asset.primitives.front();
            if(!pose||*pose!=frame.pose||gpu.asset_!=&asset||gpu.expression_weights_.size()!=1||!gpu.expression_weights_[0].empty()||
                !primitive.camera_morphs.empty()||gpu.draws_.size()!=1||gpu.draws_[0].primitive!=0||
                gpu.draws_[0].stream!=0||gpu.draws_[0].expression_stream||gpu.draws_[0].camera_correction||
                gpu.streams_.size()!=1||!bgfx::isValid(gpu.streams_[0])){
                scale_review_error_="Actual reviewed generic renderer pose/base stream differs.";return;
            }
            const auto points=gpu.ReadPublishedBaseSkinPositions(0,indices);
            if(!points||*points!=frame.skin[0].positions){
                scale_review_error_="Actual renderer base-skin kernel differs from validated all-vertex witness.";return;
            }
            candidate->actual_skin[i]=*points;
            const auto distinct=[&](const SceneViewportTarget& other){
                return out.Color().idx!=other.Color().idx&&out.Framebuffer().idx!=other.Framebuffer().idx&&
                    out.DepthAttachment().idx!=other.DepthAttachment().idx;
            };
            if(!fate::editor_environment_frame::Submit(*r,out,candidate->width,candidate->height,completed_frame,scale_review_error_)||
                out.Samples()!=1||out.Width()!=candidate->width||out.Height()!=candidate->height||
                !bgfx::isValid(out.Framebuffer())||!bgfx::isValid(out.DepthAttachment())||
                (i&&(out.DepthFormat()!=candidate->targets[0].DepthFormat()||out.HasStencil()!=candidate->targets[0].HasStencil()))||
                !distinct(viewport_)||(i&&!distinct(candidate->targets[0]))||
                !fate::editor_environment_frame::Read(*r,out,completed_frame,scale_review_error_)){
                if(scale_review_error_.empty())scale_review_error_="Actual isolated scale target refused.";return;
            }
            candidate->renderers[i]=std::move(r);
        }
        // Every point influenced only by protected nodes must remain exactly
        // equal in the actual renderer kernel, not merely CPU predicted.
        for(std::size_t v=0;v<asset.vertex_streams[0].size();++v){
            const auto& point=asset.vertex_streams[0][v];bool affected=false;
            for(std::size_t k=0;k<point.weights.size();++k)if(point.weights[k]>0)
                affected=affected||std::ranges::find(group->nodes,asset.skins[0].at(point.joints[k]).node)!=group->nodes.end();
            if(!affected&&candidate->actual_skin[0][v]!=candidate->actual_skin[1][v]){
                scale_review_error_="Actual renderer changed protected branch vertex.";return;
            }
        }
        if(!exact_source()){if(scale_review_error_.empty())scale_review_error_="Current reviewed source differs after rendering.";return;}
        scale_review_=std::move(candidate);scale_review_show_scaled_=false;scale_review_error_.clear();
    }catch(const std::exception& e){scale_review_error_=e.what();}
#else
    (void)completed_frame;
#endif
}

void EditorGenericCreatorInspection::DrawOpen(bool show_button,bool requested,bool permitted)
{
    ImGui::BeginDisabled(!permitted);
    const bool clicked=show_button&&ImGui::Button("Inspect Reviewed Generic Rig...");
    ImGui::EndDisabled();
    if((clicked||requested)&&permitted){
        path_.fill(0);digest_.fill(0);error_.clear();
        ImGui::OpenPopup("Reviewed Generic Rig");
    }
    if(!ImGui::BeginPopupModal("Reviewed Generic Rig",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::TextWrapped("Read-only isolated Creator inspection. Provide the descriptor and its separately reviewed SHA-256. This does not open a playable Project or sign an asset.");
    ImGui::SetNextItemWidth(600.F);ImGui::InputText("##ReviewedGenericPath",path_.data(),path_.size());
    ImGui::TextUnformatted("Absolute local Project v2 descriptor");
    ImGui::SetNextItemWidth(600.F);ImGui::InputText("##ReviewedGenericSHA",digest_.data(),digest_.size());
    ImGui::TextUnformatted("Expected reviewed SHA-256 (not calculated here)");
    ImGui::BeginDisabled(!permitted||path_[0]==0||digest_[0]==0);
    if(ImGui::Button("Verify and inspect")){
        try{
            if(!std::filesystem::u8path(path_.data()).is_absolute())
                error_="Select an absolute local descriptor path.";
            else{
                auto candidate=OpenReviewedGenericCreatorV2(path_.data(),digest_.data(),error_);
                if(candidate){
                    // Owner only. The private renderer is initialized at the
                    // beginning of NEXT Draw, never in a normal scene frame.
                    owner_=std::move(candidate);selected_=-1;zoom_=1.;yaw_=pitch_=0.;
                    error_.clear();fatal_=false;submitted_=false;ImGui::CloseCurrentPopup();
                }
            }
        }catch(const std::exception& e){error_=e.what();}
    }
    ImGui::EndDisabled();ImGui::SameLine();
    if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
    if(!error_.empty())ImGui::TextWrapped("Inspection refused: %s",error_.c_str());
    ImGui::EndPopup();
}

const NativeReviewedGenericFrame& EditorGenericCreatorInspection::SelectedFrame()const
{return selected_<0?owner_->Bind():owner_->Keys()[static_cast<std::size_t>(selected_)];}
bool EditorGenericCreatorInspection::Prepare()
{
    auto renderer=std::make_unique<SceneRenderer>();
    if(!renderer->Initialize(stage_,false,true)||!renderer->SetSceneShadowStyle(std::nullopt)||
        !renderer->SetCharacter(owner_->Asset(),{0,0,0},false)||
        !renderer->SetCharacterPose(SelectedFrame().pose)){
        error_="Could not initialize exact generic rig inspection renderer.";fatal_=true;return false;
    }
    renderer->SetViewportSamples(1);
    renderer_=std::move(renderer);return true;
}
bool EditorGenericCreatorInspection::Select(int key)
{
    if(!renderer_||key<-1||key>=static_cast<int>(owner_->Keys().size()))return false;
    if(key==selected_)return true;
    const auto& frame=key<0?owner_->Bind():owner_->Keys()[static_cast<std::size_t>(key)];
    if(!renderer_->SetCharacterPose(frame.pose)){
        // The GPU setter need not be transactional. Never claim old/new pose
        // on a possibly partially changed renderer.
        renderer_.reset();fatal_=true;error_="Exact inspected pose could not be published.";return false;
    }
    selected_=key;return true;
}
bool EditorGenericCreatorInspection::FrameCamera(std::uint16_t width,std::uint16_t height)
{
    if(!width||!height)return false;
    const auto& bounds=owner_->Bounds();
    auto fit=bounds.FitDistance(static_cast<double>(width)/height);
    if(!fit)return false;
    const double upper=(119.-bounds.radius)/ *fit;
    if(upper<1.)return false;
    zoom_=std::clamp(zoom_,1.,upper);
    const double distance=*fit*zoom_,horizontal=distance*std::cos(pitch_);
    std::array<float,3> target{},eye{};
    for(unsigned i=0;i<3;++i)target[i]=static_cast<float>(bounds.center[i]);
    const std::array<double,3> offset{horizontal*std::sin(yaw_),distance*std::sin(pitch_),horizontal*std::cos(yaw_)};
    for(unsigned i=0;i<3;++i)eye[i]=static_cast<float>(bounds.center[i]+offset[i]);
    const double separation=std::hypot(double(eye[0])-target[0],double(eye[1])-target[1],double(eye[2])-target[2]);
    if(!std::isfinite(separation)||separation-bounds.radius<=.05||separation+bounds.radius>=120.)return false;
    renderer_->SetCamera({eye,target,true});
    // Verify actual float camera and native projection for every reviewed
    // point, not only a double-precision analytic bounding approximation.
    const auto passes=[&](const auto& frame){
        for(const auto& row:frame.skin)for(const auto& p:row.positions){
            const auto projected=renderer_->ProjectViewport(width,height,p);
            if(!projected||(*projected)[0]<=0||(*projected)[0]>=1||(*projected)[1]<=0||(*projected)[1]>=1)return false;
        }
        return true;
    };
    return passes(owner_->Bind())&&std::ranges::all_of(owner_->Keys(),passes);
}
bool EditorGenericCreatorInspection::HasUnsavedScaleLayer()const noexcept
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    return scale_layer_&&scale_layer_->Dirty();
#else
    return false;
#endif
}
bool EditorGenericCreatorInspection::DrawInspection()
{
    submitted_=false;
    if(scale_review_finish_outer_close_){scale_review_finish_outer_close_=false;return true;}
    if(feature_finish_outer_close_){feature_finish_outer_close_=false;return true;}
    if(!renderer_&&!fatal_)Prepare();
    const auto* main=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(main->WorkPos,ImGuiCond_Always);
    ImGui::SetNextWindowSize(main->WorkSize,ImGuiCond_Always);
    ImGui::SetNextWindowViewport(main->ID);
    bool close=false;
    if(ImGui::Begin("Fate Creator - Reviewed Generic Rig",nullptr,panel_flags)){
        ImGui::TextUnformatted("Fate Character Creator | Reviewed generic rig");ImGui::SameLine();
        if(ImGui::Button("Close inspection"))close=true;
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
        if(editor_close_requested_){
            editor_close_requested_=false;
            if(HasUnsavedScaleLayer()){
                close=false;editor_close_after_discard_=true;
                ImGui::OpenPopup("Discard unsaved scale layer and close inspection");
            }else{close=true;editor_close_confirmed_=true;}
        }else if(close&&HasUnsavedScaleLayer()){
            close=false;editor_close_after_discard_=false;
            ImGui::OpenPopup("Discard unsaved scale layer and close inspection");
        }
        if(ImGui::BeginPopupModal("Discard unsaved scale layer and close inspection",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
            ImGui::TextWrapped(editor_close_after_discard_?
                "Close the editor and discard unsigned local scale inputs? The reviewed rig and ordinary saved Project remain unchanged.":
                "Close inspection and discard unsigned local scale inputs? The reviewed rig and ordinary editor remain unchanged.");
            if(ImGui::Button(editor_close_after_discard_?"Discard local layer and close editor":"Discard and close inspection")){
                close=true;editor_close_confirmed_=editor_close_after_discard_;editor_close_after_discard_=false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();if(ImGui::Button("Keep editing scale layer")){
                close=false;editor_close_after_discard_=false;editor_close_confirmed_=false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        ImGui::TextDisabled(scale_review_?"Retained local scale A/B | same camera | Technical lighting | No production admission":
            "Unscaled reviewed viewport | 5 reviewed keys + Bind | Technical lighting | No production admission");
#else
#ifdef FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW
        if(editor_close_requested_){editor_close_requested_=false;close=true;editor_close_confirmed_=true;}
#endif
        ImGui::TextDisabled("Read-only | Authored precision: 5 reviewed keys + Bind | Technical lighting | No production admission");
#endif
        ImGui::Separator();
        const float panel=std::clamp(ImGui::GetContentRegionAvail().x*.32F,240.F,420.F);
        const float stage=std::max(120.F,ImGui::GetContentRegionAvail().x-panel-ImGui::GetStyle().ItemSpacing.x);
        if(ImGui::BeginChild("Generic inspection stage",{stage,0},ImGuiChildFlags_Borders)){
            ImGui::BeginDisabled(FeatureReviewBusy()||bool(scale_review_)||bool(scale_review_pending_)||scale_review_clear_);
            if(ImGui::Button("+Z")){yaw_=pitch_=0.;}ImGui::SameLine();
            if(ImGui::Button("45 degrees")){yaw_=pi/4;pitch_=0;}ImGui::SameLine();
            if(ImGui::Button("+X")){yaw_=pi/2;pitch_=0;}ImGui::SameLine();
            if(ImGui::Button("-Z")){yaw_=pi;pitch_=0;}ImGui::SameLine();
            if(ImGui::Button("Fit all poses"))zoom_=1.;
            if(!close&&!fatal_&&renderer_){
                if(ImGui::Button("Bind pose"))Select(-1);
                for(int k=0;k<static_cast<int>(owner_->Keys().size());++k){
                    ImGui::SameLine();
                    char label[32];std::snprintf(label,sizeof(label),"Key %d",k+1);
                    if(ImGui::Button(label))Select(k);
                }
            }
            ImGui::EndDisabled();
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
            ImGui::BeginDisabled(close||!CanReviewScale());
            if(ImGui::Button("Review validated branch deformation"))RequestScaleReview();
            ImGui::EndDisabled();
            ImGui::BeginDisabled(close||!scale_review_||scale_review_clear_);
            ImGui::SameLine();if(ImGui::Button("A: reviewed unscaled"))scale_review_show_scaled_=false;
            ImGui::SameLine();if(ImGui::Button("B: validated scaled"))scale_review_show_scaled_=true;
            if(ImGui::Button("Close scale review"))scale_review_clear_=true;
            ImGui::EndDisabled();
            ImGui::TextUnformatted(scale_review_pending_?"Waiting for completed host frame and independent actual A/B readback.":
                scale_review_error_.empty()?" ":scale_review_error_.c_str());
            if(!scale_review_error_.empty()&&ImGui::IsItemHovered())ImGui::SetTooltip("%s",scale_review_error_.c_str());
#endif
            DrawFeatureReview(close);
            if(FeatureReviewAccepted())ImGui::TextUnformatted("Selected: retained actual independent feature pose");
            else if(selected_<0)ImGui::TextUnformatted("Selected: Bind pose");
            else ImGui::Text("Selected reviewed key %d / %.3f seconds",selected_+1,SelectedFrame().seconds);
            ImGui::TextDisabled(FeatureReviewBusy()?"Fixed feature review camera | Close review to orbit":scale_review_?"Matched retained A/B camera | Close review to orbit or edit":"Right drag: orbit | Wheel: zoom out / return to fit");
            const auto size=ImGui::GetContentRegionAvail();const auto scale=ImGui::GetIO().DisplayFramebufferScale;
            if(!close&&!fatal_&&FeatureReviewAccepted()&&size.x>1&&size.y>1){
                const auto& review=Target();const float factor=std::min(size.x/review.Width(),size.y/review.Height());
                const auto flip=bgfx::getCaps()->originBottomLeft;
                ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(review.Color(),true)),
                    {factor*review.Width(),factor*review.Height()},{0,flip?1.F:0.F},{1,flip?0.F:1.F});
                submitted_=true;
            }else if(!close&&!fatal_&&scale_review_&&!scale_review_clear_&&size.x>1&&size.y>1){
                const auto& review=Target();const float scale_factor=std::min(size.x/review.Width(),size.y/review.Height());
                const auto flip=bgfx::getCaps()->originBottomLeft;
                ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(review.Color(),true)),
                    {scale_factor*review.Width(),scale_factor*review.Height()},{0,flip?1.F:0.F},{1,flip?0.F:1.F});
                submitted_=true;
            }else if(!close&&!fatal_&&!scale_review_&&!scale_review_clear_&&renderer_&&size.x>1&&size.y>1){
                const auto limit=std::min<std::uint32_t>(bgfx::getCaps()->limits.maxTextureSize,65535U);
                // First inspection is 1x and bounded to avoid unreviewed
                // high-resolution allocations. Preserve actual pixel aspect.
                const double factor=std::min({1.,1280./(size.x*scale.x),800./(size.y*scale.y),
                    double(limit)/(size.x*scale.x),double(limit)/(size.y*scale.y)});
                const auto w=static_cast<std::uint16_t>(std::max(1.,size.x*scale.x*factor));
                const auto h=static_cast<std::uint16_t>(std::max(1.,size.y*scale.y*factor));
                if(FrameCamera(w,h)){
                    auto texture=renderer_->SubmitViewport(viewport_,w,h,false);
                    if(bgfx::isValid(texture)){
                        submitted_=true;error_.clear();
                        ImGui::InvisibleButton("Generic orbit",size,ImGuiButtonFlags_MouseButtonRight);
                        const auto lo=ImGui::GetItemRectMin(),hi=ImGui::GetItemRectMax();
                        const auto flip=bgfx::getCaps()->originBottomLeft;
                        ImGui::GetWindowDrawList()->AddImage(ImTextureRef(EditorImguiRenderer::TextureId(texture,true)),lo,hi,{0,flip?1.F:0.F},{1,flip?0.F:1.F});
                        const auto& io=ImGui::GetIO();
                        if(!FeatureReviewBusy()&&ImGui::IsItemActive()&&ImGui::IsMouseDown(ImGuiMouseButton_Right)){
                            yaw_=std::remainder(yaw_-io.MouseDelta.x*.009,2*pi);
                            pitch_=std::clamp(pitch_+io.MouseDelta.y*.009,-1.25,1.25);
                        }
                        if(!FeatureReviewBusy()&&ImGui::IsItemHovered()&&io.MouseWheel!=0)
                            zoom_=std::clamp(zoom_*std::exp(-std::clamp(double(io.MouseWheel),-2.,2.)*.14),1.,10.);
                    }else error_="Inspection viewport submission failed.";
                }else error_="Cannot fit all reviewed skin vertices in actual viewport projection.";
            }
            if(!error_.empty())ImGui::TextWrapped("Inspection unavailable: %s",error_.c_str());
        }
        ImGui::EndChild();ImGui::SameLine();
        if(ImGui::BeginChild("Generic rig information",{0,0},ImGuiChildFlags_Borders)){
            const auto& s=owner_->Semantics();const auto& src=owner_->Source();const auto& asset=owner_->Asset();const auto& b=owner_->Bounds();
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
            if(!close){
                if(!scale_layer_)scale_layer_=std::make_shared<EditorGenericScaleLayerPanel>();
                if(FeatureReviewBusy()||scale_review_||scale_review_pending_||scale_review_clear_)
                    ImGui::TextWrapped("Scale inputs and Save As wait until explicit Close scale review.");
                else scale_layer_->Draw(std::filesystem::u8path(path_.data()),digest_.data(),*owner_);
                ImGui::Separator();
            }
#endif
            ImGui::Text("Deform bones: %zu | Semantic groups: %zu",s.bones.size(),s.groups.size());
            ImGui::Text("All-pose bound radius: %.4f m",b.radius);
            if(ImGui::CollapsingHeader("Stable deform identifiers",ImGuiTreeNodeFlags_DefaultOpen)){
                for(const auto& bone:s.bones)ImGui::TextWrapped("%s | %s | parent %s",bone.id.c_str(),bone.name.c_str(),bone.parent_id?bone.parent_id->c_str():"rig object");
            }
            if(ImGui::CollapsingHeader("Semantic branches",ImGuiTreeNodeFlags_DefaultOpen)){
                for(const auto& group:s.groups){
                    ImGui::PushID(group.id.c_str());
                    ImGui::TextWrapped("%s | %s | root %s",group.id.c_str(),group.kind.c_str(),asset.node_names.at(group.root).c_str());
                    if(ImGui::TreeNode("Members / protected complement")){
                        for(auto n:group.nodes)ImGui::TextWrapped("Member: %s",asset.node_names.at(n).c_str());
                        for(auto n:group.protected_nodes)ImGui::TextWrapped("Protected: %s",asset.node_names.at(n).c_str());
                        ImGui::TreePop();
                    }ImGui::PopID();
                }
            }
            if(ImGui::CollapsingHeader("Neutral shape targets",ImGuiTreeNodeFlags_DefaultOpen))
                for(const auto& name:s.shape_targets)ImGui::TextWrapped("%s | neutral only",name.c_str());
            if(ImGui::CollapsingHeader("Reviewed motion tracks",ImGuiTreeNodeFlags_DefaultOpen))
                for(const auto& id:src.motion_track_bone_ids)ImGui::TextWrapped("%s",id.c_str());
            if(ImGui::CollapsingHeader("Exact provenance",ImGuiTreeNodeFlags_DefaultOpen)){
                ImGui::Text("Consumed dependencies: %zu",src.dependency_sha256.size());
                ImGui::TextWrapped("Reviewed Project SHA-256: %s",src.project_sha256.c_str());
                ImGui::TextWrapped("GLB SHA-256: %s",src.glb_sha256.c_str());
                ImGui::TextWrapped("Motion SHA-256: %s",src.motion_sha256.c_str());
                ImGui::TextWrapped("Plan SHA-256: %s",src.plan_sha256.c_str());
                for(const auto& [path,sha]:src.dependency_sha256){ImGui::TextWrapped("%s",path.c_str());ImGui::TextWrapped("%s",sha.c_str());}
            }
        }ImGui::EndChild();
    }
    ImGui::End();
    // Confirmed outer Close must never destroy the borrowed owner or a
    // texture referenced by this frame. With close=true no preview was
    // submitted above; retire the independent pair at the host boundary,
    // then return the already-confirmed Close on the next Draw.
    if(close&&FeatureReviewBusy()){RequestFeatureOuterClose();return false;}
    if(close&&(scale_review_||scale_review_pending_||scale_review_clear_)){
        scale_review_clear_=true;scale_review_close_after_=true;return false;
    }
    return close;
}
