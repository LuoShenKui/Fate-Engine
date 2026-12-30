#include "native_transition_preview.h"
#include "character_pose_exposure.h"
#include <cmath>
#include <utility>

std::optional<NativeTransitionPreviewSample> NativeTransitionPreview::Sample(
    const SkinnedCharacter& rig,const CharacterLocomotion& signed_locomotion,
    int base_exposure_hz,const std::optional<CharacterLocomotionTransitionBlend>& draft,
    int tick,std::string& error)
{
    if(tick<0||static_cast<unsigned>(tick)>=kTicks||!CharacterPoseExposure::Accepts(base_exposure_hz))
    {
        error="Transition preview requires tick 0..179 and a valid signed base exposure rate.";
        return std::nullopt;
    }
    if(draft&&!ValidLocomotionTransitionBlend(*draft))
    {
        error="Draft transition settings are invalid.";
        return std::nullopt;
    }
    // Copy the immutable signed clip set and override only this reviewed
    // transition parameter group. No filesystem or descriptor operations.
    auto clip_set=signed_locomotion;
    if(draft)clip_set.transition_blend=*draft;
    NativeCharacterMotion motion;
    if(!motion.InitializeLocomotion(rig,clip_set))
    {
        error="Could not initialize transition preview from the existing rig and clips.";
        return std::nullopt;
    }
    CharacterPoseExposure exposure(base_exposure_hz);
    NativeTransitionPreviewSample result{};
    for(unsigned frame=0;frame<=static_cast<unsigned>(tick);++frame)
    {
        const float speed=frame>=kMoveStart&&frame<kStopStart?clip_set.move_speed_mps:0.F;
        // Synthetic grounded path, ordinary Move only. The real production
        // state selection, weights, playback clocks and root curve sampling
        // live in NativeCharacterMotion, not in this preview tool.
        if(!motion.AdvanceLocomotion(kTickSeconds,speed,true,false))
        {
            error="Could not sample transition preview.";
            return std::nullopt;
        }
        result.tick=frame;
        result.synthetic_speed_mps=speed;
        result.published=exposure.PublishThisFrame(1.0/60.0);
        result.live={frame,motion.State(),motion.BlendWeights(),motion.ActiveBlendSeconds(),motion.WalkPoseSample()};
        if(result.published)
        {
            result.shown=result.live;
            const auto pose=motion.WorldPose();
            result.shown_pose.assign(pose.begin(),pose.end());
        }
    }
    if(result.shown_pose.empty())
    {
        error="Transition preview did not produce an exposed pose.";
        return std::nullopt;
    }
    error.clear();
    return result;
}
