#include "native_project.h"
#include "audio_engine.h"
#include "physics_world.h"
#include "world_kernel.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
using nlohmann::json;
using V=std::array<float,3>;
void Require(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
bool Ok(const json& r){return r.is_object()&&r.value("ok",false);}
json Snapshot(WorldKernel& world)
{
    auto r=world.Request({{"op","snapshot"}});
    Require(Ok(r),"snapshot");
    return r.at("snapshot");
}
bool Inside(const json& snapshot,std::size_t n)
{return snapshot.at("trigger_zones").at(n).at("state").at("occupied").get<bool>();}
std::vector<std::pair<std::string,bool>> Step(PhysicsWorld& physics,WorldKernel& world)
{
    std::vector<V> samples;
    Require(physics.Advance(2*PhysicsWorld::fixed_step,&samples)&&samples.size()==2,"two actual fixed tick feet samples");
    auto r=world.SampleTriggerZones(samples);Require(Ok(r),"trigger sample");
    std::vector<std::pair<std::string,bool>> events;
    for(auto& edge:r.at("events"))
    {
        Require(edge.at("sample").get<unsigned>()<2&&edge.at("event").at("event")=="OnStateChanged","edge contract");
        events.emplace_back(edge.at("id").get<std::string>(),edge.at("occupied").get<bool>());
    }
    return events;
}

void CheckBoundTickOrdering(const NativeProject& p)
{
    Require(p.bricks.size()==3&&p.bricks[1].door_instance_id=="side_door"&&
        p.bricks[2].trigger_zone&&p.bricks[2].trigger_zone->enter_door=="side_door",
        "two-tick fixture contract");
    const auto side=p.bricks[1].position;
    const auto setup=[&](PhysicsWorld& physics) {
        Require(physics.AddPlayer(p.geometry,*p.player_spawn)&&
            physics.SetDoorPose(PoseFromDoorHinge(p.bricks[0].position,false),0)&&
            physics.SetDoorPose(PoseFromDoorHinge(side,false),1),"two-tick signed physical scene");
        physics.SetPlayerInput(0.F,1.F,false);
    };
    std::vector<V> blocked;
    {
        PhysicsWorld physics;setup(physics);
        Require(physics.Advance(2*PhysicsWorld::fixed_step,&blocked)&&blocked.size()==2&&
            physics.DoorBlocksPassage(side,1),"legacy two-tick closed collider baseline");
    }
    std::vector<V> opened;
    {
        WorldKernel world;PhysicsWorld physics;setup(physics);
        Require(world.Start(p),"bound two-tick Rust world");
        Require(physics.AdvanceWithPlayerTickAction(2*PhysicsWorld::fixed_step,[&](const auto& feet,unsigned tick) {
            Require(tick==opened.size()&&tick<2,"ordered fixed tick callback");
            opened.push_back(feet);
            if(tick==0)
            {
                Require(physics.DoorBlocksPassage(side,1),"still closed during first physical tick");
                Require(!physics.Advance(PhysicsWorld::fixed_step),"recursive advance rejected");
            }
            else
                Require(!physics.DoorBlocksPassage(side,1),"second physical tick already sees open collider");
            const auto reply=world.SampleTriggerZones(std::span(&feet,1));
            Require(Ok(reply)&&reply.at("actions").size()==(tick==0?1:0),"first edge only, no held duplicate");
            if(tick==0)
            {
                const auto& action=reply.at("actions").at(0);
                Require(action.at("door")==1&&action.at("target")=="side_door"&&
                    action.at("edge")=="OnEnter"&&action.at("event").at("event")=="OnUsed"&&
                    action.at("state").at("open")==true,"authoritative first-tick open");
                Require(physics.SetDoorPose(PoseFromDoorHinge(side,true),1)&&
                    !physics.DoorBlocksPassage(side,1),"opened before second update");
            }
            return true;
        })&&opened.size()==2,"exactly two fixed callbacks");
        Require(opened[0]==blocked[0],"first physical sample identical to closed baseline");
        std::cout<<"Two-tick baseline feet "<<json(blocked)<<" action feet "<<json(opened)
            <<" gain="<<opened[1][2]-blocked[1][2]<<'\n';
        Require(opened[1][2]>blocked[1][2]+.015F,"second actual capsule moved farther after first-tick collider open");
        Require(Snapshot(world).at("doors").at(1).at("open")==true,"authoritative door still open");
        std::cout<<"Bound two-tick collider: first z="<<opened[0][2]<<", second closed z="<<blocked[1][2]
            <<", second open z="<<opened[1][2]<<"; recursive Advance refused PASS\n";
    }
    {
        // A denied action still returns the authoritative closed Door state.
        // Applying that same pose must not disturb the actual closed batch.
        WorldKernel world;PhysicsWorld physics;setup(physics);
        Require(world.Start(p)&&world.Request({{"op","toggle_lock"},{"door",1}}).value("ok",false),
            "ordinary Rust lock before bound action");
        std::vector<V> denied;
        Require(physics.AdvanceWithPlayerTickAction(2*PhysicsWorld::fixed_step,[&](const V& feet,unsigned tick) {
            denied.push_back(feet);
            const auto reply=world.SampleTriggerZones(std::span(&feet,1));
            Require(Ok(reply)&&reply.at("actions").size()==(tick==0?1:0),"one denied enter and no duplicate");
            if(tick==0)
            {
                const auto& a=reply.at("actions").at(0);
                Require(a.at("door")==1&&a.at("event").at("event")=="OnDenied"&&
                    a.at("event").at("payload").get<std::string>().ends_with("reason=locked")&&
                    a.at("state").at("locked")==true&&a.at("state").at("open")==false,"real locked Door denial");
                Require(physics.SetDoorPose(PoseFromDoorHinge(side,false),1),"apply unchanged denied collider");
            }
            Require(physics.DoorBlocksPassage(side,1),"denied remains physically closed");
            return true;
        })&&denied==blocked,"denied same collider preserves exact legacy two-tick feet");
    }
    {
        PhysicsWorld physics;setup(physics);
        std::vector<V> unchanged;
        Require(physics.AdvanceWithPlayerTickAction(2*PhysicsWorld::fixed_step,[&](const auto& feet,unsigned tick) {
            Require(tick==unchanged.size(),"unchanged callback order");unchanged.push_back(feet);return true;
        })&&unchanged==blocked,"nonmutating callback preserves exact legacy two-tick feet");
        std::cout<<"Denied unchanged collider and nonmutating callback exactly match closed legacy batch feet\n";
    }
    {
        // A callback may fail after a committed collider transform. The
        // completed tick is not replayed; pending fixed tick must still see
        // the actual new contacts and authoritative open state.
        WorldKernel world;PhysicsWorld physics;setup(physics);
        Require(world.Start(p),"bound failure-after-transform world");
        Require(!physics.AdvanceWithPlayerTickAction(2*PhysicsWorld::fixed_step,[&](const V& feet,unsigned tick) {
            Require(tick==0&&feet==blocked[0],"failure-after-transform first actual tick");
            const auto reply=world.SampleTriggerZones(std::span(&feet,1));
            Require(Ok(reply)&&reply.at("actions").size()==1&&reply.at("actions")[0].at("state").at("open")==true,
                "first action committed open");
            Require(physics.SetDoorPose(PoseFromDoorHinge(side,true),1),"first actual collider opened");
            return false;
        })&&!physics.DoorBlocksPassage(side,1),"failed callback halts after changed collider");
        Require(physics.AdvanceWithPlayerTickAction(0,[&](const V& feet,unsigned tick) {
            Require(tick==0&&feet==opened[1]&&!physics.DoorBlocksPassage(side,1),"next pending tick sees refreshed open contacts");
            const auto reply=world.SampleTriggerZones(std::span(&feet,1));
            Require(Ok(reply)&&reply.at("actions").empty(),"committed action not replayed");
            return true;
        }),"resume only pending substep after failed changed-collider callback");
        std::cout<<"Failed callback after transform preserves committed collider and pending-tick movement\n";
    }
    {
        // Callback failure consumes the completed tick and halts the batch;
        // the same tick must not be replayed on the next Advance.
        PhysicsWorld physics;setup(physics);
        unsigned callbacks=0;
        Require(!physics.AdvanceWithPlayerTickAction(2*PhysicsWorld::fixed_step,[&](const auto& feet,unsigned tick) {
            Require(tick==0&&feet==blocked[0],"first completed tick");++callbacks;return false;
        })&&callbacks==1,"fail stops remaining fixed substeps");
        Require(physics.AdvanceWithPlayerTickAction(0,[&](const auto& feet,unsigned tick) {
            Require(tick==0&&feet==blocked[1],"pending tick, not replayed failed callback");++callbacks;return true;
        })&&callbacks==2,"remaining accumulator consumed once");
    }
}

void CheckBoundAction(const NativeProject& p,const std::filesystem::path& path)
{
    Require(p.bricks.size()==3&&p.bricks[0].locked&&p.bricks[1].locked&&
        p.bricks[1].door_instance_id=="side_door"&&p.bricks[2].trigger_zone&&
        p.bricks[2].trigger_zone->enter_door=="side_door"&&p.bricks[2].trigger_zone->leave_door=="side_door",
        "bound fixture contract");
    const auto side=p.bricks[1].position;
    std::unique_ptr<AudioEngine> reviewed_audio;
    if(p.bricks[1].door_audio)
    {
        reviewed_audio=std::make_unique<AudioEngine>(true);
        Require(reviewed_audio->Ready()&&reviewed_audio->InitializeDoorCues()&&
            reviewed_audio->InitializeReviewedDoorCue(1,p.bricks[1].door_audio->pcm)&&
            reviewed_audio->VerifyDoorOutput(false),"actual reviewed audio initial silence");
    }
    const auto setup=[&](WorldKernel& world,PhysicsWorld& physics) {
        Require(world.Start(p)&&physics.AddPlayer(p.geometry,*p.player_spawn)&&
            physics.SetDoorPose(PoseFromDoorHinge(p.bricks[0].position,false),0)&&
            physics.SetDoorPose(PoseFromDoorHinge(side,false),1),"bound signed scene real Jolt");
    };
    const auto sample=[&](WorldKernel& world,PhysicsWorld& physics) {
        std::vector<V> rows;
        Require(physics.Advance(2*PhysicsWorld::fixed_step,&rows)&&rows.size()==2,"bound actual fixed tick samples");
        auto reply=world.SampleTriggerZones(rows);
        Require(Ok(reply)&&reply.at("events").is_array()&&reply.at("actions").is_array(),"kernel action reply");
        Require(reply.at("events").size()==reply.at("actions").size(),"one action per edge");
        for(const auto& action:reply.at("actions"))
        {
            Require(action.at("door")==1&&action.at("target")=="side_door"&&
                action.at("source")=="zone_ui"&&action.at("event").at("event")=="OnUsed","stable authorized target");
            const bool open=action.at("state").at("open").get<bool>();
            Require(physics.SetDoorPose(PoseFromDoorHinge(side,open),1)&&
                physics.DoorBlocksPassage(side,1)!=open,"actual action collider state");
            if(reviewed_audio)Require(reviewed_audio->PlayDoorEvent(action.at("event").at("event").get<std::string>(),open,
                PoseFromDoorHinge(side,false).center,1)&&reviewed_audio->VerifyDoorOutput(true),"actual Rust OnUsed reviewed cue PCM");
        }
        if(reviewed_audio&&reply.at("actions").empty())Require(reviewed_audio->VerifyDoorOutput(false),"actual hold/no action silence");
        return reply.at("actions");
    };
    json held;PlayerCheckpoint checkpoint;
    {
        WorldKernel world;PhysicsWorld physics;setup(world,physics);
        Require(Snapshot(world).at("version")==3&&physics.DoorBlocksPassage(side,1),"initial bound state");
        const auto before=Snapshot(world).at("doors").at(0);
        physics.SetPlayerInput(0.F,1.F,false);
        unsigned count=0;
        for(int frame=0;frame<50;++frame)
        {
            auto actions=sample(world,physics);
            if(actions.empty())continue;
            Require(actions.size()==1&&actions[0].at("edge")=="OnEnter"&&actions[0].at("state").at("open")==true,"actual enter");
            count+=actions.size();break;
        }
        Require(count==1&&!physics.DoorBlocksPassage(side,1),"one physical enter");
        physics.SetPlayerInput(0.F,0.F,false);
        for(int i=0;i<5;++i)Require(sample(world,physics).empty(),"held no repeated action");
        held=Snapshot(world);
        Require(held.at("doors").at(0)==before&&held.at("doors").at(1).at("open")==true,"only targeted door mutated");
        checkpoint=physics.CapturePlayerCheckpoint(0.F);
        if(reviewed_audio)
        {
            const auto denied=world.Request({{"op","interact"},{"door",1},{"actor","native-audio-test"},{"distance_m",100}});
            Require(Ok(denied)&&denied.at("event").at("event")=="OnDenied"&&reviewed_audio->PlayDoorEvent(
                denied.at("event").at("event").get<std::string>(),true,PoseFromDoorHinge(side,false).center,1)&&
                reviewed_audio->VerifyDoorOutput(false)&&Snapshot(world)==held,"actual Rust denied Door audio silent; state unchanged");
        }
        Require(world.Save(path,&checkpoint),"bound world save");
    }
    {
        WorldKernel world;PhysicsWorld physics;setup(world,physics);
        PlayerCheckpoint saved;
        Require(world.Load(path,&saved)&&Snapshot(world)==held&&saved.feet==checkpoint.feet,"cold exact bound state");
        physics.ApplyPlayerCheckpoint(saved);
        Require(physics.SetDoorPose(PoseFromDoorHinge(side,true),1)&&!physics.DoorBlocksPassage(side,1),"cold restore collider");
        if(reviewed_audio)Require(reviewed_audio->StopReviewedDoorCues()&&reviewed_audio->VerifyDoorOutput(false),"cold restore no audio");
        Require(sample(world,physics).empty(),"held action not replayed on reload");
        physics.SetPlayerInput(0.F,1.F,false);
        unsigned count=0;
        for(int frame=0;frame<50;++frame)
        {
            auto actions=sample(world,physics);
            if(actions.empty())continue;
            Require(actions.size()==1&&actions[0].at("edge")=="OnLeave"&&actions[0].at("state").at("open")==false,"actual leave");
            count+=actions.size();break;
        }
        Require(count==1&&physics.DoorBlocksPassage(side,1),"one leave closes real collider");
        Require(Snapshot(world).at("doors").at(0)==held.at("doors").at(0),"primary Door untouched");
    }
    auto changed=p;changed.bricks[2].trigger_zone->leave_door.clear();
    WorldKernel world;Require(world.Start(changed),"changed action layout start");
    const auto initial=Snapshot(world);
    PlayerCheckpoint unused;
    Require(!world.Load(path,&unused)&&Snapshot(world)==initial,"changed action layout must reject checkpoint");
    std::cout<<"Actual Jolt fixed ticks + Rust bound enter/leave, collider toggles, hold, cold checkpoint and altered link rejection PASS\n";
    if(reviewed_audio)std::cout<<"Actual signed Door audio: Rust/Jolt OnUsed enter/leave PCM, actual denial, held edge and cold restore silence PASS\n";
}
}

