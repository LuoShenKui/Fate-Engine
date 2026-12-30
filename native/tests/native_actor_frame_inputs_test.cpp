#include "native_actor_frame_inputs.h"
#include "scene_geometry.h"
#include "navigation_mesh.h"

#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool status,const char* reason){if(!status)throw std::runtime_error(reason);}
bool MotionEqual(PlayerMotion a,PlayerMotion b)
{return a.world_x==b.world_x&&a.world_z==b.world_z&&a.grounded==b.grounded;}
bool TurnEqual(const std::optional<NativePlayerTurnDriveSample>& a,const std::optional<NativePlayerTurnDriveSample>& b)
{
    return a.has_value()==b.has_value()&&(!a||(a->heading_yaw==b->heading_yaw&&a->target_yaw==b->target_yaw&&
        a->drive_scale==b->drive_scale&&a->pivoting==b->pivoting&&a->input_active==b->input_active));
}
bool Same(const NativeActorFrameInput& a,const NativeActorFrameInput& b)
{
    return a.feet==b.feet&&MotionEqual(a.motion,b.motion)&&a.arrived==b.arrived&&a.detours==b.detours&&
        a.sprint_applied==b.sprint_applied&&a.sprint_sequence==b.sprint_sequence&&TurnEqual(a.turn_drive,b.turn_drive);
}
SceneGeometry Room()
{
    SceneGeometry r;r.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};r.triangles={0,1,2,1,3,2};return r;
}
void Pair()
{
    NativeProject project;project.character=std::make_shared<SkinnedCharacter>();
    NativeActorInstance peer;peer.id="npc_7";peer.binding.character=project.character;
    project.additional_actors.push_back(peer);
    NativeActorMotionRegistry actors;Require(actors.Initialize(&project),"actor registry");
    auto room=Room();NavigationMesh mesh;PhysicsWorld physics;
    Require(!physics.ReadPlayerPresentation("primary")&&!physics.ReadPlayerPresentation("npc_7"),"unbound player");
    Require(!NativeActorFrameInputs::Capture(actors,physics,true,false,false),"missing bound player");
    Require(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&
        physics.AddPlayer(room,{0,.05F,5.F})&&physics.AddNavigator("npc_7",room,mesh,{-3,.05F,0.F},{3,.05F,0.F})&&
        physics.ConfigurePlayerTurnDrive({540.F,90.F,15.F},0.F)&&physics.ConfigurePlayerSprint({4,8,5.2F}),"physical setup");
    auto camera_only=NativeActorFrameInputs::Capture(actors,physics,false,false,false);
    Require(camera_only&&!camera_only->Find("primary")&&!camera_only->Find("npc_7"),"camera-only or clip actor has no physical inputs");
    Require(!NativeActorFrameInputs::Capture(actors,physics,true,true,false)&&
        !NativeActorFrameInputs::Capture(actors,physics,false,true,true)&&
        !NativeActorFrameInputs::Capture(actors,physics,false,true,false)&&
        !physics.ReadPlayerPresentation("npc_7")&&!physics.ReadPlayerPresentation(""),"wrong controller/role");
    bool saw_sprint=false,saw_pivot=false,saw_change=false,saw_arrival=false;
    std::optional<NativeActorFrameInputs> previous;
    NativeActorFrameInput old_primary,old_peer;
    for(unsigned i=0;i<300;++i)
    {
        physics.SetPlayerInput(i>=80&&i<150?-1.F:0.F,i>=20&&i<80?1.F:0.F,false);
        if(i==40)physics.RequestPlayerSprint();
        Require(physics.Advance(PhysicsWorld::fixed_step),"physical tick");
        const auto frame=NativeActorFrameInputs::Capture(actors,physics,true,false,true);
        Require(frame.has_value(),"frame capture");
        const auto* a=frame->Find("primary");const auto* b=frame->Find("npc_7");
        const auto route=physics.ReadNavigator("npc_7");
        Require(a&&b&&a!=b&&route&&!frame->Find("wrong")&&!frame->Find(""),"exact key lookup");
        const NativeActorFrameInput direct_a{physics.PlayerFeet(),physics.ReadPlayerMotion(),false,0,
            physics.PlayerSprintApplied(),physics.PlayerSprintSequence(),physics.ReadPlayerTurnDrive()};
        const NativeActorFrameInput direct_b{route->feet,route->motion,route->arrived,route->detours,false,0,{}};
        Require(Same(*a,direct_a)&&Same(*b,direct_b),"frame differs from legacy role reads");
        if(previous)
        {
            Require(Same(*previous->Find("primary"),old_primary)&&Same(*previous->Find("npc_7"),old_peer),
                "previous frame mutated by later physics");
            saw_change|=old_primary.feet!=a->feet&&old_peer.feet!=b->feet;
        }
        saw_sprint|=a->sprint_applied&&a->sprint_sequence>0;
        saw_pivot|=a->turn_drive&&a->turn_drive->pivoting;
        saw_arrival|=b->arrived;
        old_primary=*a;old_peer=*b;previous=frame;
    }
    Require(saw_sprint&&saw_pivot&&saw_change&&saw_arrival,"nontrivial sprint/turn/route coverage");
}
void RoutedPrimary()
{
    NativeProject p;p.character=std::make_shared<SkinnedCharacter>();
    NativeActorMotionRegistry actors;Require(actors.Initialize(&p),"primary route registry");
    auto room=Room();NavigationMesh mesh;PhysicsWorld world;
    Require(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&
        world.AddNavigator("primary",room,mesh,{-2,.05F,0.F},{2,.05F,0.F}),"route setup");
    for(unsigned frame=0;frame<200;++frame)
    {
        Require(world.Advance(PhysicsWorld::fixed_step),"routed tick");
        const auto input=NativeActorFrameInputs::Capture(actors,world,false,true,false);
        auto route=world.ReadNavigator("primary");
        Require(input&&route&&input->Find("primary")&&!input->Find("npc_7"),"routed primary lookup");
        const NativeActorFrameInput direct{route->feet,route->motion,route->arrived,route->detours,false,0,{}};
        Require(Same(*input->Find("primary"),direct),"routed primary snapshot mismatch");
    }
    Require(world.NavigatorArrived(),"primary route arrival");
}
}

int main()
{
    try{Pair();RoutedPrimary();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    std::cout<<"300 paired and 200 routed-primary Jolt/Recast frames exact; prior snapshots immutable; independent sprint, turn, arrival and actor-key checks PASS\n";
}
