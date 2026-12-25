#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

struct NativeSpringSphere
{
    std::array<float,3> offset;
    float radius;
};

struct NativeSpringColliderGroup
{
    std::uint32_t node;
    std::vector<NativeSpringSphere> spheres;
};

struct NativeSpringBoneGroup
{
    std::optional<std::uint32_t> center;
    std::vector<std::uint32_t> roots,collider_groups;
    std::array<float,3> gravity_direction;
    float stiffness,gravity,drag,tip_radius;
};

struct NativeVrmSpring
{
    std::vector<NativeSpringBoneGroup> bone_groups;
    std::vector<NativeSpringColliderGroup> collider_groups;
};

// VRM 0.x authored data only: no simulation/automatic activation during import.
// Invalid or unsupported optional settings do not change an older skinned model.
std::optional<NativeVrmSpring> DecodeNativeVrmSpring(std::string_view extension,std::size_t nodes);
