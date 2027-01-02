#include "editor_generic_creator_inspection.h"
#include "editor_imgui_renderer.h"
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
#include "editor_generic_scale_layer_panel.h"
#endif
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace {
constexpr double pi=3.14159265358979323846;
constexpr auto panel_flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
    ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings;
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
        ImGui::TextDisabled("Unscaled reviewed viewport | 5 reviewed keys + Bind | Technical lighting | No production admission");
#else
        ImGui::TextDisabled("Read-only | Authored precision: 5 reviewed keys + Bind | Technical lighting | No production admission");
#endif
        ImGui::Separator();
        const float panel=std::clamp(ImGui::GetContentRegionAvail().x*.32F,240.F,420.F);
        const float stage=std::max(120.F,ImGui::GetContentRegionAvail().x-panel-ImGui::GetStyle().ItemSpacing.x);
        if(ImGui::BeginChild("Generic inspection stage",{stage,0},ImGuiChildFlags_Borders)){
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
            if(selected_<0)ImGui::TextUnformatted("Selected: Bind pose");
            else ImGui::Text("Selected reviewed key %d / %.3f seconds",selected_+1,SelectedFrame().seconds);
            ImGui::TextDisabled("Right drag: orbit | Wheel: zoom out / return to fit");
            const auto size=ImGui::GetContentRegionAvail();const auto scale=ImGui::GetIO().DisplayFramebufferScale;
            if(!close&&!fatal_&&renderer_&&size.x>1&&size.y>1){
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
                        if(ImGui::IsItemActive()&&ImGui::IsMouseDown(ImGuiMouseButton_Right)){
                            yaw_=std::remainder(yaw_-io.MouseDelta.x*.009,2*pi);
                            pitch_=std::clamp(pitch_+io.MouseDelta.y*.009,-1.25,1.25);
                        }
                        if(ImGui::IsItemHovered()&&io.MouseWheel!=0)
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
                scale_layer_->Draw(std::filesystem::u8path(path_.data()),digest_.data(),*owner_);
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
    ImGui::End();return close;
}
