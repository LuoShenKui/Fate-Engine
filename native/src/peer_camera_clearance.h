#pragma once
#include "player_dimensions.h"
#include <algorithm>
#include <array>
#include <cmath>

// Segment against the routed actor's actual CharacterVirtual capsule,
// conservatively expanded by 8 cm for a camera near plane. CharacterVirtual
// has no ordinary rigid body in the narrow-phase query.
inline float PeerCameraFraction(const std::array<float,3>& focus,
    const std::array<float,3>& boom,const std::array<float,3>& feet)
{
    const auto finite=[](const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x);});};
    if(!finite(focus)||!finite(boom)||!finite(feet))return 1.F;
    constexpr double radius=static_cast<double>(player_radius)+.08;
    constexpr double low=player_radius,high=2.0*player_half_height-player_radius;
    std::array<double,3> o{},d{};
    for(unsigned i=0;i<3;++i){o[i]=double(focus[i])-feet[i];d[i]=boom[i];}
    const auto sq=[](double x){return x*x;};
    if(sq(o[0])+sq(o[2])+sq(o[1]-std::clamp(o[1],low,high))<=radius*radius)return 0.F;
    double best=1.0;
    const auto accept=[&](double a,double b,double c,auto valid)
    {
        if(a<=1e-14)return;
        const double discriminant=b*b-a*c;
        if(discriminant<0)return;
        const double root=std::sqrt(std::max(0.,discriminant));
        for(double t:{(-b-root)/a,(-b+root)/a})
            if(t>=0.&&t<best&&valid(t))best=t;
    };
    // Cylinder wall between the two capsule cap centres.
    accept(sq(d[0])+sq(d[2]),o[0]*d[0]+o[2]*d[2],sq(o[0])+sq(o[2])-radius*radius,
        [&](double t){const auto y=o[1]+t*d[1];return y>=low&&y<=high;});
    for(double y:{low,high})
    {
        const double dy=o[1]-y;
        accept(sq(d[0])+sq(d[1])+sq(d[2]),o[0]*d[0]+dy*d[1]+o[2]*d[2],
            sq(o[0])+sq(dy)+sq(o[2])-radius*radius,[](double){return true;});
    }
    return static_cast<float>(best);
}

// Closest segment point to the capsule axis. Endpoints, cylinder stationary
// point, and two cap stationary points cover the finite piecewise quadratic.
// Smoothly shorten before hard obstruction to avoid a one-frame zoom jump;
// the hard capsule remains the upper bound. No persistent temporal state.
inline float PeerCameraSoftFraction(const std::array<float,3>& focus,
    const std::array<float,3>& boom,const std::array<float,3>& feet)
{
    const auto finite=[](const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x);});};
    if(!finite(focus)||!finite(boom)||!finite(feet))return 1.F;
    const float hit=PeerCameraFraction(focus,boom,feet);
    if(hit<1.F)return std::max(.005F,hit-.01F);
    constexpr double hard=static_cast<double>(player_radius)+.08,soft=.75;
    constexpr double low=player_radius,high=2.0*player_half_height-player_radius;
    std::array<double,3> o{},d{};
    for(unsigned i=0;i<3;++i){o[i]=double(focus[i])-feet[i];d[i]=boom[i];}
    const auto sq=[](double x){return x*x;};
    const double length_sq=sq(d[0])+sq(d[1])+sq(d[2]);
    if(length_sq<1e-14)return 1.F;
    double best=1e30,best_t=0.;
    const auto consider=[&](double t)
    {
        t=std::clamp(t,0.,1.);
        const double x=o[0]+t*d[0],y=o[1]+t*d[1],z=o[2]+t*d[2];
        const double dist=sq(x)+sq(z)+sq(y-std::clamp(y,low,high));
        if(dist<best){best=dist;best_t=t;}
    };
    consider(0);consider(1);
    if(std::abs(d[1])>1e-12){consider((low-o[1])/d[1]);consider((high-o[1])/d[1]);}
    const double hz=sq(d[0])+sq(d[2]);
    if(hz>1e-14)consider(-(o[0]*d[0]+o[2]*d[2])/hz);
    for(double y:{low,high})consider(-(o[0]*d[0]+(o[1]-y)*d[1]+o[2]*d[2])/length_sq);
    const double distance=std::sqrt(best);
    // If the closest point is the target itself and the whole ray heads
    // away, the nearby peer is behind the camera segment, not in its path.
    // Hard contact was already handled above; do not shorten a clear orbit.
    if(distance>=soft||best_t<=1e-9)return 1.F;
    double k=std::clamp((soft-distance)/(soft-hard),0.,1.);
    k=k*k*(3.-2.*k);
    return static_cast<float>(1.-k*(1.-std::max(.005,best_t-.01)));
}
