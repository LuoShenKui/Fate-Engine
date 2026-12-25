#include "native_sprint_ribbon_json.h"
#include "native_sprint_burst.h"

#include <iostream>

int main()
{
    constexpr CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    SkinnedCharacter rig;
    rig.node_names={"Base","Tip"};
    rig.bind_world={identity,identity};
    const auto descriptor=nlohmann::json::parse(R"({
        "base":{"node":"Base","offset_meters":[0,0,0]},
        "tip":{"node":"Tip","offset_meters":[0,1,0]},
        "duration_seconds":0.25,"lifetime_seconds":0.2,"teleport_meters":1
    })");
    const auto settings=ReadSprintRibbon(descriptor,rig);
    for (int i=0;i<5;++i)
    {
        auto invalid=descriptor;
        if (i==0) invalid["tip"]["node"]="Missing";
        if (i==1) invalid["tip"]=invalid["base"];
        if (i==2) invalid["base"]["offset_meters"][0]=5;
        if (i==3) invalid["lifetime_seconds"]=true;
        if (i==4) invalid["surplus"]=0;
        try { static_cast<void>(ReadSprintRibbon(invalid,rig)); return i+1; }
        catch (const std::exception&) {}
    }

    NativeSprintBurst sprint;
    NativeSprintRibbonPlayer ribbon;
    if (!sprint.Configure({10,24,5.2F}) || !ribbon.Bind(rig,settings,0)) return 6;
    auto pose=rig.bind_world;
    std::uint64_t sequence=0;
    sprint.Request();
    sequence+=sprint.Step(false,true).began; // rejected input is consumed
    if (sequence || ribbon.Advance(0.,sequence,true,pose,identity)) return 7;
    sequence+=sprint.Step(true,true).began;  // no latent request
    pose[1][12]=.2F;
    if (sequence || ribbon.Advance(.04,sequence,true,pose,identity) || !ribbon.Visible(.04).empty()) return 8;

    sprint.Request();
    sequence+=sprint.Step(true,true).began;
    if (sequence!=1 || !ribbon.Advance(.08,sequence,true,pose,identity)) return 9;
    pose[1][12]=.5F;
    if (ribbon.Advance(.12,sequence,false,pose,identity) || !ribbon.Visible(.12).empty()) return 10;
    if (ribbon.Advance(.16,sequence,true,pose,identity)) return 11;
    const auto strip=ribbon.Visible(.16);
    if (strip.size()!=4 || strip.back().position!=NativeRibbonHistory::Point{.5F,1,0}) return 12;
    if (ribbon.Advance(.34,sequence,true,pose,identity) || !ribbon.Visible(.38).empty()) return 13;
    ribbon.Reset(sequence);
    if (ribbon.Advance(.4,sequence,true,pose,identity) || !ribbon.Visible(.4).empty()) return 14;
    if (!ribbon.Advance(.5,sequence+1,true,pose,identity) ||
        ribbon.Advance(.49,sequence+2,true,pose,identity) ||
        !ribbon.Advance(.51,sequence+2,true,pose,identity) ||
        !ribbon.Visible(.51).empty()) return 15; // a newer accepted action starts a separate strip
    std::cout<<"sprint ribbon: authored two sockets, strict invalid data, rejected vs accepted fixed-step input, held pose, expiry and reset passed\n";
}
