#include "physics_world.h"
#include "scene_geometry.h"

#include <cmath>
#include <iostream>

namespace
{
bool Near(float a,float b,float e=.08F) { return std::abs(a-b)<=e; }

bool Run(const SceneGeometry& room,bool split,float base_speed=2.2F)
{
    PhysicsWorld physics;
    if (!physics.AddPlayer(room,{0,.05F,0}) || !physics.ConfigurePlayerSprint({4,8,5.2F})) return false;
    if (physics.ConfigurePlayerMoveSpeed(-1.F) || physics.ConfigurePlayerMoveSpeed(21.F) ||
        !physics.ConfigurePlayerMoveSpeed(base_speed)) return false;
    constexpr auto dt=PhysicsWorld::fixed_step;
    const auto tick=[&] { return split ?
        physics.Advance(dt*.5) && physics.Advance(dt*.5) : physics.Advance(dt); };
    for (int i=0;i<50;++i) if (!tick()) return false;
    if (!physics.ReadPlayerMotion().grounded) return false;
    physics.SetPlayerInput(1.F,0.F,false);
    if (!tick() || !Near(physics.ReadPlayerMotion().world_x,base_speed)) return false;
    const auto walk_checkpoint=physics.CapturePlayerCheckpoint(0);
    physics.RequestPlayerSprint();
    for (int i=0;i<4;++i)
        if (!tick() || !Near(physics.ReadPlayerMotion().world_x,5.2F) ||
            physics.PlayerSprintSequence()!=1 || !physics.PlayerSprintApplied()) return false;
    physics.RequestPlayerSprint();
    if (!tick() || !Near(physics.ReadPlayerMotion().world_x,base_speed) || physics.PlayerSprintSequence()!=1 ||
        physics.PlayerSprintApplied()) return false;
    physics.SetPlayerInput(0.F,0.F,false);
    if (!tick() || !Near(physics.ReadPlayerMotion().world_x,0.F)) return false;
    physics.ApplyPlayerCheckpoint(walk_checkpoint);
    if (physics.PlayerSprintApplied()) return false;
    physics.SetPlayerInput(1.F,0.F,false);
    if (!tick() || !Near(physics.ReadPlayerMotion().world_x,base_speed) || physics.PlayerSprintSequence()!=1 ||
        physics.PlayerSprintApplied()) return false;
    physics.RequestPlayerSprint();
    physics.SetPlayerInput(1.F,0.F,true);
    return tick() && physics.PlayerSprintSequence()==1 && !physics.PlayerSprintApplied() && Near(physics.ReadPlayerMotion().world_x,base_speed);
}
}

int main()
{
    SceneGeometry room;
    room.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};
    room.triangles={0,1,2,1,3,2};
    if (!Run(room,false) || !Run(room,true) || !Run(room,false,3.F) || !Run(room,true,3.F)) return 1;
    std::cout<<"Sprint through native Jolt: 2.2 to 5.2 m/s for exactly four fixed ticks at 60/120 Hz; stop, cooldown, jump and checkpoint verified.\n";
}
