#include "physics_world.h"
#include "scene_geometry.h"
#include <array>
#include <cmath>
#include <iostream>
#include <vector>
namespace {
bool Near(float a,float b,float eps=.006F){return std::abs(a-b)<=eps;}
struct Sample{std::array<float,3> feet;NativePlayerTurnDriveSample drive;float speed;};
std::optional<std::vector<Sample>> Run(const SceneGeometry& room,bool split)
{
    PhysicsWorld physics;
    if(!physics.AddPlayer(room,{0,.05F,0})||!physics.ConfigurePlayerMoveSpeed(3)||
       !physics.ConfigurePlayerTurnDrive({900,90,15},0)||
       !physics.ConfigurePlayerSprint({4,8,5.2F}))return std::nullopt;
    const auto tick=[&]{return split?physics.Advance(PhysicsWorld::fixed_step*.5)&&physics.Advance(PhysicsWorld::fixed_step*.5):physics.Advance(PhysicsWorld::fixed_step);};
    for(int i=0;i<50;++i)if(!tick())return std::nullopt;
    if(!physics.ReadPlayerMotion().grounded)return std::nullopt;
    const auto start=physics.PlayerFeet();
    physics.SetPlayerInput(0,-1,false);
    std::vector<Sample> out;
    for(int i=0;i<12;++i)
    {
        if(!tick())return std::nullopt;
        const auto motion=physics.ReadPlayerMotion();const auto s=physics.ReadPlayerTurnDrive();
        if(!s||!motion.grounded||!Near(motion.world_z,-3*s->drive_scale)||!Near(motion.world_x,0))return std::nullopt;
        if(i<6&&!Near(physics.PlayerFeet()[2],start[2],.0005F))return std::nullopt;
        if(i==0&&(!s->pivoting||std::abs(s->heading_yaw)<.2F))return std::nullopt;
        out.push_back({physics.PlayerFeet(),*s,motion.world_z});
    }
    if(!Near(start[2]-physics.PlayerFeet()[2],.2F)||out.back().drive.pivoting)return std::nullopt;
    if(!tick()||!Near(physics.ReadPlayerMotion().world_z,-3.F))return std::nullopt;
    const auto checkpoint=physics.CapturePlayerCheckpoint(0);
    physics.SetPlayerInput(0,0,false);
    if(!tick()||!Near(physics.ReadPlayerMotion().world_z,0))return std::nullopt;
    physics.ApplyPlayerCheckpoint(checkpoint);physics.ResetPlayerTurnDrive(0);
    if(!physics.ReadPlayerTurnDrive()||physics.ReadPlayerTurnDrive()->heading_yaw!=0)return std::nullopt;
    physics.SetPlayerInput(0,-1,false);physics.RequestPlayerSprint();
    if(!tick()||!Near(physics.ReadPlayerMotion().world_z,-5.2F)||!physics.PlayerSprintApplied())return std::nullopt;
    physics.ApplyPlayerCheckpoint(checkpoint);physics.ResetPlayerTurnDrive(0);
    physics.SetPlayerInput(0,-1,true);
    if(!tick()||!Near(physics.ReadPlayerMotion().world_z,-3.F)||physics.PlayerSprintApplied())return std::nullopt;
    return out;
}
bool Legacy(const SceneGeometry& room)
{
    PhysicsWorld physics;
    if(!physics.AddPlayer(room,{0,.05F,0})||!physics.ConfigurePlayerMoveSpeed(3))return false;
    for(int i=0;i<50;++i)if(!physics.Advance(PhysicsWorld::fixed_step))return false;
    physics.SetPlayerInput(0,-1,false);
    return physics.Advance(PhysicsWorld::fixed_step)&&Near(physics.ReadPlayerMotion().world_z,-3)&&!physics.ReadPlayerTurnDrive();
}
}
int main()
{
    SceneGeometry room;room.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};room.triangles={0,1,2,1,3,2};
    const auto a=Run(room,false),b=Run(room,true);
    if(!a||!b||!Legacy(room))return 1;
    for(std::size_t i=0;i<a->size();++i)
    {
        const auto& x=(*a)[i];const auto& y=(*b)[i];
        if(x.feet!=y.feet||x.drive.heading_yaw!=y.drive.heading_yaw||x.drive.drive_scale!=y.drive.drive_scale||x.speed!=y.speed)return 2;
    }
    std::cout<<"Jolt input pivot: first6 fixed ticks hold, 12-tick acceleration 0.2m; 60/120 split exact; stop, checkpoint, sprint and jump bypass; legacy 3m/s immediately.\n";
}
