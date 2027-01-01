#include "peer_camera_clearance.h"
#include "player_camera.h"

#include "physics_world.h"
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
constexpr float default_distance=3.6F, near_distance=FollowCameraSettings::near_distance, far_distance=FollowCameraSettings::far_distance;
constexpr float face_distance=.56F, face_near=.42F, face_far=1.10F;
constexpr float rad=std::numbers::pi_v<float>/180.F;
constexpr float face_min_pitch=-32.F*rad, face_max_pitch=45.F*rad;
}

PlayerCamera::PlayerCamera(std::optional<FollowCameraSettings> settings)
{
    if (settings && settings->Valid())
    {
        yaw_=settings->yaw_degrees*FollowCameraSettings::rad;
        pitch_=std::clamp(settings->pitch_degrees*FollowCameraSettings::rad,
            FollowCameraSettings::min_pitch,FollowCameraSettings::max_pitch);
        boom_distance_=settings->boom_meters;
        authored_boom_distance_=settings->boom_meters;
        body_framing_=settings->body_framing;
        avoid_peer_obstruction_=settings->avoid_peer_obstruction;
        face_focus_height_=settings->face_focus_height_meters;
    }
}

void PlayerCamera::HandleEvent(const SDL_Event& event)
{
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_C)
    {
        follow_ = !follow_;
    }
    if (follow_ && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_V)
    {
        face_inspection_ = !face_inspection_;
        if (face_inspection_)
        {
            face_boom_distance_ = face_distance;
            face_pitch_ = 0.F;
        }
    }
    if (follow_ && event.type == SDL_EVENT_MOUSE_WHEEL && std::isfinite(event.wheel.y))
    {
        const float steps=event.wheel.direction==SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
        auto& distance=face_inspection_ ? face_boom_distance_ : boom_distance_;
        distance=std::clamp(distance*std::exp2(-std::clamp(steps,-20.F,20.F)*.25F),
            face_inspection_ ? face_near : near_distance,face_inspection_ ? face_far : far_distance);
    }
    if (follow_ && event.type == SDL_EVENT_MOUSE_MOTION && (event.motion.state & SDL_BUTTON_RMASK))
    {
        yaw_ = std::remainder(yaw_ + event.motion.xrel * 0.007F, 2.0F * std::numbers::pi_v<float>);
        auto& pitch=face_inspection_ ? face_pitch_ : pitch_;
        pitch=std::clamp(pitch+event.motion.yrel*.006F,face_inspection_ ? face_min_pitch : FollowCameraSettings::min_pitch,
            face_inspection_ ? face_max_pitch : FollowCameraSettings::max_pitch);
    }
}

std::array<float,2> PlayerCamera::ReviewedHorizontalInput(float strafe,float forward) const
{
    if(!std::isfinite(strafe)||!std::isfinite(forward)||std::abs(strafe)>1.F||std::abs(forward)>1.F)return {};
    const auto yaw=follow_?yaw_:0.F;
    std::array<float,2> v{strafe*std::cos(yaw)+forward*std::sin(yaw),forward*std::cos(yaw)-strafe*std::sin(yaw)};
    const auto length=std::hypot(v[0],v[1]);
    if(!std::isfinite(length))return {};
    if(length>1.F){const auto scale=std::nextafter(1.F,0.F)/length;v[0]*=scale;v[1]*=scale;}
    return v;
}

void PlayerCamera::ApplyMovement(PhysicsWorld& physics, bool jump) const
{
    const bool* keys = SDL_GetKeyboardState(nullptr);
    const float strafe = static_cast<float>(keys[SDL_SCANCODE_D]) - static_cast<float>(keys[SDL_SCANCODE_A]);
    const float forward = static_cast<float>(keys[SDL_SCANCODE_W]) - static_cast<float>(keys[SDL_SCANCODE_S]);
    const auto yaw = follow_ ? yaw_ : 0.0F;
    physics.SetPlayerInput(strafe * std::cos(yaw) + forward * std::sin(yaw),
        forward * std::cos(yaw) - strafe * std::sin(yaw), jump);
}

