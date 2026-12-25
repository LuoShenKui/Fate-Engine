#include "native_motion_smear.h"

#include <algorithm>
#include <cmath>

namespace
{
bool Range(float v,float lo,float hi) { return std::isfinite(v) && v>=lo && v<=hi; }
}

bool NativeMotionSmear::BeginAction(double time,const SmearActionProfile& p)
{
    if (!std::isfinite(time) || time<0 || (prior_ && time<prior_->time) || (cue_ && time<cue_->start) ||
        !Range(p.duration_seconds,1.F/120.F,1.F) || !Range(p.min_speed_mps,.05F,80.F) ||
        !Range(p.shutter_seconds,1.F/240.F,.08F) || !Range(p.max_stretch_metres,.005F,.75F) ||
        !Range(p.teleport_metres,.20F,10.F) || p.max_stretch_metres>p.teleport_metres)
        return false;
    cue_=Cue{time,p};
    return true;
}

std::optional<NativeMotionSmear::V> NativeMotionSmear::Publish(double time,V sample)
{
    if (!std::isfinite(time) || time<0 || !std::ranges::all_of(sample,[](float x){return std::isfinite(x);}) ||
        (prior_ && time<prior_->time))
    {
        ResetDiscontinuity();
        return std::nullopt;
    }
    if (prior_ && time==prior_->time) return std::nullopt; // not a distinct exposure
    const auto before=prior_;
    prior_=History{time,sample};
    if (!cue_ || !before || time<cue_->start) return std::nullopt;
    const auto p=cue_->profile;
    if (time-cue_->start>p.duration_seconds)
    {
        cue_.reset();
        return std::nullopt;
    }
    const auto seconds=time-before->time;
    if (seconds>MaxHistorySeconds) return std::nullopt;
    V delta{};
    for (std::size_t i=0;i<3;++i) delta[i]=sample[i]-before->sample[i];
    const auto travelled=std::hypot(delta[0],delta[1],delta[2]);
    if (!std::isfinite(travelled) || travelled>=p.teleport_metres)
    {
        ResetDiscontinuity();
        return std::nullopt;
    }
    if (travelled<seconds*p.min_speed_mps) return std::nullopt;
    const auto length=std::min<double>(p.max_stretch_metres,travelled*p.shutter_seconds/seconds);
    for (auto& v:delta) v=-v*static_cast<float>(length/travelled); // Draw behind the pose.
    return delta;
}

void NativeMotionSmear::ResetDiscontinuity()
{
    prior_.reset();
    cue_.reset();
}
