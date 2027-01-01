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
using Frames=std::vector<std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot>>;
bool SameStep(const NativeJoltGarment::StepResult& a,const NativeJoltGarment::StepResult& b){
 return a.pin_error==b.pin_error&&a.max_displacement==b.max_displacement&&a.max_edge_strain==b.max_edge_strain&&
 a.min_capsule_clearance==b.min_capsule_clearance&&a.worst_edge_rest==b.worst_edge_rest&&a.worst_edge_error==b.worst_edge_error&&
 a.reference_edge_strain==b.reference_edge_strain&&a.worst_a==b.worst_a&&a.worst_b==b.worst_b&&a.worst_pins==b.worst_pins&&a.retries==b.retries&&a.iterations_used==b.iterations_used;
}
bool SameVertex(const SkinVertex& a,const SkinVertex& b){
 return a.position==b.position&&a.joints==b.joints&&a.weights==b.weights&&a.normal==b.normal&&a.uv0==b.uv0&&
 a.outline_vertex_alpha==b.outline_vertex_alpha&&a.shadow_bias==b.shadow_bias;
}
void TaggedAsset(const SkinnedCharacter& a,const SkinnedCharacter& old,std::string_view id)
{
 Need(a.node_names==old.node_names&&a.node_parents==old.node_parents&&a.bind_local==old.bind_local&&a.bind_world==old.bind_world&&
      a.faces_negative_z==old.faces_negative_z&&a.skins.size()==old.skins.size()&&a.skins.size()==1&&a.skins[0].size()==38&&
      a.morph_delta_streams==old.morph_delta_streams&&a.materials.size()==old.materials.size()+8&&a.primitives.size()==old.primitives.size()+9,
      "actual same decoded 38-joint rig/primitive prefix with appended tagged streams");
 for(unsigned i=0;i<a.skins[0].size();++i)Need(a.skins[0][i].node==old.skins[0][i].node&&a.skins[0][i].inverse_bind==old.skins[0][i].inverse_bind,
      "actual exact original skin palette and inverse binds");
 for(unsigned i=0;i<old.vertex_streams.size();++i)Need(std::ranges::equal(a.vertex_streams[i],old.vertex_streams[i],SameVertex),"actual all original decoded vertex streams exact");
 for(unsigned i=0;i<old.primitives.size();++i){const auto& p=a.primitives[i];const auto& q=old.primitives[i];
  Need(p.node==q.node&&p.skin==q.skin&&p.material==q.material&&p.vertex_stream==q.vertex_stream&&p.indices==q.indices&&
       p.mesh==q.mesh&&p.morph_targets.size()==q.morph_targets.size()&&p.camera_morphs.empty(),"actual unchanged original indexed primitive ownership");
 }
 Need(a.garment_contacts.size()==1&&old.garment_contacts.size()==1&&a.garment_contacts[0].stream==old.garment_contacts[0].stream&&
      a.garment_contacts[0].body_indices==old.garment_contacts[0].body_indices&&a.garment_contacts[0].garment_indices==old.garment_contacts[0].garment_indices,
      "actual unchanged signed physical stream/collision triangles");
 const auto hi=std::ranges::find(a.node_names,std::string("Fate_Head"));Need(hi!=a.node_names.end(),"actual head name");
 const auto head=static_cast<std::size_t>(hi-a.node_names.begin());
 unsigned bangs=0,reveal=0,ranked=0;std::set<std::uint32_t> streams;std::set<int> ranks;
 for(unsigned i=old.primitives.size();i<a.primitives.size();++i){const auto& p=a.primitives[i];
  Need(p.node<a.node_names.size()&&a.node_names[p.node]=="Fate_UpperLid_R"&&p.skin==0&&p.material&&*p.material>=old.materials.size()&&
       p.vertex_stream>=old.vertex_streams.size()&&p.vertex_stream<a.vertex_streams.size()&&streams.insert(p.vertex_stream).second&&
       !p.indices.empty()&&p.indices.size()%3==0&&p.camera_morphs.empty()&&p.morph_targets.empty(),"actual independent indexed head marker geometry, no camera morph");
  const auto& m=a.materials[*p.material];const auto& vertices=a.vertex_streams[p.vertex_stream];
  for(auto index:p.indices){Need(index<vertices.size(),"actual marker index");const auto& v=vertices[index];
   Need(v.uv0&&v.normal&&v.weights==std::array<float,4>{1,0,0,0}&&std::ranges::all_of(v.joints,[&](auto j){return j<a.skins[0].size()&&a.skins[0][j].node==head;}),
        "actual valid exact head palette weights and UV");
   const auto skinned=SkinPosition(v,a.skins[0],a.bind_world);Need(skinned.has_value(),"actual bind skin marker");
   for(unsigned k=0;k<3;++k)Need(std::abs((*skinned)[k]-v.position[k])<1e-5F,"actual model-rest head bind mapping");
  }
  if(m.face_layer==FaceLayerRole::BangsOccluder){Need(CanUseCharacterFaceLayerRole(m,m.face_layer),"actual signed masked bangs eligibility");++bangs;}
  if(m.face_layer==FaceLayerRole::RevealLine){Need(CanUseCharacterFaceLayerRole(m,m.face_layer),"actual signed blend reveal eligibility");++reveal;}
  if(m.eye_overlay_stack){
   Need(m.eye_overlay_stack->group=="Eye.L"&&m.alpha==CharacterMaterial::Alpha::Blend&&m.base_texture.has_value(),"actual signed overlay stack");
   const bool flip=id=="alpha"||id=="gamma";
   Need((m.name=="Overlay.Red"&&m.eye_overlay_stack->rank==int(flip))||
        (m.name=="Overlay.Green"&&m.eye_overlay_stack->rank==int(!flip)),"actual independently authored alternating rank");
   ranks.insert(m.eye_overlay_stack->rank);++ranked;
  }
 }
 Need(bangs==1&&reveal==1&&ranked==2&&ranks==std::set<int>{0,1}&&streams.size()==9,"every actual source tag owns legal positive primitives");
}
void SamePhysical(const NativeActorPhysicalPresentation::ActorPresentation& a,const NativeActorPhysicalPresentation::ActorPresentation& b,
 const NativeActorFrameInput& f,const NativeActorFrameInput& g)
{
 Need(a.receipt.id==b.receipt.id&&a.receipt.origin==b.receipt.origin&&a.receipt.yaw==b.receipt.yaw&&a.receipt.speed==b.receipt.speed&&
      a.receipt.published==b.receipt.published&&a.receipt.support_changed==b.receipt.support_changed&&a.exposure_tick==b.exposure_tick&&
      a.cloth_steps_at_exposure==b.cloth_steps_at_exposure&&a.live_cloth_steps==b.live_cloth_steps&&a.pose==b.pose&&
      *a.raw_cloth==*b.raw_cloth&&*a.cloth_driver_pose==*b.cloth_driver_pose&&*a.face==*b.face&&
      SameStep(a.live_cloth_step,b.live_cloth_step)&&SameStep(a.cloth_step_at_exposure,b.cloth_step_at_exposure)&&
      a.live_mapped_strain==b.live_mapped_strain&&a.mapped_strain_at_exposure==b.mapped_strain_at_exposure&&
      f.feet==g.feet&&f.motion.world_x==g.motion.world_x&&f.motion.world_z==g.motion.world_z&&f.motion.grounded==g.motion.grounded&&
      f.arrived==g.arrived&&f.detours==g.detours&&f.sprint_applied==g.sprint_applied&&f.sprint_sequence==g.sprint_sequence&&
      !f.turn_drive&&!g.turn_drive,"actual tagged vs untagged every fixed tick exact Jolt input, Ozz/support/face and cloth");
}

