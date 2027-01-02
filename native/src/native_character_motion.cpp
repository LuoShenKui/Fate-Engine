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
    std::array<ozz::unique_ptr<ozz::animation::Animation>, 4> animations;
    std::array<ozz::unique_ptr<ozz::animation::Animation>,2> turn_animations;
    std::unique_ptr<AnimationPose> pose;
    std::vector<std::uint32_t> joint_to_node;
    std::vector<CharacterMatrix> world;
    // Only populated for explicit authored-precision standalone clips.
    std::optional<ozz::animation::offline::RawAnimation> authored;
    std::vector<ozz::math::Transform> authored_locals;
    std::vector<CharacterMatrix> authored_candidate_world;
    // Explicit independently clocked nonphysical feature sampling only.
    std::vector<float> feature_durations;
    std::vector<int> feature_by_joint;
    std::array<float,4> durations{}, clocks{};
    std::array<float,4> weights{1,0,0};
    CharacterMotionState state = CharacterMotionState::Idle;
    float move_speed{}, blend_seconds{}, active_blend_seconds{};
    CharacterLocomotionTransitionBlend transition_blend;
    std::optional<float> walk_cycle_meters;
    std::vector<std::array<float,2>> move_visual_root_y_curve;
    std::vector<std::array<float,2>> reviewed_move_visual_root_x_curve;
    std::optional<CharacterWalkPoseSample> walk_pose;
    bool air_one_shot=false;
    std::optional<CharacterAirPoseSample> air_pose;
};

bool ValidLocomotionTransitionBlend(const CharacterLocomotionTransitionBlend& blend)
{
    const auto valid=[](const std::optional<float>& value) {
        return !value || (std::isfinite(*value) && *value>=.025F && *value<=2.F);
    };
    return valid(blend.idle_to_move_seconds) && valid(blend.move_to_idle_seconds) &&
        (!blend.idle_to_move_phase || (std::isfinite(*blend.idle_to_move_phase) &&
            *blend.idle_to_move_phase>=0.F && *blend.idle_to_move_phase<1.F));
}

bool ValidMoveVisualRootYCurve(std::span<const std::array<float,2>> keys)
{
    if (keys.empty()) return true; // Legacy.
    if (keys.size()<2 || keys.size()>32 || keys.front()[0]!=0.F || keys.back()[0]!=1.F ||
        keys.front()[1]!=keys.back()[1]) return false;
    float prior=-1.F;
    for (const auto& key:keys)
    {
        if (!std::isfinite(key[0]) || !std::isfinite(key[1]) || key[0]<=prior ||
            key[0]<0.F || key[0]>1.F || std::abs(key[1])>.25F) return false;
        prior=key[0];
    }
    return true;
}

bool ValidReviewedMoveVisualRootXCurve(std::span<const std::array<float,2>> keys,
    std::span<const std::array<float,2>> height_keys)
{
    if (keys.empty()) return true; // Existing Projects are unchanged.
    // Exact reviewed V03 run clock: 17 uniform phases, both curves periodic.
    // No arbitrary lateral authoring, root-motion or widened displacement.
    if (keys.size()!=17U || height_keys.size()!=keys.size() ||
        !ValidMoveVisualRootYCurve(keys) || !ValidMoveVisualRootYCurve(height_keys)) return false;
    for (std::size_t i=0;i<keys.size();++i)
        if (keys[i][0]!=static_cast<float>(i)/16.F || keys[i][0]!=height_keys[i][0] ||
            std::abs(keys[i][1])>.02F) return false;
    return true;
}

float SampleMoveVisualRootYCurve(std::span<const std::array<float,2>> keys,float phase)
{
    if (keys.empty()) return 0.F;
    for (std::size_t i=1;i<keys.size();++i)
        if (phase<=keys[i][0])
            return std::lerp(keys[i-1][1],keys[i][1],
                std::clamp((phase-keys[i-1][0])/(keys[i][0]-keys[i-1][0]),0.F,1.F));
    return keys.back()[1];
}

NativeCharacterMotion::NativeCharacterMotion() = default;
NativeCharacterMotion::~NativeCharacterMotion() = default;

