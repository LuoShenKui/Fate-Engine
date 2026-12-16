#include "native_character_motion.h"
#include "animation_pose.h"

#include <ozz/animation/offline/animation_builder.h>
#include <ozz/animation/offline/raw_animation.h>
#include <ozz/animation/offline/raw_skeleton.h>
#include <ozz/animation/offline/skeleton_builder.h>
#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/skeleton.h>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <string_view>

struct NativeCharacterMotion::Backend
{
    ozz::unique_ptr<ozz::animation::Skeleton> rig;
    std::array<ozz::unique_ptr<ozz::animation::Animation>, 3> animations;
    std::unique_ptr<AnimationPose> pose;
    std::vector<std::uint32_t> joint_to_node;
    std::vector<CharacterMatrix> world;
    std::array<float,3> durations{}, clocks{};
    std::array<float,3> weights{1,0,0};
    CharacterMotionState state = CharacterMotionState::Idle;
    float move_speed{}, blend_seconds{};
};

NativeCharacterMotion::NativeCharacterMotion() = default;
NativeCharacterMotion::~NativeCharacterMotion() = default;

bool NativeCharacterMotion::Initialize(const SkinnedCharacter& character, const CharacterMotionClip& clip)
{
    return InitializeClips(character,std::span(&clip,1));
}

bool NativeCharacterMotion::InitializeLocomotion(const SkinnedCharacter& character, const CharacterLocomotion& locomotion)
{
    if (!std::isfinite(locomotion.move_speed_mps) || locomotion.move_speed_mps <= 0 ||
        !std::isfinite(locomotion.blend_seconds) || locomotion.blend_seconds <= 0) return false;
    if (!InitializeClips(character,locomotion.clips)) return false;
    backend_->move_speed = locomotion.move_speed_mps;
    backend_->blend_seconds = locomotion.blend_seconds;
    return AdvanceLocomotion(0,0,true);
}

bool NativeCharacterMotion::InitializeClips(const SkinnedCharacter& character, std::span<const CharacterMotionClip> clips)
{
    if ((clips.size() != 1 && clips.size() != 3) || character.bind_local.empty() || character.bind_local.size() != character.node_parents.size() ||
        character.bind_local.size() > ozz::animation::Skeleton::kMaxJoints) return false;
    const auto count = character.bind_local.size();
    std::vector<std::vector<std::uint32_t>> children(count);
    std::vector<std::uint32_t> roots;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto parent = character.node_parents[i];
        if (!parent) roots.push_back(i);
        else if (*parent >= count || *parent == i) return false;
        else children[*parent].push_back(i);
    }
    auto candidate = std::make_unique<Backend>();
    ozz::animation::offline::RawSkeleton source;
    source.roots.resize(roots.size());
    const auto add = [&](auto&& self, std::uint32_t i, ozz::animation::offline::RawSkeleton::Joint& joint) -> bool {
        candidate->joint_to_node.push_back(i);
        joint.name = "FateNode_" + std::to_string(i);
        const auto& m = character.bind_local[i];
        ozz::math::Float4x4 local;
        for (int col = 0; col < 4; ++col)
            local.cols[col] = ozz::math::simd_float4::Load(m[col*4], m[col*4+1], m[col*4+2], m[col*4+3]);
        if (!ozz::math::ToAffine(local,&joint.transform)) return false;
        joint.children.resize(children[i].size());
        for (std::size_t n = 0; n < children[i].size(); ++n)
            if (!self(self,children[i][n],joint.children[n])) return false;
        return true;
    };
    for (std::size_t i = 0; i < roots.size(); ++i)
        if (!add(add,roots[i],source.roots[i])) return false;
    if (candidate->joint_to_node.size() != count) return false; // missing roots / cycle
    candidate->rig = ozz::animation::offline::SkeletonBuilder{}(source);
    if (!candidate->rig) return false;
    for (std::size_t index = 0; index < clips.size(); ++index)
    {
        const auto& clip = clips[index];
        if (!std::isfinite(clip.duration_seconds) || clip.duration_seconds <= 0) return false;
        std::vector<int> node_to_track(count,-1);
        for (std::size_t i = 0; i < clip.tracks.size(); ++i)
        {
            const auto& track = clip.tracks[i];
            if (track.node >= count || node_to_track[track.node] >= 0 || track.keys.empty()) return false;
            node_to_track[track.node] = static_cast<int>(i);
        }
        ozz::animation::offline::RawAnimation raw;
        raw.duration = clip.duration_seconds;
        raw.tracks.resize(count);
        for (std::size_t j = 0; j < count; ++j)
        {
            const auto node = candidate->joint_to_node[j];
            if (std::string_view(candidate->rig->joint_names()[j]) != "FateNode_" + std::to_string(node)) return false;
            const auto& m = character.bind_local[node];
            ozz::math::Float4x4 local;
            for (int c = 0; c < 4; ++c)
                local.cols[c] = ozz::math::simd_float4::Load(m[c*4],m[c*4+1],m[c*4+2],m[c*4+3]);
            ozz::math::Transform bind;
            if (!ozz::math::ToAffine(local,&bind)) return false;
            auto& out = raw.tracks[j];
            out.translations = {{0,bind.translation}};
            out.scales = {{0,bind.scale}};
            if (node_to_track[node] == -1) out.rotations = {{0,bind.rotation}};
            else for (const auto& key : clip.tracks[node_to_track[node]].keys)
            {
                const auto& q = key.local_rotation_xyzw;
                const auto length = std::inner_product(q.begin(),q.end(),q.begin(),0.0F);
                if (!std::isfinite(key.time_seconds) || !std::isfinite(length) || std::abs(length - 1.F) > 0.002F)
                    return false;
                const auto inv = 1.F/std::sqrt(length);
                out.rotations.push_back({key.time_seconds,{q[0]*inv,q[1]*inv,q[2]*inv,q[3]*inv}});
            }
        }
        if (!raw.Validate()) return false;
        candidate->animations[index] = ozz::animation::offline::AnimationBuilder{}(raw);
        if (!candidate->animations[index]) return false;
        candidate->durations[index] = clip.duration_seconds;
    }
    candidate->pose = std::make_unique<AnimationPose>(*candidate->rig);
    candidate->world.resize(count);
    backend_ = std::move(candidate);
    return true;
}

