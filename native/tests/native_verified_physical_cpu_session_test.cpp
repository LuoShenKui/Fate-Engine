#include "native_verified_physical_cpu_session.h"
#include <Jolt/Core/Factory.h>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>

namespace {
using V=std::array<float,3>;
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using Owner=std::shared_ptr<const NativeVerifiedPhysicalScene>;
using Snapshot=std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot>;
using Session=NativeVerifiedPhysicalCpuSession;
using Actor=NativeActorPhysicalPresentation::ActorPresentation;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
float Travel(V a,V b){return std::hypot(a[0]-b[0],a[2]-b[2]);}
bool Step(const NativeJoltGarment::StepResult& a,const NativeJoltGarment::StepResult& b){
 return a.pin_error==b.pin_error&&a.max_displacement==b.max_displacement&&a.max_edge_strain==b.max_edge_strain&&
 a.min_capsule_clearance==b.min_capsule_clearance&&a.worst_edge_rest==b.worst_edge_rest&&a.worst_edge_error==b.worst_edge_error&&
 a.reference_edge_strain==b.reference_edge_strain&&a.worst_a==b.worst_a&&a.worst_b==b.worst_b&&a.worst_pins==b.worst_pins&&
 a.retries==b.retries&&a.iterations_used==b.iterations_used;
}
// Deep witness, not aliases to the immutable publication being checked.
struct Row {
 V feet{},origin{}; float yaw{},speed{};bool arrived{},grounded{},published{};
 unsigned supports{};std::uint64_t exposure{},steps{},held_steps{};
 std::vector<CharacterMatrix> pose,driver;std::vector<V> cloth;
 std::vector<NativeActorPhysicalPresentation::OwnedExpression> face;
 NativeJoltGarment::StepResult live{},held{};float live_strain{},held_strain{};
};
Row Read(const Actor& r,const NativeActorFrameInput& i){
 return {i.feet,r.receipt.origin,r.receipt.yaw,r.receipt.speed,i.arrived,i.motion.grounded,r.receipt.published,
 r.receipt.support_changed,r.exposure_tick,r.live_cloth_steps,r.cloth_steps_at_exposure,r.pose,*r.cloth_driver_pose,
 *r.raw_cloth,*r.face,r.live_cloth_step,r.cloth_step_at_exposure,r.live_mapped_strain,r.mapped_strain_at_exposure};
}
bool Same(const Row& a,const Row& b){
 return a.feet==b.feet&&a.origin==b.origin&&a.yaw==b.yaw&&a.speed==b.speed&&a.arrived==b.arrived&&a.grounded==b.grounded&&
 a.published==b.published&&a.supports==b.supports&&a.exposure==b.exposure&&a.steps==b.steps&&a.held_steps==b.held_steps&&
 a.pose==b.pose&&a.driver==b.driver&&a.cloth==b.cloth&&a.face==b.face&&Step(a.live,b.live)&&Step(a.held,b.held)&&
 a.live_strain==b.live_strain&&a.held_strain==b.held_strain;
}
constexpr const char* ids[]{"alpha","beta","primary"};
struct Run {
 Scene first,last; Snapshot first_inputs,last_inputs;
 std::map<std::string,Row> initial,final;
};
void Retained(const Run& r){
 for(const auto* id:ids)Need(Same(Read(*r.first->actors->Find(id),*r.first_inputs->inputs.Find(id)),r.initial.at(id))&&
  Same(Read(*r.last->actors->Find(id),*r.last_inputs->inputs.Find(id)),r.final.at(id)),"retained actual complete rows unchanged");
}
Run Exercise(Session& s,const Owner& owner,const Owner& other,bool split,bool basic_door){
 std::string error;const auto dt=PhysicsWorld::fixed_step;const auto initial=s.InitialWorldTable();
 Need(initial&&initial->rust_version==1&&initial->doors.size()==(basic_door?1U:0U)&&initial->triggers.empty()&&
  !initial->recipe_id.empty()&&!s.LastCompleteScene()&&!s.LastCompleteSnapshot(),"actual signed world, no fabricated tick zero");
 if(basic_door){
  const auto& row=initial->doors.front();
  const V hinge{4.5F,-.15F,2.4F};const auto pose=PoseFromDoorHinge(hinge,false);
  Need(row.recipe_index==0&&row.door_index==0&&row.id=="diagnostic-door"&&row.hinge==hinge&&row.center==pose.center&&row.yaw==pose.yaw&&
   row.enabled&&row.locked&&!row.open&&row.has_collision&&row.has_trigger&&s.BasicDoorCollidersMatch(),"exact reviewed authored locked initial state and actual Jolt transform");
 }else Need(!s.BasicDoorCollidersMatch(),"doorless has no Door witness");
 const auto world=*initial;Need(!owner->RenderAdmissionAllowed(),"selected Fidelity still blocked");
 Need(!s.Advance(std::numeric_limits<double>::quiet_NaN(),0,0,false,error).ok&&
  !s.Advance(dt,2,0,false,error).ok&&!s.Poisoned()&&!s.LastCompleteScene()&&s.FractionalTickDebt()==0.,"invalid no mutation");
 Need(s.Advance(dt*.5,0,0,false,error).ok&&s.FractionalTickDebt()==.5&&!s.LastCompleteScene(),"fractional only");
 Need(s.Advance(100.,1,0,true,error).ok&&s.FractionalTickDebt()==.5&&!s.LastCompleteScene(),"paused frozen");
 Run run;Scene prior;
 std::map<std::string,unsigned> published,grounded,moving,supports;std::map<std::string,float> maximum;
 for(unsigned tick=1;tick<=96;++tick){
  const float x=tick>=6&&tick<=61?-1.F:0.F;
  if(tick>1&&split){auto half=s.Advance(dt*.5,x,0,false,error);Need(half.ok&&half.completed.empty()&&s.LastCompleteScene()==prior,"half tick no publication");}
  auto result=s.Advance((tick==1||split)?dt*.5:dt,x,0,false,error);
  if(!result.ok)std::cerr<<error<<'\n';
  Need(result.ok&&result.completed.size()==1&&!s.Poisoned(),"actual signed fixed CPU tick");
  const auto& done=result.completed.front();const auto scene=s.LastCompleteScene();const auto inputs=s.LastCompleteSnapshot();
  Need(done.tick==tick&&done.scene==scene&&done.edges.empty()&&done.actions.empty()&&scene&&scene->tick==tick&&
   scene->verified_owner==owner&&!scene->technical_owner&&scene->world&&*scene->world==world&&
   scene->actors&&inputs&&scene->actors==inputs->physical&&scene->actors->tick==tick&&inputs->inputs.Size()==3&&
   scene->actors->actors.size()==3&&scene->actors->owners->actors.size()==3&&
   scene->actors->owners->scene_runtime_sha256==world.scene_runtime_sha256&&scene->actors->owners->recipe_sha256==world.recipe_sha256&&
   (!prior||scene->actors->owners==prior->actors->owners),"complete owner-bound physical/actor/world tick");
  if(tick==2){
   const auto* factory=JPH::Factory::sInstance;Need(factory!=nullptr,"actual live Jolt");
   auto refused=basic_door?Session::OpenBasicDoor(other,error):Session::Open(other,error);Need(!refused&&error.find("process-global Jolt owner")!=std::string::npos&&JPH::Factory::sInstance==factory,
    "second equal-SHA different owner rejected before Jolt mutation");
  }
  if(basic_door)Need(s.BasicDoorCollidersMatch(),"every completed authoritative Rust Door row matches actual Jolt transform");
  unsigned index=0;
  for(const auto* id:ids){
   const auto* r=scene->actors->Find(id);const auto* f=inputs->inputs.Find(id);const auto& seal=scene->actors->owners->actors.at(index++);
   Need(r&&f&&seal.id==id&&seal.asset&&seal.locomotion&&seal.runtime_sha256=="b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4"&&
    seal.material_sha256=="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f"&&seal.garment_vertex_count==9222&&
    r->pose.size()==seal.asset->bind_world.size()&&r->raw_cloth&&r->raw_cloth->size()==seal.garment_vertex_count&&r->cloth_driver_pose&&r->face&&
    r->live_cloth_steps==2*tick&&r->cloth_steps_at_exposure==2*r->exposure_tick&&r->exposure_tick<=tick,
    "exact signed owner/asset and 120Hz held/live raw cloth");
   auto expected=f->feet;if(std::string_view(id)=="primary")expected[1]-=.02F;
   Need(r->receipt.origin==expected&&r->receipt.speed==std::hypot(f->motion.world_x,f->motion.world_z),"measured per-ID local offset and speed");
   const auto& m=r->live_cloth_step;
   Need(m.pin_error<.002F&&m.max_edge_strain<.5F&&r->live_mapped_strain<.5F&&m.min_capsule_clearance>-.04F&&m.max_displacement<.5F,
    "existing raw cloth bounds every actual tick");
   maximum[id]=std::max(maximum[id],m.max_displacement);published[id]+=r->receipt.published;grounded[id]+=f->motion.grounded;
   moving[id]+=r->receipt.speed>.16F;supports[id]+=r->receipt.support_changed;
   if(r->receipt.published)Need(r->exposure_tick==tick,"exposure current tick");
   else{
    Need(bool(prior),"held row requires prior frame");
    const auto* old=prior->actors->Find(id);
    Need(old->exposure_tick==r->exposure_tick&&old->raw_cloth==r->raw_cloth&&old->cloth_driver_pose==r->cloth_driver_pose&&old->face==r->face&&
     Step(old->cloth_step_at_exposure,r->cloth_step_at_exposure)&&old->mapped_strain_at_exposure==r->mapped_strain_at_exposure,"exact held raw publication");
   }
   for(const auto& peer:scene->actors->actors)if(peer.receipt.id!=id)
    Need(peer.raw_cloth!=r->raw_cloth&&peer.cloth_driver_pose!=r->cloth_driver_pose&&peer.face!=r->face,"distinct per-ID payloads");
   if(tick==1)run.initial.emplace(id,Read(*r,*f));
   if(tick==96)run.final.emplace(id,Read(*r,*f));
  }
  if(tick==1){run.first=scene;run.first_inputs=inputs;}
  if(tick==96){run.last=scene;run.last_inputs=inputs;}
  prior=scene;
 }
 Need(s.LastCompleteScene()==run.last&&s.LastCompleteSnapshot()==run.last_inputs&&*initial==world,"complete last and initial world immutable");
 auto zero=s.Advance(0.,1,0,false,error),pause=s.Advance(10.,1,0,true,error);
 Need(zero.ok&&zero.completed.empty()&&pause.ok&&pause.completed.empty()&&
  !s.Advance(dt,0,std::numeric_limits<float>::infinity(),false,error).ok&&s.LastCompleteScene()==run.last,"no phantom frame");
 for(const auto* id:ids){
  const auto& first=run.initial.at(id);const auto& last=run.final.at(id);const auto d=Travel(first.feet,last.feet);
  Need(d>1.F&&grounded[id]>80&&moving[id]>30&&published[id]==20&&supports[id]>0&&maximum[id]>.015F,"actual grounded motion/support/cloth per ID");
  if(std::string_view(id)=="primary")Need(Travel(first.feet,{2.65F,-.1F,0})<.1F&&last.speed<.08F&&last.feet[0]<first.feet[0]-1.F,"signed player spawn/stop");
  else{
   const V start=std::string_view(id)=="alpha"?V{-4,-.1F,1.4F}:V{-8,-.1F,-1.4F};const V goal{start[0]-2.8F,start[1],start[2]};
   Need(Travel(first.feet,start)<.15F&&Travel(last.feet,goal)<.1F&&last.arrived&&last.speed<.05F,"signed route endpoints actual arrival/idle");
  }
  std::cout<<"VerifiedActor,"<<id<<",ticks=96,steps="<<last.steps<<",exposures="<<published[id]<<",travel="<<d<<",grounded="<<grounded[id]
   <<",moving="<<moving[id]<<",supports="<<supports[id]<<",max_cloth="<<maximum[id]<<'\n';
 }
 Retained(run);return run;
}
}
int main(int argc,char** argv){
 try{
  Need(argc==3||(argc==5&&std::string_view(argv[3])=="--basic-door"),"reviewed fixture and SHA required");std::string error;
  const bool basic_door=argc==5;
  if(basic_door)Need(!OpenReviewedPhysicalSceneV2(argv[1],argv[4],error)&&error.find("reviewed Project digest mismatch")!=std::string::npos,
    "stale doorless digest cannot authorize changed Door closure");
  Need(!Session::Open({},error)&&JPH::Factory::sInstance==nullptr,"null owner refused");
  auto a=OpenReviewedPhysicalSceneV2(argv[1],argv[2],error);if(!a)throw std::runtime_error(error);
  auto b=OpenReviewedPhysicalSceneV2(argv[1],argv[2],error);if(!b)throw std::runtime_error(error);
  Need(a!=b&&a->ReviewedProjectSha256()==b->ReviewedProjectSha256()&&a->AuditReceipt()==b->AuditReceipt()&&
    &a->Geometry()!=&b->Geometry(),"fresh same SHA distinct owner");
  Need(!(basic_door?Session::Open(a,error):Session::OpenBasicDoor(a,error))&&JPH::Factory::sInstance==nullptr,
    "cross-profile factory refuses before Jolt mutation");
  const auto open=[&](const Owner& source){return basic_door?Session::OpenBasicDoor(source,error):Session::Open(source,error);};
  auto s=open(a);if(!s)throw std::runtime_error(error);
  auto first=Exercise(*s,a,b,false,basic_door);s.reset();
  Need(JPH::Factory::sInstance==nullptr&&first.first->verified_owner==a&&first.last->verified_owner==a,"destroy Jolt retain exact source");Retained(first);
  // Same retained source owner may be reused, never its old session epoch.
  s=open(a);if(!s)throw std::runtime_error(error);
  Need(!s->LastCompleteScene()&&!s->LastCompleteSnapshot(),"same owner reopen starts empty");
  const auto tick=s->Advance(PhysicsWorld::fixed_step,0,0,false,error);const auto again=s->LastCompleteScene();const auto input=s->LastCompleteSnapshot();
  Need(tick.ok&&tick.completed.size()==1&&again&&input&&again==tick.completed.front().scene&&again->tick==1&&
   again->verified_owner==first.first->verified_owner&&!again->technical_owner&&again->actors==input->physical&&
   again->actors->owners!=first.first->actors->owners,"same verified source, distinct actual actor epoch");
  for(const auto* id:ids)Need(Same(Read(*again->actors->Find(id),*input->inputs.Find(id)),first.initial.at(id))&&
    again->actors->Find(id)->raw_cloth!=first.first->actors->Find(id)->raw_cloth,"same source deterministic first tick but new payload owners");
  if(basic_door)Need(s->BasicDoorCollidersMatch()&&*again->world==*first.first->world,"same reviewed Door owner reopens exact Rust/Jolt initial state");
  s.reset();Need(JPH::Factory::sInstance==nullptr,"same owner reopen releases Jolt");Retained(first);
  s=open(b);if(!s)throw std::runtime_error(error);
  auto second=Exercise(*s,b,a,true,basic_door);s.reset();
  Need(JPH::Factory::sInstance==nullptr&&first.last->actors->owners!=second.last->actors->owners&&
   first.last->verified_owner!=second.last->verified_owner&&*first.last->world==*second.last->world,"different source token and actor epoch, same world");
  for(const auto* id:ids)Need(Same(first.initial.at(id),second.initial.at(id))&&Same(first.final.at(id),second.final.at(id)),"fixed/split actual endpoint equality");
  const std::weak_ptr<const NativeVerifiedPhysicalScene> weak_a=a,weak_b=b;a.reset();b.reset();
  Need(weak_a.lock()==first.first->verified_owner&&weak_b.lock()==second.last->verified_owner,"frames retain exact owner after session/external handles released");
  Retained(first);Retained(second);
  std::cout<<(basic_door?"Verified immutable basic Door CPU session:":"Verified doorless CPU session:")<<" 2 full epochs 96 ticks each, 192 cloth steps per actor, one same-source epoch reopen, retained frames/global Jolt guard; renderer not admitted\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