bool NativeCharacterMotion::Initialize(const SkinnedCharacter& character, const CharacterMotionClip& clip)
{
    return InitializeClips(character,std::span(&clip,1));
}

bool NativeCharacterMotion::Initialize(const SkinnedCharacter& character,const CharacterMotionClip& clip,NativeClipSamplingMode mode)
{
    if(mode!=NativeClipSamplingMode::Compressed&&mode!=NativeClipSamplingMode::AuthoredPrecision)return false;
    return InitializeClips(character,std::span(&clip,1),nullptr,mode);
}

bool NativeCharacterMotion::InitializeLocomotion(const SkinnedCharacter& character, const CharacterLocomotion& locomotion)
{
    if (!std::isfinite(locomotion.move_speed_mps) || locomotion.move_speed_mps <= 0 ||
        !std::isfinite(locomotion.blend_seconds) || locomotion.blend_seconds <= 0 ||
        !ValidMoveVisualRootYCurve(locomotion.move_visual_root_y_curve) ||
        !ValidReviewedMoveVisualRootXCurve(locomotion.reviewed_move_visual_root_x_curve,
            locomotion.move_visual_root_y_curve) ||
        !ValidLocomotionTransitionBlend(locomotion.transition_blend)) return false;
    if (locomotion.walk_cycle_meters &&
        !(*locomotion.walk_cycle_meters>=CharacterLocomotion::min_walk_cycle_meters &&
          *locomotion.walk_cycle_meters<=CharacterLocomotion::max_walk_cycle_meters)) return false;
    if(locomotion.turn_steps&&(!std::isfinite((*locomotion.turn_steps)[0].duration_seconds)||
        !std::isfinite((*locomotion.turn_steps)[1].duration_seconds)||
        (*locomotion.turn_steps)[0].duration_seconds<.15F||(*locomotion.turn_steps)[0].duration_seconds>.8F||
        std::abs((*locomotion.turn_steps)[0].duration_seconds-(*locomotion.turn_steps)[1].duration_seconds)>1e-6F))return false;
    if (locomotion.sprint_clip)
    {
        const std::array clips{locomotion.clips[0],locomotion.clips[1],locomotion.clips[2],*locomotion.sprint_clip};
        if (!InitializeClips(character,clips,locomotion.turn_steps?&*locomotion.turn_steps:nullptr)) return false;
    }
    else if (!InitializeClips(character,locomotion.clips,locomotion.turn_steps?&*locomotion.turn_steps:nullptr)) return false;
    backend_->move_speed = locomotion.move_speed_mps;
    backend_->blend_seconds = backend_->active_blend_seconds = locomotion.blend_seconds;
    backend_->transition_blend=locomotion.transition_blend;
    backend_->walk_cycle_meters=locomotion.walk_cycle_meters;
    backend_->move_visual_root_y_curve=locomotion.move_visual_root_y_curve;
    backend_->reviewed_move_visual_root_x_curve=locomotion.reviewed_move_visual_root_x_curve;
    backend_->air_one_shot=locomotion.air_one_shot;
    return AdvanceLocomotion(0,0,true);
}

