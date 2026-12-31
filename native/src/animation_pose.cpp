#include "animation_pose.h"

#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/blending_job.h>
#include <ozz/animation/runtime/local_to_model_job.h>
#include <ozz/animation/runtime/skeleton.h>

#include <algorithm>
#include <array>
#include <cmath>

AnimationPose::AnimationPose(const ozz::animation::Skeleton& skeleton)
    : skeleton_(skeleton),
      blended_pose_(skeleton.num_soa_joints()),
      model_transforms_(skeleton.num_joints())
{
    for (std::size_t i = 0; i < contexts_.size(); ++i)
    {
        contexts_[i].Resize(skeleton.num_joints());
        poses_[i].resize(skeleton.num_soa_joints());
    }
}

bool AnimationPose::SampleBlend(const ozz::animation::Animation& first, float first_ratio,
    const ozz::animation::Animation& second, float second_ratio, float second_weight)
{
    if (first.num_tracks() != skeleton_.num_joints() || second.num_tracks() != skeleton_.num_joints()) return false;
    second_weight = std::clamp(second_weight, 0.0F, 1.0F);
    return SampleWeighted({&first,&second,nullptr,nullptr},{first_ratio,second_ratio,0,0},{1.F-second_weight,second_weight,0,0});
}

bool AnimationPose::SampleWeighted(const std::array<const ozz::animation::Animation*, 4>& animations,
    const std::array<float, 4>& ratios, const std::array<float, 4>& weights,
    const ozz::animation::Animation* extra,float extra_ratio,float extra_weight)
{
    if(!std::isfinite(extra_weight)||extra_weight<0||extra_weight>1) return false;
    std::array<ozz::animation::BlendingJob::Layer, 5> layers;
    std::size_t count = 0;
    for (std::size_t i = 0; i < animations.size(); ++i)
    {
        if (!std::isfinite(weights[i]) || weights[i] < 0) return false;
        if (weights[i] == 0) continue;
        if (!animations[i] || animations[i]->num_tracks() != skeleton_.num_joints() ||
            !std::isfinite(ratios[i]) || ratios[i] < 0 || ratios[i] > 1) return false;
        ozz::animation::SamplingJob sampler;
        sampler.animation = animations[i];
        sampler.ratio = ratios[i];
        sampler.context = &contexts_[i];
        sampler.output = {poses_[i].data(), poses_[i].size()};
        if (!sampler.Run()) return false;
        layers[count].transform = sampler.output;
        layers[count++].weight = extra_weight>0?weights[i]*(1.F-extra_weight):weights[i];
    }
    if(extra_weight>0)
    {
        if(!extra||extra->num_tracks()!=skeleton_.num_joints()||
            !std::isfinite(extra_ratio)||extra_ratio<0||extra_ratio>1)return false;
        ozz::animation::SamplingJob sampler;
        sampler.animation=extra;sampler.ratio=extra_ratio;
        sampler.context=&contexts_[4];sampler.output={poses_[4].data(),poses_[4].size()};
        if(!sampler.Run())return false;
        layers[count].transform=sampler.output;layers[count++].weight=extra_weight;
    }
    if (!count) return false;
    ozz::animation::BlendingJob blend;
    blend.rest_pose = skeleton_.joint_rest_poses();
    blend.layers = {layers.data(), count};
    blend.output = {blended_pose_.data(), blended_pose_.size()};
    if (!blend.Run())
    {
        return false;
    }

    ozz::animation::LocalToModelJob local_to_model;
    local_to_model.skeleton = &skeleton_;
    local_to_model.input = blend.output;
    local_to_model.output = {model_transforms_.data(), model_transforms_.size()};
    return local_to_model.Run();
}

bool AnimationPose::SampleAuthoredLocals(std::span<const ozz::math::Transform> locals)
{
    if(locals.size()!=static_cast<std::size_t>(skeleton_.num_joints()))return false;
    // Ozz SkeletonBuilder uses the same AoS -> SoA packing convention.
    // Reuse existing preallocated local/model buffers and LocalToModelJob.
    for(std::size_t i=0;i<blended_pose_.size();++i)
    {
        ozz::math::SimdFloat4 translations[4],rotations[4],scales[4];
        for(unsigned k=0;k<4;++k)
        {
            const auto index=i*4+k;
            const auto value=index<locals.size()?locals[index]:ozz::math::Transform::identity();
            translations[k]=ozz::math::simd_float4::Load3PtrU(&value.translation.x);
            rotations[k]=ozz::math::simd_float4::LoadPtrU(&value.rotation.x);
            scales[k]=ozz::math::simd_float4::Load3PtrU(&value.scale.x);
        }
        ozz::math::Transpose4x3(translations,&blended_pose_[i].translation.x);
        ozz::math::Transpose4x4(rotations,&blended_pose_[i].rotation.x);
        ozz::math::Transpose4x3(scales,&blended_pose_[i].scale.x);
    }
    ozz::animation::LocalToModelJob job;
    job.skeleton=&skeleton_;job.input={blended_pose_.data(),blended_pose_.size()};
    job.output={model_transforms_.data(),model_transforms_.size()};
    return job.Run();
}

std::span<const ozz::math::Float4x4> AnimationPose::ModelTransforms() const
{
    return model_transforms_;
}
