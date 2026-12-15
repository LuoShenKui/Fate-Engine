#pragma once

#include <array>
#include <numbers>

struct DoorPose
{
    std::array<float, 3> center;
    float yaw;
};

inline constexpr std::array<float, 3> door_half_size{0.75F, 1.0F, 0.15F};

inline DoorPose PoseFromDoorHinge(const std::array<float, 3>& hinge, bool open)
{
    return {{hinge[0] + (open ? 0.0F : door_half_size[0]), hinge[1] + door_half_size[1],
        hinge[2] - (open ? door_half_size[0] : 0.0F)}, open ? std::numbers::pi_v<float> * 0.5F : 0.0F};
}