namespace {
// New opt-in admission only. Native glTF affine matrices have exact
// homogeneous row [0,0,0,1]. Current source-precision limits bound each
// local component/axis scale to 1e4 and reject axes <=1e-6. A normalized
// dot/relative round-trip tolerance of 4e-6 admits only float32 TRS noise,
// not orthogonalization of authored shear; no absolute metre floor for
// tiny scales. Translation/homogeneous row must round-trip exactly.
constexpr double precise_trs_tolerance=4.e-6;
constexpr double precise_local_limit=1.e4;
bool ValidAuthoredRestAffine(const CharacterMatrix& m)
{
    if(!std::ranges::all_of(m,[](float x){return std::isfinite(x)&&std::abs(x)<=precise_local_limit;})||
        m[3]!=0.F||m[7]!=0.F||m[11]!=0.F||m[15]!=1.F)return false;
    std::array<double,3> lengths{};
    for(unsigned c=0;c<3;++c)
    {
        lengths[c]=std::hypot(double(m[c*4]),double(m[c*4+1]),double(m[c*4+2]));
        if(!(lengths[c]>1.e-6&&lengths[c]<=precise_local_limit))return false;
        for(unsigned p=0;p<c;++p)
        {
            double dot=0.;for(unsigned k=0;k<3;++k)dot+=double(m[c*4+k])*m[p*4+k];
            if(std::abs(dot)>precise_trs_tolerance*lengths[c]*lengths[p])return false;
        }
    }
    return true;
}
bool AuthoredRestRoundTrip(const CharacterMatrix& m,const ozz::math::Transform& bind)
{
    const std::array<double,4> q{bind.rotation.x,bind.rotation.y,bind.rotation.z,bind.rotation.w};
    const double norm=std::inner_product(q.begin(),q.end(),q.begin(),0.);
    if(!std::isfinite(norm)||std::abs(norm-1.)>precise_trs_tolerance)return false;
    for(float scale:{bind.scale.x,bind.scale.y,bind.scale.z})
        if(!std::isfinite(scale)||std::abs(scale)<=1.e-6||std::abs(scale)>precise_local_limit)return false;
    const auto reconstructed=ozz::math::Float4x4::FromAffine(bind);
    CharacterMatrix actual{};
    for(unsigned c=0;c<4;++c)ozz::math::StorePtrU(reconstructed.cols[c],actual.data()+4*c);
    if(!std::ranges::all_of(actual,[](float x){return std::isfinite(x);}))return false;
    for(unsigned i:{3U,7U,11U,12U,13U,14U,15U})if(actual[i]!=m[i])return false;
    for(unsigned c=0;c<3;++c)
    {
        const double length=std::hypot(double(m[c*4]),double(m[c*4+1]),double(m[c*4+2]));
        for(unsigned k=0;k<3;++k)if(std::abs(double(actual[c*4+k])-m[c*4+k])>precise_trs_tolerance*length)return false;
    }
    return true;
}
}

bool NativeCharacterMotion::InitializeClips(const SkinnedCharacter& character, std::span<const CharacterMotionClip> clips,
    const std::array<CharacterMotionClip,2>* turns,NativeClipSamplingMode mode)
{
    const bool precise=mode==NativeClipSamplingMode::AuthoredPrecision;
    if((mode!=NativeClipSamplingMode::Compressed&&!precise)||(precise&&(clips.size()!=1||turns)))return false;

    if ((clips.size() != 1 && clips.size() != 3 && clips.size() != 4) || character.bind_local.empty() || character.bind_local.size() != character.node_parents.size() ||
        character.bind_local.size() > ozz::animation::Skeleton::kMaxJoints) return false;
    const auto count = character.bind_local.size();
    if(precise)
    {
        // Same public native motion v1 bounds, enforced here too for direct
        // C++ callers. No unbounded raw source allocation or implicit T/S.
        if(!std::isfinite(clips[0].duration_seconds)||clips[0].duration_seconds<=0.F||
            clips[0].duration_seconds>120.F||clips[0].tracks.empty()||clips[0].tracks.size()>count||
            !std::ranges::all_of(character.bind_local,ValidAuthoredRestAffine))
            return false;
        for(const auto& track:clips[0].tracks)if(track.keys.empty()||track.keys.size()>240U)return false;
    }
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
        if (!ozz::math::ToAffine(local,&joint.transform)||(precise&&!AuthoredRestRoundTrip(m,joint.transform))) return false;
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
    const auto build_animation=[&](const CharacterMotionClip& clip,ozz::unique_ptr<ozz::animation::Animation>& output)->bool
    {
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
            if(precise&&!AuthoredRestRoundTrip(m,bind))return false;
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
        if(precise)
        {
            candidate->authored.emplace(std::move(raw));
            return true;
        }
        output=ozz::animation::offline::AnimationBuilder{}(raw);
        return bool(output);
    };
    for(std::size_t index=0;index<clips.size();++index)
    {
        if(!build_animation(clips[index],candidate->animations[index]))return false;
        candidate->durations[index]=clips[index].duration_seconds;
    }
    if(turns)
        for(std::size_t i=0;i<turns->size();++i)
            if(!build_animation((*turns)[i],candidate->turn_animations[i]))return false;
    candidate->pose = std::make_unique<AnimationPose>(*candidate->rig);
    candidate->world.resize(count);
    if(precise){candidate->authored_locals.resize(count);candidate->authored_candidate_world.resize(count);}
    backend_ = std::move(candidate);
    return true;
}

