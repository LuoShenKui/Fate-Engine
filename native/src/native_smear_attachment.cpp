#include "native_smear_attachment.h"

#include <algorithm>
#include <cmath>

namespace
{
template <class T>
bool Finite(const T& value)
{
    return std::ranges::all_of(value,[](float item){ return std::isfinite(item); });
}

bool Affine(const CharacterMatrix& m)
{
    constexpr float epsilon=1.e-5F;
    return Finite(m) && std::abs(m[3])<=epsilon && std::abs(m[7])<=epsilon &&
        std::abs(m[11])<=epsilon && std::abs(m[15]-1.F)<=epsilon;
}

NativeSmearAttachment::V Transform(const CharacterMatrix& m,const NativeSmearAttachment::V& p)
{
    return {m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12],
            m[1]*p[0]+m[5]*p[1]+m[9]*p[2]+m[13],
            m[2]*p[0]+m[6]*p[1]+m[10]*p[2]+m[14]};
}
}

bool NativeSmearAttachment::Bind(const SkinnedCharacter& character,std::string_view node,V local_point)
{
    node_.reset();
    if (node.empty() || character.node_names.size()!=character.bind_world.size() || !Finite(local_point))
        return false;
    const auto& names=character.node_names;
    const auto found=std::ranges::find(names,node);
    if (found==names.end() || std::find(found+1,names.end(),node)!=names.end()) return false;
    const auto index=static_cast<std::size_t>(found-names.begin());
    if (!Affine(character.bind_world[index])) return false;
    bone_count_=names.size();
    local_point_=local_point;
    node_=index;
    return true;
}

std::optional<NativeSmearAttachment::V> NativeSmearAttachment::WorldPoint(
    std::span<const CharacterMatrix> pose,const CharacterMatrix& actor_to_world) const
{
    if (!node_ || pose.size()!=bone_count_ || !Affine(pose[*node_]) || !Affine(actor_to_world)) return {};
    const auto in_actor=Transform(pose[*node_],local_point_);
    const auto result=Transform(actor_to_world,in_actor);
    if (!Finite(result)) return {};
    return result;
}

bool NativeSmearExposure::Bind(const SkinnedCharacter& character,std::string_view node,V local_point)
{
    Reset();
    bound_=attachment_.Bind(character,node,local_point);
    return bound_;
}

bool NativeSmearExposure::BeginAction(double time,const SmearActionProfile& profile)
{
    if (!bound_ || (end_ && time<=*end_) || !gate_.BeginAction(time,profile)) return false;
    end_=time+static_cast<double>(profile.duration_seconds);
    sample_.reset();
    return true;
}

void NativeSmearExposure::Publish(double time,std::span<const CharacterMatrix> pose,
    const CharacterMatrix& actor_to_world)
{
    if (!bound_) return;
    if (!std::isfinite(time) || time<0 || (published_at_ && time<*published_at_))
    {
        Reset();
        return;
    }
    // Check only genuine publications; a redraw cannot replace an exposure.
    if (published_at_ && time==*published_at_) return;
    const auto point=attachment_.WorldPoint(pose,actor_to_world);
    if (!point)
    {
        Reset();
        return;
    }
    published_at_=time;
    sample_.reset();
    if (const auto shift=gate_.Publish(time,*point))
    {
        const V tail{(*point)[0]+(*shift)[0],(*point)[1]+(*shift)[1],(*point)[2]+(*shift)[2]};
        if (Finite(tail) && tail!=*point) sample_=Sample{*point,tail};
    }
}

std::optional<NativeSmearExposure::Sample> NativeSmearExposure::Visible(double time) const
{
    if (!std::isfinite(time) || !published_at_ || !end_ || time<*published_at_ || time>*end_ ||
        time-*published_at_>NativeMotionSmear::MaxHistorySeconds) return {};
    return sample_;
}

void NativeSmearExposure::Reset()
{
    gate_.ResetDiscontinuity();
    published_at_.reset();
    end_.reset();
    sample_.reset();
}

std::optional<double> SmearClipMarkerCrossing(double previous,double current,double length,double phase)
{
    if (!std::isfinite(previous) || !std::isfinite(current) || !std::isfinite(length) || !std::isfinite(phase) ||
        previous<0 || current<=previous || length<1.0/240.0 || phase<=0 || phase>=length ||
        current-previous>NativeMotionSmear::MaxHistorySeconds)
        return {};
    // Allow a fraction of a nanosecond at an exact floating-point boundary,
    // while not replaying a cue already consumed at the previous sample.
    constexpr double tolerance=1e-10;
    if (current+tolerance<phase) return {};
    const auto n=std::floor((current+tolerance-phase)/length);
    const auto marker=std::fma(n,length,phase);
    if (marker<=previous+tolerance || marker>current+tolerance) return {};
    return std::min(marker,current);
}
