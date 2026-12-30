#pragma once
#include "native_character_motion.h"
#include <optional>
#include <string>
#include <vector>

// Editor-only deterministic start/Move/stop presentation preview. The caller
// supplies the existing verified rig and locomotion clip set. No project,
// physics, IK, springs, cloth, hitstop, or world input is owned by this helper.
struct NativeTransitionPreviewSample
{
    struct PoseState
    {
        unsigned tick;
        CharacterMotionState state;
        std::array<float,4> weights;
        float blend_seconds;
        std::optional<CharacterWalkPoseSample> walk;
    };
    unsigned tick;
    float synthetic_speed_mps;
    bool published;
    PoseState live,shown;
    std::vector<CharacterMatrix> shown_pose;
};
class NativeTransitionPreview
{
public:
    static constexpr unsigned kTicks=180; // exactly three seconds at 60 Hz
    static constexpr unsigned kMoveStart=30, kStopStart=120;
    static constexpr float kTickSeconds=1.F/60.F;
    // nullopt reads the signed transition settings; a present empty object
    // explicitly auditions the ordinary default. No asset path/clip can change.
    // Uses the signed BASE exposure rate only, not optional per-state/refinement.
    static std::optional<NativeTransitionPreviewSample> Sample(
        const SkinnedCharacter& rig,const CharacterLocomotion& signed_locomotion,
        int base_exposure_hz,const std::optional<CharacterLocomotionTransitionBlend>& draft,
        int tick,std::string& error);
};