bool NativeCharacterMotion::InitializeFeatureComposition(const SkinnedCharacter& character,
    std::span<const CharacterMotionClip> clips)
{
    // The typed reviewed caller owns semantic confinement. Also validate
    // disjoint actual track targets and original independent durations.
    if(clips.empty()||clips.size()>3||character.bind_local.empty()||
       character.bind_local.size()>ozz::animation::Skeleton::kMaxJoints)return false;
    std::vector<int> feature_by_node(character.bind_local.size(),-1);
    std::vector<float> durations;durations.reserve(clips.size());
    CharacterMotionClip combined{};
    for(std::size_t i=0;i<clips.size();++i)
    {
        const auto& clip=clips[i];
        if(!std::isfinite(clip.duration_seconds)||clip.duration_seconds<=0.F||
           clip.duration_seconds>120.F||clip.tracks.empty()||
           clip.tracks.size()>feature_by_node.size())return false;
        durations.push_back(clip.duration_seconds);
        combined.duration_seconds=std::max(combined.duration_seconds,clip.duration_seconds);
        for(const auto& track:clip.tracks)
        {
            if(track.node>=feature_by_node.size()||feature_by_node[track.node]>=0||
               track.keys.empty()||track.keys.size()>240U)return false;
            float prior=-1.F;
            for(const auto& key:track.keys)
            {
                if(!std::isfinite(key.time_seconds)||key.time_seconds<0.F||
                   key.time_seconds>clip.duration_seconds||key.time_seconds<=prior)return false;
                prior=key.time_seconds;
            }
            feature_by_node[track.node]=static_cast<int>(i);
            combined.tracks.push_back(track);
        }
    }
    // One existing Ozz rig/raw animation. Original track time/key values
    // are unchanged. Containing duration validates storage only.
    if(!InitializeClips(character,std::span(&combined,1),nullptr,
                        NativeClipSamplingMode::AuthoredPrecision))return false;
    auto& b=*backend_;
    b.feature_durations=std::move(durations);
    b.feature_by_joint.reserve(b.joint_to_node.size());
    for(auto node:b.joint_to_node)b.feature_by_joint.push_back(feature_by_node[node]);
    return true;
}

namespace {
// RawAnimation was completely validated at initialization. Its T/S tracks
// contain exactly one bind value; rotations are finite normalized keys with
// strictly increasing float32 times. Exact shortest-path nlerp uses double
// arithmetic and a binary search (no per-frame raw validation or allocation).
bool SampleAuthoredTrack(const ozz::animation::offline::RawAnimation::JointTrack& track,
    float time,ozz::math::Transform& output)
{
    const auto& keys=track.rotations;
    const auto hi=std::lower_bound(keys.begin(),keys.end(),time,[](const auto& k,float t){return k.time<t;});
    const auto& b=hi==keys.end()?keys.back():*hi;
    const auto& a=hi==keys.begin()||hi==keys.end()?b:*(hi-1);
    const double mix=&a==&b?0.:(double(time)-a.time)/(double(b.time)-a.time);
    const std::array<double,4> left{a.value.x,a.value.y,a.value.z,a.value.w},right{b.value.x,b.value.y,b.value.z,b.value.w};
    const double sign=std::inner_product(left.begin(),left.end(),right.begin(),0.)<0.?-1.:1.;
    std::array<double,4> q{};
    for(unsigned k=0;k<4;++k)q[k]=std::lerp(left[k],sign*right[k],mix);
    const double length=std::inner_product(q.begin(),q.end(),q.begin(),0.);
    if(!(length>0.)||!std::isfinite(length))return false;
    const auto inv=1./std::sqrt(length);
    output.translation=track.translations.front().value;output.scale=track.scales.front().value;
    output.rotation={float(q[0]*inv),float(q[1]*inv),float(q[2]*inv),float(q[3]*inv)};
    return true;
}
}

