#include "native_verified_physical_cpu_session.h"
#include "scene_renderer.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <iostream>
#include <stdexcept>
namespace {
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using Session=NativeVerifiedPhysicalCpuSession;
using B=NativeReviewedInspectionBinding;
using C=NativeOwnedGradeSelection;
using Image=std::vector<SceneRenderer::TrioPixel>;
constexpr unsigned W=768,H=432,RW=W*2,RH=H*2;
const CameraPlacement camera{{0.F,11.5F,-1.7F},{-1.5F,1.F,0.F},true};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct FrameDrain{
 SceneRenderer& renderer;std::uint32_t& frame;bool pending=true;
 ~FrameDrain(){if(pending){const auto f=bgfx::frame();(void)renderer.AcknowledgeOwnedTrioFrame(f,false);frame=f;}}
 void Done(bool adopt){const auto f=bgfx::frame();pending=false;Need(f==frame+1&&renderer.AcknowledgeOwnedTrioFrame(f,adopt),"actual frame acknowledgement");frame=f;}
};
struct CopyTarget{
 bgfx::TextureHandle target=BGFX_INVALID_HANDLE;unsigned w{},h{};
 CopyTarget(unsigned x,unsigned y):w(x),h(y){target=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);Need(bgfx::isValid(target),"actual readback alloc");}
 ~CopyTarget(){bgfx::destroy(target);bgfx::resetView(fate::npr::viewport_resolve);}
 void Queue(bgfx::TextureHandle color){Need(bgfx::isValid(color),"actual copy source");bgfx::blit(fate::npr::viewport_resolve,{.handle=target},{.handle=color});}
 Image Read(SceneRenderer* r,std::uint32_t& frame){
  Image out(std::size_t(w)*h);const auto ready=bgfx::read({.handle=target},out.data());Need(ready!=UINT32_MAX,"actual readback request");
  bool ack=true;
  do{
   const auto f=bgfx::frame();
   if(r){const bool accepted=r->AcknowledgeOwnedTrioFrame(f,false);ack=ack&&f==frame+1&&accepted;}
   frame=f;
  }while(!fate::npr::TrioReadbackFrameReached(frame,ready));
  // Do not release CPU output storage before the backend reaches its actual
  // requested readback frame, even if an idle acknowledgement is rejected.
  Need(ack,"all actual idle readback frames acknowledged");return out;
 }
};
struct Frame{Image raw,logical;B::Prepared prepared;std::optional<std::array<float,6>> fit;std::uint16_t map{};};
Frame Capture(SceneRenderer& renderer,std::uint32_t& frame,const Scene& scene,bool dynamic,std::uint64_t builds,bool rebuilt,bool adopt,
 C channel=C::Base,std::string_view mood={}){
 // Targets outlive the drain on any exception after a queued blit.
 CopyTarget hi(RW,RH),lo(W,H);
 std::string error;FrameDrain drain{renderer,frame};
 if(!renderer.PublishOwnedTrioReviewedInspectionScene(scene,channel,mood,error))throw std::runtime_error(error);
 const auto r=renderer.SubmitOwnedTrioViewport(W,H,error);if(!r)throw std::runtime_error(error);
 Need(r->reviewed_inspection&&r->reviewed_inspection->Scene()==scene&&r->physical&&r->physical->source==scene->actors&&
  r->technical_supersample_active&&r->raster_width==RW&&r->raster_height==RH&&r->technical_static_shadow_active&&
  r->technical_static_shadow_rebuilt==rebuilt&&r->technical_static_shadow_build_count==builds&&!r->technical_actor_cast_active&&
  r->dynamic_world_shadow_active==dynamic&&r->dynamic_world_shadow_door_count==(dynamic?scene->world->doors.size():0)&&
  bool(r->dynamic_world_shadow_fit)==dynamic,"actual authoritative world shadow receipt");
 for(const auto& c:r->physical->garment)Need(c.final_positions&&c.measured_signed_pairs==0&&c.measured_full_body_pairs==0,"actual owned garment");
 for(const auto& p:r->physical->peer_body)Need(p.body_triangles&&p.pairs==0,"actual peer garment");
 const auto raw=renderer.InspectPendingOwnedTrioRaster();Need(raw&&raw->frame==r->frame&&raw->width==RW&&raw->height==RH,"same-frame raw raster");
 hi.Queue(raw->color);lo.Queue(r->color);drain.Done(adopt);
 auto pixels=hi.Read(&renderer,frame),logical=lo.Read(&renderer,frame);
 unsigned max_error=0;
 for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
  const auto k=std::size_t(2*y)*RW+2*x;
  for(unsigned c=0;c<4;++c){const unsigned mean=(unsigned(pixels[k][c])+pixels[k+1][c]+pixels[k+RW][c]+pixels[k+RW+1][c]+2)/4;
   max_error=std::max(max_error,unsigned(std::abs(int(mean)-int(logical[std::size_t(y)*W+x][c]))));}
 }
 Need(max_error<=1,"actual independent raw four-tap mean");
 return {std::move(pixels),std::move(logical),r->reviewed_inspection,r->dynamic_world_shadow_fit,r->technical_static_shadow_depth};
}
Image ReadFront(SceneRenderer& renderer,std::uint32_t& frame){
 const auto r=renderer.CommittedOwnedTrioViewport();Need(bool(r),"actual committed front");
 CopyTarget lo(W,H);FrameDrain d{renderer,frame};lo.Queue(r->color);d.Done(false);return lo.Read(&renderer,frame);
}
std::array<Scene,2> MakeScenes(const char* path,const char* sha){
 std::string error;auto owner=OpenReviewedPhysicalSceneV2(path,sha,error);if(!owner)throw std::runtime_error(error);
 auto session=Session::OpenInteractiveBasicDoor(owner,error);if(!session)throw std::runtime_error(error);
 const auto advance=[&](float z=0.F,double seconds=PhysicsWorld::fixed_step){
  auto r=session->Advance(seconds,0,z,false,error);
  Need(r.ok&&!r.completed.empty()&&session->BasicDoorCollidersMatch(),"actual complete collider tick");return r;
 };
 auto closed=advance().completed.back().scene;
 Need(closed->world->doors.size()==2&&closed->world->doors[0].id=="interactive-door"&&closed->world->doors[0].locked&&!closed->world->doors[0].open,"actual initial reviewed Door");
 using I=NativeActorCpuScheduler::DoorIntent;std::uint64_t seq=0;
 const auto queue=[&](I i){if(!session->QueuePlayerDoor(session->LastCompleteScene(),++seq,"interactive-door",i,error))throw std::runtime_error(error);};
 queue(I::SetUnlocked);advance();
 for(unsigned i=0;i<48;++i)advance(1.F);
 queue(I::Interact);auto batch=advance(1.F,100.);
 Need(batch.completed.size()==4&&batch.completed.front().scene->world->doors[0].open,"actual first step opened");
 auto opened=batch.completed.back().scene;
 Need(opened->world->doors[0].open&&opened->world->doors[1]==closed->world->doors[1]&&opened->actors->owners==closed->actors->owners,"same owner and remote Door");
 return {closed,opened};
}
enum class WorldKind {OldDoors,NoDoors,BakedDoors,BakedWood,WoodNoDoors};
struct WorldImage{Image raw;SceneRenderer::LegacyShadowFitWitness fit;};
WorldImage LegacyWorld(const B::Candidate& p,WorldKind kind,bool cast=true,
 const CameraPlacement& observation=camera,bool outlines=true){
 const auto& s=p.Scene();auto g=s->verified_owner->Geometry();auto profile=p.Grade()->Source()->Profile();
 if(!outlines)profile.outlines=false; // separate independent diagnostic only
 const bool baked=kind==WorldKind::BakedDoors||kind==WorldKind::BakedWood;
 if(baked){
  for(const auto& d:s->world->doors){
   StaticCollisionBox b{{0,0,0},door_half_size};
   auto box=BuildStaticCollisionBoxGeometry(b,d.center,d.open?90.F:0.F,1.F);
   Need(bool(box),"independent world-space baked box");
   const auto first=g.triangles.size();Need(AppendTranslatedStaticGeometry(g,*box,{0,0,0}),"append independent Door");
   g.color_ranges.push_back({first,g.triangles.size(),{.875F,.5F,.125F},1.F,false});
  }
 }
 if(kind==WorldKind::BakedWood||kind==WorldKind::WoodNoDoors){
   // Static world semantics are Stone. Compare this independent Wood-ramp
   // control only on the Door core, never on the unrelated world color.
   auto wood=profile.ramp.ForMaterial("Wood");
   for(auto& o:profile.ramp.overrides)if(o.semantic=="Stone")o.ramp=wood;
   if(std::ranges::none_of(profile.ramp.overrides,[](const auto& o){return o.semantic=="Stone"&&o.region.empty();}))
    profile.ramp.overrides.push_back({"Stone","",wood});
 }
 if(!cast){profile.scene_shadows.reset();profile.scene_shadow_override.reset();for(auto& mood:profile.scene_moods){mood.shadows.strength=0.F;mood.shadows.actor_cast=false;}}
 SceneRenderer renderer;SceneViewportTarget target;
 Need(renderer.Initialize(g,false),"actual independent world renderer");
 if(kind==WorldKind::OldDoors)for(const auto& d:s->world->doors)Need(renderer.SetDoorPose({d.center,d.yaw},d.door_index),"actual legacy Door pose");
 renderer.SetCamera(observation);renderer.ApplyFidelity(profile);
 Need(renderer.ApplyActorMood(profile,p.Grade()->ActorGrade().mood)&&renderer.ApplySceneMood(profile,p.Grade()->SceneGrade().mood),"actual legacy grade");
 const auto color=renderer.SubmitViewport(target,W,H,true,nullptr,true);
 Need(bgfx::isValid(color)&&target.Width()==RW&&target.Height()==RH&&renderer.SceneShadowsActive()==cast&&!renderer.ActorShadowActive(),"actual independent highres static control");
 CopyTarget read(RW,RH);read.Queue(color);auto f=bgfx::frame();auto pixels=read.Read(nullptr,f);
 // Inspect the independent fit only after actual readback completion.
 const auto fit=renderer.InspectLegacyShadowFit();if(cast)Need(bool(fit)&&fit->static_map.build_count==1,"actual completed independent fit");
 return {std::move(pixels),fit.value_or(SceneRenderer::LegacyShadowFitWitness{})};
}
bool Near(const SceneRenderer::TrioPixel& a,const SceneRenderer::TrioPixel& b){
 for(unsigned c=0;c<4;++c)if(std::abs(int(a[c])-int(b[c]))>1)return false;return true;
}
Image Oracle(const Frame& actual,const Frame& old){
 Need(actual.prepared->Scene()==old.prepared->Scene()&&actual.fit,"actual matched scene and conservative fit");
 const auto old_world=LegacyWorld(*old.prepared,WorldKind::OldDoors);
 const auto baked=LegacyWorld(*old.prepared,WorldKind::BakedDoors);
 const auto wood=LegacyWorld(*old.prepared,WorldKind::BakedWood);
 const auto bare_doors=LegacyWorld(*old.prepared,WorldKind::OldDoors,false);
 const auto bare_world=LegacyWorld(*old.prepared,WorldKind::NoDoors,false);
 const auto wood_bare=LegacyWorld(*old.prepared,WorldKind::BakedWood,false);
 const auto wood_no_door=LegacyWorld(*old.prepared,WorldKind::WoodNoDoors,false);
 Need(old_world.fit.static_bounds==*actual.fit&&baked.fit==old_world.fit&&wood.fit==baked.fit,"actual independent baked same fit");
 std::vector<bool> door(actual.raw.size()),baked_door(actual.raw.size()),actor(actual.raw.size());
 for(std::size_t k=0;k<door.size();++k){
  door[k]=bare_doors.raw[k]!=bare_world.raw[k];baked_door[k]=wood_bare.raw[k]!=wood_no_door.raw[k];
  actor[k]=old.raw[k]!=old_world.raw[k];
 }
 std::size_t outside=0,world_changed=0,world_mismatch=0,door_expected=0,door_match=0,door_unexpected=0,door_brightened=0,
  door_baseline_bad=0,door_core_pixels=0,actor_core=0,actor_mismatch=0,alpha_bad=0;
 for(std::size_t k=0;k<actual.raw.size();++k)alpha_bad+=actual.raw[k][3]!=old.raw[k][3];
 for(unsigned y=2;y<RH-2;++y)for(unsigned x=2;x<RW-2;++x){
  const auto k=std::size_t(y)*RW+x;bool near_door=false,near_actor=false,door_core=true,inside_actor=true;
  for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx){const auto q=std::size_t(int(y)+dy)*RW+std::size_t(int(x)+dx);near_door|=door[q];near_actor|=actor[q];door_core&=door[q]&&baked_door[q];inside_actor&=actor[q];}
  if(!near_door&&!near_actor){++outside;world_changed+=baked.raw[k]!=old_world.raw[k];world_mismatch+=actual.raw[k]!=baked.raw[k];}
  if(door_core&&!near_actor){
   ++door_core_pixels;door_baseline_bad+=!Near(old.raw[k],wood_bare.raw[k]);
   // Enumerate expected contribution from the independent baked control,
   // even if the actual renderer produces no receiver change at all.
   const bool expected=wood.raw[k]!=wood_bare.raw[k],observed=actual.raw[k]!=old.raw[k];
   door_expected+=expected;
   if(expected)door_match+=observed&&Near(actual.raw[k],wood.raw[k]);
   else door_unexpected+=observed;
   bool brighter=false;for(unsigned c=0;c<3;++c)brighter|=actual.raw[k][c]>old.raw[k][c];door_brightened+=brighter;
  }
  if(inside_actor&&!near_door){++actor_core;actor_mismatch+=actual.raw[k]!=old.raw[k];}
 }
 std::cout<<"DynamicWorld tick="<<actual.prepared->Scene()->tick<<" outside="<<outside<<" independent_world_cast="<<world_changed
  <<" outside_mismatch="<<world_mismatch<<" door_core="<<door_core_pixels<<" door_baseline_bad="<<door_baseline_bad
  <<" door_expected_receiver="<<door_expected<<" independent_door_match="<<door_match<<" door_unexpected="<<door_unexpected<<" door_brightened="<<door_brightened
  <<" actor_core="<<actor_core<<" actor_mismatch="<<actor_mismatch<<" alpha_bad="<<alpha_bad<<'\n';
 Need(outside>100&&world_changed>=16&&world_mismatch==0&&alpha_bad==0,"actual world cast exact independent baked outside real Door/actor support");
 Need(door_core_pixels>=16&&door_baseline_bad==0&&door_expected>=16&&door_match*100>=door_expected*99&&
  door_unexpected==0&&door_brightened==0,"actual independent expected Door receiver support and Wood core, no omitted/unexpected shading");
 Need(actor_core>=16&&actor_mismatch==0,"actor independent lighting unchanged");
 return bare_doors.raw;
}
// New independent receiver observation. Original strict Oracle remains
// untouched, including its actual failure. Diagnostic mode measures, never
// promotes a partial result; the distinct positive case keeps all gates.
void ReceiverObservation(const Scene& scene,const CameraPlacement& observation,C channel,std::string_view mood,bool positive){
 constexpr auto policy=B::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows;
 const auto capture=[&](bool dynamic){
  SceneRenderer r;auto frame=bgfx::frame();std::string error;
  if(!r.InitializeOwnedTrioReviewedInspectionViewport(scene,policy,frame,error))throw std::runtime_error(error);
  if(dynamic&&!r.EnableOwnedDynamicWorldShadows(error))throw std::runtime_error(error);
  r.SetCamera(observation);return Capture(r,frame,scene,dynamic,1,true,true,channel,mood);
 };
 const auto old=capture(false),actual=capture(true);
 Need(old.prepared->Scene()==actual.prepared->Scene()&&old.prepared->Grade()->ActorGrade()==actual.prepared->Grade()->ActorGrade()&&
  old.prepared->Grade()->SceneGrade()==actual.prepared->Grade()->SceneGrade()&&actual.fit,"actual matched authoritative receiver scene and exact grade");
 const auto& p=*old.prepared;
 const auto old_world=LegacyWorld(p,WorldKind::OldDoors,true,observation);
 const auto old_world_no_outline=LegacyWorld(p,WorldKind::OldDoors,true,observation,false);
 const auto old_bare=LegacyWorld(p,WorldKind::OldDoors,false,observation);
 const auto no_door=LegacyWorld(p,WorldKind::NoDoors,false,observation);
 const auto bare_no_outline=LegacyWorld(p,WorldKind::OldDoors,false,observation,false);
 const auto no_door_no_outline=LegacyWorld(p,WorldKind::NoDoors,false,observation,false);
 const auto baked=LegacyWorld(p,WorldKind::BakedDoors,true,observation);
 const auto wood=LegacyWorld(p,WorldKind::BakedWood,true,observation,false);
 const auto wood_bare=LegacyWorld(p,WorldKind::BakedWood,false,observation,false);
 const auto wood_no_door=LegacyWorld(p,WorldKind::WoodNoDoors,false,observation,false);
 Need(old_world.fit.static_bounds==*actual.fit&&baked.fit==old_world.fit&&wood.fit==baked.fit&&
  old_world_no_outline.fit==old_world.fit,"same actual legacy static fits, outline control cannot change caster fit");
 const auto n=old.raw.size();std::vector<bool> door(n),surface(n),baked_surface(n),actor(n),ink(n);
 for(std::size_t k=0;k<n;++k){
  door[k]=old_bare.raw[k]!=no_door.raw[k];
  surface[k]=bare_no_outline.raw[k]!=no_door_no_outline.raw[k];
  baked_surface[k]=wood_bare.raw[k]!=wood_no_door.raw[k];
  actor[k]=old.raw[k]!=old_world.raw[k];
  // Explicit independently observed hull/ink support; no color-key
  // assumption about actual ink (histogram below reports it).
  ink[k]=old_world.raw[k]!=old_world_no_outline.raw[k]||old_bare.raw[k]!=bare_no_outline.raw[k];
 }
 using Pair=std::pair<SceneRenderer::TrioPixel,SceneRenderer::TrioPixel>;
 std::map<Pair,std::size_t> mismatch_pairs,ink_pairs;
 std::size_t original_core=0,original_bad=0,original_bad_ink=0,shared_core=0,baseline_bad=0,
  expected=0,match=0,unexpected=0,brightened=0,observed=0,outside=0,world_cast=0,world_mismatch=0,
  actor_core=0,actor_bad=0,alpha_bad=0,independent_surface_shaded=0;
 for(std::size_t k=0;k<n;++k)alpha_bad+=old.raw[k][3]!=actual.raw[k][3];
 for(unsigned y=2;y<RH-2;++y)for(unsigned x=2;x<RW-2;++x){
  const auto k=std::size_t(y)*RW+x;bool near_door=false,near_actor=false,near_ink=false,
   original_inner=true,shared_inner=true,inside_actor=true;
  for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx){
   const auto q=std::size_t(int(y)+dy)*RW+std::size_t(int(x)+dx);
   near_door|=door[q];near_actor|=actor[q];near_ink|=ink[q];original_inner&=door[q]&&baked_surface[q];
   shared_inner&=surface[q]&&baked_surface[q];inside_actor&=actor[q];
  }
  if(!near_door&&!near_actor){++outside;world_cast+=baked.raw[k]!=old_world.raw[k];world_mismatch+=actual.raw[k]!=baked.raw[k];}
  if(inside_actor&&!near_door){++actor_core;actor_bad+=actual.raw[k]!=old.raw[k];}
  if(original_inner&&!near_actor){
   ++original_core;
   if(!Near(old.raw[k],wood_bare.raw[k])){
    ++original_bad;original_bad_ink+=ink[k];
    ++(ink[k]?ink_pairs:mismatch_pairs)[{old.raw[k],wood_bare.raw[k]}];
   }
  }
  if(!shared_inner||near_actor||near_ink)continue;
  ++shared_core;
  const bool correct_base=Near(old.raw[k],wood_bare.raw[k])&&Near(old.raw[k],bare_no_outline.raw[k]);
  baseline_bad+=!correct_base;
  const bool e=wood.raw[k]!=wood_bare.raw[k],a=actual.raw[k]!=old.raw[k];
  expected+=e;observed+=a;independent_surface_shaded+=e&&correct_base;
  if(e)match+=a&&Near(actual.raw[k],wood.raw[k]);
  else unexpected+=a;
  bool brighter=false;for(unsigned c=0;c<3;++c)brighter|=actual.raw[k][c]>old.raw[k][c];brightened+=brighter;
 }
 const auto histogram=[&](const char* label,const auto& histogram){
  std::vector<std::pair<Pair,std::size_t>> sorted(histogram.begin(),histogram.end());
  std::ranges::sort(sorted,[](const auto& a,const auto& b){return a.second>b.second;});
  for(unsigned i=0;i<std::min<std::size_t>(8,sorted.size());++i){
   const auto& [pair,count]=sorted[i];std::cout<<"ReceiverHistogram "<<label<<" count="<<count<<" old=";
   for(auto c:pair.first)std::cout<<unsigned(c)<<',';std::cout<<" baked=";
   for(auto c:pair.second)std::cout<<unsigned(c)<<',';std::cout<<'\n';
  }
 };
 histogram("actual-outline",ink_pairs);histogram("other",mismatch_pairs);
 std::cout<<"ReceiverObservation tick="<<scene->tick<<" mood="<<mood<<" mode="<<(positive?"distinct-positive":"diagnosis-only")
  <<" original_core="<<original_core<<" original_bad="<<original_bad<<" original_bad_ink="<<original_bad_ink
  <<" shared_core="<<shared_core<<" baseline_bad="<<baseline_bad<<" expected="<<expected<<" expected_calibrated="<<independent_surface_shaded
  <<" observed="<<observed<<" matched="<<match<<" unexpected="<<unexpected<<" brightened="<<brightened
  <<" world_outside="<<outside<<" world_cast="<<world_cast<<" world_mismatch="<<world_mismatch
  <<" actor_core="<<actor_core<<" actor_bad="<<actor_bad<<" alpha_bad="<<alpha_bad<<'\n';
 Need(outside>100&&world_cast>=16&&world_mismatch==0&&actor_core>=16&&actor_bad==0&&alpha_bad==0,
  "actual original independent world/actor/alpha gates unchanged");
 if(positive)Need(shared_core>=16&&baseline_bad==0&&expected>=16&&match*100>=expected*99&&unexpected==0&&brightened==0,
  "distinct actual expected receiver contribution >=16 and >=99% matched, no unrelated changes");
 else Need(original_core>=16&&original_bad>0,"diagnostic must actually reproduce historical receiver baseline issue");
}
void ReceiverDiagnostic(const char* path,const char* sha,bool positive){
 const auto scenes=MakeScenes(path,sha);
 if(!positive){
  ReceiverObservation(scenes[0],camera,C::Base,{},false);
  std::cout<<"Dynamic Door receiver baseline diagnosis only; original strict failure remains\n";return;
 }
 // Independently selected actual authored sunset scene channel and closer
 // observation of the same closed authoritative target, no source/pose edit.
 const auto center=scenes[0]->world->doors[0].center;
 const CameraPlacement close{{center[0],center[1]+1.4F,center[2]+3.4F},center,true};
 ReceiverObservation(scenes[0],close,C::SceneOnly,"sunset-backlight",true);
 std::cout<<"Distinct actual closer authored-mood receiver positive only; original strict result remains\n";
}
void Test(const char* path,const char* sha){
 const auto scenes=MakeScenes(path,sha);
 // Pure independent layout negative controls on actual decoded rows; no
 // modified table is submitted to the renderer or authoritative scheduler.
 const std::array<float,6> bounds{-1.F,-1.F,-1.F,1.F,1.F,1.F};
 const auto layout=NativeDynamicWorldShadowLayout::Build(*scenes[0]->world,bounds);
 Need(layout&&layout->Poses(*scenes[0]->world)&&layout->Poses(*scenes[1]->world)&&
  layout->Poses(*scenes[0]->world)!=layout->Poses(*scenes[1]->world),"immutable layout distinct closed/open pose key");
 auto bad=*scenes[0]->world;bad.doors[1].id=bad.doors[0].id;
 Need(!NativeDynamicWorldShadowLayout::Build(bad,bounds)&&!layout->Poses(bad),"duplicate identity rejected");
 bad=*scenes[0]->world;bad.doors[0].center[0]+=.25F;Need(!layout->Poses(bad),"noncanonical pose rejected");
 bad=*scenes[0]->world;bad.doors[0].hinge[0]+=.25F;Need(!layout->Poses(bad),"changed authored hinge rejected");
 constexpr auto policy=B::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows;
 std::array<Frame,2> old,actual;std::string error;
 {
  SceneRenderer r;auto frame=bgfx::frame();if(!r.InitializeOwnedTrioReviewedInspectionViewport(scenes[0],policy,frame,error))throw std::runtime_error(error);
  r.SetCamera(camera);old[0]=Capture(r,frame,scenes[0],false,1,true,true);old[1]=Capture(r,frame,scenes[1],false,1,false,true);
  Need(!r.EnableOwnedDynamicWorldShadows(error),"no late mutation");
 }
 {
  SceneRenderer r;auto frame=bgfx::frame();if(!r.InitializeOwnedTrioReviewedInspectionViewport(scenes[0],policy,frame,error))throw std::runtime_error(error);
  if(!r.EnableOwnedDynamicWorldShadows(error))throw std::runtime_error(error);r.SetCamera(camera);
  actual[0]=Capture(r,frame,scenes[0],true,1,true,true);
  auto other_camera=camera;other_camera.eye[0]+=.25F;r.SetCamera(other_camera);
  auto camera_only=Capture(r,frame,scenes[0],true,1,false,true);
  Need(camera_only.raw!=actual[0].raw&&camera_only.map==actual[0].map,"camera change does not invalidate world pose/light cache");
  r.SetCamera(camera);
  auto same=Capture(r,frame,scenes[0],true,1,false,true);
  Need(same.raw==actual[0].raw&&same.logical==actual[0].logical&&same.map==actual[0].map,"same pose cache hit");
  const auto old_front=r.CommittedOwnedTrioViewport();
  auto aborted=Capture(r,frame,scenes[1],true,2,true,false);
  Need(r.CommittedOwnedTrioViewport()->revision==old_front->revision&&ReadFront(r,frame)==same.logical,"queued moved Door abort retains old front");
  actual[1]=Capture(r,frame,scenes[1],true,3,true,true);
  Need(aborted.raw==actual[1].raw&&actual[1].map==actual[0].map&&actual[1].fit==actual[0].fit,"actual moved Door rebuild after abort and immutable fit");
  auto hit=Capture(r,frame,scenes[1],true,3,false,true);Need(hit.raw==actual[1].raw,"same actual open pose cache hit");
 }
 const auto closed=Oracle(actual[0],old[0]),opened=Oracle(actual[1],old[1]);
 std::size_t moved=0;for(std::size_t k=0;k<closed.size();++k)moved+=closed[k]!=opened[k];
 Need(moved>=16,"actual visible moved Door in independent no-shadow world raster");
 std::cout<<"DynamicWorld moved Door raw pixels="<<moved<<'\n';
 std::cout<<"Actual authoritative dynamic opaque Door world shadow diagnostic; not signed admission\n";
}
}
int main(int argc,char**argv){
 if(argc!=4||std::string_view(argv[3])!="--interactive-door")return 1;
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
 if(!bgfx::init(init))return 3;bool ok=false;
 try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");
  const char* mode=std::getenv("FATE_DYNAMIC_WORLD_SHADOW_RECEIVER_TEST");
  if(!mode||std::string_view(mode)=="strict")Test(argv[1],argv[2]);
  else if(std::string_view(mode)=="diagnostic")ReceiverDiagnostic(argv[1],argv[2],false);
  else if(std::string_view(mode)=="positive")ReceiverDiagnostic(argv[1],argv[2],true);
  else throw std::runtime_error("unknown explicit receiver test mode");
  ok=true;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 bgfx::shutdown();return ok?0:4;
}
