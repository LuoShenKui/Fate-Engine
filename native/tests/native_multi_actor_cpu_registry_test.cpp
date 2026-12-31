#include "native_actor_frame_inputs.h"
#include "native_actor_simulation_registry.h"
#include "scene_geometry.h"
#include "navigation_mesh.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <map>

namespace {
using V=std::array<float,3>;
constexpr CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
SceneGeometry Floor()
{
    SceneGeometry r;r.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};r.triangles={0,1,2,1,3,2};return r;
}
NativeProject Composition(bool routed=true)
{
    NativeProject p;auto rig=std::make_shared<SkinnedCharacter>();
    rig->bind_local={identity};rig->node_parents={std::nullopt};
    p.character=rig;p.character_binds_player=true;p.character_pose_hz=12;
    // Descriptor order intentionally differs from map key order.
    for(auto [id,hz,z]:std::array<std::tuple<const char*,int,float>,3>{{{"gamma",30,4},{"alpha",8,-4},{"beta",24,0}}}){
        NativeActorInstance a;a.id=id;a.binding.character=rig;a.binding.character_pose_hz=hz;
        a.binding.character_position={-3,.05F,z};
        if(routed)a.binding.character_route_goal=V{3,.05F,z};
        p.additional_actors.push_back(std::move(a));
    }
    return p;
}
bool Same(const NativeActorFrameInput& a,const NativeActorFrameInput& b)
{
    return a.feet==b.feet&&a.motion.world_x==b.motion.world_x&&a.motion.world_z==b.motion.world_z&&
        a.motion.grounded==b.motion.grounded&&a.arrived==b.arrived&&a.detours==b.detours&&
        a.sprint_applied==b.sprint_applied&&a.sprint_sequence==b.sprint_sequence&&
        a.turn_drive.has_value()==b.turn_drive.has_value()&&(!a.turn_drive||
        (a.turn_drive->heading_yaw==b.turn_drive->heading_yaw&&a.turn_drive->target_yaw==b.turn_drive->target_yaw&&
         a.turn_drive->drive_scale==b.turn_drive->drive_scale&&a.turn_drive->pivoting==b.turn_drive->pivoting&&
         a.turn_drive->input_active==b.turn_drive->input_active));
}
void InvalidOwnership()
{
    auto p=Composition();NativeActorMotionRegistry m;
    Need(!m.Initialize(&p)&&m.Size()==0,"legacy admission still one peer");
    const auto copy=p; // rejected source mutations are done only before any sealed registry
    p.additional_actors[0].id="primary";
    Need(!m.InitializeForMultiActorCpu(&p)&&m.Size()==0,"reserved key");
    p=copy;p.additional_actors[0].id=p.additional_actors[1].id;
    Need(!m.InitializeForMultiActorCpu(&p)&&m.Size()==0,"duplicate key");
    p=copy;p.additional_actors[0].binding.character_binds_player=true;
    Need(!m.InitializeForMultiActorCpu(&p)&&m.Size()==0,"second player");
    p=copy;p.additional_actors[0].binding.character_pose_hz=13;
    Need(!m.InitializeForMultiActorCpu(&p)&&m.Size()==0,"invalid rate");
    p=copy;p.additional_actors[0].binding.character.reset();
    Need(!m.InitializeForMultiActorCpu(&p)&&m.Size()==0,"missing signed binding");
    p=copy;p.additional_actors.push_back(p.additional_actors[0]);p.additional_actors.back().id="fourth";
    Need(!m.InitializeForMultiActorCpu(&p)&&m.Size()==0,"total four actor cap");
    p=copy;p.character_route_goal=V{1,0,1};
    Need(!m.InitializeForMultiActorCpu(&p)&&m.Size()==0,"current CPU multi primary route not admitted");
    p=copy;
    Need(m.InitializeForMultiActorCpu(&p)&&m.Size()==4&&!m.PeerBinding()&&
        m.ActorIds()==std::vector<std::string>{"alpha","beta","gamma","primary"}&&
        m.Binding("alpha")==&p.additional_actors[1].binding&&m.Binding("primary")==static_cast<const NativeActorBinding*>(&p)&&
        !m.Binding("unknown")&&!m.Find("unknown")&&!m.InitializeForMultiActorCpu(&p),"exact sealed keys/pointers");
    // Explicit multi CPU mode cannot route through the old pair adapter,
    // even for a Project with just one additional actor.
    auto one=copy;one.additional_actors.resize(1);
    NativeActorMotionRegistry old_pair,opt_in_single;
    Need(old_pair.Initialize(&one)&&old_pair.PeerBinding()&&
        opt_in_single.InitializeForMultiActorCpu(&one)&&opt_in_single.Size()==2&&
        !opt_in_single.PeerBinding()&&opt_in_single.AdditionalBinding(one.additional_actors[0].id),
        "single additional explicit multi mode must not expose legacy peer adapter");
    PhysicsWorld physics;NativeActorSimulationRegistry sim(physics);
    Need(!sim.Initialize(&copy,m)&&sim.Size()==0,"same value different source cannot borrow registry");
    Need(sim.Initialize(&p,m)&&sim.Size()==4&&!sim.Initialize(&p,m)&&
        !sim.BindCloth("unknown",0,{})&&!sim.BindCloth("primary",0,{})&&
        !sim.BindRoutedSupport("unknown")&&!sim.BindRoutedSupport("primary")&&!sim.BindRoutedSupport("alpha"),
        "invalid solver bind no resource publication");
}
void ActualFrames()
{
    const auto p=Composition();NativeActorMotionRegistry m;
    Need(m.InitializeForMultiActorCpu(&p),"multi motion owners");
    const auto room=Floor();NavigationMesh mesh;PhysicsWorld physics;
    Need(!NativeActorFrameInputs::CaptureForMultiActorCpu(m,physics),"missing physical primary rejects frame");
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&physics.ConfigureNavigatorCapacity(3)&&
        physics.AddPlayer(room,{0,.05F,8})&&physics.ConfigurePlayerTurnDrive({540.F,90.F,15.F},0.F)&&
        physics.ConfigurePlayerSprint({4,8,5.2F}),"actual Jolt player and Recast");
    for(std::size_t i=0;i<p.additional_actors.size();++i){
        const auto& a=p.additional_actors[i];
        Need(physics.AddNavigator(a.id,room,mesh,a.binding.character_position,*a.binding.character_route_goal),"actual named route");
        if(i<2)Need(!NativeActorFrameInputs::CaptureForMultiActorCpu(m,physics),"missing route fails whole frame");
    }
    Need(!NativeActorFrameInputs::Capture(m,physics,true,false,true),"legacy pair capture refuses opt-in registry");
    const float q=std::sqrt(.5F);
    const CharacterMotionClip clip{1.F,{{0,{{0,{0,0,0,1}},{.5F,{0,0,q,q}},{1.F,{0,0,1,0}}}}}};
    for(const auto& id:m.ActorIds()){
        auto* state=m.Find(id);Need(state&&state->motion.Initialize(*m.Binding(id)->character,clip),"actual Ozz owner");
    }
    std::array<unsigned,4> publishes{},steps{};
    std::optional<NativeActorFrameInputs> previous;
    std::map<std::string,NativeActorFrameInput> prior;
    constexpr double dt=1./60.;
    bool saw_sprint=false,saw_turn=false;
    for(unsigned tick=0;tick<60;++tick){
        physics.SetPlayerInput(tick<20?0.F:tick<40?-1.F:0.F,tick<20?1.F:0.F,false);
        if(tick==10)physics.RequestPlayerSprint();
        Need(physics.Advance(PhysicsWorld::fixed_step),"actual physics tick");
        auto frame=NativeActorFrameInputs::CaptureForMultiActorCpu(m,physics);
        Need(frame&&frame->Size()==4&&!frame->Find("unknown"),"complete immutable physical snapshot");
        for(std::size_t i=0;i<m.ActorIds().size();++i){
            const auto& id=m.ActorIds()[i];const auto* f=frame->Find(id);Need(f,"exact owner");
            if(previous)Need(Same(*previous->Find(id),prior.at(id)),"prior frame immutable after physics");
            if(id=="primary"){
                const auto p=physics.ReadPlayerPresentation(id);
                Need(p&&Same(*f,NativeActorFrameInput{p->feet,p->motion,false,0,p->sprint_applied,p->sprint_sequence,p->turn_drive}),"primary physical authority");
                saw_sprint|=f->sprint_applied&&f->sprint_sequence>0;
                saw_turn|=f->turn_drive&&f->turn_drive->pivoting;
            }else{
                const auto r=physics.ReadNavigator(id);
                Need(r&&Same(*f,NativeActorFrameInput{r->feet,r->motion,r->arrived,r->detours,false,0,{}}),"route physical authority, no player control leaked");
            }
            prior[id]=*f;
            auto* state=m.Find(id);
            // Deliberate independent hold schedule; this tests ownership,
            // not a new production scheduler or hitstop policy.
            if(tick<i*3)continue;
            const auto held=m.Find(m.ActorIds()[(i+1)%4])->clip_seconds;
            state->clip_seconds+=float(dt);state->facial_seconds+=dt;
            Need(state->motion.SampleLoop(state->clip_seconds)&&
                state->spring_clock.Advance(dt,[&](float){++steps[i];return true;}),"actual Ozz and fixed clock");
            if(state->exposure.PublishThisFrame(dt)){
                ++publishes[i];state->display_pose.assign(state->motion.WorldPose().begin(),state->motion.WorldPose().end());
            }
            Need(m.Find(m.ActorIds()[(i+1)%4])->clip_seconds==held,"independent clock mutation");
        }
        previous=std::move(frame);
    }
    for(std::size_t i=0;i<4;++i){
        const auto* state=m.Find(m.ActorIds()[i]);
        const auto expected=static_cast<unsigned>(std::floor((double(60-i*3)-1.)*dt*state->exposure.ActiveRate()+1e-6))+1U;
        Need(steps[i]==60-i*3&&publishes[i]==expected&&!state->display_pose.empty()&&
            std::abs(state->facial_seconds-(60-i*3)*dt)<1e-6,"independent held clocks and exact actual publications");
        if(i)Need(state->motion.WorldPose()[0]!=m.Find(m.ActorIds()[i-1])->motion.WorldPose()[0],"actual sampled poses differ");
    }
    Need(saw_sprint&&saw_turn,"nontrivial primary sprint/turn with no routed leakage");
    const auto untouched=m.Find("beta")->display_pose;
    m.Find("alpha")->display_pose.clear();m.Find("alpha")->spring_clock.Reset();
    Need(m.Find("beta")->display_pose==untouched,"published pose isolation");
}
void ExtraRoute()
{
    auto p=Composition(false);
    p.additional_actors[0].binding.character_binds_player=false;
    NativeActorMotionRegistry m;Need(m.InitializeForMultiActorCpu(&p),"static actor registry");
    auto room=Floor();NavigationMesh mesh;PhysicsWorld physics;
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&physics.ConfigureNavigatorCapacity(2)&&
        physics.AddPlayer(room,{0,.05F,8}),"static scene physical setup");
    auto frame=NativeActorFrameInputs::CaptureForMultiActorCpu(m,physics);
    Need(frame&&frame->Size()==1&&!frame->Find("alpha")&&!frame->Find("beta")&&!frame->Find("gamma"),"static actor gets no fake physical row");
    Need(physics.AddNavigator("unknown",room,mesh,{-3,.05F,0},{3,.05F,0})&&
        !NativeActorFrameInputs::CaptureForMultiActorCpu(m,physics),"unclaimed physics route refuses entire frame");
}
void CameraOnlyPrimary()
{
    auto p=Composition(false);p.character_binds_player=false;
    NativeActorMotionRegistry m;
    Need(m.InitializeForMultiActorCpu(&p),"static primary explicit CPU registry");
    const auto room=Floor();PhysicsWorld physics;
    Need(physics.ConfigureNavigatorCapacity(2)&&physics.AddPlayer(room,{0,.05F,8})&&
        physics.ReadPlayerPresentation("primary").has_value(),"actual camera-only physical player");
    const auto frame=NativeActorFrameInputs::CaptureForMultiActorCpu(m,physics);
    Need(frame&&frame->Size()==0&&!frame->Find("primary")&&!frame->Find("alpha")&&!frame->Find("beta")&&!frame->Find("gamma"),
        "static primary and camera-only player cannot synthesize actor physical row");
}
void PhysicalFixture(const char* path)
{
    // Exact existing legacy fixed-support physical source fixture. This
    // isolated solver test uses deliberately synthetic feet per index rather
    // than the ActualFrames Jolt routes; no combined route+cloth or final
    // presented geometry acceptance is inferred.
    std::string error;
    auto loaded=LoadNativeProject(path,error);
    Need(loaded&&loaded->character&&loaded->character_locomotion&&loaded->character_walk_support&&
        !(*loaded->character_walk_support)[0].contact_pivot&&!(*loaded->character_walk_support)[1].contact_pivot&&
        loaded->character->garment_contacts.size()==1&&loaded->character->garment_contacts[0].jolt_cloth&&
        !loaded->character->garment_contacts[0].jolt_follow_presented_pose&&
        !loaded->character->garment_contacts[0].under_layer&&loaded->additional_actors.empty(),
        "actual existing signed legacy fixed-support physical Project (not reviewed fullrun)");
    // In-memory composition only; no new signed descriptor or asset data.
    NativeProject p=*loaded;
    for(auto id:{"gamma","alpha","beta"}){
        NativeActorInstance a;a.id=id;
        a.binding=static_cast<const NativeActorBinding&>(*loaded);
        a.binding.character_binds_player=false;a.binding.character_route_goal=V{3,0,3};
        a.support_sole_material="Fate_BaseBody_Neutral";
        p.additional_actors.push_back(std::move(a));
    }
    NativeActorMotionRegistry m;
    PhysicsWorld physics; // Jolt registration outlives all garment solvers
    {
        auto bad=p;
        auto beta=std::ranges::find(bad.additional_actors,std::string("beta"),&NativeActorInstance::id);
        Need(beta!=bad.additional_actors.end(),"beta actual clone");
        beta->support_sole_material="missing_independent_sole_material";
        NativeActorMotionRegistry owner;NativeActorSimulationRegistry isolated(physics);
        Need(owner.InitializeForMultiActorCpu(&bad)&&isolated.Initialize(&bad,owner)&&
            isolated.BindRoutedSupport("alpha")&&!isolated.BindRoutedSupport("beta")&&!isolated.RoutedSupport("beta")&&
            isolated.BindRoutedSupport("gamma"),"per-ID support selector cannot silently borrow other actor");
    }
    NativeActorSimulationRegistry sim(physics);
    Need(m.InitializeForMultiActorCpu(&p)&&sim.Initialize(&p,m)&&sim.Size()==4,"four actual signed-asset solver owners");
    std::map<std::string,std::unique_ptr<NativeRoutedSupportPresentation>> independent_support;
    for(const auto& id:m.ActorIds()){
        auto* state=m.Find(id);
        const auto* binding=m.Binding(id);
        Need(state->motion.InitializeLocomotion(*binding->character,*binding->character_locomotion)&&
            sim.BindCloth(id,0,state->motion.WorldPose())&&sim.Cloth(id),"actual Ozz and Jolt garment");
        auto* cloth=sim.Cloth(id);
        Need(!sim.BindCloth(id,0,state->motion.WorldPose())&&sim.Cloth(id)==cloth,"live solver cannot be replaced");
        if(id!="primary"){
            auto direct=std::make_unique<NativeRoutedSupportPresentation>();
            Need(sim.BindRoutedSupport(id)&&sim.RoutedSupport(id)&&
                direct->Bind(*binding->character,*binding->character_walk_support,m.AdditionalBinding(id)->support_sole_material)&&
                !sim.BindRoutedSupport(id),"actual signed routed support independent owner");
            independent_support.emplace(id,std::move(direct));
        }
    }
    Need(!sim.RoutedSupport("primary")&&!sim.RoutedSupport("absent")&&!sim.Cloth("absent"),"no implicit solver owner");
    for(std::size_t i=0;i<m.ActorIds().size();++i)for(std::size_t j=0;j<i;++j){
        Need(sim.Cloth(m.ActorIds()[i])!=sim.Cloth(m.ActorIds()[j]),"live cloth allocations distinct");
        if(m.ActorIds()[i]!="primary"&&m.ActorIds()[j]!="primary")
            Need(sim.RoutedSupport(m.ActorIds()[i])!=sim.RoutedSupport(m.ActorIds()[j]),"live support allocations distinct");
    }
    constexpr float dt=1.F/60.F;
    std::array<unsigned,4> advances{};
    for(unsigned tick=0;tick<24;++tick)for(std::size_t i=0;i<m.ActorIds().size();++i){
        if(tick%(i+1)!=0)continue;
        const auto& id=m.ActorIds()[i];
        auto* state=m.Find(id);auto* cloth=sim.Cloth(id);
        // Capture all other visible cloth/support, not just their pointer.
        std::map<std::string,std::pair<std::uint64_t,std::vector<V>>> held;
        std::map<std::string,std::vector<CharacterMatrix>> held_support;
        for(const auto& other:m.ActorIds())if(other!=id){
            held.emplace(other,std::pair{std::uint64_t(sim.Cloth(other)->Steps()),std::vector<V>(sim.Cloth(other)->DisplayMesh().begin(),sim.Cloth(other)->DisplayMesh().end())});
            if(auto* support=sim.RoutedSupport(other))held_support.emplace(other,std::vector<CharacterMatrix>(support->Pose().begin(),support->Pose().end()));
        }
        ++advances[i];
        const float speed=1.F+float(i)*.2F;
        Need(state->motion.AdvanceLocomotion(dt,speed,true,false),"independent actual locomotion sample");
        V feet{float(i)*3.F+advances[i]*dt*speed,p.player_spawn?(*p.player_spawn)[1]:0.F,0.F};
        const bool publish=state->exposure.PublishThisFrame(dt);
        Need(cloth->Advance(state->motion.WorldPose(),{feet,0.F},dt,p.scene_wind_acceleration.value_or(V{})),"actual independent cloth step");
        if(auto* support=sim.RoutedSupport(id)){
            auto* direct=independent_support.at(id).get();
            Need(support->Advance(state->motion.WorldPose(),state->motion.WalkPoseSample(),feet,0.F,dt,true,publish)&&
                direct->Advance(state->motion.WorldPose(),state->motion.WalkPoseSample(),feet,0.F,dt,true,publish)&&
                std::ranges::equal(support->Pose(),direct->Pose())&&support->Changed()==direct->Changed(),"actual support equals direct owner");
        }
        for(const auto& [other,prior]:held)
            Need(sim.Cloth(other)->Steps()==prior.first&&std::ranges::equal(sim.Cloth(other)->DisplayMesh(),prior.second),"one solver cannot advance other cloth snapshot");
        for(const auto& [other,prior]:held_support)
            Need(std::ranges::equal(sim.RoutedSupport(other)->Pose(),prior),"one solver cannot mutate other support pose");
    }
    for(std::size_t i=0;i<4;++i)
        Need(sim.Cloth(m.ActorIds()[i])->Steps()==2*advances[i]&&!sim.Cloth(m.ActorIds()[i])->DisplayMesh().empty(),"actual independent 120Hz cloth steps");
    std::cout<<"Existing signed legacy fixed-support physical source cloned only in memory: four actual Jolt cloth solvers, three actual routed support solvers, independent schedules/synthetic feet/snapshots PASS; no combined route/cloth or final presentation claim\n";
}
}
int main(int argc,char** argv)
{
    try{
        if(argc==2){PhysicalFixture(argv[1]);return 0;}
        Need(argc==1,"expected optional signed Project path");
        InvalidOwnership();ActualFrames();ExtraRoute();CameraOnlyPrimary();
    }
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    std::cout<<"Four bounded CPU actors: sealed borrowed binding IDs, actual Ozz sampling/independent clocks, three actual Jolt/Recast routes and immutable physical snapshots PASS\n";
    return 0;
}
