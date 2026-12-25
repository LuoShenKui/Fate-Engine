#include "actor_hitstop.h"
#include "physics_world.h"
#include "scene_geometry.h"

#include <iostream>
#include <limits>
#include <vector>

namespace
{
struct Trace
{
    std::vector<std::array<float,3>> feet;
    std::vector<float> camera_ray;
    std::vector<std::uint64_t> impacts;
    unsigned held{};
};

std::optional<Trace> Run(bool wall,bool door,bool split,bool presentation,bool miss=false)
{
    PhysicsWorld world;
    SceneGeometry geometry;
    geometry.positions={-10,0,-10,-10,0,10,10,0,-10,10,0,10};
    geometry.triangles={0,1,2,1,3,2};
    if (wall)
    {
        const std::vector<float> divider{-2,0,.7F,2,0,.7F,-2,2,.7F,2,2,.7F};
        geometry.positions.insert(geometry.positions.end(),divider.begin(),divider.end());
        const std::vector<int> faces{4,6,5,5,6,7};
        geometry.triangles.insert(geometry.triangles.end(),faces.begin(),faces.end());
    }
    const float inf=std::numeric_limits<float>::infinity();
    if (world.ConfigurePracticeTarget({17,{0,1,1.3F}}) ||
        !world.AddPlayer(geometry,{0,.05F,0}) ||
        world.ConfigurePracticeTarget({0,{0,1,1.3F}}) ||
        world.ConfigurePracticeTarget({17,{0,inf,1.3F}}) ||
        !world.ConfigurePracticeTarget({17,{0,1,miss ? -1.3F : 1.3F}}) ||
        (door && !world.SetDoorPose({{0,1,.7F},0.F}))) return {};
    constexpr auto dt=PhysicsWorld::fixed_step;
    const auto advance=[&]() {
        if (!split) return world.Advance(dt);
        return world.Advance(dt*.5) && !world.TakePracticeImpact() && world.Advance(dt*.5);
    };
    for (unsigned i=0;i<50;++i) if (!advance()) return {};
    if (!world.ReadPlayerMotion().grounded) return {};

    Trace trace;
    ActorHitstop hold;
    const auto checkpoint=world.CapturePlayerCheckpoint(0);
    for (unsigned i=0;i<56;++i)
    {
        if (i==20 && door && !world.SetDoorPose({{2,1,.7F},0.F})) return {};
        if (i==39)
        {
            world.RequestPracticeContact(); // Cancel input buffered before reload.
            world.ApplyPlayerCheckpoint(checkpoint);
        }
        if (i==0 || i==1 || i==20 || i==40)
        {
            world.RequestPracticeContact();
            world.RequestPracticeContact(); // Duplicate host input before the logical tick.
        }
        if (i>=43) world.SetPlayerInput(0,1,false);
        if (!advance()) return {};
        if (const auto cue=world.TakePracticeImpact())
        {
            if (cue->target_id!=17 || world.TakePracticeImpact()) return {};
            trace.impacts.push_back(cue->simulation_tick);
            if (presentation && !hold.Begin(6)) return {};
        }
        trace.held+=hold.Advance(dt).held;
        const auto feet=world.PlayerFeet();
        trace.feet.push_back(feet);
        trace.camera_ray.push_back(world.CameraBoomFraction({feet[0],feet[1]+1.F,feet[2]},{0,0,2}));
    }
    return trace;
}
}

int main()
{
    const auto clear=Run(false,false,false,false);
    const auto hold=Run(false,false,false,true);
    const auto split=Run(false,false,true,true);
    const auto wall=Run(true,false,false,true);
    const auto door=Run(false,true,false,true);
    const auto reverse=Run(false,false,false,true,true);
    if (!clear || !hold || !split || !wall || !door || !reverse) return 1;
    if (clear->impacts!=std::vector<std::uint64_t>{51,71,91} || split->impacts!=clear->impacts ||
        hold->held!=18 || split->held!=18 || clear->held || hold->impacts!=clear->impacts ||
        hold->feet!=clear->feet || hold->camera_ray!=clear->camera_ray ||
        split->feet!=clear->feet || split->camera_ray!=clear->camera_ray ||
        clear->feet.back()[2]<=clear->feet.front()[2]) return 2;
    if (!wall->impacts.empty() || wall->held || wall->camera_ray.front()>=1 ||
        !reverse->impacts.empty() || reverse->held) return 3;
    if (door->impacts!=std::vector<std::uint64_t>{71,91} || door->held!=12 ||
        door->camera_ray.front()>=1 || door->camera_ray[20]!=1) return 4;
    std::cout<<"Jolt practice contact: solid wall blocks, moving the closed door clears the ray; "
        "same accepted ticks, feet, and camera ray with 60/120 Hz sampling and presentation hold on/off.\n";
}
