#pragma once
#include "editor_generic_scale_layer.h"
#include <array>
#include <optional>

class EditorGenericScaleLayerPanel final
{
public:
    void Draw(const std::filesystem::path&,std::string_view,const NativeVerifiedGenericCreator&);
    bool Dirty()const noexcept{return controller_&&controller_->Dirty();}
    const NativeGenericDisplayScaleDraft::Evaluation* CurrentValidatedEvaluation()const noexcept
    {return controller_&&controller_->CurrentValidated()?controller_->LastValid():nullptr;}
private:
    std::optional<EditorGenericScaleLayer> controller_;
    std::array<char,4097> open_path_{},save_path_{};
    std::array<char,65> open_sha_{};
    std::string error_,saved_sha_;
};
