#pragma once

#include "follow_camera_settings.h"
#include <array>
#include <optional>

union SDL_Event;
class PhysicsWorld;

struct StereoEyeFrustum {float horizontal_shift_tangent,vertical_fov_degrees;std::array<float,3> observer_eye;};

struct CameraPlacement
{
    std::array<float, 3> eye;
    std::array<float, 3> target;
    bool follow;
    std::optional<StereoEyeFrustum> stereo=std::nullopt;
};

class PlayerCamera
{
public:
    explicit PlayerCamera(std::optional<FollowCameraSettings> settings=std::nullopt);
    void HandleEvent(const SDL_Event& event);
    // Explicit reviewed host: read-only camera-relative horizontal input,
    // bounded to the new scheduler's unit disk. Legacy movement unchanged.
    std::array<float,2> ReviewedHorizontalInput(float strafe,float forward) const;
    void ApplyMovement(PhysicsWorld& physics, bool jump) const;
    bool FaceInspection() const { return face_inspection_; }
    // Fixed lenses for the dedicated headless street review. The player camera
    // still uses the normal input, zoom and pitch limits outside that review.
    enum class ReviewLens { None, EyeLevel, LowAngle };
    CameraPlacement Place(const PhysicsWorld& physics, ReviewLens lens = ReviewLens::None) const;

private:
    float boom_distance_ = 3.6F;
    float yaw_ = 0.0F;
    float pitch_ = 0.47F;
    float authored_boom_distance_ = 3.6F;
    std::optional<FollowCameraSettings::BodyFraming> body_framing_;
    float face_focus_height_=FollowCameraSettings::default_face_focus_height;
    float face_boom_distance_ = 0.F;
    float face_pitch_ = 0.F;
    bool avoid_peer_obstruction_ = false;
    bool face_inspection_ = false;
    bool follow_ = true;
};
