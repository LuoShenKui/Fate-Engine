// Actual sealed bounded CPU scene -> explicitly unsigned partial 1x
// viewport. No signed full Fidelity, window, hard-depth or cast admission.
#include "native_verified_physical_cpu_session.h"
#include "scene_renderer.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <map>
#include <array>

namespace {
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using Owner=std::shared_ptr<const NativeVerifiedPhysicalScene>;
using Session=NativeVerifiedPhysicalCpuSession;
using B=NativeReviewedInspectionBinding;
using C=NativeOwnedGradeSelection;
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
using Receipt=SceneRenderer::OwnedBoundedViewportReceipt;
constexpr unsigned W=960,H=540,RW=800,RH=450;
// Wide whole signed street observation, with all four source-owned
// placements retained. No source edits, actor relocation or hidden fallback.
const CameraPlacement camera{{0.F,16.F,-1.7F},{-1.5F,1.F,0.F},true};
const CameraPlacement shifted{{.5F,16.F,-1.7F},{-1.5F,1.F,0.F},true};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Harness {
 SceneRenderer& renderer;std::uint32_t frame;
 ~Harness(){const auto next=bgfx::frame();(void)renderer.AcknowledgeOwnedBoundedFrame(next,false);}
 void Advance(bool adopt){const auto next=bgfx::frame();Need(next==frame+1&&renderer.AcknowledgeOwnedBoundedFrame(next,adopt),"one actual bounded frame ack");frame=next;}
 Image Copy(bgfx::TextureHandle color,unsigned w,unsigned h,bool adopt){
  auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
  struct Cleanup{bgfx::TextureHandle h;~Cleanup(){if(bgfx::isValid(h))bgfx::destroy(h);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{read};
  Need(bgfx::isValid(color)&&bgfx::isValid(read),"actual bounded target readback");
  bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});Advance(adopt);
  Image pixels(std::size_t(w)*h);const auto ready=bgfx::read({.handle=read},pixels.data());
  Need(ready!=UINT32_MAX,"actual bounded readback submitted");
  // Even a failed acknowledgement must not release the asynchronous readback
  // destination while the backend still owns it.
  bool ack_ok=true;
  do{
   const auto next=bgfx::frame();
   const bool ordered=next==frame+1;
   const bool acknowledged=renderer.AcknowledgeOwnedBoundedFrame(next,false);
   ack_ok=ack_ok&&ordered&&acknowledged;
   frame=next;
  }while(!fate::npr::TrioReadbackFrameReached(frame,ready));
  Need(ack_ok,"one actual bounded readback frame ack");
  return pixels;
 }
};
Scene Tick(Session& session,float x=0.F){
 std::string error;auto r=session.Advance(PhysicsWorld::fixed_step,x,0,false,error);
 if(!r.ok)throw std::runtime_error(error);
 Need(r.completed.size()==1&&r.completed[0].scene==session.LastCompleteScene()&&r.completed[0].edges.empty()&&r.completed[0].actions.empty()&&
      r.completed[0].scene->world->doors.empty()&&r.completed[0].scene->world->triggers.empty(),"actual complete signed doorless CPU scene");
 return r.completed[0].scene;
}
std::size_t Changes(const Image& a,const Image& b){
 Need(!a.empty()&&a.size()==b.size(),"actual full image dimensions");std::size_t n=0;for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;
}
struct Captured {Image pixels;B::Prepared prepared;CameraPlacement observation;unsigned width{},height{};};
Image Legacy(const B::Candidate& candidate,const CameraPlacement& observation,unsigned w,unsigned h,
             const NativeActorPhysicalPresentation::ActorPresentation* row=nullptr)
{
 const auto& scene=candidate.Scene();const auto& plan=*candidate.Grade();const auto& grade=plan.Source()->Profile();
 SceneViewportTarget out;SceneRenderer r;
 Need(r.Initialize(scene->verified_owner->Geometry(),false),"independent actual signed source world");
 if(row){
  const auto& owners=scene->actors->owners->actors;
  const auto owner=std::ranges::find(owners,row->receipt.id,&NativeActorPhysicalPresentation::SealedOwner::id);
  Need(owner!=owners.end()&&owner->asset&&row==scene->actors->Find(row->receipt.id),"same retained signed owner");
  std::vector<CharacterExpressionAmount> face;for(const auto& e:*row->face)face.push_back({e.id,e.weight});
  Need(r.SetCharacter(*owner->asset,row->receipt.origin)&&r.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
      r.SetCharacterPoseExpression(row->pose,face,!row->receipt.published,false),"independent actual pose/face/raw cloth");
  r.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
  const auto& contacts=r.CharacterGarmentContactResults();
  Need(!contacts.empty()&&std::ranges::all_of(contacts,[](const auto& c){return c.remaining_pairs==0;}),"independent actual final garment");
 }
 r.SetCamera(observation);r.ApplyFidelity(grade);
 Need(r.ApplyActorMood(grade,plan.ActorGrade().mood)&&r.ApplySceneMood(grade,plan.SceneGrade().mood),"independent exact same unsigned 1x grade");
 const auto color=r.SubmitViewport(out,w,h);
 Need(bgfx::isValid(color)&&out.Width()==w&&out.Height()==h&&out.Samples()==1&&
      !r.SceneShadowsActive()&&!r.ActorShadowActive()&&r.StaticShadowBuildCount()==0&&r.ActorShadowBuildCount()==0&&r.PeerShadowBuildCount()==0,
      "actual independent 1x no-shadow raster");
 auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 struct Cleanup{bgfx::TextureHandle h;~Cleanup(){if(bgfx::isValid(h))bgfx::destroy(h);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{read};
 Need(bgfx::isValid(read),"actual independent copy");
 bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});auto frame=bgfx::frame();
 Image pixels(std::size_t(w)*h);const auto ready=bgfx::read({.handle=read},pixels.data());Need(ready!=UINT32_MAX,"actual independent readback");
 do{frame=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
 return pixels;
}
void Oracle(const Captured& capture)
{
 Need(capture.prepared&&capture.pixels.size()==std::size_t(capture.width)*capture.height,"actual retained bounded front");
 const auto& s=capture.prepared->Scene();const auto world=Legacy(*capture.prepared,capture.observation,capture.width,capture.height);
 auto expected=world;std::vector<bool> support(world.size());std::size_t overlap=0;bool visible=true;
 for(const auto& row:s->actors->actors){
  const auto solo=Legacy(*capture.prepared,capture.observation,capture.width,capture.height,&row);std::size_t n=0;
  for(std::size_t i=0;i<world.size();++i)if(world[i]!=solo[i]){overlap+=support[i];support[i]=true;expected[i]=solo[i];++n;}
  std::cout<<"BoundedGpuRole count="<<s->actors->actors.size()<<",tick="<<s->tick<<",id="<<row.receipt.id
      <<",visible="<<n<<",size="<<capture.width<<'x'<<capture.height<<'\n';
  visible&=n>=16;
 }
 const auto mismatch=Changes(capture.pixels,expected);
 std::cout<<"BoundedGpuOracle count="<<s->actors->actors.size()<<",tick="<<s->tick<<",overlap="<<overlap<<",mismatch="<<mismatch<<'\n';
 Need(visible&&overlap==0&&mismatch==0,"actual each independent signed actor visible and exact whole-scene disjoint union");
}
void CheckPhysical(const Receipt& receipt,const Scene& scene,unsigned count)
{
 Need(receipt.physical&&receipt.physical->source==scene->actors&&receipt.reviewed_binding&&receipt.reviewed_inspection&&
      receipt.reviewed_inspection->Scene()==scene&&receipt.reviewed_binding->BoundPolicy()==B::Policy::BoundedCpuGradeOnly1xNoShadows&&
      !receipt.reviewed_binding->UsesExactSignedProfile()&&receipt.reviewed_inspection->Grade()->Source()->Technical1xNoShadowCompatible()&&
      receipt.reviewed_binding->Omitted().runtime_supersample&&receipt.reviewed_binding->Omitted().actor_cast&&receipt.reviewed_binding->Omitted().static_shadows,
      "actual exact bounded scene and unsigned omissions");
 const auto& evidence=*receipt.physical;
 Need(evidence.ids.size()==count&&evidence.ids==receipt.reviewed_binding->BoundedSlotIds()&&evidence.exposure_ticks.size()==count&&
      evidence.garment.size()==count&&evidence.peer_body.size()==count*(count-1)&&receipt.reviewed_owner_exposure.size()==count,
      "actual active count full per-owner and directed peer receipt, no dummy rows");
 for(unsigned i=0;i<count;++i){
  const auto* row=scene->actors->Find(evidence.ids[i]);const auto& g=evidence.garment[i];
  Need(row&&row->raw_cloth&&g.vertices==row->raw_cloth->size()&&evidence.exposure_ticks[i]==row->exposure_tick&&
       g.final_positions&&g.final_positions->size()==g.vertices&&g.garment_triangles&&g.signed_body_triangles&&
       g.full_body_triangles>=g.signed_body_triangles&&g.solver.remaining_pairs==0&&g.measured_signed_pairs==0&&g.measured_full_body_pairs==0&&
       receipt.reviewed_owner_exposure[i]==receipt.reviewed_inspection->Grade()->ActorGrade().exposure,
       "actual per-ID presented garment and zero signed/full-body contact");
 }
 for(const auto& pair:evidence.peer_body)Need(pair.body_triangles&&pair.pairs==0,"actual every directed peer garment/body contact zero");
}
bool SameFront(const std::optional<Receipt>& a,const std::optional<Receipt>& b)
{
 return bool(a)==bool(b)&&(!a||(a->revision==b->revision&&a->frame==b->frame&&a->color.idx==b->color.idx&&
    a->width==b->width&&a->height==b->height&&a->physical==b->physical&&a->reviewed_inspection==b->reviewed_inspection));
}
void Test(const char* path,const char* sha,unsigned count)
{
 std::string error;auto owner=OpenReviewedBoundedPhysicalSceneV2(path,sha,error);if(!owner)throw std::runtime_error(error);
 const auto foreign_owner=OpenReviewedBoundedPhysicalSceneV2(path,sha,error);Need(foreign_owner&&foreign_owner!=owner,"actual independent same-SHA owner");
 const auto open=[&](const Owner& o){auto q=Session::OpenBoundedDoorless(o,error);if(!q)throw std::runtime_error(error);return q;};
 auto session=open(owner);const auto first=Tick(*session);const auto hold=Tick(*session);Scene moved;
 const auto f0=session->LastCompleteSnapshot()->inputs.Find("primary")->feet;
 for(unsigned t=3;t<=31;++t)moved=Tick(*session,-1.F);
 const auto f1=session->LastCompleteSnapshot()->inputs.Find("primary")->feet;
 Need(f1[0]<f0[0]-.5F&&first->actors->actors.size()==count&&hold->actors->actors.size()==count&&moved->actors->actors.size()==count,"actual moved primary and exact actor count");
 for(const auto& row:hold->actors->actors)Need(row.exposure_tick==first->actors->Find(row.receipt.id)->exposure_tick&&
   row.raw_cloth==first->actors->Find(row.receipt.id)->raw_cloth&&moved->actors->Find(row.receipt.id)->exposure_tick>row.exposure_tick,"actual held then newer source exposure");
 session.reset();session=open(owner);const auto reopened=Tick(*session);session.reset();
 session=open(foreign_owner);const auto foreign=Tick(*session);session.reset();
 Need(reopened->verified_owner==owner&&reopened->actors->owners!=first->actors->owners&&foreign->verified_owner!=owner,"actual same source reopened and foreign actor epoch");
 Captured base,held,later,camera_moved,resized;
 {
  SceneRenderer renderer;const auto frame=bgfx::frame();
  Need(!renderer.InitializeOwnedTrioReviewedInspectionViewport(first,B::Policy::BoundedCpuGradeOnly1xNoShadows,frame,error),"old trio API refuses new bounded policy even three actors");
  Need(renderer.InitializeOwnedBoundedReviewedInspectionViewport(first,frame,error),"actual independent resident bounded renderer");
  Harness h{renderer,frame};
  Need(!renderer.InspectOwnedTrioResources()&&!renderer.CommittedOwnedTrioViewport(),"bounded cannot expose old fixed trio receipts");
  const auto resources=renderer.InspectOwnedBoundedResources();Need(resources&&resources->size()==count,"actual exact resident GPU count");
  auto ids=std::vector<std::string>{"primary"};for(const auto& row:first->actors->owners->actors)if(row.id!="primary")ids.push_back(row.id);
  for(unsigned i=0;i<count;++i){
   const auto& gpu=(*resources)[i];
   Need(gpu.id==ids[i]&&gpu.owner_slot==i+1&&!gpu.streams.empty()&&!gpu.indices.empty(),"actual active resident GPU resources");
   for(unsigned j=0;j<i;++j){
    for(auto stream:gpu.streams)Need(std::ranges::find((*resources)[j].streams,stream)==(*resources)[j].streams.end(),"distinct actor vertex streams");
    for(auto index:gpu.indices)Need(std::ranges::find((*resources)[j].indices,index)==(*resources)[j].indices.end(),"distinct actor index buffers");
   }
  }
  const auto render=[&](const Scene& scene,const CameraPlacement& observation,unsigned w,unsigned height,bool adopt){
   renderer.SetCamera(observation);
   if(!renderer.PublishOwnedBoundedReviewedInspectionScene(scene,C::Base,{},error))throw std::runtime_error(error);
   auto r=renderer.SubmitOwnedBoundedViewport(w,height,error);if(!r)throw std::runtime_error(error);
   CheckPhysical(*r,scene,count);
   Need(r->width==w&&r->height==height&&r->frame==h.frame+1&&bgfx::isValid(r->color)&&
        !renderer.SceneShadowsActive()&&!renderer.ActorShadowActive()&&renderer.StaticShadowBuildCount()==0&&renderer.ActorShadowBuildCount()==0&&renderer.PeerShadowBuildCount()==0,
        "actual bounded 1x logical target, no shadow execution");
   const auto front=renderer.CommittedOwnedBoundedViewport();
   Need(!renderer.AcknowledgeOwnedBoundedFrame(h.frame+2U,true)&&!renderer.AcknowledgeOwnedTrioFrame(h.frame+1U,true)&&
        SameFront(front,renderer.CommittedOwnedBoundedViewport()),"wrong and old-mode ack cannot adopt pending bounded frame");
   const auto pixels=h.Copy(r->color,w,height,adopt);
   if(adopt){const auto actual=renderer.CommittedOwnedBoundedViewport();Need(actual&&actual->reviewed_inspection==r->reviewed_inspection&&actual->physical==r->physical&&actual->revision==r->revision,"actual committed exact complete bound scene");}
   else Need(SameFront(front,renderer.CommittedOwnedBoundedViewport()),"actual aborted candidate preserves prior exact front");
   return Captured{pixels,r->reviewed_inspection,observation,w,height};
  };
  base=render(first,camera,W,H,true);
  held=render(hold,camera,W,H,true);
  later=render(moved,camera,W,H,true);Need(Changes(base.pixels,later.pixels)>=16,"actual moved same-camera scene RGB");
  camera_moved=render(moved,shifted,W,H,true);Need(Changes(later.pixels,camera_moved.pixels)>=16,"actual independent moved-camera same-pose same-size RGB");
  const auto front=renderer.CommittedOwnedBoundedViewport();Need(front.has_value(),"actual complete prior front");
  Need(renderer.PublishOwnedBoundedReviewedInspectionScene(moved,C::Base,{},error)&&!renderer.SubmitOwnedBoundedViewport(0,RH,error),"invalid bounded resize rejects without adoption");
  h.Advance(false);
  Need(SameFront(front,renderer.CommittedOwnedBoundedViewport())&&h.Copy(front->color,W,H,false)==camera_moved.pixels,"actual invalid resize preserves prior front pixels");
  const auto aborted=render(moved,shifted,RW,RH,false);
  Need(SameFront(front,renderer.CommittedOwnedBoundedViewport())&&h.Copy(front->color,W,H,false)==camera_moved.pixels,"actual resized abort preserves original exact pixels");
  resized=render(moved,shifted,RW,RH,true);
  Need(resized.pixels==aborted.pixels,"actual same resized/moved camera candidate replay exact");
  const auto current=renderer.CommittedOwnedBoundedViewport();Need(current&&current->width==RW&&current->height==RH,"actual resized complete front");
  const auto after=renderer.InspectOwnedBoundedResources();Need(after&&after->size()==count,"actual persistent active resident count");
  for(unsigned i=0;i<count;++i)Need((*after)[i].id==(*resources)[i].id&&(*after)[i].streams==(*resources)[i].streams&&
   (*after)[i].indices==(*resources)[i].indices&&(*after)[i].textures==(*resources)[i].textures&&(*after)[i].pose_revision>=(*resources)[i].pose_revision,
   "actual persistent distinct GPU ownership across frames and resize");
  const auto refuse=[&](const Scene& scene){
   Need(!renderer.PublishOwnedBoundedReviewedInspectionScene(scene,C::Base,{},error),"actual stale/foreign bounded snapshot refused");
   h.Advance(false);Need(SameFront(current,renderer.CommittedOwnedBoundedViewport())&&h.Copy(current->color,RW,RH,false)==resized.pixels,"actual refusal preserves last complete image");
  };
  refuse(first);refuse(reopened);refuse(foreign);
  Need(!renderer.CommittedOwnedTrioViewport(),"old fixed receipt remains unavailable");
 }
 // Exclusive owned renderer retired before independent actual legacy
 // controls; no simultaneous geometry owners or modified source model.
 Oracle(base);Oracle(held);Oracle(later);Oracle(camera_moved);Oracle(resized);
 // Reopen same source/new session epoch in a genuinely fresh renderer.
 {
  SceneRenderer renderer;const auto frame=bgfx::frame();
  Need(renderer.InitializeOwnedBoundedReviewedInspectionViewport(reopened,frame,error),"fresh actual bounded session renderer");
  Harness h{renderer,frame};renderer.SetCamera(camera);
  Need(renderer.PublishOwnedBoundedReviewedInspectionScene(reopened,C::Base,{},error),"actual cold bounded frame");
  const auto r=renderer.SubmitOwnedBoundedViewport(W,H,error);Need(r.has_value(),"actual cold candidate");
  CheckPhysical(*r,reopened,count);Need(h.Copy(r->color,W,H,true)==base.pixels,"same exact source cold scene raster");
 }
 std::cout<<"BoundedGpuActual count="<<count<<",physical_directed_pairs="<<count*(count-1)<<" | unsigned partial 1x, no shadows/full Fidelity/window admission\n";
}
// Separate explicit Base-only route. Reuse the exact independently verified
// bounded CPU scene, final surface solver and actual asynchronous readbacks.
using SFit=SceneRenderer::OwnedBoundedShadowFit;
bool SameFit(const SFit& a,const SceneRenderer::LegacyShadowMapFit& b){
 return a.transform==b.transform&&a.bias==b.bias&&a.width==b.width&&a.height==b.height&&a.depth_format==b.depth_format;
}
struct ShadowCapture {Captured image;Receipt evidence;};
Image ShadowLegacy(const ShadowCapture& capture,bool static_world,const NativeActorPhysicalPresentation::ActorPresentation* row,
 bool cast,SceneRenderer::LegacyShadowFitWitness* fit=nullptr)
{
 const auto& prepared=*capture.image.prepared;const auto& scene=prepared.Scene();
 auto grade=prepared.Grade()->Source()->Profile();
 if(!cast){
  if(grade.scene_shadows)grade.scene_shadows->actor_cast=false;
  if(grade.scene_shadow_override)grade.scene_shadow_override->actor_cast=false;
  for(auto& mood:grade.scene_moods)mood.shadows.actor_cast=false;
 }
 if(!static_world){
  grade.scene_shadows.reset();grade.scene_shadow_override.reset();
  for(auto& mood:grade.scene_moods)mood.shadows.strength=0.F;
 }
 SceneViewportTarget out;SceneRenderer r;
 Need(r.Initialize(scene->verified_owner->Geometry(),false),"actual independent identical signed world");
 if(row){
  const auto& owners=scene->actors->owners->actors;
  const auto owner=std::ranges::find(owners,row->receipt.id,&NativeActorPhysicalPresentation::SealedOwner::id);
  Need(owner!=owners.end()&&owner->asset&&row==scene->actors->Find(row->receipt.id),"actual same immutable role");
  std::vector<CharacterExpressionAmount> face;for(const auto& e:*row->face)face.push_back({e.id,e.weight});
  Need(r.SetCharacter(*owner->asset,row->receipt.origin)&&r.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
       r.SetCharacterPoseExpression(row->pose,face,!row->receipt.published,false),"actual independent exact pose/face/raw cloth");
  r.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
  const auto& contacts=r.CharacterGarmentContactResults();
  Need(!contacts.empty()&&std::ranges::all_of(contacts,[](const auto& c){return c.remaining_pairs==0;}),"actual independent final garment");
 }
 r.SetCamera(capture.image.observation);r.ApplyFidelity(grade);
 Need(r.ApplyActorMood(grade,{})&&r.ApplySceneMood(grade,{}),"actual Base grade");
 const auto w=capture.image.width,h=capture.image.height;
 const auto color=r.SubmitViewport(out,w,h);
 Need(bgfx::isValid(color)&&out.Width()==w&&out.Height()==h&&out.Samples()==1&&
      r.SceneShadowsActive()==static_world&&r.ActorShadowActive()==cast&&r.StaticShadowBuildCount()==unsigned(static_world)&&
      r.ActorShadowBuildCount()==unsigned(cast)&&r.PeerShadowBuildCount()==0,"actual independent 1x selected map activation");
 auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 struct Cleanup{bgfx::TextureHandle h;~Cleanup(){if(bgfx::isValid(h))bgfx::destroy(h);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{read};
 Need(bgfx::isValid(read),"actual independent readback target");
 bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});auto frame=bgfx::frame();
 Image pixels(std::size_t(w)*h);const auto ready=bgfx::read({.handle=read},pixels.data());
 Need(ready!=UINT32_MAX,"actual independent readback submitted");
 do{frame=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
 if(fit){const auto measured=r.InspectLegacyShadowFit();Need(measured&&bool(measured->actor_map)==cast,"actual completed independent map fit");*fit=*measured;}
 return pixels;
}
void ShadowOracle(const ShadowCapture& c)
{
 const auto& actual=c.image.pixels;const auto& evidence=c.evidence;
 const auto& scene=c.image.prepared->Scene();const unsigned n=scene->actors->actors.size();
 const auto w=c.image.width,h=c.image.height;
 const auto no_shadow=ShadowLegacy(c,false,nullptr,false);
 SceneRenderer::LegacyShadowFitWitness world_fit;
 const auto world=ShadowLegacy(c,true,nullptr,false,&world_fit);
 Need(evidence.static_fit&&evidence.static_shadow_bounds&&*evidence.static_shadow_bounds==world_fit.static_bounds&&SameFit(*evidence.static_fit,world_fit.static_map)&&actual.size()==world.size()&&world.size()==no_shadow.size(),"actual exact static bounds/fit and image dimensions");
 std::vector<Image> casts;std::vector<std::vector<bool>> support;
 std::vector<bool> used(world.size());std::vector<std::size_t> positive(n),marginal(n),core(n),same(n),visible(n);
 for(unsigned slot=0;slot<n;++slot){
  const auto& id=evidence.physical->ids[slot];const auto* row=scene->actors->Find(id);Need(row,"actual evidence stable slot ID");
  SceneRenderer::LegacyShadowFitWitness solo_fit,cast_fit;
  const auto solo=ShadowLegacy(c,true,row,false,&solo_fit);casts.push_back(ShadowLegacy(c,true,row,true,&cast_fit));
  Need(*evidence.static_shadow_bounds==solo_fit.static_bounds&&*evidence.static_shadow_bounds==cast_fit.static_bounds&&
       SameFit(*evidence.static_fit,solo_fit.static_map)&&SameFit(*evidence.static_fit,cast_fit.static_map)&&cast_fit.actor_map&&
       SameFit(evidence.actor_cast_fit[slot],*cast_fit.actor_map),"actual exact independently matched per-active map fit");
  support.emplace_back(world.size());
  for(std::size_t k=0;k<world.size();++k)if(solo[k]!=world[k]){
   Need(!used[k],"actual independent visible role supports disjoint");used[k]=support.back()[k]=true;++visible[slot];
  }
 }
 std::size_t outside=0,static_delta=0,mismatch=0,alpha=0;
 for(std::size_t k=0;k<world.size();++k)if(!used[k]){
  ++outside;static_delta+=world[k]!=no_shadow[k];alpha+=world[k][3]!=no_shadow[k][3];
  auto expected=world[k];
  for(unsigned i=0;i<n;++i){
   positive[i]+=casts[i][k]!=world[k];alpha+=casts[i][k][3]!=world[k][3];
   for(unsigned ch=0;ch<3;++ch)expected[ch]=std::min(expected[ch],casts[i][k][ch]);
  }
  mismatch+=actual[k]!=expected;alpha+=actual[k][3]!=world[k][3];
  for(unsigned i=0;i<n;++i){auto without=world[k];for(unsigned j=0;j<n;++j)if(i!=j)
    for(unsigned ch=0;ch<3;++ch)without[ch]=std::min(without[ch],casts[j][k][ch]);
   marginal[i]+=without!=expected;}
 }
 for(unsigned i=0;i<n;++i)for(unsigned y=1;y<h-1;++y)for(unsigned x=1;x<w-1;++x){
  bool inside=true;for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
   inside&=support[i][std::size_t(int(y)+dy)*w+std::size_t(int(x)+dx)];
  if(inside){++core[i];same[i]+=actual[std::size_t(y)*w+x]==casts[i][std::size_t(y)*w+x];}
 }
 std::cout<<"BoundedShadowUnion count="<<n<<",tick="<<scene->tick<<",outside="<<outside<<",static="<<static_delta<<",mismatch="<<mismatch<<",alpha="<<alpha<<'\n';
 bool direct=true;
 for(unsigned i=0;i<n;++i){
  std::cout<<"BoundedShadowRole tick="<<scene->tick<<",id="<<evidence.physical->ids[i]<<",visible="<<visible[i]<<",positive="<<positive[i]<<",marginal="<<marginal[i]<<",core="<<core[i]<<",same="<<same[i]<<'\n';
  direct&=visible[i]>=16&&positive[i]>=16&&marginal[i]>=16&&core[i]>=16&&same[i]*100>=core[i]*99;
 }
 Need(outside>100&&static_delta>=16&&mismatch==0&&alpha==0,"actual static causal world and exact independent cast union");
 Need(direct,"actual every bounded role positive/direct/marginal and opaque core; no masking substitution");
}
void ShadowPhysical(const Receipt& r,const Scene& scene,unsigned count)
{
 Need(r.physical&&r.physical->source==scene->actors&&r.reviewed_binding&&r.reviewed_inspection&&r.reviewed_inspection->Scene()==scene&&
      r.reviewed_binding->BoundPolicy()==B::Policy::BoundedCpuGradeOnly1xWorldAndActorShadows&&
      !r.reviewed_binding->UsesExactSignedProfile(),"actual exact bounded shadow-only binding");
 const auto& o=r.reviewed_binding->Omitted();const auto& source=scene->verified_owner->SelectedFidelity();
 const auto& g=r.reviewed_inspection->Grade()->Source()->Profile();
 Need(o.selected_id==source.id&&o.preset_sha256==source.signed_preset_sha256&&o.ramp_sha256==source.signed_ramp_sha256&&
      o.runtime_supersample==source.runtime_supersample&&!o.msaa&&!o.static_shadows&&!o.actor_cast&&o.shadow_channels.empty()&&
      o.actor_cast_channels.empty()&&r.reviewed_inspection->Grade()->Source()->Technical1xWorldAndActorShadowCompatible()&&
      g.scene_shadows==source.scene_shadows&&g.scene_shadow_override==source.scene_shadow_override&&g.scene_moods.size()==source.scene_moods.size()&&
      g.IndependentActorKeyLight()==source.IndependentActorKeyLight()&&g.SceneKeyLight()==source.SceneKeyLight(),"actual exact source numeric shadow styles and only original runtime2x omitted");
 for(unsigned i=0;i<g.scene_moods.size();++i)Need(g.scene_moods[i].id==source.scene_moods[i].id&&g.scene_moods[i].key==source.scene_moods[i].key&&
    g.scene_moods[i].shadows==source.scene_moods[i].shadows&&g.scene_moods[i].environment_tint_linear==source.scene_moods[i].environment_tint_linear&&
    g.scene_moods[i].sky_tint_linear==source.scene_moods[i].sky_tint_linear,"actual exact retained source mood fields, not execution");
 const auto& e=*r.physical;Need(e.ids==r.reviewed_binding->BoundedSlotIds()&&e.ids.size()==count&&e.garment.size()==count&&
      e.exposure_ticks.size()==count&&e.peer_body.size()==count*(count-1)&&r.reviewed_owner_exposure.size()==count,"actual active physical evidence no dummies");
 for(unsigned i=0;i<count;++i){const auto* row=scene->actors->Find(e.ids[i]);const auto& p=e.garment[i];
  Need(row&&row->raw_cloth&&p.vertices==row->raw_cloth->size()&&p.final_positions&&p.final_positions->size()==p.vertices&&e.exposure_ticks[i]==row->exposure_tick&&
      p.garment_triangles&&p.signed_body_triangles&&p.full_body_triangles>=p.signed_body_triangles&&p.solver.remaining_pairs==0&&
      p.measured_signed_pairs==0&&p.measured_full_body_pairs==0&&r.reviewed_owner_exposure[i]==r.reviewed_inspection->Grade()->ActorGrade().exposure,"actual final physical role garment");
 }
 for(const auto& p:e.peer_body)Need(p.body_triangles&&p.pairs==0,"actual every directed physical contact");
 Need(r.static_shadow_active&&r.actor_cast_active&&r.static_fit&&r.static_fit->width==2048&&r.static_fit->height==2048&&r.static_shadow_depth!=bgfx::kInvalidHandle&&
      r.static_shadow_build_count==r.static_fit->build_count&&r.actor_cast_fit.size()==count&&r.actor_cast_depth.size()==count&&
      r.actor_cast_rebuilt.size()==count&&r.actor_cast_build_count.size()==count,"actual active static + bounded caster maps");
 for(unsigned i=0;i<count;++i){
  Need(r.actor_cast_depth[i]!=bgfx::kInvalidHandle&&r.actor_cast_depth[i]!=r.static_shadow_depth&&r.actor_cast_fit[i].width==512&&
      r.actor_cast_fit[i].height==512&&r.actor_cast_build_count[i]==r.actor_cast_fit[i].build_count,"actual independent per-role map");
  for(unsigned j=0;j<i;++j)Need(r.actor_cast_depth[i]!=r.actor_cast_depth[j],"actual distinct caster maps");
 }
}
void TestShadows(const char* path,const char* sha,unsigned count)
{
 std::string error;auto owner=OpenReviewedBoundedPhysicalSceneV2(path,sha,error);if(!owner)throw std::runtime_error(error);
 const auto foreign_owner=OpenReviewedBoundedPhysicalSceneV2(path,sha,error);Need(foreign_owner&&foreign_owner!=owner,"actual independently reviewed same SHA");
 const auto open=[&](const Owner& o){auto s=Session::OpenBoundedDoorless(o,error);if(!s)throw std::runtime_error(error);return s;};
 auto session=open(owner);const auto first=Tick(*session);auto held=Tick(*session);Scene moved;
 for(unsigned t=3;t<=31;++t)moved=Tick(*session,-1.F);
 for(const auto& row:first->actors->actors)Need(held->actors->Find(row.receipt.id)->raw_cloth==row.raw_cloth&&moved->actors->Find(row.receipt.id)->exposure_tick>row.exposure_tick,"real held then changed pose exposure");
 session.reset();session=open(owner);const auto reopened=Tick(*session);session.reset();session=open(foreign_owner);const auto foreign=Tick(*session);session.reset();
 Need(first->actors->actors.size()==count&&reopened->actors->owners!=first->actors->owners&&foreign->verified_owner!=owner,"actual stable distinct source/actor epochs");
 auto old=B::Bind(first,B::Policy::BoundedCpuGradeOnly1xNoShadows,error);Need(bool(old),"old no-shadow remains actual distinct");
 auto old_grade=old->Prepare(first,C::Base,{},nullptr,error);Need(old_grade&&!old_grade->Grade()->Source()->Technical1xWorldAndActorShadowCompatible(),"old grade cannot be cast grade");
 Need(!B::Bind(first,B::Policy::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows,error)&&
      !B::Bind(first,B::Policy::InteractiveBasicDoorExactSelectedClassic2xValidation,error),"bounded cannot enter old 2x/full signed policies");
 ShadowCapture base,later;
 {
  SceneRenderer renderer;const auto frame=bgfx::frame();
  Need(!renderer.InitializeOwnedTrioReviewedInspectionViewport(first,B::Policy::BoundedCpuGradeOnly1xWorldAndActorShadows,frame,error),"old trio renderer refuses bounded casting even count3");
  if(!renderer.InitializeOwnedBoundedReviewedShadowViewport(first,frame,error))throw std::runtime_error(error);
  Harness h{renderer,frame};
  const auto resources=renderer.InspectOwnedBoundedResources();Need(resources&&resources->size()==count,"actual exact active resident count");
  for(unsigned i=0;i<count;++i){Need((*resources)[i].owner_slot==i+1&&!(*resources)[i].streams.empty()&&!(*resources)[i].indices.empty(),"actual resident role streams");
   for(unsigned j=0;j<i;++j){for(auto s:(*resources)[i].streams)Need(std::ranges::find((*resources)[j].streams,s)==(*resources)[j].streams.end(),"distinct exact streams");}}
  const auto render=[&](const Scene& scene,unsigned w,unsigned height,bool adopt){
   renderer.SetCamera(camera);
   if(!renderer.PublishOwnedBoundedReviewedInspectionScene(scene,C::Base,{},error))throw std::runtime_error(error);
   auto r=renderer.SubmitOwnedBoundedViewport(w,height,error);if(!r)throw std::runtime_error(error);
   ShadowPhysical(*r,scene,count);Need(r->width==w&&r->height==height&&r->frame==h.frame+1,"actual 1x bounded candidate");
   const auto prior=renderer.CommittedOwnedBoundedViewport();
   Need(!renderer.AcknowledgeOwnedBoundedFrame(h.frame+2,true)&&!renderer.AcknowledgeOwnedTrioFrame(h.frame+1,true)&&
       SameFront(prior,renderer.CommittedOwnedBoundedViewport()),"wrong ack cannot adopt actual bounded casting");
   auto pixels=h.Copy(r->color,w,height,adopt);
   if(adopt){auto actual=renderer.CommittedOwnedBoundedViewport();Need(actual&&actual->physical==r->physical&&actual->reviewed_inspection==r->reviewed_inspection&&actual->revision==r->revision,"actual complete committed shadow candidate");}
   else Need(SameFront(prior,renderer.CommittedOwnedBoundedViewport()),"actual shadow abort retains front");
   return ShadowCapture{{std::move(pixels),r->reviewed_inspection,camera,w,height},*r};
  };
  base=render(first,W,H,true);
  Need(base.evidence.static_shadow_rebuilt&&base.evidence.static_shadow_build_count==1&&std::ranges::all_of(base.evidence.actor_cast_rebuilt,[](bool b){return b;})&&
       std::ranges::all_of(base.evidence.actor_cast_build_count,[](auto n){return n==1;}),"actual initial all active maps built");
  const auto repeat=render(first,W,H,true);
  Need(repeat.image.pixels==base.image.pixels&&!repeat.evidence.static_shadow_rebuilt&&repeat.evidence.static_shadow_build_count==1&&
       std::ranges::none_of(repeat.evidence.actor_cast_rebuilt,[](bool b){return b;})&&repeat.evidence.actor_cast_build_count==base.evidence.actor_cast_build_count,
       "actual exact stable cache replay");
  const auto held_frame=render(held,W,H,true);Need(!held_frame.evidence.static_shadow_rebuilt&&held_frame.evidence.static_shadow_build_count==1,"actual held frame static cache");
  // Abort a genuinely changed physical candidate before its first adoption:
  // it overwrites resident caster maps, not merely a scratch color target.
  const auto held_front=renderer.CommittedOwnedBoundedViewport();
  const auto moved_abort=render(moved,W,H,false);
  Need(moved_abort.evidence.actor_cast_rebuilt[0]&&moved_abort.evidence.actor_cast_build_count[0]>held_frame.evidence.actor_cast_build_count[0]&&
       SameFront(held_front,renderer.CommittedOwnedBoundedViewport())&&h.Copy(held_front->color,W,H,false)==held_frame.image.pixels,
       "actual changed caster map abort retains exact held front");
  later=render(moved,W,H,true);
  Need(later.image.pixels==moved_abort.image.pixels&&Changes(base.image.pixels,later.image.pixels)>=16&&
       !moved_abort.evidence.static_shadow_rebuilt&&!later.evidence.static_shadow_rebuilt&&later.evidence.static_shadow_build_count==1,
       "actual moved replay exact, immutable world cached");
  for(unsigned i=0;i<count;++i){
   const bool overwritten=moved_abort.evidence.actor_cast_rebuilt[i];
   Need(moved_abort.evidence.actor_cast_build_count[i]==held_frame.evidence.actor_cast_build_count[i]+unsigned(overwritten)&&
        later.evidence.actor_cast_rebuilt[i]==overwritten&&
        later.evidence.actor_cast_build_count[i]==moved_abort.evidence.actor_cast_build_count[i]+unsigned(overwritten),
        "actual aborted caster overwrite invalidated and rebuilt exactly per slot");
  }
  const auto prior=renderer.CommittedOwnedBoundedViewport();
  const auto aborted=render(moved,RW,RH,false);
  Need(SameFront(prior,renderer.CommittedOwnedBoundedViewport())&&h.Copy(prior->color,W,H,false)==later.image.pixels,"actual resized abort keeps existing full pixels");
  const auto resized=render(moved,RW,RH,true);Need(resized.image.pixels==aborted.image.pixels,"actual resize replay exact after abort");
  const auto current=renderer.CommittedOwnedBoundedViewport();
  Need(!renderer.PublishOwnedBoundedReviewedInspectionScene(moved,C::Paired,"sunny",error),"actual unvalidated mood refused");
  h.Advance(false);
  for(const auto& invalid:{first,reopened,foreign}){
   Need(!renderer.PublishOwnedBoundedReviewedInspectionScene(invalid,C::Base,{},error),"actual stale/foreign actor epoch refused");
   h.Advance(false);Need(SameFront(current,renderer.CommittedOwnedBoundedViewport())&&h.Copy(current->color,RW,RH,false)==resized.image.pixels,"actual refusal preserves prior pixels");
  }
 }
 ShadowOracle(base);ShadowOracle(later);
 {
  SceneRenderer renderer;const auto f=bgfx::frame();Need(renderer.InitializeOwnedBoundedReviewedShadowViewport(reopened,f,error),"actual independent fresh shadow renderer");
  Harness h{renderer,f};renderer.SetCamera(camera);Need(renderer.PublishOwnedBoundedReviewedInspectionScene(reopened,C::Base,{},error),"actual cold route");
  const auto r=renderer.SubmitOwnedBoundedViewport(W,H,error);Need(r.has_value(),"actual cold candidate");
  ShadowPhysical(*r,reopened,count);Need(h.Copy(r->color,W,H,true)==base.image.pixels,"actual cold exact pixels");
 }
 std::cout<<"BoundedShadowActual count="<<count<<" | Base only, unsigned partial 1x, actual per-owner casting, no full signed/window admission\n";
}

}
int main(int argc,char** argv)
{
 if(argc!=4&&(argc!=5||std::string_view(argv[4])!="--shadows"))return 1;
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
 if(!bgfx::init(init))return 3;
 bool okay=false;
 try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");const auto count=std::stoul(argv[3]);Need(count>=1&&count<=4,"bounded exact count");if(argc==5)TestShadows(argv[1],argv[2],count);else Test(argv[1],argv[2],count);okay=true;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 bgfx::shutdown();return okay?0:4;
}
