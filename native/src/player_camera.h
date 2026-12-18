#pragma once

#include <array>

union SDL_Event;
class PhysicsWorld;

struct CameraPlacement
{
    std::array<float, 3> eye;
    std::array<float, 3> target;
    bool follow;
};

class PlayerCamera
{
public:
    void HandleEvent(const SDL_Event& event);
    void ApplyMovement(PhysicsWorld& physics, bool jump) const;
    CameraPlacement Place(const PhysicsWorld& physics) const;

private:
    float yaw_ = 0.0F;
    float pitch_ = 0.47F;
    bool follow_ = true;
};
