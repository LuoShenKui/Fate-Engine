#pragma once
#include "native_skinned_character.h"
#include <array>
#include <string>
#include <string_view>

// Review-only, no runtime schema/API/layout change. The future signed
// CharacterAsset manifest must parse this exact version and feed it only
// through verified actual GLB and source/export receipt byte digests.
// Never activates a shape or bypasses existing BodyFit or rigid-head rules.
struct NativeSewnIdentityReviewV1
{
    unsigned version=1;
    std::string runtime_sha256,source_witness_sha256,export_map_sha256;
    std::array<std::string,5> roles;
    struct Control {std::string name,owner,companion,companion_target;};
    std::array<Control,2> controls;
    std::array<std::string,2> shoulder_existing_dependents;
    unsigned head_neck_ring_vertices{},neck_body_ring_vertices{},mixed_support_triangles{};
    float support_min_y{},support_max_y{};
};

// Pure validation of a separately loaded, unadmitted source asset with its
// actual verified byte digests. Does not alter the asset, expose controls,
// sign anything or grant native runtime admission.
bool ValidateReviewedSewnIdentityV1(const SkinnedCharacter& asset,
    const NativeSewnIdentityReviewV1& review,
    std::string_view actual_runtime_sha256,std::string_view actual_source_witness_sha256,
    std::string_view actual_export_map_sha256,std::string& error);
