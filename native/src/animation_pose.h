#pragma once

#include <ozz/animation/runtime/sampling_job.h>
#include <ozz/base/maths/simd_math.h>
#include <ozz/base/maths/soa_transform.h>
#include <ozz/base/maths/transform.h>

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
    bool SampleWeighted(const std::array<const ozz::animation::Animation*, 4>& animations,
        const std::array<float, 4>& ratios, const std::array<float, 4>& weights,
        const ozz::animation::Animation* extra=nullptr,float extra_ratio=0.F,float extra_weight=0.F);
    // Already validated local TRS in the same Ozz joint order. Direct
    // source-preserving clip only; no compression/blending or new hierarchy.
    bool SampleAuthoredLocals(std::span<const ozz::math::Transform> locals);
    std::span<const ozz::math::Float4x4> ModelTransforms() const;

private:
    const ozz::animation::Skeleton& skeleton_;
    std::array<ozz::animation::SamplingJob::Context, 5> contexts_;
    std::array<std::vector<ozz::math::SoaTransform>, 5> poses_;
    std::vector<ozz::math::SoaTransform> blended_pose_;
    std::vector<ozz::math::Float4x4> model_transforms_;
};

bool VerifyAnimationPose();
