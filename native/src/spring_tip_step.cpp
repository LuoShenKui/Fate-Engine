#include "spring_tip_step.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float fixed_dt=1.F/60.F;
constexpr float epsilon=1e-6F;
using P=SpringPoint;

P Add(P a,P b) { return {a[0]+b[0],a[1]+b[1],a[2]+b[2]}; }
P Scale(P a,float s) { return {a[0]*s,a[1]*s,a[2]*s}; }
P Sub(P a,P b) { return Add(a,Scale(b,-1.F)); }
float Dot(P a,P b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
P Cross(P a,P b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
float Length(P a) { return std::hypot(a[0],a[1],a[2]); }
bool Finite(P a) { return std::ranges::all_of(a,[](float v){return std::isfinite(v);}); }
P Unit(P a,P fallback)
{
    const auto n=Length(a);
    return std::isfinite(n) && n>epsilon ? Scale(a,1.F/n) : fallback;
}
P Perpendicular(P axis)
{
    const auto other=std::abs(axis[0])<0.8F ? P{1,0,0} : P{0,1,0};
    return Unit(Cross(axis,other),{0,0,1});
}
}

std::optional<SpringTipState> StepSpringTip60(const SpringTipState& state,
    SpringPoint head,SpringPoint rest_direction,float length,float stiffness,float drag,
    SpringPoint acceleration,float tip_radius,std::span<const SpringWorldSphere> spheres,float bend_preference_degrees)
{
    if (!Finite(state.previous) || !Finite(state.current) || !Finite(head) || !Finite(rest_direction) ||
        !Finite(acceleration) || !std::isfinite(length) || length<=epsilon ||
        !std::isfinite(stiffness) || stiffness<0.F || stiffness>100.F ||
        !std::isfinite(drag) || drag<0.F || drag>1.F ||
        !std::isfinite(tip_radius) || tip_radius<0.F || spheres.size()>512U ||
        !(bend_preference_degrees>=1.F && bend_preference_degrees<=180.F)) return std::nullopt;
    const auto rest=Unit(rest_direction,{0,0,0});
    if (Length(rest)<epsilon) return std::nullopt;
    const auto inertia=Scale(Sub(state.current,state.previous),1.F-drag);
    const auto spring=Scale(Sub(Add(head,Scale(rest,length)),state.current),stiffness);
    const auto candidate=Add(Add(state.current,inertia),Scale(Add(acceleration,spring),fixed_dt*fixed_dt));
    if (!Finite(candidate)) return std::nullopt;
    auto direction=Unit(Sub(candidate,head),rest);
    // Artist-directed shape preference. Limit the unconstrained bend around
    // the authored pose before the collider solve. A collider may force a
    // larger bend: contact and bone length remain hard constraints, never
    // overridden by this visual preference.
    if (bend_preference_degrees<180.F)
    {
        const float radians=bend_preference_degrees*.0174532925199433F;
        const float limit_cos=std::cos(radians);
        const float dot=std::clamp(Dot(direction,rest),-1.F,1.F);
        if (dot<limit_cos)
        {
            const auto tangent=Unit(Sub(direction,Scale(rest,dot)),Perpendicular(rest));
            direction=Unit(Add(Scale(rest,limit_cos),Scale(tangent,std::sin(radians))),rest);
        }
    }

    // Project onto the contact circle on the bone-length sphere. Radial push
    // followed by normalization can trap a collinear tip inside the collider.
    // Multiple body spheres can overlap (e.g. upper leg and hip on a turn).
    // Keep the residual gate unchanged and allow bounded additional convergence.
    constexpr unsigned max_contact_passes=16;
    for (unsigned pass=0; pass<max_contact_passes; ++pass)
    {
        bool corrected=false;
        for (const auto& sphere : spheres)
        {
            if (!Finite(sphere.center) || !std::isfinite(sphere.radius) || sphere.radius<0.F)
                return std::nullopt;
            const auto radius=sphere.radius+tip_radius;
            const auto offset=Sub(sphere.center,head);
            const auto distance=Length(offset);
            if (!std::isfinite(radius) || !std::isfinite(distance)) return std::nullopt;
            const auto tolerance=1e-5F*std::max(1.F,length);
            if (Length(Sub(Scale(direction,length),offset))+tolerance>=radius) continue;
            // A sphere containing the entire feasible tip shell is not solvable
            // without violating bone length. Never emit a penetrated pose.
            if (distance<=epsilon || radius>distance+length) return std::nullopt;
            const auto normal=Scale(offset,1.F/distance);
            const double l=length,d=distance,r=radius;
            const auto max_cos=static_cast<float>(std::clamp((l*l+d*d-r*r)/(2.0*l*d),-1.0,1.0));
            const auto tangent=Unit(Sub(direction,Scale(normal,Dot(direction,normal))),Perpendicular(normal));
            direction=Unit(Add(Scale(normal,max_cos),Scale(tangent,std::sqrt(std::max(0.F,1.F-max_cos*max_cos)))),rest);
            corrected=true;
        }
        if (!corrected) break;
    }
    const auto current=Add(head,Scale(direction,length));
    if (!Finite(current)) return std::nullopt;
    for (const auto& sphere : spheres)
        if (Length(Sub(current,sphere.center))+1e-5F*std::max(1.F,length)<sphere.radius+tip_radius)
            return std::nullopt;
    return SpringTipState{state.current,current};
}
