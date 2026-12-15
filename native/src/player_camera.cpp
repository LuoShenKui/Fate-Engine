#include "player_camera.h"

#include "physics_world.h"
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <numbers>

void PlayerCamera::HandleEvent(const SDL_Event& event)
{
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_C)
    {
        follow_ = !follow_;
    }
    if (follow_ && event.type == SDL_EVENT_MOUSE_MOTION && (event.motion.state & SDL_BUTTON_RMASK))
    {
        yaw_ = std::remainder(yaw_ + event.motion.xrel * 0.007F, 2.0F * std::numbers::pi_v<float>);
        pitch_ = std::clamp(pitch_ + event.motion.yrel * 0.006F, 0.18F, 1.05F);
    }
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

CameraPlacement PlayerCamera::Place(const PhysicsWorld& physics) const
{
    const auto feet = physics.PlayerFeet();
    const float forward_x = std::sin(yaw_);
    const float forward_z = std::cos(yaw_);
    const std::array<float, 3> target{feet[0] + forward_x * 0.7F, feet[1] + 1.0F, feet[2] + forward_z * 0.7F};
    constexpr float distance = 3.6F;
    const float horizontal = distance * std::cos(pitch_);
    const std::array<float, 3> boom{-forward_x * horizontal,
        distance * std::sin(pitch_), -forward_z * horizontal};
    const float hit = physics.CameraBoomFraction(target, boom);
    const float length_fraction = hit < 1.0F ? std::max(0.12F, hit - 0.08F) : 1.0F;
    return {{target[0] + boom[0] * length_fraction, target[1] + boom[1] * length_fraction,
        target[2] + boom[2] * length_fraction}, target, follow_};
}
