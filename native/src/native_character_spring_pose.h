#pragma once

#include "native_skinned_character.h"
#include "spring_tip_step.h"
#include "native_scene_wind.h"

struct SpringActorFrame
{
    SpringPoint origin;
    float yaw_radians;
};

// Native stage limited to explicitly selected, non-overlapping linear VRM0
// chains with no custom center. The caller starts a new solver on asset changes.
class NativeCharacterSpringPose
{
public:
    bool Bind(const SkinnedCharacter& asset,std::span<const std::uint32_t> selected_roots, float root_motion_scale=1.F, float bend_preference_degrees=180.F);
    void Reset();
    bool Advance60(std::span<const CharacterMatrix> animated_pose,
        std::optional<SpringActorFrame> placement=std::nullopt,
        fate::npr::SceneWind world_wind={});
    std::span<const CharacterMatrix> Pose() const { return result_; }
    // Transfer only the explicitly bound spring branches. Useful for replacing
    // an authored exposure without copying corrected legs into its immutable base.
    bool CopyBranches(std::span<CharacterMatrix> target,std::span<const CharacterMatrix> source) const;
    // Restore the animated spring chains in the corrected parents' world frames.
    // A changed upper-leg parent must carry its skirt rest pose before resolving.
    bool RebaseAnimatedBranches(std::span<CharacterMatrix> target,std::span<const CharacterMatrix> animated) const;
    std::size_t LinkCount() const { return links_.size(); }
    std::size_t ResetLinksLastStep() const { return reset_links_; }
    // Inspect the actual published matrices, including downstream leg edits.
    // Returns no value for malformed pose input.
    std::optional<float> MaxContactPenetration(std::span<const CharacterMatrix> pose) const;

private:
    struct Link
    {
        std::uint32_t node;
        std::vector<std::uint32_t> descendants; // linear, does not include node
        std::uint32_t group;
        std::optional<SpringTipState> state;
    };
    struct Branch
    {
        std::optional<std::uint32_t> parent;
        std::vector<std::uint32_t> nodes;
    };
    NativeVrmSpring rig_;
    std::vector<Branch> branches_;
    std::vector<Link> links_;
    std::vector<CharacterMatrix> result_;
    std::optional<SpringActorFrame> previous_placement_;
    std::size_t pose_size_{},reset_links_{};
    float root_motion_scale_=1.F;
    float bend_preference_degrees_=180.F;
};
