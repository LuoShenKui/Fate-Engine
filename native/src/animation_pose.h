#pragma once

#include <ozz/animation/runtime/sampling_job.h>
#include <ozz/base/maths/simd_math.h>
#include <ozz/base/maths/soa_transform.h>

#include <span>
#include <vector>

namespace ozz::animation
{
class Animation;
class Skeleton;
}

class AnimationPose
{
public:
    explicit AnimationPose(const ozz::animation::Skeleton& skeleton);
    bool SampleBlend(const ozz::animation::Animation& first, float first_ratio,
        const ozz::animation::Animation& second, float second_ratio, float second_weight);
    std::span<const ozz::math::Float4x4> ModelTransforms() const;

private:
    const ozz::animation::Skeleton& skeleton_;
    ozz::animation::SamplingJob::Context first_context_;
    ozz::animation::SamplingJob::Context second_context_;
    std::vector<ozz::math::SoaTransform> first_pose_;
    std::vector<ozz::math::SoaTransform> second_pose_;
    std::vector<ozz::math::SoaTransform> blended_pose_;
    std::vector<ozz::math::Float4x4> model_transforms_;
};

bool VerifyAnimationPose();
