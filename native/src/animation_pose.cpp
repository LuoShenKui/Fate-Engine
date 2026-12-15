#include "animation_pose.h"

#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/blending_job.h>
#include <ozz/animation/runtime/local_to_model_job.h>
#include <ozz/animation/runtime/skeleton.h>

#include <algorithm>
#include <array>

AnimationPose::AnimationPose(const ozz::animation::Skeleton& skeleton)
    : skeleton_(skeleton),
      first_context_(skeleton.num_joints()),
      second_context_(skeleton.num_joints()),
      first_pose_(skeleton.num_soa_joints()),
      second_pose_(skeleton.num_soa_joints()),
      blended_pose_(skeleton.num_soa_joints()),
      model_transforms_(skeleton.num_joints())
{
}

bool AnimationPose::SampleBlend(const ozz::animation::Animation& first, float first_ratio,
    const ozz::animation::Animation& second, float second_ratio, float second_weight)
{
    if (first.num_tracks() != skeleton_.num_joints() || second.num_tracks() != skeleton_.num_joints())
    {
        return false;
    }

    ozz::animation::SamplingJob first_sampler;
    first_sampler.animation = &first;
    first_sampler.ratio = first_ratio;
    first_sampler.context = &first_context_;
    first_sampler.output = {first_pose_.data(), first_pose_.size()};

    ozz::animation::SamplingJob second_sampler;
    second_sampler.animation = &second;
    second_sampler.ratio = second_ratio;
    second_sampler.context = &second_context_;
    second_sampler.output = {second_pose_.data(), second_pose_.size()};

    if (!first_sampler.Run() || !second_sampler.Run())
    {
        return false;
    }

    second_weight = std::clamp(second_weight, 0.0F, 1.0F);
    std::array<ozz::animation::BlendingJob::Layer, 2> layers;
    layers[0].transform = first_sampler.output;
    layers[0].weight = 1.0F - second_weight;
    layers[1].transform = second_sampler.output;
    layers[1].weight = second_weight;

    ozz::animation::BlendingJob blend;
    blend.rest_pose = skeleton_.joint_rest_poses();
    blend.layers = {layers.data(), layers.size()};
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

std::span<const ozz::math::Float4x4> AnimationPose::ModelTransforms() const
{
    return model_transforms_;
}
