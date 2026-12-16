#pragma once

#include <ozz/animation/runtime/sampling_job.h>
#include <ozz/base/maths/simd_math.h>
#include <ozz/base/maths/soa_transform.h>

#include <array>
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
    bool SampleWeighted(const std::array<const ozz::animation::Animation*, 3>& animations,
        const std::array<float, 3>& ratios, const std::array<float, 3>& weights);
    std::span<const ozz::math::Float4x4> ModelTransforms() const;

private:
    const ozz::animation::Skeleton& skeleton_;
    std::array<ozz::animation::SamplingJob::Context, 3> contexts_;
    std::array<std::vector<ozz::math::SoaTransform>, 3> poses_;
    std::vector<ozz::math::SoaTransform> blended_pose_;
    std::vector<ozz::math::Float4x4> model_transforms_;
};

bool VerifyAnimationPose();
