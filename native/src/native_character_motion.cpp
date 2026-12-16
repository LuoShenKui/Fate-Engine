#include "native_character_motion.h"
#include "animation_pose.h"

#include <ozz/animation/offline/animation_builder.h>
#include <ozz/animation/offline/raw_animation.h>
#include <ozz/animation/offline/raw_skeleton.h>
#include <ozz/animation/offline/skeleton_builder.h>
#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/skeleton.h>

#include <cmath>
#include <numeric>
#include <string_view>

struct NativeCharacterMotion::Backend
{
    ozz::unique_ptr<ozz::animation::Skeleton> rig;
    ozz::unique_ptr<ozz::animation::Animation> animation;
    std::unique_ptr<AnimationPose> pose;
    std::vector<std::uint32_t> joint_to_node;
    std::vector<CharacterMatrix> world;
    float duration{};
};

NativeCharacterMotion::NativeCharacterMotion() = default;
NativeCharacterMotion::~NativeCharacterMotion() = default;

bool NativeCharacterMotion::Initialize(const SkinnedCharacter& character, const CharacterMotionClip& clip)
{
    if (!std::isfinite(clip.duration_seconds) || clip.duration_seconds <= 0 ||
        character.bind_local.empty() || character.bind_local.size() != character.node_parents.size() ||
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
    candidate->animation = ozz::animation::offline::AnimationBuilder{}(raw);
    if (!candidate->animation) return false;
    candidate->duration = clip.duration_seconds;
    candidate->pose = std::make_unique<AnimationPose>(*candidate->rig);
    candidate->world.resize(count);
    backend_ = std::move(candidate);
    return true;
}

bool NativeCharacterMotion::SampleLoop(float seconds)
{
    if (!backend_ || !std::isfinite(seconds) || seconds < 0) return false;
    const auto ratio = std::fmod(seconds,backend_->duration)/backend_->duration;
    if (!backend_->pose->SampleBlend(*backend_->animation,ratio,*backend_->animation,ratio,0)) return false;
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