bool NativeCharacterMotion::SampleFeatureComposition(std::span<const float> seconds)
{
    if(!backend_||!backend_->authored||backend_->feature_durations.empty()||
       seconds.size()!=backend_->feature_durations.size()||
       !std::ranges::all_of(seconds,[](float t){return std::isfinite(t)&&t>=0.F;}))return false;
    auto& b=*backend_;
    if(b.feature_by_joint.size()!=b.authored_locals.size())return false;
    std::array<float,3> wrapped{};
    for(std::size_t i=0;i<seconds.size();++i)wrapped[i]=std::fmod(seconds[i],b.feature_durations[i]);
    for(std::size_t j=0;j<b.authored_locals.size();++j)
    {
        const int slot=b.feature_by_joint[j];
        const float time=slot<0?0.F:wrapped[static_cast<std::size_t>(slot)];
        if(!SampleAuthoredTrack(b.authored->tracks[j],time,b.authored_locals[j]))return false;
    }
    // All independently sampled locals feed exactly one existing Ozz model
    // pass; no world matrix patches or default resets by subsequent layers.
    if(!b.pose->SampleAuthoredLocals(b.authored_locals))return false;
    const auto matrices=b.pose->ModelTransforms();
    for(std::size_t j=0;j<matrices.size();++j)
    {
        auto& out=b.authored_candidate_world[b.joint_to_node[j]];
        for(unsigned c=0;c<4;++c)ozz::math::StorePtrU(matrices[j].cols[c],out.data()+c*4);
        if(!std::ranges::all_of(out,[](float x){return std::isfinite(x);}))return false;
    }
    b.world.swap(b.authored_candidate_world);
    b.walk_pose.reset();b.air_pose.reset();return true;
}

bool NativeCharacterMotion::SampleLoop(float seconds)
{
    if (!backend_ || !backend_->feature_durations.empty() || !std::isfinite(seconds) || seconds < 0) return false;
    if(backend_->authored)
    {
        auto& b=*backend_;
        const float time=std::fmod(seconds,b.durations[0]);
        for(std::size_t j=0;j<b.authored_locals.size();++j)
            if(!SampleAuthoredTrack(b.authored->tracks[j],time,b.authored_locals[j]))return false;
        if(!b.pose->SampleAuthoredLocals(b.authored_locals))return false;
        const auto matrices=b.pose->ModelTransforms();
        for(std::size_t j=0;j<matrices.size();++j)
        {
            auto& out=b.authored_candidate_world[b.joint_to_node[j]];
            for(unsigned c=0;c<4;++c)ozz::math::StorePtrU(matrices[j].cols[c],out.data()+c*4);
            if(!std::ranges::all_of(out,[](float x){return std::isfinite(x);}))return false;
        }
        b.world.swap(b.authored_candidate_world);
        b.walk_pose.reset();b.air_pose.reset();return true;
    }
    const auto ratio = std::fmod(seconds,backend_->durations[0])/backend_->durations[0];
    if (!backend_->pose->SampleWeighted({backend_->animations[0].get(),nullptr,nullptr,nullptr},
        {ratio,0,0,0},{1,0,0,0}) || !CopyWorldPose()) return false;
    backend_->walk_pose.reset();
    backend_->air_pose.reset();
    return true;
}

