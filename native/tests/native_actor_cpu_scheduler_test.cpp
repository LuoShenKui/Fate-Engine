#include "native_actor_cpu_scheduler.h"
#include "navigation_mesh.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using V=std::array<float,3>;
using nlohmann::json;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Run {
    std::vector<V> feet;
    std::map<std::uint64_t,std::map<std::string,V>> owner_feet;
    std::map<std::string,std::vector<CharacterMatrix>> owner_poses;
    std::map<std::string,std::vector<V>> owner_cloth;
    std::vector<json> actions;
    std::vector<CharacterMatrix> final_pose;
    std::vector<V> final_cloth;
    std::uint64_t ticks{};
};
Run Scenario(const NativeProject& source,const NativeProject& signed_bricks,bool locked,bool split)
{
    // Preserve exact legacy original assets. Only this in-memory technical
    // composition changes placement and adds two independently routed actors.
    // Door/Trigger configuration comes from the real validated Brick fixture.
    NativeProject p=source;
    Need(p.bricks.empty()&&signed_bricks.bricks.size()==3&&signed_bricks.bricks[1].door_instance_id=="side_door"&&
        signed_bricks.bricks[2].trigger_zone&&signed_bricks.player_spawn,"exact source and signed Brick fixture");
    p.bricks=signed_bricks.bricks;p.player_spawn=signed_bricks.player_spawn;
    (*p.player_spawn)[1]=-.10F;
    for(auto& b:p.bricks)b.position[1]-=.15F; // same relative height on actual original road
    p.bricks[1].locked=locked;
    // The signed test's leave boundary is past the Door and within normal
    // interaction range. No C++ action/result fabrication.
    const std::array<std::pair<const char*,V>,2> routes{{{"beta",{-8.F,-.10F,-1.4F}},{"alpha",{-4.F,-.10F,1.4F}}}};
    for(const auto& [id,start]:routes){
        NativeActorInstance a;a.id=id;a.binding=static_cast<const NativeActorBinding&>(source);
        a.binding.character_binds_player=false;a.binding.character_position=start;
        a.binding.character_route_goal=V{start[0]-2.8F,start[1],start[2]};
        a.support_sole_material="Fate_BaseBody_Neutral";
        p.additional_actors.push_back(std::move(a));
    }
    NavigationMesh mesh;PhysicsWorld physics;
    Need(mesh.Bake(p.geometry.CollisionPositions(),p.geometry.CollisionTriangles())&&
        physics.ConfigureNavigatorCapacity(2)&&physics.AddPlayer(p.geometry,*p.player_spawn)&&
        physics.ConfigurePlayerMoveSpeed(p.player_move_speed_mps),"actual original signed Jolt/Recast");
    for(const auto& a:p.additional_actors)
        Need(physics.AddNavigator(a.id,p.geometry,mesh,a.binding.character_position,*a.binding.character_route_goal),"actual routed capsules");
    NativeActorMotionRegistry motion;NativeActorSimulationRegistry sim(physics);
    Need(motion.InitializeForMultiActorCpu(&p)&&sim.Initialize(&p,motion),"actual owners");
    NativeActorCpuFrameCoordinator coordinator(p,physics,motion,sim);
    std::string error;
    Need(coordinator.Initialize(error),"coordinator init");
    NativeActorCpuScheduler scheduler(p,physics,coordinator);
    Need(scheduler.Initialize(error),"scheduler physical Door and live Rust start");
    Need(physics.DoorBlocksPassage(p.bricks[1].position,1),"actual initially closed Door");
    Run trace;
    std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> retained;
    std::map<std::string,std::vector<CharacterMatrix>> retained_poses;
    std::map<std::string,V> initial_feet;
    std::map<std::string,float> maximum_cloth_move;
    std::map<std::string,unsigned> moving,grounded;
    for(const auto& id:motion.ActorIds()){
        if(id=="primary")initial_feet.emplace(id,physics.PlayerFeet());
        else{
            const auto row=physics.ReadNavigator(id);Need(row.has_value(),"actual initial routed owner");
            initial_feet.emplace(id,row->feet);
        }
    }
    auto step=[&](double seconds,bool paused=false){
        auto r=scheduler.Advance(seconds,paused,false,error);
        if(!r.ok)std::cerr<<error<<'\n';
        Need(r.ok&&!scheduler.Poisoned(),"actual complete scheduler step");
        for(const auto& done:r.completed){
            Need(done.tick==++trace.ticks,"every successful fixed tick once, ordered");
            for(const auto& a:done.actions)trace.actions.push_back(a);
        }
        if(!r.completed.empty()){
            const auto& frame=scheduler.LastFrame();
            Need(frame&&frame->tick==trace.ticks&&frame->actors.size()==3&&
                frame->inputs.Find("primary")->feet==physics.PlayerFeet(),"latest complete immutable physical frame");
            const auto complete=scheduler.LastCompleteSnapshot();
            Need(complete&&complete==frame->snapshot&&complete==coordinator.LastCompleteSnapshot()&&
                complete->physical&&complete->physical->tick==trace.ticks&&complete->physical->actors.size()==3,
                "scheduler exposes only last complete immutable actor snapshot");
            for(const auto& id:motion.ActorIds()){
                const auto* row=complete->physical->Find(id);
                Need(row&&row->pose==motion.Find(id)->display_pose&&row->raw_cloth&&
                    *row->raw_cloth==motion.Find(id)->display_cloth&&row->live_cloth_steps==trace.ticks*2&&
                    complete->inputs.Find(id)&&complete->inputs.Find(id)->feet==frame->inputs.Find(id)->feet,
                    "scheduler actual complete held/model-space snapshot row");
            }
            if(!retained){retained=complete;for(const auto& row:complete->physical->actors)retained_poses.emplace(row.receipt.id,row.pose);}
            else for(const auto& row:retained->physical->actors)Need(row.pose==retained_poses.at(row.receipt.id),"older scheduler snapshot remains exact");
            trace.feet.push_back(frame->inputs.Find("primary")->feet);
            for(const auto& id:motion.ActorIds())trace.owner_feet[trace.ticks][id]=frame->inputs.Find(id)->feet;
            for(const auto& id:motion.ActorIds()){
                const auto* cloth=sim.Cloth(id);const auto* input=frame->inputs.Find(id);
                Need(cloth&&input&&cloth->Steps()==trace.ticks*2&&
                    !motion.Find(id)->display_pose.empty()&&!motion.Find(id)->display_cloth.empty(),"every owner actual Ozz/raw cloth publication");
                const auto measurement=cloth->LastStep();
                Need(measurement.pin_error<.002F&&measurement.max_edge_strain<.5F&&cloth->MappedStrain()<.5F&&
                    measurement.min_capsule_clearance>-.04F&&measurement.max_displacement<.5F,
                    "existing actual raw cloth physical bounds at observed complete endpoints");
                maximum_cloth_move[id]=std::max(maximum_cloth_move[id],measurement.max_displacement);
                moving[id]+=std::hypot(input->motion.world_x,input->motion.world_z)>.16F;
                grounded[id]+=input->motion.grounded;
            }
        }
        return r.completed.size();
    };
    const auto dt=PhysicsWorld::fixed_step;
    physics.SetPlayerInput(0.F,1.F,false);
    Need(step(dt*.5)==0&&scheduler.FractionalTickDebt()==.5&&physics.SimulationTick()==0,"fractional debt only");
    Need(step(100.,true)==0&&scheduler.FractionalTickDebt()==.5&&physics.SimulationTick()==0,"pause freezes debt and actual owners");
    Need(!scheduler.Advance(dt,false,true,error).ok&&!scheduler.Poisoned()&&scheduler.FractionalTickDebt()==.5,"unsupported hitstop refuses without mutation");
    Need(!scheduler.Advance(std::numeric_limits<double>::quiet_NaN(),false,false,error).ok&&
        scheduler.FractionalTickDebt()==.5,"nonfinite delta refused");
    Need(step(dt*.5)==1&&trace.actions.size()==1,"one actual enter action");
    const auto enter=trace.actions.front();
    Need(enter.at("target")=="side_door"&&enter.at("edge")=="OnEnter"&&
        enter.at("event").at("event")== (locked?"OnDenied":"OnUsed")&&
        enter.at("state").at("open")==!locked&&physics.DoorBlocksPassage(p.bricks[1].position,1)==locked,
        "actual Rust-authorized collider or locked denial");
    // Compare two partitions over exactly the same tick count. Keep only
    // matched endpoint rows (the batched bridge returns final display).
    Need(step(dt)==1&&trace.actions.size()==1,"second fixed tick held occupancy silent");
    for(unsigned batch=0;batch<9;++batch){
        if(split)for(unsigned i=0;i<4;++i)Need(step(dt*.5)==0&&step(dt*.5)==1,"split fixed tick");
        else Need(step(batch==0?100.:4.*dt)==4,"long delta clamped to exactly four ticks");
    }
    Need(trace.ticks==38&&trace.actions.size()==(locked?1U:2U),"held no repeated action, actual leave only for moving open route");
    if(!locked)Need(trace.actions.back().at("edge")=="OnLeave"&&trace.actions.back().at("event").at("event")=="OnUsed"&&
        trace.actions.back().at("state").at("open")==false&&physics.DoorBlocksPassage(p.bricks[1].position,1),"real exit closes collider");
    else Need(enter.at("event").at("payload").get<std::string>().ends_with("reason=locked"),"true Rust denial");
    trace.final_pose=motion.Find("primary")->display_pose;trace.final_cloth=motion.Find("primary")->display_cloth;
    for(const auto& id:motion.ActorIds()){
        trace.owner_poses.emplace(id,motion.Find(id)->display_pose);
        trace.owner_cloth.emplace(id,motion.Find(id)->display_cloth);
    }
    for(const auto& id:motion.ActorIds())if(id!="primary"){
        const auto end=scheduler.LastFrame()->inputs.Find(id)->feet;
        const float travel=std::hypot(end[0]-initial_feet.at(id)[0],end[2]-initial_feet.at(id)[2]);
        Need(travel>.5F&&moving.at(id)>4&&grounded.at(id)>4&&maximum_cloth_move.at(id)>.015F,
            "actual routed actor travel, grounded motion and nontrivial raw cloth dynamic");
        std::cout<<"SchedulerActor,"<<id<<",travel="<<travel<<",moving_samples="<<moving.at(id)
            <<",grounded_samples="<<grounded.at(id)<<",raw_cloth_max="<<maximum_cloth_move.at(id)<<'\n';
    }
    const auto prev=physics.SimulationTick();
    const auto checkpoint=physics.CapturePlayerCheckpoint(0.F);
    Need(ValidPlayerCheckpoint(checkpoint),"actual checkpoint captured");
    physics.ApplyPlayerCheckpoint(checkpoint);
    Need(!scheduler.Advance(4.*dt,false,false,error).ok&&scheduler.Poisoned()&&physics.SimulationTick()==prev&&scheduler.LastFrame()->tick==prev&&
        trace.final_pose==motion.Find("primary")->display_pose&&trace.final_cloth==motion.Find("primary")->display_cloth,
        "invalidated tick poisons; no additional ticks or altered prior publication");
    Need(scheduler.LastCompleteSnapshot()->physical->tick==prev&&scheduler.LastCompleteSnapshot()==coordinator.LastCompleteSnapshot(),
        "checkpoint poison cannot publish new immutable snapshot");
    for(const auto& row:retained->physical->actors)Need(row.pose==retained_poses.at(row.receipt.id),"first retained actual frame unchanged after scheduler poison");
    Need(!scheduler.Advance(dt,false,false,error).ok&&physics.SimulationTick()==prev,"no retry after poison");
    return trace;
}
}

