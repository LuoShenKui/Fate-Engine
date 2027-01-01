#include "native_verified_physical_cpu_session.h"
#include "scene_renderer.h"
#include <algorithm>
#include <cmath>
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
Frame Capture(SceneRenderer& renderer,std::uint32_t& frame,const Scene& scene,bool dynamic,std::uint64_t builds,bool rebuilt,bool adopt){
 // Targets outlive the drain on any exception after a queued blit.
 CopyTarget hi(RW,RH),lo(W,H);
 std::string error;FrameDrain drain{renderer,frame};
 if(!renderer.PublishOwnedTrioReviewedInspectionScene(scene,C::Base,{},error))throw std::runtime_error(error);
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
WorldImage LegacyWorld(const B::Candidate& p,WorldKind kind,bool cast=true){
 const auto& s=p.Scene();auto g=s->verified_owner->Geometry();auto profile=p.Grade()->Source()->Profile();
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
 renderer.SetCamera(camera);renderer.ApplyFidelity(profile);
 Need(renderer.ApplyActorMood(profile,{})&&renderer.ApplySceneMood(profile,{}),"actual legacy grade");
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
 try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");Test(argv[1],argv[2]);ok=true;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 bgfx::shutdown();return ok?0:4;
}
