#pragma once

#include <bgfx/bgfx.h>

#include <array>
#include <cstdint>
#include <optional>

#include "door_pose.h"
#include "character_gpu.h"
#include "anime_ramp.h"
#include "door_use_feedback.h"
#include "player_camera.h"
#include "scene_viewport_target.h"

struct SceneGeometry;

class SceneRenderer
{
public:
    SceneRenderer() = default;
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    bool Initialize(const SceneGeometry& geometry, bool verify_pixels);
    void Submit(int width, int height, bool draw_window);
    // Submit the same scene to a panel-owned render target. Sample the returned
    // borrowed color in a later view, once per frame; do not resize/destroy the
    // target between scene submission and the consumer's submission.
    static constexpr bgfx::ViewId viewport_view = 3;
    bgfx::TextureHandle SubmitViewport(SceneViewportTarget& target, std::uint32_t width, std::uint32_t height);
    // Top-left normalized coordinates in the displayed viewport image.
    // Authoring pick tests rigid room triangles and rendered door boxes, not skinned meshes or outlines.
    std::optional<std::size_t> PickViewportDoor(const SceneGeometry& geometry,
        std::uint16_t width, std::uint16_t height, float x, float y) const;
    // Normalized top-left position for an editor overlay. An off-panel point
    // still projects; a point behind the view/clip planes does not.
    std::optional<std::array<float,2>> ProjectViewport(std::uint16_t width, std::uint16_t height,
        const std::array<float,3>& world) const;
    void EndFrame(std::uint32_t frame);
    // The project owns the immutable character until the scene is released.
    bool SetCharacter(const SkinnedCharacter& asset, std::array<float, 3> position, bool represents_player = false);
    void PlaceCharacter(std::array<float,3> position, float yaw);
    bool SetCharacterPose(std::span<const CharacterMatrix> pose);
    void SetCharacterEyeDetailEnabled(bool enabled) { character_eye_detail_enabled_ = enabled; }
    void SetCharacterFaceDetailEnabled(bool enabled) { character_face_detail_enabled_ = enabled; }
    void SetCharacterHairDetailEnabled(bool enabled) { character_hair_detail_enabled_ = enabled; }
    void SetCharacterTransparencyEnabled(bool enabled) { character_transparency_enabled_ = enabled; }
    bool GapPixelsVerified() const;
    bool DoorPixelsVerified(bool open) const;
    bool SetDoorPose(const DoorPose& pose, std::size_t door = 0);
    void TrimDoorPoses(std::size_t count);
    bool StartDoorUseFeedback(std::size_t door,bool open,const DoorUseFeedbackStyle& style);
    void AdvanceDoorUseFeedback(float seconds);
    void ClearDoorUseFeedback() { door_use_feedback_.clear(); }
    std::size_t ActiveDoorUseFeedbackCount() const;
    bool SetPlayerFeet(const std::array<float, 3>& feet);
    void RestartProbe();
    void SetCamera(CameraPlacement camera);
    void StartPerspectiveProbe();
    bool PerspectivePixelsVerified() const;
    void SetAnimeProfile(const AnimeRampProfile* profile);
    void ApplyFidelity(const NativeFidelityProfile& profile);
    void SetViewportSamples(unsigned samples) { viewport_samples_ = samples; }
    void SetActorOutlinePreview(const ActorOutlineStyle& style) { actor_outline_style_ = style; }
    bool SetAnimeEnabled(bool enabled);
    void SetRampLightY(float y);
    bool SetRampLightDirection(const std::array<float,3>& direction);
    bool SetActorKeyLight(std::optional<std::array<float,3>> direction);
    bool AnimePixelsVerified() const;
    void SetOutlineEnabled(bool enabled);
    bool OutlinePixelsVerified(bool visible) const;
    bool OutlineEnabled() const;

private:
    void Draw(bgfx::ViewId view, int width, int height, bool has_stencil = false) const;
    void ViewMatrices(int width, int height, bool perspective, float* view, float* projection) const;
    bool EnsureBoxMesh();
    void BindColor(const float* color, const char* semantic, const char* region = "",bool actor = false) const;
    const std::array<float,3>& ActorLightDirection() const
    {
        return actor_light_direction_ ? *actor_light_direction_ : light_direction_;
    }
    void DrawOutline(bgfx::ViewId view, int width, int height, const DoorPose& pose,
        const std::array<float, 3>& half_size) const;
    void DrawBox(bgfx::ViewId view, std::uint64_t state, const DoorPose& pose,
        const std::array<float, 3>& half_size, const float* color, const char* semantic) const;

    static constexpr std::uint16_t probe_size = 64;
    bgfx::VertexBufferHandle vertices_ = BGFX_INVALID_HANDLE;
    bgfx::VertexBufferHandle box_vertices_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle geometry_color_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_colors_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_stops_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_light_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_options_ = BGFX_INVALID_HANDLE;
    const AnimeRampProfile* profile_ = nullptr;
    bool anime_enabled_ = false;
    bool outline_enabled_ = false;
    ActorOutlineStyle actor_outline_style_;
    unsigned viewport_samples_ = 1;
    float light_y_ = 0.5F;
    std::array<float,3> light_direction_{0.F,0.5F,0.8660254F};
    std::optional<std::array<float,3>> actor_light_direction_;
    std::vector<DoorPose> doors_;
    struct DoorPulse
    {
        std::array<float,3> color{};
        float remaining{}, duration{};
    };
    std::vector<DoorPulse> door_use_feedback_;
    std::optional<DoorPose> player_;
    bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle outline_program_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_viewport_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_ink_ = BGFX_INVALID_HANDLE;
    CharacterGpu character_;
    bool draw_character_ = false;
    bool character_transparency_enabled_ = true;
    bool character_eye_detail_enabled_ = true;
    bool character_hair_detail_enabled_ = true;
    bool character_face_detail_enabled_ = true;
    bool character_represents_player_ = false;
    float character_yaw_{};
    std::array<float, 3> character_position_{};
    SceneViewportTarget probe_target_;
    bgfx::TextureHandle readback_ = BGFX_INVALID_HANDLE;
    std::array<std::uint8_t, probe_size * probe_size * 4> pixels_{};
    std::uint32_t readback_frame_ = UINT32_MAX;
    std::uint32_t current_frame_ = 0;
    bool probe_submitted_ = false;
    bool camera_probe_ = false;
    CameraPlacement camera_{};
    float view_[16]{};
    float half_extent_ = 1.0F;
    float far_plane_ = 10.0F;
};

inline constexpr std::uint32_t scene_clear_color = 0x263445FF;