int main(int argc,char** argv)
{
    try
    {
        Require(argc==3||argc==4,"Project path and save path or --reject required");
        std::string error;auto p=LoadNativeProject(argv[1],error);
        if(std::string_view(argv[2])=="--reject")
        {
            Require(!p,"malformed trigger project accepted");
            std::cout<<"Rejected trigger Project: "<<error<<'\n';return 0;
        }
        Require(p&&p->player_spawn,"valid signed scene");
        if(argc==4&&std::string_view(argv[2])=="--check-bound")
        {CheckBoundAction(*p,std::filesystem::u8path(argv[3]));return 0;}
        if(argc==3&&std::string_view(argv[2])=="--check-bound-two-ticks")
        {CheckBoundTickOrdering(*p);return 0;}
        if(std::string_view(argv[2])=="--check-trigger-only")
        {
            WorldKernel world;
            Require(p->bricks.size()==2&&world.Start(*p)&&VerifyDoorlessWorldKernel(world,*p),"trigger-only kernel layout");
            std::cout<<"Trigger-only Recipe start, exact snapshot and restore PASS\n";
            return 0;
        }
        Require(p->bricks.size()==3&&p->bricks[0].locked&&p->bricks[1].trigger_zone&&p->bricks[2].trigger_zone,"mixed door/zone binding");
        const auto door=*p->bricks[0].locked;
        const auto path=std::filesystem::u8path(argv[2]);
        PlayerCheckpoint checkpoint;
        json occupied;
        {
            WorldKernel world;PhysicsWorld physics;
            Require(world.Start(*p)&&VerifyWorldKernel(world,door),"initial door behavior");
            Require(physics.AddPlayer(p->geometry,*p->player_spawn)&&physics.SetDoorPose(PoseFromDoorHinge(p->bricks[0].position,false)),"actual Jolt scene");
            const auto initial=Snapshot(world);
            Require(initial.at("version")==2&&!Inside(initial,0)&&!Inside(initial,1),"initial occupancy");
            physics.SetPlayerInput(0.F,1.F,false);
            std::vector<std::pair<std::string,bool>> entries;
            for(int frame=0;frame<50;++frame)
            {
                const auto events=Step(physics,world);entries.insert(entries.end(),events.begin(),events.end());
                occupied=Snapshot(world);
                if(Inside(occupied,0)&&Inside(occupied,1))break;
            }
            Require(entries==std::vector<std::pair<std::string,bool>>{{"zone_a",true},{"zone_b",true}}&&Inside(occupied,0)&&Inside(occupied,1),"simultaneous zones deterministic enter");
            physics.SetPlayerInput(0.F,0.F,false);
            for(int frame=0;frame<5;++frame)Require(Step(physics,world).empty(),"held repeated enter");
            Require(Snapshot(world)==occupied&&occupied.at("doors")==initial.at("doors"),"hold or door contamination");
            checkpoint=physics.CapturePlayerCheckpoint(0.F);
            Require(world.Save(path,&checkpoint),"save occupied trigger state and player");
        }
        {
            WorldKernel restarted;PhysicsWorld physics;
            Require(restarted.Start(*p)&&physics.AddPlayer(p->geometry,*p->player_spawn)&&
                physics.SetDoorPose(PoseFromDoorHinge(p->bricks[0].position,false)),"new process + Jolt world");
            PlayerCheckpoint restored;
            Require(restarted.Load(path,&restored)&&Snapshot(restarted)==occupied&&restored.feet==checkpoint.feet,"cold restore");
            physics.ApplyPlayerCheckpoint(restored);
            Require(Step(physics,restarted).empty(),"duplicate enter after restore");
            physics.SetPlayerInput(0.F,1.F,false);
            std::vector<std::pair<std::string,bool>> leaves;
            for(int frame=0;frame<50;++frame)
            {
                auto events=Step(physics,restarted);leaves.insert(leaves.end(),events.begin(),events.end());
                const auto now=Snapshot(restarted);if(!Inside(now,0)&&!Inside(now,1))break;
            }
            Require(leaves==std::vector<std::pair<std::string,bool>>{{"zone_a",false},{"zone_b",false}},"deterministic exit");
            Require(Snapshot(restarted).at("doors")==occupied.at("doors"),"exit changed door");
        }
        auto changed=*p;changed.bricks[1].position[2]+=.1F;
        {
            WorldKernel world;Require(world.Start(changed),"changed layout start");
            const auto before=Snapshot(world);
            PlayerCheckpoint unused;
            Require(!world.Load(path,&unused)&&Snapshot(world)==before,"wrong layout applied");
        }
        std::cout<<"Signed mixed scene actual Jolt fixed ticks, two ordered enters/leaves, hold, cold save restore, changed layout rejected, door unchanged PASS\n";
        return 0;
    }
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
