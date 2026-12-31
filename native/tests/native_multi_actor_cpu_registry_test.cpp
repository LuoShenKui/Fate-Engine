#include "native_actor_frame_inputs.h"
#include "native_actor_cpu_frame_coordinator.h"
#include "native_actor_simulation_registry.h"
#include "scene_geometry.h"
#include "navigation_mesh.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <map>
#include <limits>
#include <numbers>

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
void PhysicsPublicationToken()
{
    const auto room=Floor();PhysicsWorld physics;
    Need(physics.AddPlayer(room,{0,.05F,0})&&!physics.CompletedPresentationTick(),"initial physical token absent");
    Need(!physics.AdvanceWithPlayerTickAction(PhysicsWorld::fixed_step,[](const auto&,unsigned){return false;})&&
        physics.SimulationTick()==1&&!physics.CompletedPresentationTick(),"failed actual callback consumes physics tick but cannot publish");
    Need(physics.Advance(0.)&&!physics.CompletedPresentationTick()&&physics.SimulationTick()==1,
        "zero tick cannot rehabilitate rejected physical tick");
    Need(physics.Advance(PhysicsWorld::fixed_step)&&physics.CompletedPresentationTick()==std::optional<std::uint64_t>{2},
        "next completed successful physical tick has exact token");
    auto restored=physics.CapturePlayerCheckpoint(0.F);
    const auto old_feet=physics.PlayerFeet();restored.feet[0]+=1.F;
    physics.ApplyPlayerCheckpoint(restored);
    Need(physics.PlayerFeet()!=old_feet&&physics.SimulationTick()==2&&!physics.CompletedPresentationTick(),
        "actual checkpoint changes actor input and invalidates unconsumed tick");
    Need(physics.Advance(0.)&&!physics.CompletedPresentationTick()&&physics.SimulationTick()==2,
        "zero-step cannot rehabilitate replaced physical input");
    Need(physics.Advance(PhysicsWorld::fixed_step)&&physics.CompletedPresentationTick()==std::optional<std::uint64_t>{3},
        "only a new real tick can publish (coordinator cannot skip invalidated tick 2)");
    Need(physics.ConfigurePlayerTurnDrive({540.F,90.F,15.F},0.F)&&!physics.CompletedPresentationTick(),
        "direct turn sample configuration invalidates current actor token");
    Need(physics.Advance(PhysicsWorld::fixed_step)&&physics.CompletedPresentationTick()==std::optional<std::uint64_t>{4},
        "new tick after turn setup");
    physics.ResetPlayerTurnDrive(1.F);
    Need(!physics.CompletedPresentationTick()&&physics.SimulationTick()==4,
        "direct turn sample reset invalidates actor token");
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
void ComposedPhysicalFixture(const char* path)
{
    // A CPU integration gate on the exact legacy signed single-actor source.
    // The added actors exist only in the immutable in-memory diagnostic;
    // no new signed Project, production session or renderer admission.
    std::string error;auto loaded=LoadNativeProject(path,error);
    Need(loaded&&loaded->character&&loaded->character_binds_player&&loaded->player_spawn&&
        loaded->character_locomotion&&loaded->character_walk_support&&loaded->character_facial_presentation&&loaded->character_pose_hz==12&&
        !(*loaded->character_walk_support)[0].contact_pivot&&!(*loaded->character_walk_support)[1].contact_pivot&&
        !loaded->character_pose_hz_by_state&&!loaded->character_turn_drive&&!loaded->character_turn_rate_degrees_per_second&&
        !loaded->character_visual_swing_arc&&loaded->character_art_pose_scale.empty()&&loaded->character_spring_roots.empty()&&
        loaded->character->garment_contacts.size()==1&&loaded->character->garment_contacts[0].jolt_cloth&&
        !loaded->character->garment_contacts[0].jolt_follow_presented_pose&&!loaded->character->garment_contacts[0].under_layer&&
        loaded->additional_actors.empty(),"actual legacy signed physical source profile");
    NativeProject p=*loaded;
    struct AuthoredRoute {const char* id;V start,goal;};
    // Actual original street-road geometry has x [-21,21], z [-2.64,2.64]
    // and top y=-.15. Use separated, explicit routes on that existing floor;
    // actual Recast endpoints must verify (no fallback synthetic floor).
    const std::array<AuthoredRoute,3> routes{{
        {"gamma",{7.F,-.1F,-1.4F},{7.F,-.1F,1.2F}},
        {"alpha",{-8.F,-.1F,-1.4F},{-5.2F,-.1F,-1.4F}},
        {"beta",{-3.F,-.1F,1.4F},{-6.4F,-.1F,1.4F}}}};
    for(const auto& r:routes){
        NativeActorInstance a;a.id=r.id;
        a.binding=static_cast<const NativeActorBinding&>(*loaded);
        a.binding.character_binds_player=false;a.binding.character_position=r.start;a.binding.character_route_goal=r.goal;
        a.support_sole_material="Fate_BaseBody_Neutral";
        p.additional_actors.push_back(std::move(a));
    }
    // Borrowed immutable project/mesh outlive registry, physics and cloth.
    NavigationMesh mesh;PhysicsWorld physics;
    Need(mesh.Bake(p.geometry.CollisionPositions(),p.geometry.CollisionTriangles())&&
        physics.ConfigureNavigatorCapacity(3)&&physics.AddPlayer(p.geometry,*p.player_spawn)&&
        physics.ConfigurePlayerMoveSpeed(p.player_move_speed_mps),"actual signed scene Recast/Jolt");
    for(const auto& r:routes){
        const auto verified=mesh.FindAuthoredRoute(r.start,r.goal);
        Need(!verified.empty()&&physics.AddNavigator(r.id,p.geometry,mesh,r.start,r.goal),"actual signed scene routed capsule");
    }
    NativeActorMotionRegistry motion;NativeActorSimulationRegistry sim(physics);
    Need(motion.InitializeForMultiActorCpu(&p)&&sim.Initialize(&p,motion)&&sim.Size()==4&&physics.NavigatorCount()==3,
        "four actual physical actor owners");
    NativeActorCpuFrameCoordinator coordinator(p,physics,motion,sim);
    Need(coordinator.Initialize(error)&&!coordinator.Poisoned(),"reusable CPU coordinator initialized actual owners");
    Need(!coordinator.Advance(error)&&!coordinator.Poisoned()&&coordinator.PublishedTick()==0&&!coordinator.LastCompleteSnapshot(),
        "before physics tick preflight refuses without poisoning or snapshot");
    std::map<std::string,std::unique_ptr<NativeRoutedSupportPresentation>> direct;
    for(const auto& id:motion.ActorIds())if(id!="primary"){
        const auto* b=motion.Binding(id);
        auto baseline=std::make_unique<NativeRoutedSupportPresentation>();
        Need(baseline->Bind(*b->character,*b->character_walk_support,motion.AdditionalBinding(id)->support_sole_material),"actual independent direct support oracle");
        direct.emplace(id,std::move(baseline));
    }
    Need(!sim.RoutedSupport("primary"),"primary retains specialized fixed support");
    struct Totals {
        V initial{},last{};
        unsigned grounded{},moving{},idle{},arrived_idle{},published{},support_changed{};
        float distance{},max_pin{},max_cage{},max_map{},max_displacement{};
        float min_clearance=std::numeric_limits<float>::infinity();
        bool arrived{};
    };
    std::map<std::string,Totals> totals;
    const auto initial=NativeActorFrameInputs::CaptureForMultiActorCpu(motion,physics);
    Need(initial&&initial->Size()==4,"initial actual frame");
    for(const auto& id:motion.ActorIds()){
        auto& t=totals[id];const auto* f=initial->Find(id);
        Need(f,"actual initial keyed snapshot");t.initial=t.last=f->feet;
    }
    constexpr float dt=1.F/60.F;
    constexpr unsigned frames=96;
    auto last_frame=initial;
    const auto same_face=[](const auto& a,const auto& b){return std::ranges::equal(a,b,[](const auto& x,const auto& y){return x.id==y.id&&x.weight==y.weight;});};
    struct Held {
        std::uint64_t steps;
        double seconds;
        std::vector<V> mesh,shown_cloth;
        std::vector<CharacterMatrix> ordinary,shown,support;
        std::vector<CharacterExpressionAmount> face;
    };
    const auto snapshot=[&](const std::string& id){
        const auto* o=motion.Find(id);const auto* c=sim.Cloth(id);
        Held h{c->Steps(),o->facial_seconds,c->DisplayMesh(),o->display_cloth,
            std::vector<CharacterMatrix>(o->motion.WorldPose().begin(),o->motion.WorldPose().end()),o->display_pose,{},o->display_face};
        if(const auto* support=sim.RoutedSupport(id))h.support.assign(support->Pose().begin(),support->Pose().end());
        return h;
    };
    const auto same_display=[&](const Held& a,const Held& b){
        return a.shown_cloth==b.shown_cloth&&a.shown==b.shown&&same_face(a.face,b.face);
    };
    const auto same_live=[](const Held& a,const Held& b){
        return a.steps==b.steps&&a.seconds==b.seconds&&a.mesh==b.mesh&&a.ordinary==b.ordinary&&a.support==b.support;
    };
    std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> previous_snapshot,first_snapshot,second_snapshot;
    const auto same_step=[](const NativeJoltGarment::StepResult& a,const NativeJoltGarment::StepResult& b){
        const auto tie=[](const auto& s){return std::tie(s.pin_error,s.max_displacement,s.max_edge_strain,s.min_capsule_clearance,
            s.worst_edge_rest,s.worst_edge_error,s.reference_edge_strain,s.worst_a,s.worst_b,s.worst_pins,s.retries,s.iterations_used);};
        return tie(a)==tie(b);
    };
    const auto finite_step=[](const NativeJoltGarment::StepResult& s){return std::ranges::all_of(
        std::array{s.pin_error,s.max_displacement,s.max_edge_strain,s.min_capsule_clearance,s.worst_edge_rest,s.worst_edge_error,s.reference_edge_strain},
        [](float x){return std::isfinite(x);});};
    struct SnapshotWitness {
        Held display;
        std::vector<CharacterMatrix> driver;
        std::vector<NativeActorPhysicalPresentation::OwnedExpression> owned_face;
        std::uint64_t exposure{},exposure_steps{},live_steps{};
        NativeJoltGarment::StepResult exposure_step{},live_step{};
        float exposure_strain{},live_strain{};
    };
    std::map<std::string,SnapshotWitness> first_payload,second_payload,last_payload;
    const auto capture_witness=[&](const auto& saved,const auto& id){
        const auto* row=saved->physical->Find(id);Need(row&&row->cloth_driver_pose&&row->face,"actual snapshot witness");
        return SnapshotWitness{snapshot(id),*row->cloth_driver_pose,*row->face,row->exposure_tick,row->cloth_steps_at_exposure,
            row->live_cloth_steps,row->cloth_step_at_exposure,row->live_cloth_step,row->mapped_strain_at_exposure,row->live_mapped_strain};
    };
    unsigned held_driver_diverged=0,held_pose_changed=0,held_reused=0;
    const auto retained_exact=[&](const auto& saved,const auto& payload){
        Need(bool(saved)&&bool(saved->physical),"retained complete physical snapshot");
        for(const auto& [id,old]:payload){
            const auto* row=saved->physical->Find(id);
            Need(row&&row->pose==old.display.shown&&*row->raw_cloth==old.display.shown_cloth&&
                same_face(*row->face,old.display.face)&&*row->face==old.owned_face&&
                *row->cloth_driver_pose==old.driver&&row->exposure_tick==old.exposure&&row->cloth_steps_at_exposure==old.exposure_steps&&
                row->live_cloth_steps==old.live_steps&&same_step(row->cloth_step_at_exposure,old.exposure_step)&&
                same_step(row->live_cloth_step,old.live_step)&&row->mapped_strain_at_exposure==old.exposure_strain&&row->live_mapped_strain==old.live_strain,
                "retained earlier complete pose/raw cloth/face/driver/exposure metrics unchanged");
        }
    };
    for(unsigned tick=0;tick<frames;++tick){
        physics.SetPlayerInput(tick>=6&&tick<62?-1.F:0.F,0.F,false);
        Need(physics.Advance(PhysicsWorld::fixed_step),"one completed actual Jolt tick");
        std::map<std::string,Held> before,expected;
        for(const auto& id:motion.ActorIds())before.emplace(id,snapshot(id));
        expected=before;
        unsigned observed=0;
        // Read-only observation only: the coordinator owns every real step
        // and schedule. Audit exact cross-owner isolation and unpublished
        // display buffers at each actual intermediate preparation boundary.
        const auto prepared=coordinator.Advance(error,[&](std::string_view id,const auto& actual_motion,const auto& actual_sim){
            Need(&actual_motion==&motion&&&actual_sim==&sim&&id==motion.ActorIds().at(observed++),"actual stable coordinator order");
            Need(coordinator.LastCompleteSnapshot()==previous_snapshot,"no immutable snapshot publication before complete preparation");
            for(const auto& owner:motion.ActorIds()){
                const auto current=snapshot(owner);
                Need(same_display(current,before.at(owner)),"display not committed before all owners succeed");
                if(owner!=id)Need(same_live(current,expected.at(owner)),"coordinator actor cannot mutate another live owner");
                else expected[owner]=current;
            }
        });
        if(!prepared)std::cerr<<error<<"\n";
        Need(prepared&&prepared->tick==tick+1&&prepared->actors.size()==4&&observed==4&&!coordinator.Poisoned()&&
            coordinator.PublishedTick()==tick+1,"one actual complete coordinator frame");
        const auto& frame=prepared->inputs;
        const auto published=prepared->snapshot;Need(published&&published==coordinator.LastCompleteSnapshot()&&published->physical&&
            published->physical->tick==tick+1&&published->physical->actor_snapshot_revision==physics.ActorSnapshotRevision()&&
            published->physical->actors.size()==4&&published->physical->owners&&published->physical->owners->actors.size()==4&&
            published->physical->owners->recipe_sha256==p.recipe_sha256&&published->physical->owners->scene_runtime_sha256==p.scene_runtime_sha256&&
            (!previous_snapshot||published->physical->owners==previous_snapshot->physical->owners)&&!published->physical->Find("absent"),
            "actual sealed complete snapshot and retained cohort identity");
        Need(frame.Size()==4&&!frame.Find("absent")&&published->inputs.Size()==4,"one immutable four-owner frame");
        for(const auto& receipt:prepared->actors){
            const auto& id=receipt.id;const auto* f=frame.Find(id);Need(f,"actual keyed input");
            auto& t=totals.at(id);auto* state=motion.Find(id);auto* cloth=sim.Cloth(id);
            if(id=="primary"){
                const auto row=physics.ReadPlayerPresentation(id);
                Need(row&&Same(*f,NativeActorFrameInput{row->feet,row->motion,false,0,row->sprint_applied,row->sprint_sequence,row->turn_drive}),"primary actual physical authority");
            }else{
                const auto row=physics.ReadNavigator(id);
                Need(row&&Same(*f,NativeActorFrameInput{row->feet,row->motion,row->arrived,row->detours,false,0,{}}),"routed actual physical authority");
                auto* baseline=direct.at(id).get();const auto* support=sim.RoutedSupport(id);
                Need(support&&baseline->Advance(state->motion.WorldPose(),state->motion.WalkPoseSample(),receipt.origin,receipt.yaw,dt,f->motion.grounded,receipt.published)&&
                    std::ranges::equal(support->Pose(),baseline->Pose())&&support->Changed()==baseline->Changed()&&
                    receipt.support_changed==unsigned(support->Changed()),"actual same-ID routed support matches independent direct solve");
            }
            V expected_origin=f->feet;if(id=="primary")for(unsigned a=0;a<3;++a)expected_origin[a]+=p.character_position[a];
            Need(receipt.origin==expected_origin&&receipt.yaw==state->yaw&&receipt.speed==std::hypot(f->motion.world_x,f->motion.world_z),"coordinator consumes actual measured actor input");
            Need(last_frame&&last_frame->Find(id)&&last_frame->Find(id)->feet==t.last,"previous physical frame stays immutable");
            const auto current=snapshot(id);
            Need(same_live(current,expected.at(id)),"display commit cannot alter prepared live simulation");
            const auto* row=published->physical->Find(id);
            const auto* binding=motion.Binding(id);
            const auto oi=std::ranges::find(motion.ActorIds(),id)-motion.ActorIds().begin();
            const auto& owner=published->physical->owners->actors.at(oi);
            Need(row&&owner.id==id&&owner.asset==binding->character&&owner.locomotion==binding->character_locomotion&&
                owner.runtime_sha256==binding->character_runtime_sha256&&owner.material_sha256==binding->character_material_sha256&&
                owner.identity_sha256==binding->character_identity_sha256&&owner.garment_contact==cloth->GarmentIndex()&&
                owner.garment_stream==binding->character->garment_contacts[0].stream&&
                owner.garment_vertex_count==binding->character->vertex_streams[owner.garment_stream].size()&&
                row->receipt.id==receipt.id&&row->receipt.origin==receipt.origin&&row->receipt.yaw==receipt.yaw&&
                row->receipt.speed==receipt.speed&&row->receipt.published==receipt.published&&row->receipt.support_changed==receipt.support_changed&&
                row->pose==state->display_pose&&row->raw_cloth&&*row->raw_cloth==state->display_cloth&&
                row->face&&same_face(*row->face,state->display_face)&&row->cloth_driver_pose&&
                row->live_cloth_steps==cloth->Steps()&&same_step(row->live_cloth_step,cloth->LastStep())&&
                finite_step(row->live_cloth_step)&&finite_step(row->cloth_step_at_exposure)&&
                std::isfinite(row->live_mapped_strain)&&std::isfinite(row->mapped_strain_at_exposure)&&
                row->live_mapped_strain==cloth->MappedStrain()&&published->inputs.Find(id)&&Same(*f,*published->inputs.Find(id)),
                "complete actual identity, measured input and owned display rows");
            for(std::size_t i=0;i<row->face->size();++i)
                Need((*row->face)[i].id.data()!=state->display_face[i].id.data(),"retained expression owns ID string, not borrowed view");
            const auto* prev=previous_snapshot?previous_snapshot->physical->Find(id):nullptr;
            if(receipt.published){
                Need(row->exposure_tick==tick+1&&row->cloth_steps_at_exposure==cloth->Steps()&&
                    std::ranges::equal(*row->cloth_driver_pose,state->motion.WorldPose())&&
                    same_step(row->cloth_step_at_exposure,cloth->LastStep())&&
                    row->mapped_strain_at_exposure==cloth->MappedStrain()&&
                    (!prev||row->raw_cloth!=prev->raw_cloth),"actual new pre-support solver driver and raw exposure generation");
            }else{
                Need(prev&&row->exposure_tick==prev->exposure_tick&&row->cloth_steps_at_exposure==prev->cloth_steps_at_exposure&&
                    row->raw_cloth==prev->raw_cloth&&row->cloth_driver_pose==prev->cloth_driver_pose&&row->face==prev->face&&
                    same_step(row->cloth_step_at_exposure,prev->cloth_step_at_exposure)&&
                    row->mapped_strain_at_exposure==prev->mapped_strain_at_exposure&&row->live_cloth_steps>row->cloth_steps_at_exposure,
                    "held exact raw cloth/face/driver reuse despite ongoing simulation");
                ++held_reused;
                held_driver_diverged+=!std::ranges::equal(*row->cloth_driver_pose,state->motion.WorldPose());
                held_pose_changed+=row->pose!=prev->pose;
            }
            if(receipt.published){
                ++t.published;Need(state->display_cloth==cloth->DisplayMesh(),"actual new cloth exposure");
                const auto face=SampleFacialPresentation(*motion.Binding(id)->character_facial_presentation,before.at(id).seconds);
                Need(same_face(face,state->display_face),"actual same-clock authored facial publication");
            }else Need(state->display_cloth==before.at(id).shown_cloth&&same_face(state->display_face,before.at(id).face),"held cloth/face immutable while simulation advances");
            const auto step=cloth->LastStep();
            Need(cloth->Steps()==2*std::uint64_t(tick+1)&&step.pin_error<.002F&&step.max_edge_strain<.5F&&
                cloth->MappedStrain()<.5F&&step.min_capsule_clearance>-.04F&&step.max_displacement<.5F&&
                !state->display_pose.empty()&&!state->display_cloth.empty(),"existing physical cloth bounds, actual complete exposure");
            t.support_changed+=receipt.support_changed;
            t.max_pin=std::max(t.max_pin,step.pin_error);t.max_cage=std::max(t.max_cage,step.max_edge_strain);
            t.max_map=std::max(t.max_map,cloth->MappedStrain());t.max_displacement=std::max(t.max_displacement,step.max_displacement);
            t.min_clearance=std::min(t.min_clearance,step.min_capsule_clearance);
            t.grounded+=f->motion.grounded;t.moving+=receipt.speed>.16F;
            t.idle+=state->motion.State()==CharacterMotionState::Idle;t.arrived=f->arrived;
            t.arrived_idle+=f->arrived&&state->motion.State()==CharacterMotionState::Idle;
            t.distance+=std::hypot(f->feet[0]-t.last[0],f->feet[2]-t.last[2]);t.last=f->feet;
        }
        for(std::size_t a=0;a<motion.ActorIds().size();++a)for(std::size_t b=0;b<a;++b){
            const auto x=frame.Find(motion.ActorIds()[a])->feet,y=frame.Find(motion.ActorIds()[b])->feet;
            Need(std::hypot(x[0]-y[0],x[2]-y[2])>=.54F,"actual actor capsules never overlap horizontally");
        }
        if(tick==0){
            std::map<std::string,Held> committed;
            for(const auto& id:motion.ActorIds())committed.emplace(id,snapshot(id));
            Need(!coordinator.Advance(error)&&!coordinator.Poisoned()&&coordinator.PublishedTick()==1,"same physics tick replay refused");
            for(const auto& id:motion.ActorIds())Need(same_display(snapshot(id),committed.at(id))&&same_live(snapshot(id),committed.at(id)),"replay no owner mutation");
        }
        if(tick==0||tick==1){
            auto& saved=tick==0?first_snapshot:second_snapshot;
            auto& payload=tick==0?first_payload:second_payload;saved=published;
            for(const auto& id:motion.ActorIds())payload.emplace(id,capture_witness(saved,id));
        }
        retained_exact(first_snapshot,first_payload);
        if(second_snapshot)retained_exact(second_snapshot,second_payload);
        last_frame=frame;previous_snapshot=published;
    }
    Need(first_snapshot!=second_snapshot&&first_snapshot->physical->tick==1&&second_snapshot->physical->tick==2&&
        held_reused>0&&held_driver_diverged>0&&held_pose_changed>0,"two retained immutable generations and actual distinct held/new physical states");
    unsigned arrived=0;
    for(const auto& id:motion.ActorIds()){
        const auto& t=totals.at(id);const auto* s=motion.Find(id);
        Need(t.distance>1.F&&t.moving>25&&t.grounded>80&&t.published==20&&
            std::abs(s->facial_seconds-frames/60.)<1e-5&&t.support_changed>0&&t.max_displacement>.015F,
            "nontrivial actual travel/ground/exposure/support and dynamic cloth");
        if(t.arrived){
            const auto route=std::ranges::find_if(routes,[&](const auto& r){return id==r.id;});
            Need(route!=routes.end()&&std::hypot(t.last[0]-route->goal[0],t.last[2]-route->goal[2])<.1F,
                "arrived actor actual authored endpoint");
            ++arrived;
        }
        std::cout<<"ComposedActor,"<<id<<",initial="<<t.initial[0]<<','<<t.initial[1]<<','<<t.initial[2]
            <<",end="<<t.last[0]<<','<<t.last[1]<<','<<t.last[2]<<",distance="<<t.distance<<",moving="<<t.moving
            <<",idle="<<t.idle<<",ground="<<t.grounded<<",arrived="<<t.arrived<<",arrived_idle="<<t.arrived_idle<<",published="<<t.published
            <<",support="<<t.support_changed<<",cloth="<<sim.Cloth(id)->Steps()<<",pin="<<t.max_pin
            <<",cage="<<t.max_cage<<",mapped="<<t.max_map<<",clearance="<<t.min_clearance
            <<",max_move="<<t.max_displacement<<"\n";
    }
    const bool arrived_idle=std::ranges::any_of(totals,[](const auto& row){return row.second.arrived&&row.second.arrived_idle>0;});
    Need(totals.at("primary").idle>10&&arrived>=2&&arrived_idle,"actual independent stop and route endpoint/idle arrivals");
    // Explicit diagnostic exception after a real owner prepared, not a
    // fabricated solver failure. Prior successful publication stays exact,
    // and partially advanced live solvers cannot be retried.
    std::map<std::string,Held> committed;
    for(const auto& id:motion.ActorIds()){
        committed.emplace(id,snapshot(id));last_payload.emplace(id,capture_witness(previous_snapshot,id));
    }
    Need(physics.Advance(PhysicsWorld::fixed_step),"next actual physical tick for failure semantics");
    unsigned failed_after=0;
    Need(!coordinator.Advance(error,[&](std::string_view,const auto&,const auto&){++failed_after;throw std::runtime_error("intentional diagnostic observation failure");})&&
        failed_after==1&&coordinator.Poisoned()&&coordinator.PublishedTick()==frames&&coordinator.LastCompleteSnapshot()==previous_snapshot,
        "mid-prepare diagnostic exception permanently poisons; prior snapshot remains");
    for(const auto& id:motion.ActorIds())Need(same_display(snapshot(id),committed.at(id)),"prior complete publication retained after partial prepare");
    const auto first=motion.ActorIds().front();
    Need(sim.Cloth(first)->Steps()==committed.at(first).steps+2,"actual first owner advanced before diagnostic failure");
    for(const auto& id:motion.ActorIds())if(id!=first)Need(same_live(snapshot(id),committed.at(id)),"later owners not advanced after failure");
    Need(!coordinator.Advance(error)&&coordinator.Poisoned()&&coordinator.PublishedTick()==frames,"poisoned coordinator refuses retry");
    retained_exact(first_snapshot,first_payload);retained_exact(second_snapshot,second_payload);retained_exact(previous_snapshot,last_payload);
    std::cout<<"Immutable physical snapshots: held_reused="<<held_reused<<" actual_held_driver_diverged="<<held_driver_diverged
        <<", actual_held_pose_changed="<<held_pose_changed<<", retained generations1/2/96 exact, world/door table not included\n";
    std::cout<<"Reusable CPU coordinator: four actual signed-scene Jolt owners advanced through one immutable per-ID frame into Ozz, routed/primary support and independent 120Hz raw cloth; exact replay rejection and partial-prepare poison verified. Final Resolve/Measure surface residual, rendered geometry and art not covered.\n";
}
}
int main(int argc,char** argv)
{
    try{
        if(argc==2){PhysicalFixture(argv[1]);return 0;}
        if(argc==3&&std::string_view(argv[2])=="--composed"){ComposedPhysicalFixture(argv[1]);return 0;}
        Need(argc==1,"expected optional signed Project path");
        InvalidOwnership();ActualFrames();ExtraRoute();CameraOnlyPrimary();PhysicsPublicationToken();
    }
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    std::cout<<"Four bounded CPU actors: sealed borrowed binding IDs, actual Ozz sampling/independent clocks, three actual Jolt/Recast routes and immutable physical snapshots PASS\n";
    return 0;
}
