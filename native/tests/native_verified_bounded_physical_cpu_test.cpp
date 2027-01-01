#include "native_verified_physical_cpu_session.h"
#include "native_reviewed_inspection_binding.h"
#include <Jolt/Core/Factory.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

namespace {
using Session=NativeVerifiedPhysicalCpuSession;
using Owner=std::shared_ptr<const NativeVerifiedPhysicalScene>;
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using V=std::array<float,3>;
using Json=nlohmann::json;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
float Travel(const V& a,const V& b){return std::hypot(a[0]-b[0],a[2]-b[2]);}
struct Metric {V first{},last{};unsigned grounded{},moving{},published{},support{};float max_cloth{};bool arrived{};float speed{};};
void Exercise(const Owner& owner,const Owner& other,unsigned count)
{
 std::string error;using B=NativeReviewedInspectionBinding;
 Need(owner&&owner->Profile()==NativeVerifiedPhysicalScene::OwnerProfile::BoundedCpu&&!owner->RenderAdmissionAllowed(),"explicit immutable bounded CPU owner, no renderer admission");
 const auto audit=Json::parse(owner->AuditReceipt());
 Need(audit.at("profile")=="humanoid-routed-physical-cpu-bounded"&&audit.at("actors").size()==count&&
      audit.at("dependency_sha256").is_object()&&audit.at("closure_verified")==true&&audit.at("production_admitted")==false&&
      audit.at("render_capability_status")=="blocked_unsupported"&&std::ranges::any_of(audit.at("render_blockers"),[](const Json& row){return row.is_string()&&row.get_ref<const std::string&>()=="bounded physical CPU-only owner has no reviewed renderer admission";}),
      "actual exact bounded source closure and audited actor inventory");
 Need(!Session::Open(owner,error)&&!Session::OpenBasicDoor(owner,error)&&!Session::OpenInteractiveBasicDoor(owner,error)&&!JPH::Factory::sInstance,"old trio session openers refuse new source even at count3");
 auto session=Session::OpenBoundedDoorless(owner,error);if(!session)throw std::runtime_error(error);
 const auto initial=session->InitialWorldTable();Need(initial&&initial->doors.empty()&&initial->triggers.empty()&&!session->LastCompleteScene(),"actual doorless Rust initial table, no fake tick");
 std::map<std::string,Metric> metrics;
 std::vector<std::string> ids;for(auto it=audit.at("actors").begin();it!=audit.at("actors").end();++it)ids.push_back(it.key());
 Need(ids.size()==count&&std::ranges::find(ids,std::string("primary"))!=ids.end(),"actual signed actor ID set");
 const auto dt=PhysicsWorld::fixed_step;
 Scene first,prior;B::Ptr inspection;B::Prepared prepared,first_prepared;std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> first_inputs;
 std::vector<std::shared_ptr<const std::vector<V>>> retained_raw;
 std::vector<std::vector<V>> retained_values;
 std::vector<std::vector<CharacterMatrix>> retained_pose;
 for(unsigned tick=1;tick<=96;++tick){
  const float x=tick>=6&&tick<=61?-1.F:0.F;
  // Actual fixed route and independently keyed held/live CPU owners.
  auto update=session->Advance(dt,x,0,false,error);if(!update.ok)throw std::runtime_error(error);
  const auto scene=session->LastCompleteScene();const auto inputs=session->LastCompleteSnapshot();
  Need(update.completed.size()==1&&update.completed[0].scene==scene&&scene&&scene->tick==tick&&scene->verified_owner==owner&&
       !scene->technical_owner&&!scene->interactive_basic_door&&!scene->player_door&&scene->world&&*scene->world==*initial&&
       scene->actors&&inputs&&inputs->physical==scene->actors&&scene->actors->tick==tick&&
       inputs->inputs.Size()==count&&scene->actors->actors.size()==count&&scene->actors->owners->actors.size()==count&&
       (!prior||scene->actors->owners==prior->actors->owners),"complete exact actual variable actor/physics/world ownership");
  if(tick==1){
   first=scene;first_inputs=inputs;
   Need(!B::Bind(scene,B::Policy::GradeOnly1xNoShadows,error),"bounded profile refused by reviewed trio renderer, even count3");
   inspection=B::Bind(scene,B::Policy::BoundedCpuGradeOnly1xNoShadows,error);
   auto slots=ids;std::erase(slots,std::string("primary"));slots.insert(slots.begin(),"primary");
   Need(inspection&&inspection->BoundPolicy()==B::Policy::BoundedCpuGradeOnly1xNoShadows&&inspection->Bound()==scene&&
        inspection->BoundedSlotIds()==slots&&!inspection->UsesExactSignedProfile(),"actual distinct bounded immutable active slot and grade binding");
   const auto& omitted=inspection->Omitted();const auto& source=owner->SelectedFidelity();
   Need(omitted.selected_id==source.id&&omitted.preset_sha256==source.signed_preset_sha256&&omitted.ramp_sha256==source.signed_ramp_sha256&&
        omitted.runtime_supersample==source.runtime_supersample&&omitted.msaa==(source.viewport_samples!=1)&&omitted.static_shadows&&omitted.actor_cast,
        "actual original source identity and explicit unsigned 1x/no-shadow omissions");
   first_prepared=inspection->Prepare(scene,NativeOwnedGradeSelection::Base,{},nullptr,error);
   Need(first_prepared&&first_prepared->Scene()==scene&&first_prepared->Doors().empty()&&
      first_prepared->Grade()->Source()->Technical1xNoShadowCompatible()&&first_prepared->Grade()->Source()->Profile().id=="reviewed-bounded-inspection-grade-only",
      "actual bounded 1x unsigned grade only, no Door or shadow");prepared=first_prepared;
   const auto* factory=JPH::Factory::sInstance;
   Need(factory&&!Session::OpenBoundedDoorless(other,error)&&error.find("process-global Jolt owner")!=std::string::npos&&factory==JPH::Factory::sInstance,"actual second Jolt owner refused before mutation");
  }
  for(unsigned i=0;i<count;++i){
   const auto& id=ids[i];const auto* a=scene->actors->Find(id);const auto* f=inputs->inputs.Find(id);const auto& seal=scene->actors->owners->actors[i];
   Need(a&&f&&seal.id==id&&seal.asset&&seal.locomotion&&seal.runtime_sha256=="b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4"&&
       seal.material_sha256=="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f"&&
       a->raw_cloth&&a->raw_cloth->size()==seal.garment_vertex_count&&a->pose.size()==seal.asset->bind_world.size()&&a->cloth_driver_pose&&a->face&&
       a->live_cloth_steps==tick*2&&a->cloth_steps_at_exposure==a->exposure_tick*2&&a->exposure_tick<=tick,"actual immutable signed per-ID rig/motion/cloth pipeline");
   const auto& m=a->live_cloth_step;
   Need(m.pin_error<.002F&&m.max_edge_strain<.5F&&a->live_mapped_strain<.5F&&m.min_capsule_clearance>-.04F&&m.max_displacement<.5F,"actual old raw cloth bounds per owner");
   auto expected=f->feet;if(id=="primary")expected[1]-=.02F;
   Need(a->receipt.origin==expected&&a->receipt.speed==std::hypot(f->motion.world_x,f->motion.world_z),"actual per-ID physical sample and visual model offset");
   auto& stats=metrics[id];if(tick==1){stats.first=f->feet;retained_raw.push_back(a->raw_cloth);retained_values.push_back(*a->raw_cloth);retained_pose.push_back(a->pose);}
   stats.last=f->feet;stats.arrived=f->arrived;stats.speed=a->receipt.speed;
   stats.grounded+=f->motion.grounded;stats.moving+=a->receipt.speed>.16F;stats.published+=a->receipt.published;stats.support+=a->receipt.support_changed;
   stats.max_cloth=std::max(stats.max_cloth,m.max_displacement);
   if(a->receipt.published)Need(a->exposure_tick==tick,"actual current exposure tick");
   else{
    Need(bool(prior),"held requires previous actual frame");
    const auto* old=prior->actors->Find(id);
    Need(old&&old->exposure_tick==a->exposure_tick&&old->raw_cloth==a->raw_cloth&&old->cloth_driver_pose==a->cloth_driver_pose&&old->face==a->face&&
        old->mapped_strain_at_exposure==a->mapped_strain_at_exposure,"actual held immutable payload");
   }
   for(const auto& other_row:scene->actors->actors)if(other_row.receipt.id!=id)
    Need(other_row.raw_cloth!=a->raw_cloth&&other_row.cloth_driver_pose!=a->cloth_driver_pose&&other_row.face!=a->face,"independent actual actor payloads, no dummy/shared display row");
  }
  Need(!inputs->inputs.Find("absent")&&!scene->actors->Find("absent"),"no synthesized unknown physical/pose row");
  if(tick>1){auto next=inspection->Prepare(scene,NativeOwnedGradeSelection::Base,{},prepared,error);Need(next&&next->Scene()==scene,"actual later bounded source/actor epoch");prepared=std::move(next);}
  prior=scene;
 }
 for(unsigned i=0;i<count;++i){
  const auto& id=ids[i];const auto& m=metrics.at(id);const auto& row=audit.at("actors").at(id).at("placement");
  Need(m.grounded>80&&m.moving>30&&m.published==20&&m.support>0&&m.max_cloth>.015F&&Travel(m.first,m.last)>1.F,"actual grounded movement/held exposure/support/dynamic cloth per signed ID");
  if(id=="primary"){
   const auto start=row.at("world_spawn_meters").get<V>();
   Need(Travel(m.first,start)<.1F&&m.last[0]<m.first[0]-1.F&&m.speed<.08F,"actual signed player spawn/direction/stop");
  }else{
   const auto start=row.at("start_meters").get<V>(),goal=row.at("goal_meters").get<V>();
   Need(Travel(m.first,start)<.15F&&Travel(m.last,goal)<.1F&&m.arrived&&m.speed<.05F,"actual signed route endpoint and arrival");
  }
  Need(first->actors->Find(id)->raw_cloth==retained_raw[i]&&*retained_raw[i]==retained_values[i]&&first->actors->Find(id)->pose==retained_pose[i]&&
       first_inputs->inputs.Find(id)->feet==m.first,"actual retained first frame immutable across 96 ticks");
  std::cout<<"BoundedSignedActor count="<<count<<",id="<<id<<",travel="<<Travel(m.first,m.last)<<",grounded="<<m.grounded
           <<",moving="<<m.moving<<",published="<<m.published<<",support="<<m.support<<",max_cloth="<<m.max_cloth<<'\n';
 }
 const auto last=prior;
 Need(first_prepared->Scene()==first&&!inspection->Prepare(first,NativeOwnedGradeSelection::Base,{},prepared,error),"retained first and stale bounded preparation refusal");
 Need(session->Advance(dt,0,0,true,error).completed.empty()&&session->LastCompleteScene()==last,"actual paused no phantom row");
 session.reset();Need(!JPH::Factory::sInstance,"bounded actual teardown");
 session=Session::OpenBoundedDoorless(owner,error);if(!session)throw std::runtime_error(error);
 const auto fresh=session->Advance(dt,0,0,false,error);
 Need(fresh.ok&&fresh.completed.size()==1&&fresh.completed[0].scene->verified_owner==first->verified_owner&&
      fresh.completed[0].scene->actors->owners!=first->actors->owners&&fresh.completed[0].scene->actors->actors.size()==count,
      "same exact source reopened new independent actor session epoch");
 Need(!inspection->Prepare(fresh.completed[0].scene,NativeOwnedGradeSelection::Base,{},prepared,error),"same bounded source reopened foreign actor epoch refused");
 session.reset();Need(!JPH::Factory::sInstance,"actual reopened teardown");
}
}
int main(int argc,char** argv){
 try{
  Need(argc==4,"bounded reviewed fixture and exact SHA and mode required");std::string error;const std::string_view mode=argv[3];
  const auto owner=OpenReviewedBoundedPhysicalSceneV2(argv[1],argv[2],error);
  if(mode=="--old-trio"){
   Need(!owner&&error.find("bounded CPU owner requires")!=std::string::npos,"bounded opener rejects old exact trio profile");
   const auto trio=OpenReviewedPhysicalSceneV2(argv[1],argv[2],error);Need(trio&&!Session::OpenBoundedDoorless(trio,error)&&!JPH::Factory::sInstance,"old trio immutable owner cannot enter bounded session");
   auto legacy=Session::Open(trio,error);if(!legacy)throw std::runtime_error(error);
   const auto tick=legacy->Advance(PhysicsWorld::fixed_step,0,0,false,error);
   Need(tick.ok&&tick.completed.size()==1&&!NativeReviewedInspectionBinding::Bind(tick.completed[0].scene,NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xNoShadows,error)&&
        !NativeReviewedInspectionBinding::Bind(tick.completed[0].scene,NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xWorldAndActorShadows,error),"actual old signed trio cannot bind bounded policy");
   return 0;
  }
  if(mode=="--reject-old-cardinality"){
   Need(!owner&&!OpenReviewedPhysicalSceneV2(argv[1],argv[2],error)&&error.find("exactly two routed peers")!=std::string::npos&&!JPH::Factory::sInstance,
        "old exact trio profile remains exact cardinality");
   return 0;
  }
  if(mode.starts_with("--reject")&&mode!="--reject-overlap"){
   const std::map<std::string_view,std::string_view> expected{{"--reject-count","zero to three routed peers"},
     {"--reject-id","invalid or duplicate actor ID"},{"--reject-placement","routed starts/goals must be distinct"},
     {"--reject-sha","reviewed Project digest mismatch"},{"--reject-dependency","dependency digest mismatch"},{"--reject-unconsumed","closure contains unconsumed dependencies"},
     {"--reject-door","requires doorless Recipe"}};
   Need(expected.contains(mode)&&!owner&&error.find(expected.at(mode))!=std::string::npos&&!JPH::Factory::sInstance,
        "specific exact bounded descriptor/closure refused before Jolt ownership");
   std::cout<<"BoundedSignedReject "<<error<<'\n';return 0;
  }
  if(!owner)throw std::runtime_error(error);
  Need(!OpenReviewedPhysicalSceneV2(argv[1],argv[2],error)&&error.find("physical scene owner requires")!=std::string::npos,"old exact trio opener rejects bounded profile");
  if(mode=="--reject-overlap"){
   Need(!Session::OpenBoundedDoorless(owner,error)&&error.find("actual signed route initialization failed")!=std::string::npos&&!JPH::Factory::sInstance,"actual overlapping signed route refused by Jolt admission");
   return 0;
  }
  const auto count=static_cast<unsigned>(std::stoul(std::string(mode)));Need(count>=1&&count<=4,"expected actor count");
  const auto other=OpenReviewedBoundedPhysicalSceneV2(argv[1],argv[2],error);
  Need(other&&other!=owner&&other->AuditReceipt()==owner->AuditReceipt(),"fresh exact same SHA distinct immutable source owners");
  Exercise(owner,other,count);
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
