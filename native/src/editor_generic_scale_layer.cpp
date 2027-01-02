#include "editor_generic_scale_layer.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr EditorGenericScaleLayer::Scale one{1,1,1};
constexpr std::size_t history_limit=32;
using Values=EditorGenericScaleLayer::Values;
bool SameSource(const NativeVerifiedGenericCreator& a,const NativeVerifiedGenericCreator& b){
    const auto& x=a.Source();const auto& y=b.Source();
    return x.project_sha256==y.project_sha256&&x.manifest_sha256==y.manifest_sha256&&x.glb_sha256==y.glb_sha256&&
        x.material_sha256==y.material_sha256&&x.motion_sha256==y.motion_sha256&&x.wrapper_sha256==y.wrapper_sha256&&
        x.plan_sha256==y.plan_sha256&&x.scene_sha256==y.scene_sha256&&x.recipe_sha256==y.recipe_sha256&&
        x.dependency_sha256==y.dependency_sha256&&x.motion_track_bone_ids==y.motion_track_bone_ids&&a.Semantics()==b.Semantics();
}
void Push(std::vector<Values>& history,const Values& v){
    if(history.size()==history_limit)history.erase(history.begin());
    history.push_back(v);
}
}
std::optional<EditorGenericScaleLayer> EditorGenericScaleLayer::Open(
    const std::filesystem::path& path,std::string_view sha,const NativeVerifiedGenericCreator& owner,std::string& error){
    auto source=NativeGenericDisplayScaleDraft::OpenSource(path,sha,error);if(!source)return {};
    if(!SameSource(source->Source(),owner)){error="Scale layer source is not the same exact reviewed inspection owner.";return {};}
    EditorGenericScaleLayer out(std::move(*source));out.input_.keys.fill(one);
    // Eligibility comes from actual complete reviewed semantic groups and
    // the existing typed layer evaluator, not an inferred bone name.
    for(const auto& group:owner.Semantics().groups){
        std::string diagnostic;
        if(out.source_.Evaluate(group.id,out.input_.keys,diagnostic))out.eligible_.push_back(group.id);
    }
    if(out.eligible_.empty()){error="No eligible isolated semantic branch for local scale authoring.";return {};}
    out.saved_=out.input_;error.clear();return out;
}
bool EditorGenericScaleLayer::SetGroup(std::string_view id,std::string& error){
    if(std::ranges::find(eligible_,id)==eligible_.end()){error="Select an eligible exact reviewed semantic branch.";return false;}
    input_.group=id;error.clear();return true;
}
bool EditorGenericScaleLayer::SetKey(std::size_t key,const Scale& value,std::string& error){
    if(key==0||key>=4){error="Loop endpoints are fixed neutral; edit only interior keys.";return false;}
    // Keep finite invalid input as an explicitly unvalidated draft, never
    // silently clamp or replace the last valid evaluation.
    if(!std::ranges::all_of(value,[](float x){return std::isfinite(x);})){error="Scale key must be finite.";return false;}
    input_.keys[key]=value;error.clear();return true;
}
bool EditorGenericScaleLayer::Restore(const Values& v,std::string& error){
    auto next=source_.Evaluate(v.group,v.keys,error);if(!next)return false;
    input_=validated_=v;valid_=std::move(*next);return true;
}
bool EditorGenericScaleLayer::Validate(std::string& error){
    if(CurrentValidated()){error.clear();return true;}
    const auto prior=validated_;const bool had=valid_.has_value();
    auto next=source_.Evaluate(input_.group,input_.keys,error);if(!next)return false;
    if(had)Push(undo_,prior);
    redo_.clear();validated_=input_;valid_=std::move(*next);return true;
}
bool EditorGenericScaleLayer::DiscardUnvalidated(){
    if(valid_)input_=validated_;else input_=saved_;
    return true;
}
bool EditorGenericScaleLayer::DiscardToSaved(std::string& error){
    if(saved_.group.empty()){input_=validated_=saved_;valid_.reset();}
    else if(!Restore(saved_,error))return false;
    undo_.clear();redo_.clear();error.clear();return true;
}
bool EditorGenericScaleLayer::Undo(std::string& error){
    if(!CanUndo()){error="Validate or discard pending inputs before local Undo.";return false;}
    const auto prior=validated_,next=undo_.back();
    if(!Restore(next,error))return false;
    undo_.pop_back();Push(redo_,prior);return true;
}
bool EditorGenericScaleLayer::Redo(std::string& error){
    if(!CanRedo()){error="Validate or discard pending inputs before local Redo.";return false;}
    const auto prior=validated_,next=redo_.back();
    if(!Restore(next,error))return false;
    redo_.pop_back();Push(undo_,prior);return true;
}
bool EditorGenericScaleLayer::OpenSaved(const std::filesystem::path& p,std::string_view sha,std::string& error){
    if(Dirty()){error="Save or explicitly discard current inputs before opening another local layer.";return false;}
    auto next=source_.OpenSaved(p,sha,error);if(!next)return false;
    input_={next->group_id,next->scales};validated_=saved_=input_;valid_=std::move(*next);
    undo_.clear();redo_.clear();return true;
}
std::optional<std::string> EditorGenericScaleLayer::SaveAs(const std::filesystem::path& p,std::string& error){
    if(!CanSave()){error="Validate a non-neutral current scale layer before Save As.";return {};}
    auto digest=source_.SaveAs(p,input_.group,input_.keys,error);
    if(digest)saved_=input_;
    return digest;
}
