#pragma once
#include "native_generic_display_scale_draft.h"
#include <filesystem>
#include <optional>
#include <vector>

// CPU-only local control state; no renderer/Project/EditSession references.
class EditorGenericScaleLayer final
{
public:
    using Scale=std::array<float,3>;
    struct Values{
        std::string group;
        NativeGenericDisplayScaleDraft::Scales keys{};
        bool operator==(const Values&)const=default;
    };
    static std::optional<EditorGenericScaleLayer> Open(
        const std::filesystem::path&,std::string_view,const NativeVerifiedGenericCreator&,std::string&);
    const std::vector<std::string>& EligibleGroups()const noexcept{return eligible_;}
    const Values& Input()const noexcept{return input_;}
    const NativeGenericDisplayScaleDraft::Evaluation* LastValid()const noexcept{return valid_?&*valid_:nullptr;}
    const NativeVerifiedGenericCreator& Source()const noexcept{return source_.Source();}
    bool SetGroup(std::string_view,std::string&);
    bool SetKey(std::size_t,const Scale&,std::string&);
    bool Validate(std::string&);
    bool DiscardUnvalidated();
    bool DiscardToSaved(std::string&);
    bool Undo(std::string&);
    bool Redo(std::string&);
    bool CanUndo()const noexcept{return CurrentValidated()&&!undo_.empty();}
    bool CanRedo()const noexcept{return CurrentValidated()&&!redo_.empty();}
    bool CurrentValidated()const noexcept{return valid_&&input_==validated_;}
    bool Dirty()const noexcept{return input_!=saved_;}
    bool CanSave()const noexcept{return CurrentValidated()&&valid_->changed_frames>0;}
    bool OpenSaved(const std::filesystem::path&,std::string_view,std::string&);
    std::optional<std::string> SaveAs(const std::filesystem::path&,std::string&);
private:
    explicit EditorGenericScaleLayer(NativeGenericDisplayScaleDraft source):source_(std::move(source)){}
    bool Restore(const Values&,std::string&);
    NativeGenericDisplayScaleDraft source_;
    std::vector<std::string> eligible_;
    Values input_,validated_,saved_;
    std::optional<NativeGenericDisplayScaleDraft::Evaluation> valid_;
    std::vector<Values> undo_,redo_;
};