int main(int argc,char** argv)
{
    try{
        Need(argc==3,"expected exact original physical and signed bound Brick fixture");
        std::string error;
        auto physical=LoadNativeProject(argv[1],error),bricks=LoadNativeProject(argv[2],error);
        Need(physical&&bricks,"source load");
        {
            PhysicsWorld boundary;
            Need(boundary.Advance(PhysicsWorld::fixed_step*.5)&&!boundary.HasExclusiveFixedTickBoundary()&&
                !boundary.AdvanceOneFixedPresentationTick()&&boundary.SimulationTick()==0,
                "exclusive bridge refuses legacy fractional debt without consuming it");
            Need(boundary.Advance(PhysicsWorld::fixed_step*.5)&&boundary.HasExclusiveFixedTickBoundary()&&
                boundary.CompletedPresentationTick()==1,"old caller retains its existing debt");
        }
        const auto batch=Scenario(*physical,*bricks,false,false),split=Scenario(*physical,*bricks,false,true);
        const auto closed=Scenario(*physical,*bricks,true,false);
        Need(batch.actions==split.actions&&batch.final_pose==split.final_pose&&batch.final_cloth==split.final_cloth&&
            batch.feet.back()==split.feet.back(),"batched/clamped and split actual final publication exact");
        Need(batch.owner_poses==split.owner_poses&&batch.owner_cloth==split.owner_cloth,
            "every actual actor final display equal across time partitions");
        for(const auto& [tick,rows]:batch.owner_feet)Need(rows==split.owner_feet.at(tick),"all actual per-ID matched tick positions exact");
        Need(batch.feet[0]==closed.feet[0]&&batch.feet[1][2]>closed.feet[1][2]+.015F,
            "same first actor sample, next physical step sees authoritative refreshed open collider");
        std::cout<<"Actual signed-source technical CPU scheduler: Rust edges/actions, three independent Ozz/Jolt owners, fixed/split/clamp/pause, strict collider timing and invalidated checkpoint poison PASS\n";
        return 0;
    }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