CameraPlacement PlayerCamera::Place(const PhysicsWorld& physics, ReviewLens lens) const
{
    const auto feet = physics.PlayerFeet();
    const float forward_x = std::sin(yaw_);
    const float forward_z = std::cos(yaw_);
    // Ease from a locomotion view to the face without changing the default shot.
    const float closeup=std::clamp((default_distance-boom_distance_)/(default_distance-near_distance),0.F,1.F);
    const bool face_review=lens!=ReviewLens::None;
    const bool face=face_review || face_inspection_;
    // Preserve the old default 1.48 near target exactly. A configured
    // character uses its own face height for close framing, not for gameplay feet.
    const float near_focus=face_focus_height_==FollowCameraSettings::default_face_focus_height ? 1.48F : face_focus_height_-.02F;
    const float body_closeup=body_framing_ ? std::clamp(
        (authored_boom_distance_-boom_distance_)/(authored_boom_distance_-near_distance),0.F,1.F) : closeup;
    const float focus_height=face ? face_focus_height_ :
        std::lerp(body_framing_ ? body_framing_->focus_height_meters : 1.F,near_focus,body_closeup);
    const std::array<float, 3> anchor{feet[0],feet[1]+focus_height,feet[2]};
    const float focus_lead=face ? 0.F : std::lerp(body_framing_ ? body_framing_->lead_meters : .7F,0.F,body_closeup);
    constexpr float focus_clearance=.15F;
    const std::array<float, 3> lead{forward_x*focus_lead,0.F,forward_z*focus_lead};
    float lead_hit=focus_lead>0.F ? physics.CameraBoomFraction(anchor,lead) : 1.F;
    if(avoid_peer_obstruction_&&follow_&&focus_lead>0.F)
        lead_hit=std::min(lead_hit,physics.CameraPeerFraction(anchor,lead));
    // The focus can cross a wall before the player capsule stops at it.
    // A backward boom cast from inside that wall cannot fix the aim.
    const float lead_fraction=lead_hit<1.F ? std::max(0.F,lead_hit-focus_clearance/focus_lead) : 1.F;
    const std::array<float, 3> target{anchor[0]+lead[0]*lead_fraction,anchor[1],
        anchor[2]+lead[2]*lead_fraction};
    const float distance=face_review ? face_distance : face_inspection_ ? face_boom_distance_ : boom_distance_;
    constexpr float low_pitch=-12.F*rad;
    const float pitch=lens==ReviewLens::LowAngle ? low_pitch :
        face_review ? 0.F : face_inspection_ ? face_pitch_ : pitch_;
    const float horizontal = distance * std::cos(pitch);
    const std::array<float, 3> boom{-forward_x * horizontal,
        distance * std::sin(pitch), -forward_z * horizontal};
    const float hit = physics.CameraBoomFraction(target, boom);
    float length_fraction = hit < 1.0F ? std::max(0.12F, hit - 0.08F) : 1.0F;
    if(avoid_peer_obstruction_&&follow_)
    {
        // The expanded capsule already supplies near-plane margin. Permit a
        // shorter boom than the static-wall legacy floor when a peer is near.
        // Never alter orbit direction, physics, target pose or NPC position.
        if(!face&&physics.HasCameraPeer())
        {
            // Don't anticipate a character already hidden behind a static wall.
            auto available=boom;
            for(auto& v:available)v*=length_fraction;
            length_fraction*=physics.CameraPeerSoftFraction(target,available);
        }
        else
        {
            const auto peer=physics.CameraPeerFraction(target,boom);
            if(peer<1.F)length_fraction=std::min(length_fraction,std::max(.005F,peer-.01F));
        }
    }
    return {{target[0] + boom[0] * length_fraction, target[1] + boom[1] * length_fraction,
        target[2] + boom[2] * length_fraction}, target, follow_};
}