bool NativeCharacterMotion::AdvanceLocomotion(float dt, float speed, bool grounded, bool sprint_active,
    NativeTurnStepSample turn_step)
{
    if (!backend_ || backend_->blend_seconds <= 0 || !std::isfinite(dt) || dt < 0 || dt > 0.25F ||
        !std::isfinite(speed) || speed < 0) return false;
    auto& b = *backend_;
    const auto previous = b.state;
    b.state=SelectCharacterMotionState(previous,speed,grounded,sprint_active,bool(b.animations[3]));
    const auto target = static_cast<std::size_t>(b.state);
    if (previous!=b.state)
    {
        b.active_blend_seconds=b.blend_seconds;
        if (previous==CharacterMotionState::Idle && b.state==CharacterMotionState::Moving)
        {
            b.active_blend_seconds=b.transition_blend.idle_to_move_seconds.value_or(b.blend_seconds);
            if (b.transition_blend.idle_to_move_phase)
                b.clocks[1]=*b.transition_blend.idle_to_move_phase*b.durations[1];
        }
        else if (previous==CharacterMotionState::Moving && b.state==CharacterMotionState::Idle)
            b.active_blend_seconds=b.transition_blend.move_to_idle_seconds.value_or(b.blend_seconds);
    }
    const float step = std::clamp(dt / b.active_blend_seconds, 0.0F, 1.0F);
    const float walk_rate=b.walk_cycle_meters ?
        std::min(speed / *b.walk_cycle_meters,CharacterLocomotion::max_walk_cycles_per_second)*b.durations[1] :
        std::clamp(speed / b.move_speed,0.0F,2.0F);
    const std::array rates{1.0F,walk_rate,1.0F};
    if (b.state == CharacterMotionState::Sprinting && previous != b.state) b.clocks[3] = 0;
    if (b.air_one_shot && b.state==CharacterMotionState::Airborne && previous!=b.state) b.clocks[2]=0;
    std::array<float,4> ratios{};
    for (std::size_t i = 0; i < b.animations.size() && b.animations[i]; ++i)
    {
        b.weights[i] += ((i == target ? 1.0F : 0.0F) - b.weights[i])*step;
        if (i == 3)
        {
            // One-shot action: do not loop in the middle of a long burst.
            if (previous == CharacterMotionState::Sprinting && b.state == previous)
                b.clocks[i] = std::min(b.clocks[i] + dt,b.durations[i]);
        }
        else if (i==2 && b.air_one_shot)
        {
            // A new airborne episode always starts at the first authored key.
            // While blending out after landing, do not advance the air pose.
            if (previous==CharacterMotionState::Airborne && b.state==previous)
                b.clocks[i]=std::min(b.clocks[i]+dt,b.durations[i]);
        }
        else b.clocks[i] = std::fmod(b.clocks[i] + dt*rates[i],b.durations[i]);
        ratios[i] = b.clocks[i]/b.durations[i];
    }
    const ozz::animation::Animation* turn_animation=nullptr;
    if(turn_step.weight>0)
    {
        if(turn_step.direction!=1&&turn_step.direction!=-1)return false;
        turn_animation=b.turn_animations[turn_step.direction>0?0:1].get();
        if(!turn_animation)return false;
    }
    if (!b.pose->SampleWeighted({b.animations[0].get(),b.animations[1].get(),b.animations[2].get(),b.animations[3].get()},
        ratios,b.weights,turn_animation,turn_step.ratio,turn_step.weight) || !CopyWorldPose()) return false;
    if (!b.move_visual_root_y_curve.empty())
    {
        const auto y=SampleMoveVisualRootYCurve(b.move_visual_root_y_curve,ratios[1])*b.weights[1];
        if (y!=0.F)
            for (auto& matrix:b.world) matrix[13]+=y;
    }
    if (!b.reviewed_move_visual_root_x_curve.empty())
    {
        const auto x=SampleMoveVisualRootYCurve(b.reviewed_move_visual_root_x_curve,ratios[1])*b.weights[1];
        if (x!=0.F)
            for (auto& matrix:b.world) matrix[12]+=x;
    }
    b.walk_pose = CharacterWalkPoseSample{ratios[1],b.weights[1],b.state};
    b.air_pose = CharacterAirPoseSample{ratios[2],b.weights[2],b.state};
    return true;
}

CharacterMotionState NativeCharacterMotion::State() const
{
    return backend_ ? backend_->state : CharacterMotionState::Idle;
}

std::array<float, 4> NativeCharacterMotion::BlendWeights() const
{
    return backend_ ? backend_->weights : std::array{1.F,0.F,0.F,0.F};
}

float NativeCharacterMotion::ActiveBlendSeconds() const
{
    return backend_ ? backend_->active_blend_seconds : 0.F;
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

std::optional<CharacterWalkPoseSample> NativeCharacterMotion::WalkPoseSample() const
{
    return backend_ ? backend_->walk_pose : std::nullopt;
}

std::optional<CharacterAirPoseSample> NativeCharacterMotion::AirPoseSample() const
{
    return backend_ ? backend_->air_pose : std::nullopt;
}
