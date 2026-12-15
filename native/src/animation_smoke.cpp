#include "animation_pose.h"

#include <ozz/animation/offline/animation_builder.h>
#include <ozz/animation/offline/raw_animation.h>
#include <ozz/animation/offline/raw_skeleton.h>
#include <ozz/animation/offline/skeleton_builder.h>
#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/skeleton.h>

#include <cmath>

namespace
{
ozz::unique_ptr<ozz::animation::Animation> BuildClip(float start, float end)
{
    ozz::animation::offline::RawAnimation clip;
    clip.duration = 1.0F;
    clip.tracks.resize(2);
    clip.tracks[0].translations = {{0.0F, {start, 0, 0}}, {1.0F, {end, 0, 0}}};
    clip.tracks[1].translations = {{0.0F, {0, 2, 0}}};
    return ozz::animation::offline::AnimationBuilder{}(clip);
}
}

bool VerifyAnimationPose()
{
    ozz::animation::offline::RawSkeleton rig;
    rig.roots.resize(1);
    auto& root = rig.roots.front();
    root.name = "root";
    root.transform = ozz::math::Transform::identity();
    root.children.resize(1);
    root.children.front().name = "child";
    root.children.front().transform = ozz::math::Transform::identity();
    root.children.front().transform.translation.y = 2.0F;

    const auto skeleton = ozz::animation::offline::SkeletonBuilder{}(rig);
    const auto first = BuildClip(1.0F, 3.0F);
    const auto second = BuildClip(3.0F, 7.0F);
    if (!skeleton || !first || !second)
    {
        return false;
    }

    AnimationPose pose(*skeleton);
    if (!pose.SampleBlend(*first, 0.5F, *second, 0.5F, 0.25F))
    {
        return false;
    }
    const auto transforms = pose.ModelTransforms();
    const auto root_translation = transforms[0].cols[3];
    const auto child_translation = transforms[1].cols[3];
    return std::abs(ozz::math::GetX(root_translation) - 2.75F) < 0.02F &&
        std::abs(ozz::math::GetX(child_translation) - 2.75F) < 0.02F &&
        std::abs(ozz::math::GetY(child_translation) - 2.0F) < 0.02F;
}
