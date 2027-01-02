#include "editor_generic_scale_layer_panel.h"
#include <imgui.h>
#include <exception>

void EditorGenericScaleLayerPanel::Draw(const std::filesystem::path& project,std::string_view sha,const NativeVerifiedGenericCreator& owner){
    if(!ImGui::CollapsingHeader("Local unsigned display-scale authoring"))return;
    ImGui::TextWrapped("CPU key authoring of the retained reviewed source only. Save As revalidates current disk. The viewport stays unscaled until explicit A/B review; no physics, signing or Play.");
    if(!controller_){
        if(ImGui::Button("Create local unsigned scale layer"))controller_=EditorGenericScaleLayer::Open(project,sha,owner,error_);
        if(!error_.empty())ImGui::TextWrapped("%s",error_.c_str());
        return;
    }
    auto& c=*controller_;
    const auto& values=c.Input();
    const char* label=values.group.empty()?"Select semantic branch":values.group.c_str();
    if(ImGui::BeginCombo("Reviewed semantic branch",label)){
        for(const auto& id:c.EligibleGroups())
            if(ImGui::Selectable(id.c_str(),id==values.group))c.SetGroup(id,error_);
        ImGui::EndCombo();
    }
    ImGui::TextUnformatted("Five exact reviewed source key times (seconds)");
    for(std::size_t i=0;i<5;++i){
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("Key %zu / %.3f s",i+1,c.Source().Keys()[i].seconds);
        auto v=c.Input().keys[i];
        ImGui::BeginDisabled(i==0||i==4||c.Input().group.empty());
        if(ImGui::InputFloat3("XYZ scale",v.data(),"%.3f"))c.SetKey(i,v,error_);
        ImGui::EndDisabled();ImGui::PopID();
    }
    ImGui::TextDisabled("Neutral loop endpoints fixed; eligible interior range 0.75–1.25.");
    ImGui::BeginDisabled(c.Input().group.empty()||c.CurrentValidated());
    if(ImGui::Button("Validate all five keys"))c.Validate(error_);
    ImGui::EndDisabled();
    ImGui::BeginDisabled(c.CurrentValidated());
    if(ImGui::Button("Discard unvalidated inputs")){c.DiscardUnvalidated();error_.clear();}
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!c.CanUndo());if(ImGui::Button("Local Undo"))c.Undo(error_);ImGui::EndDisabled();
    ImGui::SameLine();ImGui::BeginDisabled(!c.CanRedo());if(ImGui::Button("Local Redo"))c.Redo(error_);ImGui::EndDisabled();
    if(const auto* v=c.LastValid()){
        ImGui::TextWrapped("%s | branch %s | root %s",c.CurrentValidated()?"Validated current CPU keys":"Last valid CPU keys (not current input)",v->group_id.c_str(),v->root_bone_id.c_str());
        ImGui::Text("Changed keys: %zu | Affected/unaffected vertices: %zu / %zu",v->changed_frames,v->affected_vertices,v->unaffected_vertices);
        ImGui::Text("All-pose bound radius: %.4f m",v->bounds.radius);
    }
    ImGui::Separator();
    ImGui::InputText("Fresh absolute layer path",save_path_.data(),save_path_.size());
    ImGui::TextDisabled("Outside reviewed Project; .fate-display-scale.json");
    ImGui::BeginDisabled(!c.CanSave()||!save_path_[0]);
    if(ImGui::Button("Save As unsigned scale layer")){
        try{auto result=c.SaveAs(std::filesystem::u8path(save_path_.data()),error_);if(result)saved_sha_=*result;}
        catch(const std::exception& e){error_=e.what();}
    }
    ImGui::EndDisabled();
    if(!saved_sha_.empty())ImGui::TextWrapped("Last saved unsigned SHA-256: %s",saved_sha_.c_str());
    ImGui::InputText("Saved unsigned layer path",open_path_.data(),open_path_.size());
    ImGui::InputText("Expected unsigned layer SHA-256",open_sha_.data(),open_sha_.size());
    ImGui::BeginDisabled(c.Dirty()||!open_path_[0]||!open_sha_[0]);
    if(ImGui::Button("Open saved unsigned layer")){
        try{if(c.OpenSaved(std::filesystem::u8path(open_path_.data()),open_sha_.data(),error_))saved_sha_=open_sha_.data();}
        catch(const std::exception& e){error_=e.what();}
    }
    ImGui::EndDisabled();
    if(c.Dirty()){
        ImGui::TextDisabled("Unsaved local scale inputs. Save or discard before opening another layer.");
        if(ImGui::Button("Discard local changes..."))ImGui::OpenPopup("Discard local scale changes");
    }
    if(ImGui::BeginPopupModal("Discard local scale changes",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::TextWrapped("Discard this panel's unsaved inputs and local history? The reviewed source is unchanged.");
        if(ImGui::Button("Discard local changes")){if(c.DiscardToSaved(error_))ImGui::CloseCurrentPopup();}
        ImGui::SameLine();if(ImGui::Button("Keep local changes"))ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if(!error_.empty())ImGui::TextWrapped("%s",error_.c_str());
}
