#pragma once
#include "native_skinned_character.h"
#include <functional>

// Authored *display* scale keys, not modifications to the Ozz simulation pose
// or Jolt actor. Caller supplies the exposed (held) animation phase.
struct ArtPoseScaleKey
{
    float phase;
    std::array<float,3> scale;
};
enum class ArtPoseScaleInterpolation { Hold, Linear };
struct ArtPoseScaleTrack
{
    std::uint32_t node;
    std::vector<ArtPoseScaleKey> keys;
    ArtPoseScaleInterpolation interpolation=ArtPoseScaleInterpolation::Hold;
    bool loop=true;
};
enum class ArtPoseScaleResult { Invalid, Unchanged, Applied, ConstraintRejected };
class NativeArtPoseScale
{
public:
    // First shipping scope: independent non-overlapping bone branches. Protect
    // contact/physics-controlled nodes explicitly; nested composition needs a
    // later contract and cannot silently change local-space semantics.
    bool Bind(std::span<const std::optional<std::uint32_t>> parents,
        std::span<const ArtPoseScaleTrack> tracks,std::span<const std::uint32_t> protected_nodes);
    ArtPoseScaleResult Apply(std::span<CharacterMatrix> display_pose,float exposed_phase,float weight,
        const std::function<bool(std::span<const CharacterMatrix>)>& accepts_pose={}) const;
private:
    struct BoundTrack{ArtPoseScaleTrack track;std::vector<std::uint32_t> branch;};
    std::vector<BoundTrack> tracks_;
    std::size_t nodes_{};
};
