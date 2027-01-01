#include "native_verified_physical_cpu_session.h"
#include "native_reviewed_inspection_binding.h"
#include "navigation_mesh.h"
#include <Jolt/Core/Factory.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using Session=NativeVerifiedPhysicalCpuSession;
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using I=NativeActorCpuScheduler::DoorIntent;
using O=NativeActorCpuScheduler::DoorOutcome;
using Event=NativeActorCpuScheduler::PlayerDoorOutcome;
using V=std::array<float,3>;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
bool Rust(const Event& e,std::string_view name,std::string_view suffix={}){
 const auto& event=e.rust_reply.at("event");const auto payload=event.at("payload").get<std::string>();
 return e.outcome==O::RustReply&&event.at("event").get<std::string>()==name&&(suffix.empty()||payload.ends_with(suffix));
}
struct Run {
 Session& session;std::uint64_t tick{},seq{};std::shared_ptr<const NativeVerifiedPhysicalScene> owner;
 std::shared_ptr<const NativeActorPhysicalPresentation::OwnerSet> actor_epoch;
 Scene scene;
 std::string error;
 NativeActorCpuScheduler::UpdateResult Step(double dt,float x=0,float z=0,bool paused=false){
  auto r=session.Advance(dt,x,z,paused,error);if(!r.ok)throw std::runtime_error(error);
  for(const auto& e:r.completed){
   Need(e.tick==++tick&&e.scene&&e.scene->tick==tick&&e.scene->verified_owner==owner&&!e.scene->technical_owner&&
    e.scene->interactive_basic_door&&e.scene->actors&&e.scene->actors->tick==tick&&e.scene->world&&e.scene->world->doors.size()==2&&
    e.scene->world->rust_version==1&&e.scene->world->triggers.empty()&&e.edges.empty()&&e.actions.empty(),"actual same-epoch interactive full actor/world frame");
   Need(bool(e.player_door)==bool(e.scene->player_door),"exact current-tick outcome presence");
   if(e.player_door){
    const auto& actual=*e.player_door;const auto& sealed=*e.scene->player_door;
    Need(sealed.tick==e.tick&&sealed.sequence==actual.sequence&&sealed.id==actual.id&&sealed.door==actual.door&&
     sealed.intent==actual.intent&&sealed.outcome==actual.outcome&&sealed.distance_m==actual.distance_m&&
     (actual.outcome==O::RustReply?sealed.rust_reply_json==std::optional<std::string>{actual.rust_reply.dump()}:!sealed.rust_reply_json),
     "exact sealed actual current-tick Rust or host-only outcome");
   }
   if(!actor_epoch)actor_epoch=e.scene->actors->owners;
   Need(actor_epoch==e.scene->actors->owners,"immutable actor epoch");
   for(const auto& a:e.scene->actors->actors){
    Need(a.live_cloth_steps==2*tick&&a.raw_cloth&&a.cloth_driver_pose&&a.face&&a.live_cloth_step.pin_error<.002F&&
     a.live_cloth_step.max_edge_strain<.5F&&a.live_mapped_strain<.5F&&a.live_cloth_step.min_capsule_clearance>-.04F&&
     a.live_cloth_step.max_displacement<.5F,"actual each actor measured 120Hz cloth and raw physical bounds");
    if(scene&&!a.receipt.published){
     const auto* b=scene->actors->Find(a.receipt.id);
     Need(b&&a.exposure_tick==b->exposure_tick&&a.raw_cloth==b->raw_cloth&&a.face==b->face&&a.cloth_driver_pose==b->cloth_driver_pose,
      "actual held exposure remains same payload during Door operations");
    }
   }
   Need(e.scene->world->doors[0].id=="interactive-door"&&e.scene->world->doors[1].id=="remote-door"&&
    !e.scene->world->doors[1].locked&&!e.scene->world->doors[1].open,"independent signed remote Door remains locked=false closed");
   scene=e.scene;
  }
  Need(session.LastCompleteScene()==scene&&session.BasicDoorCollidersMatch(),"actual current published Rust/Jolt body poses");
  return r;
 }
 V Feet()const{return session.LastCompleteSnapshot()->inputs.Find("primary")->feet;}
 void Queue(std::string_view id,I intent){Need(session.QueuePlayerDoor(scene,++seq,id,intent,error),"explicit current scene-bound request");}
 Event Command(std::string_view id,I intent){
  Queue(id,intent);const auto before=scene;const auto dt=PhysicsWorld::fixed_step;
  Need(Step(dt*.5).completed.empty()&&scene==before,"fractional request remains pending");
  Need(Step(999.,0,0,true).completed.empty()&&scene==before,"paused request remains pending");
  auto r=Step(dt*.5);Need(r.completed.size()==1&&r.completed[0].player_door&&r.completed[0].player_door->sequence==seq&&
   r.completed[0].player_door->id==id&&r.completed[0].player_door->intent==intent,"one actual request receipt on fixed tick");
  return *r.completed[0].player_door;
 }
};
void ActualCandidatePeer(const NativeVerifiedPhysicalScene& owner){
 // Independent actual Jolt CharacterVirtual shape/COM query for a peer.
 // This is not a signed interaction or simulated feet injection.
 NavigationMesh mesh;PhysicsWorld physics;
 Need(mesh.Bake(owner.Geometry().CollisionPositions(),owner.Geometry().CollisionTriangles())&&
  physics.ConfigureNavigatorCapacity(2)&&physics.AddPlayer(owner.Geometry(),{2.65F,-.1F,0})&&
  physics.AddNavigator("alpha",owner.Geometry(),mesh,{-4,-.1F,1.4F},{-6.8F,-.1F,1.4F})&&
  physics.AddNavigator("beta",owner.Geometry(),mesh,{-8,-.1F,-1.4F},{-10.8F,-.1F,-1.4F}),"actual private scene independent capsules");
 const auto peer=physics.ReadNavigator("alpha");Need(peer.has_value(),"actual measured peer");
 const auto feet=peer->feet;
 Need(physics.DoorPoseClearOfActors({{feet[0],feet[1]+1.F,feet[2]},0.F})==false&&
  physics.DoorPoseClearOfActors({{feet[0],feet[1]+1.F,feet[2]},std::numbers::pi_v<float>*.5F})==false&&
  physics.DoorPoseClearOfActors({{0.F,feet[1]+1.F,10.F},0.F})==true,"actual peer blocks either candidate orientation and clear control");
 Need(!physics.DoorCount(),"readonly actual shape dispatch did not create collider");
}
}
int main(int argc,char** argv){
 try{
  Need(argc==3||(argc==4&&std::string_view(argv[3])=="--reject-overlap"),"actual reviewed interactive fixture and SHA required");std::string error;
  auto owner=OpenReviewedPhysicalSceneV2(argv[1],argv[2],error);if(!owner)throw std::runtime_error(error);
  if(argc==4){
   auto denied=Session::OpenInteractiveBasicDoor(owner,error);
   Need(!denied&&error.find("initial Door overlaps")!=std::string::npos&&JPH::Factory::sInstance==nullptr,
    "actual reviewed initial actor overlap refused and private Jolt teardown");
   std::cout<<"Actual initial reviewed Door/actor overlap refused\n";return 0;
  }
  auto session=Session::OpenInteractiveBasicDoor(owner,error);if(!session)throw std::runtime_error(error);
  const auto initial=session->InitialWorldTable();
  Need(initial&&initial->doors.size()==2&&initial->doors[0].locked&&!initial->doors[0].open&&
   initial->doors[0].hinge==V{1.9F,-.15F,1.2F}&&!initial->doors[1].locked&&!initial->doors[1].open&&session->BasicDoorCollidersMatch(),"actual authored initial signed locks and colliders");
  const auto original=*initial;
  Need(!session->QueuePlayerDoor({},1,"interactive-door",I::Interact,error),"tick-zero queue denied");
  Run run{*session,0,0,owner};const auto dt=PhysicsWorld::fixed_step;run.Step(dt);
  const auto first=run.scene;
  Need(!NativeReviewedInspectionBinding::Bind(first,NativeReviewedInspectionBinding::Policy::GradeOnly1xNoShadows,error),
    "static reviewed renderer refuses even initially closed interactive frame");
  using B=NativeReviewedInspectionBinding;using C=NativeOwnedGradeSelection;
  auto binding=B::Bind(first,B::Policy::InteractiveBasicDoorGradeOnly1xNoShadows,error);
  Need(binding&&binding->BoundPolicy()==B::Policy::InteractiveBasicDoorGradeOnly1xNoShadows,"explicit interactive diagnostic only");
  auto prepared=binding->Prepare(first,C::Base,{},nullptr,error);
  Need(prepared&&prepared->Doors()[0].center==first->world->doors[0].center&&!first->player_door,"initial current verified closed pose");
  Need(!session->QueuePlayerDoor(first,1,"unknown",I::Interact,error)&&
   !session->QueuePlayerDoor(first,1,"interactive-door",static_cast<I>(99),error),"unknown Door/intent preflight");
  const auto denied=run.Command("interactive-door",I::Interact);
  Need(Rust(denied,"OnDenied","reason=locked")&&run.scene->world->doors[0].locked,"actual Rust locked precedence");
  Need(!session->QueuePlayerDoor(first,run.seq+1,"interactive-door",I::Interact,error),"stale scene refusal");
  Need(!session->QueuePlayerDoor(run.scene,run.seq,"interactive-door",I::Interact,error),"duplicate sequence refusal");
  const auto remote=run.Command("remote-door",I::Interact);
  Need(remote.distance_m>1.5F&&Rust(remote,"OnDenied","reason=out_of_trigger"),"actual Rust unlocked range denied");
  const auto remote_lock=run.Command("remote-door",I::SetLocked);
  Need(remote_lock.outcome==O::OutOfRange&&remote_lock.rust_reply.is_null(),"actual measured host out-of-range lock refusal");
  const auto same=run.Command("interactive-door",I::SetLocked);
  Need(same.outcome==O::AlreadyInState&&same.rust_reply.is_null(),"explicit same state no Rust toggle");
  const auto unlocked=run.Command("interactive-door",I::SetUnlocked);
  Need(unlocked.distance_m<=1.5F&&Rust(unlocked,"OnStateChanged","key=locked,value=false")&&!run.scene->world->doors[0].locked,"actual measured Rust unlock");
  // Walk into closed panel: measure real blocked feet, not a Door-only ray.
  const auto start=run.Feet();
  for(unsigned i=0;i<48;++i)run.Step(dt,0,1);
  const auto blocked=run.Feet();
  Need(blocked[2]>start[2]+.25F&&blocked[2]<.95F,"actual closed collider stopped player");
  const auto prior=run.scene;
  run.Queue("interactive-door",I::Interact);
  Need(!session->QueuePlayerDoor(prior,run.seq+1,"interactive-door",I::Interact,error),"one pending explicit edge only");
  auto batch=run.Step(100.,0,1);
  Need(batch.completed.size()==4&&batch.completed[0].player_door&&Rust(*batch.completed[0].player_door,"OnUsed","state=Open"),"actual first tick opens");
  for(unsigned i=1;i<4;++i)Need(!batch.completed[i].player_door,"held no repeat on catch-up");
  Need(run.Feet()[2]>blocked[2]+.04F&&run.scene->world->doors[0].open,"actual refreshed capsule moves next substeps");
  const auto opened=batch.completed[0].scene;
  Need(opened->player_door&&opened->player_door->tick==opened->tick&&!run.scene->player_door,
   "actual action tick retained, skipped later scene has no phantom event");
  auto open_prepared=binding->Prepare(opened,C::Base,{},prepared,error);
  auto skipped=binding->Prepare(run.scene,C::Base,{},prepared,error);
  Need(open_prepared&&skipped&&open_prepared->Doors()[0].center==opened->world->doors[0].center&&
   open_prepared->Doors()[0].yaw==opened->world->doors[0].yaw&&skipped->Doors()[0].center==open_prepared->Doors()[0].center&&
   skipped->Scene()->player_door==nullptr&&!binding->Prepare(first,C::Base,{},skipped,error),"actual dynamic canonical pose and skip/stale gate");
  // Not legal to lock an open Door even in measured player range.
  const auto open_lock=run.Command("interactive-door",I::SetLocked);
  Need(open_lock.outcome==O::RequiresClosed&&open_lock.rust_reply.is_null()&&run.scene->world->doors[0].open,"host refusal avoids Rust locked+open invalid state");
  for(unsigned i=0;i<60&&run.Feet()[2]<1.16F;++i)run.Step(dt,0,1);
  Need(run.Feet()[2]>=1.16F&&run.Feet()[2]<1.3F,"actual player inside candidate closed slab");
  const auto blocked_close=run.Command("interactive-door",I::Interact);
  Need(blocked_close.outcome==O::BlockedByActor&&blocked_close.rust_reply.is_null()&&run.scene->world->doors[0].open,"actual Jolt narrowphase forbids closing onto capsule");
  for(unsigned i=0;i<60&&run.Feet()[2]>.5F;++i)run.Step(dt,0,-1);
  Need(run.Feet()[2]<=.5F,"actual player clear of closed slab");
  const auto close=run.Command("interactive-door",I::Interact);
  Need(Rust(close,"OnUsed","state=Closed")&&!run.scene->world->doors[0].open,"actual Rust closes and same Jolt collider");
  const auto relock=run.Command("interactive-door",I::SetLocked);
  Need(Rust(relock,"OnStateChanged","key=locked,value=true")&&*run.scene->world==original,"actual Rust restores authored closed lock and independent other Door unchanged");
  Need(*initial==original&&*first->world==original&&first->interactive_basic_door,"retained actual initial snapshot immutable");
  auto closed_prepared=binding->Prepare(run.scene,C::Base,{},skipped,error);
  Need(closed_prepared&&closed_prepared->Doors()[0].center==first->world->doors[0].center&&
   open_prepared->Scene()==opened&&opened->world->doors[0].open&&opened->player_door,
   "actual later closed pose and retained earlier immutable open evidence");
  const auto last=run.scene;session.reset();Need(JPH::Factory::sInstance==nullptr,"actual Jolt teardown");
  ActualCandidatePeer(*owner);Need(JPH::Factory::sInstance==nullptr,"peer candidate probe teardown");
  session=Session::OpenInteractiveBasicDoor(owner,error);if(!session)throw std::runtime_error(error);
  auto fresh=session->Advance(dt,0,0,false,error);Need(fresh.ok&&fresh.completed.size()==1&&*fresh.completed[0].scene->world==original&&
   fresh.completed[0].scene->actors->owners!=last->actors->owners&&!session->QueuePlayerDoor(last,1,"interactive-door",I::Interact,error),"same owner cold new epoch rejects foreign stale frame");
  Need(!binding->Prepare(fresh.completed[0].scene,C::Base,{},closed_prepared,error),"same verified owner reopened new actor epoch refused");
  session.reset();
  std::cout<<"Actual interactive Door: locked/range/closed lock, first fixed open+next movement, actual blocked close, close/relock, peer candidate, cold epoch; no renderer or injected rollback proof\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
