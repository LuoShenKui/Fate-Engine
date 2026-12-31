#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
struct SkinnedCharacter;

// Read-only evidence from actual imported indexed skin ownership. A distinct
// owner is NOT proof of a valid pivot, usable gaze limits, or runtime gaze.
enum class NativeEyeOwnership { Unmapped, RigidHeadOnly, DistinctRigidHeadDescendants, MixedOrUnverified };
struct NativeEyeRoleReadiness
{
    unsigned referenced_vertices{};
    std::string rigid_owner; // empty if mixed/malformed/not mapped
};
struct NativeCharacterGeometryReadiness
{
    unsigned joint_nodes{};
    NativeEyeOwnership eye_ownership=NativeEyeOwnership::Unmapped;
    std::array<NativeEyeRoleReadiness,2> eyes;
};
NativeCharacterGeometryReadiness InspectCharacterGeometryReadiness(const SkinnedCharacter& asset);

struct NativeVerifiedEyeMaterialReadiness
{
    std::string name;
    bool positive_catchlight_material_requirements=false;
    bool reveal_line_material_requirements=false;
};
struct NativeVerifiedCharacterMaterialReadiness
{
    unsigned used_face_fields{},used_bangs_occluders{},used_reveal_lines{};
    std::vector<NativeVerifiedEyeMaterialReadiness> eyes;
};
// Only call on a successful existing saved binding with verified signed
// material profile. This is material-role evidence, not geometry/GPU quality.
NativeVerifiedCharacterMaterialReadiness InspectVerifiedCharacterMaterialReadiness(const SkinnedCharacter& asset);
