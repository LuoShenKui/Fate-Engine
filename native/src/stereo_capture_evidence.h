#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

// Exact two-eye content rule for the native smoke capture. In a signed
// zero-exposure/zero-scene-light mood both eyes must actually be RGB black;
// alpha may retain independent coverage. All other moods still require
// distinct eye images. Repeated-eye and same-frame submission proofs are
// enforced separately, regardless of this content policy.
inline bool StereoEyePairContentValid(
    std::span<const std::array<std::uint8_t,4>> left,
    std::span<const std::array<std::uint8_t,4>> right,bool declared_blackout)
{
    if(left.empty() || left.size()!=right.size()) return false;
    if(!declared_blackout) return !std::equal(left.begin(),left.end(),right.begin());
    const auto black=[](const auto& px){return px[0]==0 && px[1]==0 && px[2]==0;};
    return std::ranges::all_of(left,black) && std::ranges::all_of(right,black);
}
