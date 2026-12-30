#include "native_support_foot.h"

#include <algorithm>
#include <cmath>

namespace
{
using P = SupportPoint;
P Add(P a, P b) { return {a[0]+b[0],a[1]+b[1],a[2]+b[2]}; }
P Sub(P a, P b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
P Scale(P p, float k) { return {p[0]*k,p[1]*k,p[2]*k}; }
float Dot(P a, P b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
float Length(P p) { return std::hypot(p[0],p[1],p[2]); }
bool Finite(P p) { return std::all_of(p.begin(),p.end(),[](float v){return std::isfinite(v);}); }
constexpr float epsilon = 1e-5F;
bool Ratio(float v) { return v>=0 && v<1; }
float Wrap(float v) { return v<0 ? v+1 : v; }
float Smooth(float t) { return t*t*(3.F-2.F*t); }
}

std::optional<SupportLeg> NativeSupportFoot::Step(const SupportLeg& animated, float phase,
    SupportWindow window, float cap, bool eligible, bool discontinuity,
    std::optional<SupportFootReference> reference)
{
    const auto release = [&]() -> std::optional<SupportLeg> { Reset(); return std::nullopt; };
    if (!eligible || discontinuity || !Ratio(phase) || !Ratio(window.begin) ||
        !Ratio(window.end) || !(cap>0) || !std::isfinite(cap) ||
        !Finite(animated.hip) || !Finite(animated.knee) || !Finite(animated.ankle))
        return release();

    const float length = Wrap(window.end-window.begin), progress = Wrap(phase-window.begin);
    if (!(window.fade>0 && window.fade<=length*.5F) || progress>=length)
        return release();

    const auto upper = Sub(animated.knee,animated.hip);
    const float a=Length(upper), b=Length(Sub(animated.ankle,animated.knee));
    if (!std::isfinite(a+b) || std::min(a,b)<=2*epsilon) return release();

    auto reference_ankle=animated.ankle;
    float rebase=0.F;
    if (reference)
    {
        if (!Finite(reference->ankle) || !(reference->max_rebase_m>=0 && reference->max_rebase_m<=.18F))
            return release();
        auto travel=Sub(reference->ankle,animated.ankle);
        travel[1]=0; // Preserve the held pose's vertical/landing style.
        const float distance=Length(travel);
        if (!std::isfinite(distance)) return release();
        rebase=std::min(reference->max_rebase_m,distance);
        if (distance>epsilon)
            reference_ankle=Add(animated.ankle,Scale(travel,rebase/distance));
    }
    // A new cycle may entirely skip the swing interval between presented samples.
    if (!anchor_ || (previous_progress_ && progress<*previous_progress_))
        anchor_=reference_ankle;
    previous_progress_=progress;

    auto offset=Sub(*anchor_,reference_ankle);
    if (reference) offset[1]=0;
    const float offset_size=Length(offset);
    if (!std::isfinite(offset_size)) return release();
    const float blend=Smooth(std::min({1.F,progress/window.fade,(length-progress)/window.fade}));
    if ((offset_size<=epsilon && rebase<=epsilon) || blend<=0) return std::nullopt;
    const auto planted=offset_size<=epsilon ? reference_ankle :
        Add(reference_ankle,Scale(offset,std::min(cap,offset_size)/offset_size));
    const auto desired=Add(animated.ankle,Scale(Sub(planted,animated.ankle),blend));

    return SolveSupportLeg(animated,desired,(cap+rebase)*blend);
}

std::optional<SupportLeg> NativeSupportFoot::StepContactPivot(const SupportLeg& animated,float phase,
    SupportWindow window,float cap,bool eligible,bool discontinuity,SupportPoint displayed_offset,
    SupportPoint reference_offset,SupportPoint migration,std::optional<SupportFootReference> reference)
{
    const auto release=[&]() -> std::optional<SupportLeg> { Reset();return {}; };
    if(!eligible||discontinuity||!Ratio(phase)||!Ratio(window.begin)||!Ratio(window.end)||
        !(cap>0.F&&cap<=.12F)||!Finite(animated.hip)||!Finite(animated.knee)||!Finite(animated.ankle)||
        !Finite(displayed_offset)||!Finite(reference_offset)||!Finite(migration)||
        Length(displayed_offset)>.4F||Length(reference_offset)>.4F||Length(migration)>.4F)
        return release();
    const float length=Wrap(window.end-window.begin),progress=Wrap(phase-window.begin);
    if(!(window.fade>0.F&&window.fade<=length*.5F)||progress>=length)return release();
    const auto raw_contact=Add(animated.ankle,displayed_offset);
    auto reference_contact=raw_contact;
    float rebase=0.F;
    if(reference)
    {
        if(!Finite(reference->ankle)||!(reference->max_rebase_m>=0.F&&reference->max_rebase_m<=.18F))
            return release();
        auto travel=Sub(Add(reference->ankle,reference_offset),raw_contact);
        travel[1]=0.F; // Authored vertical motion remains authoritative.
        const auto distance=Length(travel);
        if(!std::isfinite(distance))return release();
        rebase=std::min(reference->max_rebase_m,distance);
        if(distance>epsilon)reference_contact=Add(raw_contact,Scale(travel,rebase/distance));
    }
    // The pivot is a changing rigid point, not a changing root. Move the
    // anchor only by the old→new local point difference evaluated at the
    // exact same current pose. Genuine actor translation is never subtracted.
    if(!pivot_anchor_||(pivot_progress_&&progress<*pivot_progress_))
        pivot_anchor_=reference_contact;
    else
    {
        migration[1]=0.F;
        pivot_anchor_=Add(*pivot_anchor_,migration);
    }
    pivot_progress_=progress;
    auto offset=Sub(*pivot_anchor_,reference_contact);offset[1]=0.F;
    const auto distance=Length(offset);
    if(!std::isfinite(distance))return release();
    const auto blend=Smooth(std::min({1.F,progress/window.fade,(length-progress)/window.fade}));
    if((distance<=epsilon&&rebase<=epsilon)||blend<=0.F)return {};
    const auto planted=distance<=epsilon?reference_contact:
        Add(reference_contact,Scale(offset,std::min(cap,distance)/distance));
    auto desired=Add(animated.ankle,Scale(Sub(planted,raw_contact),blend));
    desired[1]=animated.ankle[1];
    auto leg=SolveSupportLeg(animated,desired,(cap+rebase)*blend);
    if(leg&&std::abs(leg->ankle[1]-animated.ankle[1])>.003F)return {};
    return leg;
}

std::optional<SupportLeg> SolveSupportLeg(const SupportLeg& animated,P desired,float max_displacement_m)
{
    if (!Finite(animated.hip) || !Finite(animated.knee) || !Finite(animated.ankle) || !Finite(desired) ||
        !(max_displacement_m>=0) || !std::isfinite(max_displacement_m)) return std::nullopt;
    const auto upper=Sub(animated.knee,animated.hip);
    const float a=Length(upper),b=Length(Sub(animated.ankle,animated.knee));
    if (!std::isfinite(a+b) || std::min(a,b)<=2*epsilon) return std::nullopt;
    const auto hip_to_target=Sub(desired,animated.hip);
    const float distance=Length(hip_to_target);
    if (!std::isfinite(distance) || distance<=epsilon) return std::nullopt;
    const auto direction=Scale(hip_to_target,1.F/distance);
    const float reach=std::clamp(distance,std::abs(a-b)+epsilon,a+b-epsilon);
    const auto ankle=Add(animated.hip,Scale(direction,reach));
    if (Length(Sub(ankle,animated.ankle))>max_displacement_m+epsilon) return std::nullopt;

    // Keep the knee on the animated side, including near the reach limit.
    // A degenerate pole is ambiguous; leave the original pose untouched.
    const auto pole=Sub(upper,Scale(direction,Dot(upper,direction)));
    const float pole_size=Length(pole);
    if (pole_size<=epsilon) return std::nullopt;
    const float along=(reach*reach+a*a-b*b)/(2.F*reach);
    const float height=std::sqrt(std::max(0.F,a*a-along*along));
    const auto knee=Add(Add(animated.hip,Scale(direction,along)),Scale(pole,height/pole_size));
    if (!Finite(knee) || !Finite(ankle)) return std::nullopt;
    return SupportLeg{animated.hip,knee,ankle};
}
