#include "native_project.h"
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
}

int main(int argc,char** argv)
{
    try
    {
        Require(argc==3,"Project path and save path or --reject required");
        std::string error;auto p=LoadNativeProject(argv[1],error);
        if(std::string_view(argv[2])=="--reject")
        {
            Require(!p,"malformed trigger project accepted");
            std::cout<<"Rejected trigger Project: "<<error<<'\n';return 0;
        }
        Require(p&&p->player_spawn,"valid signed scene");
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
