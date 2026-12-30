#include "native_character_spring_pose.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <numbers>

namespace
{
constexpr CharacterMatrix At(float x,float y,float z)
{
    return {1,0,0,0, 0,1,0,0, 0,0,1,0, x,y,z,1};
}

bool CompareHeadingHistories(float direction,float root_motion_scale)
{
    SkinnedCharacter asset;
    // A nonvertical two-link strand makes yaw impulses observable.
    asset.bind_world={At(0,0,0),At(0,1,0),At(.25F,2,0),At(.45F,3,.18F),At(2,1,0)};
    asset.node_parents={std::nullopt,0,1,2,0};
    asset.authored_vrm0_springs=NativeVrmSpring{{{std::nullopt,{1},{},{1,0,0},25.F,0.F,.3F,.02F}},{}};
    constexpr std::array roots{1U};
    NativeCharacterSpringPose continuous,wrapped;
    if(!continuous.Bind(asset,roots,root_motion_scale)||!wrapped.Bind(asset,roots,root_motion_scale)) return false;
    float worst=0.F;
    // Sweep over both principal-angle seams, reverse, and finish stationary.
    // Real actor headings (atan2) use the wrapped representation; interpolation
    // can instead deliver an equivalent heading just outside [-pi,pi].
    for(unsigned tick=0;tick<241;++tick)
    {
        const auto step=std::min(tick,240U-tick);
        const float yaw=direction*(3.F+.07F*step);
        const float principal=std::remainder(yaw,2.F*std::numbers::pi_v<float>);
        if(!continuous.Advance60(asset.bind_world,SpringActorFrame{{0,0,0},yaw})||
           !wrapped.Advance60(asset.bind_world,SpringActorFrame{{0,0,0},principal})||
           continuous.ResetLinksLastStep()||wrapped.ResetLinksLastStep()||
           continuous.Pose()[4]!=asset.bind_world[4]||wrapped.Pose()[4]!=asset.bind_world[4]) return false;
        for(std::size_t node=0;node<asset.bind_world.size();++node)
            for(std::size_t term=0;term<asset.bind_world[node].size();++term)
                worst=std::max(worst,std::abs(continuous.Pose()[node][term]-wrapped.Pose()[node][term]));
        if(root_motion_scale==0.F && !std::ranges::equal(continuous.Pose(),wrapped.Pose())) return false;
    }
    std::cout<<"direction="<<direction<<" root_motion_scale="<<root_motion_scale<<" max_matrix_delta="<<worst<<'\n';
    // Allow ordinary float/trig precision differences in equivalent headings,
    // not visible strand flips from multiplying a discontinuous angular delta.
    return worst<=5e-5F;
}
}

int main()
{
    for(float direction:{-1.F,1.F})
        for(float scale:{.25F,.5F,1.F,0.F})
            if(!CompareHeadingHistories(direction,scale))
            {
                std::cerr<<"Spring pose depends on equivalent heading representation\n";
                return 1;
            }
    return 0;
}
