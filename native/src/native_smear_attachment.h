#pragma once

#include "native_motion_smear.h"
#include "native_skinned_character.h"

#include <span>
#include <string_view>

// Resolves an authored attachment against the same model-space bone matrices
// used to upload the rendered pose, before any camera-relative correction.
class NativeSmearAttachment
{
public:
    using V=NativeMotionSmear::V;
    bool Bind(const SkinnedCharacter& character,std::string_view node,V local_point={});
    std::optional<V> WorldPoint(std::span<const CharacterMatrix> presented_pose,
        const CharacterMatrix& actor_to_world) const;

private:
    std::optional<std::size_t> node_;
    std::size_t bone_count_{};
    V local_point_{};
};

// A drawable sample belongs to one published pose. Held display frames can
// read it, but cannot produce a fresh trail. Delayed render frames cannot keep
// stale exposure geometry alive beyond the cue's authored window.
class NativeSmearExposure
{
public:
    using V=NativeSmearAttachment::V;
    struct Sample { V origin, tail; };

    bool Bind(const SkinnedCharacter& character,std::string_view node,V local_point={});
    bool BeginAction(double time,const SmearActionProfile& profile);
    void Publish(double time,std::span<const CharacterMatrix> presented_pose,const CharacterMatrix& actor_to_world);
    std::optional<Sample> Visible(double render_time) const;
    void Reset();

private:
    NativeSmearAttachment attachment_;
    NativeMotionSmear gate_;
    std::optional<double> published_at_, end_;
    std::optional<Sample> sample_;
    bool bound_{};
};

// Returns the latest authored phase crossing in (previous,current]. No
// synthetic catch-up cues for old loops and no re-trigger on held samples.
std::optional<double> SmearClipMarkerCrossing(double previous,double current,double length,double phase);