bool NativeCharacterMotion::SampleLoop(float seconds)
{
    if (!backend_ || !std::isfinite(seconds) || seconds < 0) return false;
    const auto ratio = std::fmod(seconds,backend_->durations[0])/backend_->durations[0];
    return backend_->pose->SampleWeighted({backend_->animations[0].get(),nullptr,nullptr},{ratio,0,0},{1,0,0}) &&
        CopyWorldPose();
}

bool NativeCharacterMotion::AdvanceLocomotion(float dt, float speed, bool grounded)
{
    if (!backend_ || backend_->blend_seconds <= 0 || !std::isfinite(dt) || dt < 0 || dt > 0.25F ||
        !std::isfinite(speed) || speed < 0) return false;
    auto& b = *backend_;
    b.state = !grounded ? CharacterMotionState::Airborne :
        speed >= (b.state == CharacterMotionState::Moving ? 0.08F : 0.16F) ?
        CharacterMotionState::Moving : CharacterMotionState::Idle;
    const auto target = static_cast<std::size_t>(b.state);
    const float step = std::clamp(dt / b.blend_seconds, 0.0F, 1.0F);
    const std::array rates{1.0F,std::clamp(speed / b.move_speed,0.0F,2.0F),1.0F};
    std::array<float,3> ratios{};
    for (std::size_t i = 0; i < 3; ++i)
    {
        b.weights[i] += ((i == target ? 1.0F : 0.0F) - b.weights[i])*step;
        b.clocks[i] = std::fmod(b.clocks[i] + dt*rates[i],b.durations[i]);
        ratios[i] = b.clocks[i]/b.durations[i];
    }
    return b.pose->SampleWeighted({b.animations[0].get(),b.animations[1].get(),b.animations[2].get()},
        ratios,b.weights) && CopyWorldPose();
}

CharacterMotionState NativeCharacterMotion::State() const
{
    return backend_ ? backend_->state : CharacterMotionState::Idle;
}

std::array<float, 3> NativeCharacterMotion::BlendWeights() const
{
    return backend_ ? backend_->weights : std::array{1.F,0.F,0.F};
}

bool NativeCharacterMotion::CopyWorldPose()
{
    auto world = backend_->pose->ModelTransforms();
    for (std::size_t j = 0; j < world.size(); ++j)
    {
        auto& out = backend_->world[backend_->joint_to_node[j]];
        for (int c = 0; c < 4; ++c) ozz::math::StorePtrU(world[j].cols[c],out.data()+c*4);
    }
    return true;
}

std::span<const CharacterMatrix> NativeCharacterMotion::WorldPose() const
{
    return backend_ ? std::span<const CharacterMatrix>(backend_->world) : std::span<const CharacterMatrix>{};
}
