#include "native_ribbon_exposure.h"

#include <iostream>
#include <limits>

int main()
{
    using Exposure=NativeRibbonExposure;
    constexpr CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    constexpr CharacterMatrix actor{0,0,-1,0,0,1,0,0,1,0,0,0,10,2,4,1};
    constexpr Exposure::Profile action{.25F,.20F,1.F};
    SkinnedCharacter rig;
    rig.node_names={"Base","Tip"};
    rig.bind_world={identity,identity};
    auto pose=rig.bind_world;
    Exposure ribbon;
    if (ribbon.BeginAction(0,action) || ribbon.Bind(rig,{"Base"},{"Absent"})) return 1;
    if (!ribbon.Bind(rig,{"Base"},{"Tip",{1,0,0}}) || ribbon.Publish(0,pose,actor) ||
        !ribbon.BeginAction(1,action) || !ribbon.Publish(1,pose,actor)) return 2;
    pose[1][13]=.25F;
    pose[1][15]=0;
    if (ribbon.Publish(1,pose,actor)) return 3; // duplicate cannot invalidate a valid sample
    pose[1][15]=1;
    if (!ribbon.Visible(1.04).empty() ||
        !ribbon.Publish(1.08,pose,actor)) return 3;
    const auto strip=ribbon.Visible(1.08);
    if (strip.size()!=4 || strip[0].position!=Exposure::Point{10,2,4} ||
        strip[1].position!=Exposure::Point{10,2,3} ||
        strip[3].position!=Exposure::Point{10,2.25F,3}) return 4;
    if (ribbon.BeginAction(1.09,action) ||
        ribbon.BeginAction(1.09,{.25F,std::numeric_limits<float>::quiet_NaN(),1.F})) return 5;
    pose[1][13]=.50F;
    if (!ribbon.Publish(1.16,pose,actor)) return 6;
    const auto held=ribbon.Visible(1.18);
    if (held.size()!=6 || held.back().position!=Exposure::Point{10,2.5F,3} ||
        !ribbon.Visible(1.17).empty()) return 7;
    if (ribbon.Publish(1.25,pose,actor) || ribbon.Visible(1.25).size()!=4 ||
        !ribbon.Visible(1.40).empty()) return 8;
    if (!ribbon.BeginAction(2,action) || !ribbon.Publish(2,pose,actor)) return 9;
    pose[1][13]=5;
    if (!ribbon.Publish(2.08,pose,actor) || !ribbon.Visible(2.08).empty()) return 10;
    pose[1][15]=0;
    if (ribbon.Publish(2.16,pose,actor) || !ribbon.Visible(2.16).empty()) return 11;
    pose[1][15]=1;
    if (ribbon.Publish(2.20,pose,actor) || !ribbon.BeginAction(2.50,action)) return 12;
    ribbon.Reset();
    if (ribbon.Publish(2.51,pose,actor) || !ribbon.Visible(2.51).empty() ||
        ribbon.BeginAction(0,action)) return 13; // new clock must be explicitly reset
    ribbon.Reset();
    if (!ribbon.BeginAction(0,action)) return 14;
    std::cout<<"ribbon exposure: two bone sockets, actor transform, held publication, action window, fade, teleport, invalid rig and reset passed\n";
}
