#pragma once
#include "native_skinned_character.h"

struct ArtPoseTopologyResult
{
    std::size_t tested{},changed{},flipped{},area_outside{},degenerate_changed{};
    bool Accepted()const{return tested>0&&changed>0&&flipped==0&&area_outside==0&&degenerate_changed==0;}
};
// Compare the *skinned* candidate against the exact original exposed pose.
// This does not certify contacts, collision, or artistic quality. No
// mesh/pose data is repaired or changed inside this read-only audit.
std::optional<ArtPoseTopologyResult> MeasureArtPoseSkinTopology(
    const SkinnedCharacter& asset,std::span<const CharacterMatrix> original,
    std::span<const CharacterMatrix> candidate);
