#pragma once

#include "native_edit_session.h"
#include "scene_renderer.h"
#include "navigation_mesh.h"

#include <memory>

class EditorWorkspace
{
public:
    explicit EditorWorkspace(NativeEditSession& edit);
    bool Initialize();
    void Draw();
    bool MayClose() const { return !edit_.IsDirty() || discard_; }
    void RequestClose() { close_requested_ = true; }
    bool PlayRequested() const { return play_; }
    bool CanPlay() const
    {
        return !editable_doors_.empty() && (!edit_.Project().character_route_goal || !route_preview_.empty());
    }
    bool DiscardRequested() const { return discard_; }
    const NativeEditSession& Session() const { return edit_; }
    CameraPlacement ObservationCamera() const;
    std::optional<float> MotionPreviewTime() const { return motion_ ? std::optional(preview_seconds_) : std::nullopt; }
private:
    bool ReloadFromDisk(std::string& error);
    void RefreshRoutePreview();
    void ToggleObservationCamera();
    void DrawMotionPreview();
    void DrawActorKeyPreview(const NativeFidelityProfile& active);
    struct AxisDrag
    {
        std::size_t step{}, axis{};
        std::array<float,3> original{}, preview{};
        std::array<float,2> mouse_start{}, pixels_per_metre{};
        std::array<float,4> panel{};
    };
    std::optional<AxisDrag> drag_;
    struct OrbitPreview
    {
        std::array<float,3> center{};
        float yaw=0.48F, elevation=0.51F, range=4.6F;
        std::optional<std::array<float,4>> grabbed_panel;
    };
    std::optional<OrbitPreview> orbit_;
    std::unique_ptr<NativeCharacterMotion> motion_;
    float preview_seconds_=0.F;
    bool preview_playing_=false;
    bool motion_open_=false;

    std::vector<NavigationMesh::Point> route_preview_;
    bool show_route_ = true;
    bool outline_inspector_open_ = false;
    bool actor_light_open_ = false;
    NativeEditSession& edit_;
    SceneViewportTarget viewport_;
    std::unique_ptr<SceneRenderer> scene_;
    std::vector<std::size_t> editable_doors_;
    std::array<float, 3> draft_{};
    std::string status_;
    bool close_requested_ = false;
    bool play_ = false;
    bool discard_ = false;
};