void Exercise(const Owner& owner,const Owner& other,unsigned count,Frames* record=nullptr,const Frames* reference=nullptr)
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
  if(record)record->push_back(inputs);
  if(reference)Need(reference->size()==96&&(*reference)[tick-1]->physical->tick==tick,"actual independent untagged reference frame");
  if(tick==1){
   first=scene;first_inputs=inputs;
   Need(!B::Bind(scene,B::Policy::GradeOnly1xNoShadows,error),"bounded profile refused by reviewed trio renderer, even count3");
   if(reference){
    Need(!B::Bind(scene,B::Policy::BoundedCpuGradeOnly1xNoShadows,error)&&
         !B::Bind(scene,B::Policy::BoundedCpuGradeOnly1xWorldAndActorShadows,error),"actual tagged source refuses existing untagged renderer grades");
    inspection=B::Bind(scene,B::Policy::BoundedCpuTaggedGradeOnly1xNoShadows,error);
    Need(inspection&&inspection->Bound()==scene&&inspection->BoundedSlotIds().size()==count&&!inspection->UsesExactSignedProfile(),
         "actual tagged physical immutable binding, no signed render alias");
    const auto& omitted=inspection->Omitted();const auto& source=owner->SelectedFidelity();
    Need(omitted.selected_id==source.id&&omitted.preset_sha256==source.signed_preset_sha256&&
         omitted.ramp_sha256==source.signed_ramp_sha256&&omitted.runtime_supersample==source.runtime_supersample&&
         omitted.msaa==(source.viewport_samples!=1)&&omitted.static_shadows&&omitted.actor_cast,
         "actual tagged grade explicitly retains source identity, omits only recorded nonexecuted features");
    first_prepared=inspection->Prepare(scene,NativeOwnedGradeSelection::Base,{},nullptr,error);
    Need(first_prepared&&first_prepared->Scene()==scene&&first_prepared->Grade()->Source()->Technical1xNoShadowCompatible()&&
         !inspection->Prepare(scene,NativeOwnedGradeSelection::Paired,"sunny",nullptr,error),"actual tagged Base only and no shadows");prepared=first_prepared;
   }else{
   Need(!B::Bind(scene,B::Policy::BoundedCpuTaggedGradeOnly1xNoShadows,error),"actual untagged owner refuses tagged grade");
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
   }
   const auto* factory=JPH::Factory::sInstance;
   Need(factory&&!Session::OpenBoundedDoorless(other,error)&&error.find("process-global Jolt owner")!=std::string::npos&&factory==JPH::Factory::sInstance,"actual second Jolt owner refused before mutation");
  }
  for(unsigned i=0;i<count;++i){
   const auto& id=ids[i];const auto* a=scene->actors->Find(id);const auto* f=inputs->inputs.Find(id);const auto& seal=scene->actors->owners->actors[i];
   Need(a&&f&&seal.id==id&&seal.asset&&seal.locomotion&&
       seal.runtime_sha256==audit.at("actors").at(id).at("glb_sha256").get_ref<const std::string&>()&&
       seal.material_sha256==audit.at("actors").at(id).at("material_sha256").get_ref<const std::string&>()&&
       (reference||(seal.runtime_sha256=="b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4"&&
       seal.material_sha256=="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f"))&&
       a->raw_cloth&&a->raw_cloth->size()==seal.garment_vertex_count&&a->pose.size()==seal.asset->bind_world.size()&&a->cloth_driver_pose&&a->face&&
       a->live_cloth_steps==tick*2&&a->cloth_steps_at_exposure==a->exposure_tick*2&&a->exposure_tick<=tick,"actual immutable signed per-ID rig/motion/cloth pipeline");
   if(reference){
    const auto& original=*(*reference)[tick-1];const auto* b=original.physical->Find(id);const auto* g=original.inputs.Find(id);
    const auto& original_seal=original.physical->owners->actors[i];
    Need(b&&g&&original_seal.id==id&&original_seal.asset&&seal.asset!=original_seal.asset&&
         seal.runtime_sha256!=original_seal.runtime_sha256&&seal.material_sha256!=original_seal.material_sha256,"actual derived distinct asset and same stable physical role");
    if(tick==1)TaggedAsset(*seal.asset,*original_seal.asset,id);
    SamePhysical(*a,*b,*f,*g);
   }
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
  Need(argc==4||(argc==7&&std::string_view(argv[4])=="--tagged"),"bounded reviewed fixture and exact SHA and mode required");std::string error;const std::string_view mode=argv[3];
  const auto owner=OpenReviewedBoundedPhysicalSceneV2(argv[1],argv[2],error);
  if(mode=="--old-trio"){
   Need(!owner&&error.find("bounded CPU owner requires")!=std::string::npos,"bounded opener rejects old exact trio profile");
   const auto trio=OpenReviewedPhysicalSceneV2(argv[1],argv[2],error);Need(trio&&!Session::OpenBoundedDoorless(trio,error)&&!JPH::Factory::sInstance,"old trio immutable owner cannot enter bounded session");
   auto legacy=Session::Open(trio,error);if(!legacy)throw std::runtime_error(error);
   const auto tick=legacy->Advance(PhysicsWorld::fixed_step,0,0,false,error);
   Need(tick.ok&&tick.completed.size()==1&&!NativeReviewedInspectionBinding::Bind(tick.completed[0].scene,NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xNoShadows,error)&&
        !NativeReviewedInspectionBinding::Bind(tick.completed[0].scene,NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xWorldAndActorShadows,error)&&
        !NativeReviewedInspectionBinding::Bind(tick.completed[0].scene,NativeReviewedInspectionBinding::Policy::BoundedCpuTaggedGradeOnly1xNoShadows,error),"actual old signed trio cannot bind bounded policy");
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
  if(argc==7){
   auto baseline=OpenReviewedBoundedPhysicalSceneV2(argv[5],argv[6],error);
   auto baseline_other=OpenReviewedBoundedPhysicalSceneV2(argv[5],argv[6],error);
   Need(baseline&&baseline_other&&baseline!=baseline_other&&baseline->RenderAdmissionAllowed()==false,"actual original immutable baseline closure");
   const auto old_audit=Json::parse(baseline->AuditReceipt()),tagged_audit=Json::parse(owner->AuditReceipt());
   for(const auto* k:{"scene_sha256","recipe_sha256","geometry_counts","static_instances","bricks","fidelity","selected_fidelity"})
    Need(old_audit.at(k)==tagged_audit.at(k),"actual exact unchanged signed scene/Fidelity");
   std::set<std::string> tagged_assets;
   for(auto it=old_audit.at("actors").begin();it!=old_audit.at("actors").end();++it){
    auto old_row=it.value(),new_row=tagged_audit.at("actors").at(it.key());
    for(const auto* key:{"manifest_sha256","glb_sha256","material_sha256"}){
     Need(old_row.at(key)!=new_row.at(key),"actual distinct derived SHA per source role");
     if(std::string_view(key)=="glb_sha256")tagged_assets.insert(new_row.at(key).get<std::string>());
     old_row.erase(key);new_row.erase(key);
    }
    Need(old_row==new_row,"actual exact preserved signed motion/support/garment/placement/Recast receipt");
   }
   Need(tagged_assets.size()==count,"actual distinct reviewed derived marker asset per actor");
   Frames reference;reference.reserve(96);Exercise(baseline,baseline_other,count,&reference);
   Exercise(owner,other,count,nullptr,&reference);
   std::cout<<"BoundedTaggedPhysical count="<<count<<",ticks=96,exact_role_ticks="<<count*96<<" | source tags and real CPU only; no rendering or art admission\n";
  }else Exercise(owner,other,count);
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
