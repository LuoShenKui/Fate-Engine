#pragma once
#include "native_verified_generic_creator.h"
#include "scene_renderer.h"
#include <memory>

// Editor-only, no project/session/authoring mutation API. Retained reviewed
// asset outlives both its renderer and framebuffer. No deferred submission
// of the ordinary scene while active.
class EditorGenericScaleLayerPanel;
class EditorGenericCreatorInspection final
{
public:
    void DrawOpen(bool show_button,bool requested,bool permitted);
    bool Active() const noexcept {return bool(owner_);}
    // true means close requested; caller destroys this state and returns
    // without rendering the ordinary viewport until the next Draw.
    bool DrawInspection();
    bool HasUnsavedScaleLayer()const noexcept;
    void RequestEditorClose()noexcept{editor_close_requested_=true;}
    bool EditorCloseConfirmed()const noexcept{return editor_close_confirmed_;}
    const NativeVerifiedGenericCreator* Owner()const noexcept{return owner_.get();}
    const SceneRenderer* Renderer()const noexcept;
    const SceneViewportTarget& Target()const noexcept;
    const SceneRenderer* UnscaledRenderer()const noexcept{return renderer_.get();}
    const SceneViewportTarget& UnscaledTarget()const noexcept{return viewport_;}
    bool ScaleReviewActive()const noexcept{return bool(scale_review_);}
    bool CanReviewScale()const noexcept;
    bool ShowingScaledReview()const noexcept{return scale_review_show_scaled_;}
    std::span<const std::array<float,3>> ScaleReviewPublishedSkin()const noexcept;
    bool FeatureReviewBusy()const noexcept{return bool(feature_review_);}
    bool FeatureReviewAccepted()const noexcept;
    std::size_t FeatureReviewCount()const noexcept;
    std::optional<float> FeatureReviewElapsed(std::string_view group)const noexcept;
    std::span<const std::array<float,3>> FeatureReviewPublishedSkin()const noexcept;
    // Existing host invokes this after the completed ordinary/private frame.
    void ProcessScaleReviewAfterFrame(std::uint32_t completed_frame);
    int SelectedKey()const noexcept{return selected_;}
    bool Submitted()const noexcept{return submitted_;}
    const std::string& Error()const noexcept{return error_;}
private:
    bool Prepare();
    bool Select(int key);
    bool FrameCamera(std::uint16_t width,std::uint16_t height);
    const NativeReviewedGenericFrame& SelectedFrame()const;
    struct ScaleReviewState;
    std::shared_ptr<ScaleReviewState> scale_review_pending_,scale_review_;
    bool scale_review_show_scaled_{},scale_review_clear_{},scale_review_close_after_{},scale_review_finish_outer_close_{};
    std::string scale_review_error_;
    void RequestScaleReview();
    struct FeatureReviewPanel;
    std::shared_ptr<FeatureReviewPanel> feature_review_;
    bool feature_finish_outer_close_{};
    void DrawFeatureReview(bool close);
    void ProcessFeatureReviewAfterFrame(std::uint32_t completed_frame);
    void RequestFeatureOuterClose();
    std::array<char,4097> path_{};
    std::array<char,65> digest_{};
    std::string error_;
    std::shared_ptr<const NativeVerifiedGenericCreator> owner_;
    // Unconditional class layout; optional panel owns only local CPU state.
    std::shared_ptr<EditorGenericScaleLayerPanel> scale_layer_;
    SceneGeometry stage_;
    std::unique_ptr<SceneRenderer> renderer_;
    SceneViewportTarget viewport_;
    int selected_=-1;
    double yaw_{},pitch_{},zoom_=1.;
    bool submitted_{},fatal_{};
    bool editor_close_requested_{},editor_close_after_discard_{},editor_close_confirmed_{};
};
