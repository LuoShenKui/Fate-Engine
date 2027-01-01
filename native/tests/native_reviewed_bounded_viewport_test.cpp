// Actual sealed bounded CPU scene -> explicitly unsigned partial 1x
// viewport. No signed full Fidelity, window, hard-depth or cast admission.
#include "native_verified_physical_cpu_session.h"
#include "scene_renderer.h"
#include <algorithm>
#include <cmath>
#include <bx/math.h>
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
 // Opaque ticket retained beyond its source renderer to prove a same-source
 // new renderer cannot accept it, independent of matching revision/size.
 SceneRenderer::OwnedBoundedWindowTicketPtr foreign_ticket;
 {
  SceneRenderer renderer;const auto frame=bgfx::frame();
  Need(!renderer.InitializeOwnedTrioReviewedInspectionViewport(first,B::Policy::BoundedCpuGradeOnly1xNoShadows,frame,error),"old trio API refuses new bounded policy even three actors");
  Need(renderer.InitializeOwnedBoundedReviewedInspectionViewport(first,frame,error),"actual independent resident bounded renderer");
  Harness h{renderer,frame};
  Need(!renderer.EnableOwnedTrioReviewedWindowPresentation(error)&&
       renderer.EnableOwnedBoundedReviewedWindowPresentation(error)&&
       !renderer.EnableOwnedBoundedReviewedWindowPresentation(error)&&
       !renderer.CommittedOwnedBoundedWindowTicket()&&!renderer.LastAcknowledgedOwnedBoundedWindow()&&
       !renderer.CommittedOwnedTrioWindowTicket()&&
       !renderer.SubmitOwnedBoundedCommittedWindow({},W,H,error),
       "actual fresh bounded window ticket capability, no window/front or legacy ticket");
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
   const auto prior_ticket=renderer.CommittedOwnedBoundedWindowTicket();
   Need(!renderer.AcknowledgeOwnedBoundedFrame(h.frame+2U,true)&&!renderer.AcknowledgeOwnedTrioFrame(h.frame+1U,true)&&
        SameFront(front,renderer.CommittedOwnedBoundedViewport())&&
        renderer.CommittedOwnedBoundedWindowTicket()==prior_ticket&&
        !renderer.SubmitOwnedBoundedCommittedWindow(prior_ticket,w,height,error)&&
        !renderer.SubmitOwnedTrioCommittedWindow({},w,height,error),
        "wrong and old-mode ack cannot adopt pending bounded frame or queue pending window source");
   const auto pixels=h.Copy(r->color,w,height,adopt);
   const auto accepted_ticket=renderer.CommittedOwnedBoundedWindowTicket();
   if(adopt){const auto actual=renderer.CommittedOwnedBoundedViewport();Need(actual&&actual->reviewed_inspection==r->reviewed_inspection&&actual->physical==r->physical&&actual->revision==r->revision&&
       accepted_ticket&&accepted_ticket!=prior_ticket&&accepted_ticket->Revision()==r->revision&&
       accepted_ticket->SourceFrame()==r->frame&&accepted_ticket->Width()==w&&accepted_ticket->Height()==height,
       "actual committed exact complete bound scene and newly issued opaque ticket");
       Need(!renderer.SubmitOwnedBoundedCommittedWindow(prior_ticket,w,height,error)&&
            !renderer.SubmitOwnedBoundedCommittedWindow(accepted_ticket,0,height,error)&&
            !renderer.SubmitOwnedBoundedCommittedWindow(accepted_ticket,w+1,height,error),
            "actual stale/null or mismatched ticket dimensions refused");
       // Correct current ticket + exact committed dimensions must still
       // refuse the actual offscreen backend's absent/mismatched backbuffer.
       const auto* stats=bgfx::getStats();
       Need(!stats||stats->width!=w||stats->height!=height,
            "actual offscreen backbuffer absent or mismatched to current logical front");
       Need(!renderer.SubmitOwnedBoundedCommittedWindow(accepted_ticket,w,height,error)&&
            renderer.CommittedOwnedBoundedWindowTicket()==accepted_ticket&&
            SameFront(actual,renderer.CommittedOwnedBoundedViewport())&&
            !renderer.LastAcknowledgedOwnedBoundedWindow(),
            "actual exact current ticket refused by offscreen backbuffer guard");
       h.Advance(false);
       Need(renderer.CommittedOwnedBoundedWindowTicket()==accepted_ticket&&
            SameFront(actual,renderer.CommittedOwnedBoundedViewport())&&
            !renderer.LastAcknowledgedOwnedBoundedWindow(),
            "actual idle ack after refused offscreen presentation leaves no window receipt");}
   else Need(SameFront(front,renderer.CommittedOwnedBoundedViewport())&&accepted_ticket==prior_ticket,
             "actual aborted candidate preserves prior exact front and ticket");
   Need(!renderer.LastAcknowledgedOwnedBoundedWindow()&&!renderer.LastAcknowledgedOwnedTrioWindow(),
        "offscreen operation cannot report a native presentation");
   return Captured{pixels,r->reviewed_inspection,observation,w,height};
  };
  base=render(first,camera,W,H,true);
  foreign_ticket=renderer.CommittedOwnedBoundedWindowTicket();
  held=render(hold,camera,W,H,true);
  later=render(moved,camera,W,H,true);Need(Changes(base.pixels,later.pixels)>=16,"actual moved same-camera scene RGB");
  camera_moved=render(moved,shifted,W,H,true);Need(Changes(later.pixels,camera_moved.pixels)>=16,"actual independent moved-camera same-pose same-size RGB");
  const auto front=renderer.CommittedOwnedBoundedViewport();Need(front.has_value(),"actual complete prior front");
  const auto previous_ticket=renderer.CommittedOwnedBoundedWindowTicket();
  Need(previous_ticket&&!renderer.SubmitOwnedBoundedCommittedWindow(previous_ticket,RW,RH,error),
       "actual resize cannot present old differently sized front");

  Need(renderer.PublishOwnedBoundedReviewedInspectionScene(moved,C::Base,{},error)&&!renderer.SubmitOwnedBoundedViewport(0,RH,error),"invalid bounded resize rejects without adoption");
  h.Advance(false);
  Need(SameFront(front,renderer.CommittedOwnedBoundedViewport())&&renderer.CommittedOwnedBoundedWindowTicket()==previous_ticket&&
       h.Copy(front->color,W,H,false)==camera_moved.pixels,"actual invalid resize preserves prior front pixels and ticket");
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
  Need(!renderer.CommittedOwnedTrioViewport()&&!renderer.CommittedOwnedTrioWindowTicket(),"old fixed receipt remains unavailable");
  const auto resized_ticket=renderer.CommittedOwnedBoundedWindowTicket();
  Need(resized_ticket&&resized_ticket->Width()==RW&&resized_ticket->Height()==RH,
       "actual resized adopted ticket retains exact dimensions");

 }
 // Exclusive owned renderer retired before independent actual legacy
 // controls; no simultaneous geometry owners or modified source model.
 Oracle(base);Oracle(held);Oracle(later);Oracle(camera_moved);Oracle(resized);
 // Reopen same source/new session epoch in a genuinely fresh renderer.
 {
  SceneRenderer renderer;const auto frame=bgfx::frame();
  Need(renderer.InitializeOwnedBoundedReviewedInspectionViewport(reopened,frame,error)&&
       renderer.EnableOwnedBoundedReviewedWindowPresentation(error),"fresh actual bounded session renderer and ticket source");
  Harness h{renderer,frame};renderer.SetCamera(camera);
  Need(renderer.PublishOwnedBoundedReviewedInspectionScene(reopened,C::Base,{},error),"actual cold bounded frame");
  const auto r=renderer.SubmitOwnedBoundedViewport(W,H,error);Need(r.has_value(),"actual cold candidate");
  CheckPhysical(*r,reopened,count);Need(h.Copy(r->color,W,H,true)==base.pixels,"same exact source cold scene raster");
  const auto ticket=renderer.CommittedOwnedBoundedWindowTicket();
  Need(ticket&&foreign_ticket&&ticket!=foreign_ticket&&ticket->Revision()==foreign_ticket->Revision()&&
       ticket->Width()==foreign_ticket->Width()&&ticket->Height()==foreign_ticket->Height()&&
       !renderer.SubmitOwnedBoundedCommittedWindow(foreign_ticket,W,H,error)&&
       !renderer.SubmitOwnedBoundedCommittedWindow(ticket,RW,RH,error)&&
       !renderer.LastAcknowledgedOwnedBoundedWindow()&&
       renderer.CommittedOwnedBoundedWindowTicket()==ticket,
       "actual independent renderer rejects foreign and wrong-size presentation without changing front");
  std::cout<<"BoundedWindowTicket count="<<count<<",revision="<<ticket->Revision()
      <<",source_frame="<<ticket->SourceFrame()<<" | actual offscreen ticket lifecycle only; no window presentation\n";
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

// Actual verified physical tagged route, independent of the dry synthetic
// owner and the old bounded ordinary/cast routes.
using TaggedReceipt=SceneRenderer::OwnedBoundedTaggedPhysicalViewportReceipt;
using TaggedReveal=SceneRenderer::OwnedBoundedTaggedReveal;
using V3=std::array<float,3>;
struct TaggedHarness {
 SceneRenderer& renderer;std::uint32_t frame;
 ~TaggedHarness(){const auto f=bgfx::frame();(void)renderer.AcknowledgeOwnedBoundedTaggedPhysicalFrame(f,false);}
 void Advance(bool adopt){const auto f=bgfx::frame();const bool ack=renderer.AcknowledgeOwnedBoundedTaggedPhysicalFrame(f,adopt);const bool ordered=f==frame+1;frame=f;Need(ordered&&ack,"actual physical tagged frame ack");}
 Image Copy(bgfx::TextureHandle source,unsigned w,unsigned h,bool adopt){
  auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
  struct Cleanup{bgfx::TextureHandle t;~Cleanup(){if(bgfx::isValid(t))bgfx::destroy(t);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{read};
  Need(bgfx::isValid(source)&&bgfx::isValid(read),"actual physical tagged readback target");
  bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=source});Advance(adopt);
  Image pixels(std::size_t(w)*h);const auto ready=bgfx::read({.handle=read},pixels.data());
  Need(ready!=UINT32_MAX,"actual physical tagged readback submitted");bool ack=true;
  do{const auto f=bgfx::frame();const bool accepted=renderer.AcknowledgeOwnedBoundedTaggedPhysicalFrame(f,false);ack&=f==frame+1&&accepted;frame=f;}
  while(!fate::npr::TrioReadbackFrameReached(frame,ready));Need(ack,"actual physical tagged readback drain");return pixels;
 }
};
struct TaggedCapture {
 Image pixels;TaggedReceipt receipt;CameraPlacement observation;Image logical;
 unsigned RawWidth()const{return receipt.supersample_active?receipt.raster_width:receipt.width;}
 unsigned RawHeight()const{return receipt.supersample_active?receipt.raster_height:receipt.height;}
 const Image& Logical()const{return receipt.supersample_active?logical:pixels;}
};
using TaggedRaster=SceneRenderer::OwnedBoundedTaggedRasterWitness;
using TaggedRole=SceneRenderer::OwnedBoundedTaggedAttachmentRole;
void CheckTaggedRaster(const TaggedReceipt& r,const TaggedRaster& raw,const std::optional<TaggedReceipt>& front)
{
 const unsigned n=r.ids.size();
 Need(r.supersample_active&&r.raster_width==2*r.width&&r.raster_height==2*r.height&&
      raw.frame==r.frame&&raw.width==r.raster_width&&raw.height==r.raster_height&&raw.color.idx!=r.color.idx&&
      raw.count==3+2*n+unsigned(bool(front))&&r.shadows,"actual 2x raw/logical and exact counted active attachment roles");
 std::array<bool,12> roles{};std::vector<unsigned> fbs,tex;
 for(unsigned i=0;i<raw.count;++i){
  const auto& a=raw.attachments[i];const auto role=unsigned(a.role);
  Need(role<roles.size()&&!roles[role]&&a.samples==1&&a.color_format==bgfx::TextureFormat::RGBA8&&
       a.framebuffer!=bgfx::kInvalidHandle&&a.color!=bgfx::kInvalidHandle&&a.depth!=bgfx::kInvalidHandle&&a.color!=a.depth&&
       std::ranges::find(fbs,a.framebuffer)==fbs.end()&&std::ranges::find(tex,a.color)==tex.end()&&
       std::ranges::find(tex,a.depth)==tex.end(),"actual distinct all framebuffer and color/depth attachments");
  roles[role]=true;fbs.push_back(a.framebuffer);tex.push_back(a.color);tex.push_back(a.depth);
  const bgfx::FrameBufferHandle fb{a.framebuffer};
  Need(bgfx::getTexture(fb,0).idx==a.color&&bgfx::getTexture(fb,1).idx==a.depth,"actual attachment handle witness");
  if(a.role==TaggedRole::Raster)Need(a.color==raw.color.idx&&a.width==raw.width&&a.height==raw.height&&
      (a.depth_format==bgfx::TextureFormat::D32FS8||a.depth_format==bgfx::TextureFormat::D24S8),"actual raw single sample stencil");
  else {
   Need(a.depth_format==bgfx::TextureFormat::D32F,"actual nonstencil D32F attachment");
   if(a.role==TaggedRole::Front)Need(front&&a.color==front->color.idx&&a.width==front->width&&a.height==front->height,"actual independent prior logical front");
   else if(a.role==TaggedRole::LogicalScratch)Need(a.color==r.color.idx&&a.width==r.width&&a.height==r.height,"actual logical scratch");
   else if(a.role==TaggedRole::StaticShadow)Need(a.depth==r.shadows->static_shadow_depth&&a.width==2048&&a.height==2048,"actual same-size static shadow");
   else if(role>=unsigned(TaggedRole::Hard0)&&role<=unsigned(TaggedRole::Hard3)){
    const auto slot=role-unsigned(TaggedRole::Hard0);
    Need(slot<n&&a.depth==r.hard_depth[slot]&&a.framebuffer==r.hard_framebuffer[slot]&&a.width==raw.width&&a.height==raw.height,
         "actual owned 2x sampled hard map");
   }else{
    const auto slot=role-unsigned(TaggedRole::Caster0);
    Need(slot<n&&a.depth==r.shadows->actor_cast_depth[slot]&&a.width==512&&a.height==512,"actual unchanged local caster map");
   }
  }
 }
 Need(roles[unsigned(TaggedRole::Front)]==bool(front)&&roles[unsigned(TaggedRole::LogicalScratch)]&&
      roles[unsigned(TaggedRole::Raster)]&&roles[unsigned(TaggedRole::StaticShadow)],"actual all active primary attachment roles");
 for(unsigned i=0;i<4;++i)Need(roles[unsigned(TaggedRole::Hard0)+i]==(i<n)&&roles[unsigned(TaggedRole::Caster0)+i]==(i<n),
     "actual active hard/cast maps, no dummy");
 std::cout<<"CombinedTagged2xAttachments count="<<n<<",fb="<<fbs.size()<<",textures="<<tex.size()<<'\n';
}
std::pair<Image,Image> CopyTaggedBoth(TaggedHarness& h,const TaggedReceipt& r,const TaggedRaster& raw,bool adopt)
{
 struct Targets{bgfx::TextureHandle low,high;~Targets(){if(bgfx::isValid(low))bgfx::destroy(low);if(bgfx::isValid(high))bgfx::destroy(high);
     bgfx::resetView(fate::npr::viewport_resolve);}} reads{
     bgfx::createTexture2D(r.width,r.height,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK),
     bgfx::createTexture2D(raw.width,raw.height,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK)};
 Need(bgfx::isValid(reads.low)&&bgfx::isValid(reads.high)&&reads.low.idx!=reads.high.idx&&r.frame==raw.frame,
      "actual same queued frame distinct readback destinations");
 Image low(std::size_t(r.width)*r.height),high(std::size_t(raw.width)*raw.height);
 bgfx::blit(fate::npr::viewport_resolve,{.handle=reads.low},{.handle=r.color});
 bgfx::blit(fate::npr::viewport_resolve,{.handle=reads.high},{.handle=raw.color});
 const auto first=bgfx::frame();bool ack=h.renderer.AcknowledgeOwnedBoundedTaggedPhysicalFrame(first,adopt)&&first==h.frame+1;h.frame=first;
 const auto l=bgfx::read({.handle=reads.low},low.data()),q=bgfx::read({.handle=reads.high},high.data());
 // A rejected read queues nothing. Drain any other actual pending read
 // before releasing buffers, even if acknowledgement/one read failed.
 do{const auto f=bgfx::frame();const bool accepted=h.renderer.AcknowledgeOwnedBoundedTaggedPhysicalFrame(f,false);
  ack&=accepted&&f==h.frame+1;h.frame=f;
 }while((l!=UINT32_MAX&&!fate::npr::TrioReadbackFrameReached(h.frame,l))||
        (q!=UINT32_MAX&&!fate::npr::TrioReadbackFrameReached(h.frame,q)));
 Need(ack&&l!=UINT32_MAX&&q!=UINT32_MAX&&!h.renderer.InspectPendingOwnedBoundedTaggedRaster(),
      "actual dual readback completed, raw borrow revoked");
 return {std::move(high),std::move(low)};
}
void TaggedResolveOracle(const TaggedCapture& c)
{
 const unsigned w=c.receipt.width,h=c.receipt.height,rw=c.RawWidth();
 Need(c.receipt.supersample_active&&rw==2*w&&c.RawHeight()==2*h&&
      c.pixels.size()==std::size_t(rw)*c.RawHeight()&&c.logical.size()==std::size_t(w)*h,"actual doubled RGBA8 source and logical target");
 unsigned mixed=0,max_error=0;std::array<unsigned,4> bad{};
 for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
  const auto k=std::size_t(y*2)*rw+x*2;const auto& a=c.pixels[k];const auto& b=c.pixels[k+1];
  const auto& d=c.pixels[k+rw];const auto& e=c.pixels[k+rw+1];const auto& logical=c.logical[std::size_t(y)*w+x];
  mixed+=a!=b||a!=d||a!=e;
  for(unsigned ch=0;ch<4;++ch){
   const auto expected=(unsigned(a[ch])+b[ch]+d[ch]+e[ch]+2U)/4U;
   const auto delta=unsigned(std::abs(int(expected)-int(logical[ch])));max_error=std::max(max_error,delta);bad[ch]+=delta>1;
  }
 }
 std::cout<<"CombinedTagged2xResolve mixed="<<mixed<<",max_error="<<max_error<<",bad="<<bad[0]<<'/'<<bad[1]<<'/'<<bad[2]<<'/'<<bad[3]<<'\n';
 Need(mixed>=16&&std::ranges::all_of(bad,[](auto v){return v==0;}),"actual independent four raw linear RGBA taps per logical pixel");
}
void TaggedLogicalReveal(const TaggedCapture& off,const TaggedCapture& on,bool close=true)
{
 const unsigned w=off.receipt.width,h=off.receipt.height,rw=off.RawWidth();
 Need(off.receipt.supersample_active&&on.receipt.supersample_active&&off.logical.size()==on.logical.size(),"actual matched logical reveal pair");
 unsigned changed=0,full_cells=0,outside=0,alpha=0;
 for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){const auto k=std::size_t(2*y)*rw+2*x,p=std::size_t(y)*w+x;
  const unsigned n=unsigned(off.pixels[k]!=on.pixels[k])+unsigned(off.pixels[k+1]!=on.pixels[k+1])+
    unsigned(off.pixels[k+rw]!=on.pixels[k+rw])+unsigned(off.pixels[k+rw+1]!=on.pixels[k+rw+1]);
  const bool delta=off.logical[p]!=on.logical[p];changed+=delta;full_cells+=n==4&&delta;outside+=delta&&!n;alpha+=off.logical[p][3]!=on.logical[p][3];
 }
 std::cout<<"CombinedTagged2xLogicalReveal changed="<<changed<<",full_cells="<<full_cells<<",outside="<<outside<<",alpha="<<alpha<<'\n';
 Need(changed>=16&&full_cells>=(close?16U:1U)&&outside==0&&alpha==0,"actual logical reveal positive, no unsupported raw cells or alpha change");
}

V3 WorldPoint(V3 p,const NativeActorPhysicalPresentation::ActorReceipt& r){
 // Exact same pinned bx model transform as CharacterGpu::Submit; its yaw
 // maps +Z to (-sin(yaw),0,cos(yaw)), not the mirrored old test formula.
 float model[16];bx::mtxSRT(model,1,1,1,0,r.yaw,0,r.origin[0],r.origin[1],r.origin[2]);
 const auto q=bx::mul(bx::Vec3{p[0],p[1],p[2]},model);return {q.x,q.y,q.z};
}
V3 PriorMirroredWorldPoint(V3 p,const NativeActorPhysicalPresentation::ActorReceipt& r){
 // Diagnostic only: reconstruct the failed e8e69b1 camera, never submit it.
 const float c=std::cos(r.yaw),s=std::sin(r.yaw);
 return {r.origin[0]+c*p[0]+s*p[2],r.origin[1]+p[1],r.origin[2]-s*p[0]+c*p[2]};
}
const SkinnedCharacter& ExactAsset(const Scene& scene,std::string_view id){
 const auto& owners=scene->actors->owners->actors;const auto i=std::ranges::find(owners,id,&NativeActorPhysicalPresentation::SealedOwner::id);
 Need(i!=owners.end()&&i->asset,"actual exact sealed marker owner");return *i->asset;
}
std::vector<V3> MarkerPoints(const Scene& scene,std::string_view id,std::string_view material,bool prior_mirrored=false){
 const auto* row=scene->actors->Find(id);Need(row,"actual marker role");const auto& asset=ExactAsset(scene,id);
 std::vector<V3> points;
 for(const auto& p:asset.primitives){if(!p.material||asset.materials[*p.material].name!=material)continue;
  const auto& stream=asset.vertex_streams[p.vertex_stream];std::vector<bool> consumed(stream.size());
  for(auto i:p.indices){Need(i<stream.size(),"actual marker index");if(consumed[i])continue;consumed[i]=true;
   const auto pt=SkinPosition(stream[i],asset.skins[p.skin],row->pose);Need(pt.has_value(),"actual posed indexed marker");points.push_back(prior_mirrored?PriorMirroredWorldPoint(*pt,row->receipt):WorldPoint(*pt,row->receipt));}
 }
 Need(points.size()>=4,"actual positive marker primitive");return points;
}
V3 Center(const std::vector<V3>& points){V3 c{};for(const auto& x:points)for(unsigned j=0;j<3;++j)c[j]+=x[j]/float(points.size());return c;}
CameraPlacement MarkerCamera(const Scene& scene,std::string_view id,bool prior_mirrored=false){
 const auto line=MarkerPoints(scene,id,"Trio.Reveal",prior_mirrored);const auto c=Center(line);
 const auto sub=[](const V3& a,const V3& b){return V3{a[0]-b[0],a[1]-b[1],a[2]-b[2]};};
 const auto a=sub(line[1],line[0]),b=sub(line[2],line[0]);
 V3 normal{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
 const float len=std::hypot(normal[0],normal[1],normal[2]);Need(len>1e-5F,"actual geometric marker front");
 const auto front=sub(Center(MarkerPoints(scene,id,"Trio.Bangs",prior_mirrored)),c);
 const float side=normal[0]*front[0]+normal[1]*front[1]+normal[2]*front[2];Need(std::abs(side)>1e-8F,"actual nearer bangs plane");
 for(auto& x:normal)x*=side>0?1.F/len:-1.F/len;
 // Inspection camera only, derived from actual posed marker, no actor/world
 // relocation. Real sightline occlusion is preserved.
 return {{c[0]+.55F*normal[0],c[1]+.55F*normal[1],c[2]+.55F*normal[2]},c,true};
}
// Log the actual signed posed face-field front gate used by the renderer.
// This is a diagnostic of the prior vs corrected camera, not a replacement
// for the actual independent pixel/shading/occlusion test below.
float RevealFacingCosine(const Scene& scene,std::string_view id,const CameraPlacement& observation){
 const auto* row=scene->actors->Find(id);Need(row,"actual signed role for view diagnostic");
 const auto& asset=ExactAsset(scene,id);std::optional<std::uint32_t> head;
 for(const auto& m:asset.materials)if(m.face_field){
  Need(!head||*head==m.face_field->head,"actual unique signed face field anchor");head=m.face_field->head;
 }
 Need(head&&*head<row->pose.size()&&*head<asset.bind_world.size(),"actual signed posed head anchor");
 float model[16],inverse[16],delta[16],posed_model[16];
 const auto& r=row->receipt;bx::mtxSRT(model,1,1,1,0,r.yaw,0,r.origin[0],r.origin[1],r.origin[2]);
 bx::mtxInverse(inverse,asset.bind_world[*head].data());bx::mtxMul(delta,inverse,row->pose[*head].data());
 bx::mtxMul(posed_model,delta,model);const float facing=asset.faces_negative_z?-1.F:1.F;
 const bx::Vec3 normal{posed_model[8]*facing,posed_model[9]*facing,posed_model[10]*facing};
 const auto& h=row->pose[*head];const auto pivot=bx::mul(bx::Vec3{h[12],h[13],h[14]},model);
 const auto toward=bx::sub(bx::Vec3{observation.eye[0],observation.eye[1],observation.eye[2]},pivot);
 const float denom=std::sqrt(bx::dot(normal,normal)*bx::dot(toward,toward));
 Need(std::isfinite(denom)&&denom>1e-6F,"actual finite posed head facing cosine");
 const auto cosine=bx::dot(normal,toward)/denom;Need(std::isfinite(cosine),"actual finite facing cosine");return cosine;
}
// Independent exact signed posed OwnBlock primitive projection. Use actual
// indexed triangle topology, not a rectangular pixel guess. A shared
// diagonal is internal, while the four exterior edges all need a positive
// pixel-center margin. No raster/image output enters this preflight.
struct StripeCoverage {
 int x{},y{};
 std::array<bool,9> inside{};
 std::array<double,9> margin{};
 unsigned covered{};
};
StripeCoverage ProjectStripeCoverage(const SceneRenderer& renderer,const Scene& scene,std::string_view id,unsigned w,unsigned h)
{
 const auto* row=scene->actors->Find(id);Need(row,"actual signed stripe role");
 const auto& asset=ExactAsset(scene,id);
 using Point=std::array<double,2>;
 struct Edge{Point a,b;double orientation;unsigned uses;};
 std::map<std::pair<unsigned,unsigned>,Edge> edges;
 std::map<unsigned,Point> projected;
 std::array<std::array<Point,3>,2> triangles{};
 const auto orient=[](const Point& a,const Point& b,const Point& p){
  return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0]);};
 unsigned primitives=0;
 for(const auto& p:asset.primitives){
  if(!p.material||asset.materials[*p.material].name!="Trio.OwnBlock")continue;
  Need(++primitives==1&&p.indices.size()==6,"actual one signed two-triangle own opaque stripe");
  const auto& stream=asset.vertex_streams[p.vertex_stream];
  for(auto index:p.indices){
   Need(index<stream.size(),"actual stripe index in stream");
   if(projected.contains(index))continue;
   const auto pt=SkinPosition(stream[index],asset.skins[p.skin],row->pose);Need(pt.has_value(),"actual posed stripe point");
   const auto q=renderer.ProjectViewport(w,h,WorldPoint(*pt,row->receipt));Need(q.has_value(),"actual stripe point in projective depth domain");
   const auto px=double((*q)[0])*w,py=double(bgfx::getCaps()->originBottomLeft?1.F-(*q)[1]:(*q)[1])*h;
   Need(std::isfinite(px)&&std::isfinite(py),"actual finite stripe projection");
   projected.emplace(index,Point{px,py});
  }
  for(unsigned t=0;t<2;++t){
   auto& tri=triangles[t];for(unsigned j=0;j<3;++j)tri[j]=projected.at(p.indices[3*t+j]);
   const auto area=orient(tri[0],tri[1],tri[2]);Need(std::abs(area)>1e-6,"actual nondegenerate projected stripe triangle");
   for(unsigned j=0;j<3;++j){
    const auto a=p.indices[3*t+j],b=p.indices[3*t+(j+1)%3];
    const std::pair<unsigned,unsigned> key{std::min(a,b),std::max(a,b)};
    const auto [it,created]=edges.emplace(key,Edge{tri[j],tri[(j+1)%3],area>0?1.:-1.,1});
    if(!created){Need(it->second.uses==1&&it->second.a==tri[(j+1)%3]&&it->second.b==tri[j],
       "actual opposite shared stripe diagonal");++it->second.uses;}
   }
  }
 }
 Need(primitives==1&&projected.size()==4&&edges.size()==5,"actual four posed stripe vertices and five indexed edges");
 unsigned exterior=0;for(const auto& [key,edge]:edges)exterior+=edge.uses==1;
 Need(exterior==4,"actual four exterior stripe edges");
 const auto center=renderer.ProjectViewport(w,h,Center(MarkerPoints(scene,id,"Trio.OwnBlock")));
 Need(center.has_value(),"actual projected stripe center");
 StripeCoverage out;
 out.x=int((*center)[0]*w);out.y=int((bgfx::getCaps()->originBottomLeft?1.F-(*center)[1]:(*center)[1])*h);
 Need(out.x>2&&out.x<int(w)-2&&out.y>2&&out.y<int(h)-2,"actual stripe sample grid in image");
 unsigned k=0;
 for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx,++k){
  const Point sample{out.x+dx+.5,out.y+dy+.5};
  bool triangle_hit=false;
  for(const auto& tri:triangles){
   const auto sign=orient(tri[0],tri[1],tri[2])>0?1.:-1.;
   bool hit=true;for(unsigned j=0;j<3;++j)hit&=sign*orient(tri[j],tri[(j+1)%3],sample)>=-1e-7;
   triangle_hit|=hit;
  }
  double margin=1e9;
  for(const auto& [key,edge]:edges)if(edge.uses==1){
   const auto length=std::hypot(edge.b[0]-edge.a[0],edge.b[1]-edge.a[1]);Need(length>1e-6,"actual nondegenerate stripe exterior");
   margin=std::min(margin,edge.orientation*orient(edge.a,edge.b,sample)/length);
  }
  out.inside[k]=triangle_hit;out.margin[k]=margin;
  out.covered+=triangle_hit&&margin>.01;
 }
 std::cout<<"CombinedStripeProjection id="<<id<<",size="<<w<<'x'<<h<<",center="<<out.x<<'/'<<out.y<<",covered_margin="<<out.covered<<'\n';
 return out;
}
struct TaggedLegacyImage {Image pixels;std::optional<std::array<float,2>> stripe;std::optional<SceneRenderer::LegacyShadowFitWitness> fit;};
TaggedLegacyImage TaggedLegacy(const TaggedCapture& reference,std::string_view id={},bool reveal=false,bool swap_rank=false,
 bool static_world=false,bool actor_cast=false)
{
 const auto& candidate=*reference.receipt.reviewed_inspection;const auto& scene=candidate.Scene();auto grade=candidate.Grade()->Source()->Profile();
 Need(!actor_cast||(static_world&&!id.empty()),"independent actual solo caster only");
 if(!static_world){grade.scene_shadows.reset();grade.scene_shadow_override.reset();}
 else if(!actor_cast){if(grade.scene_shadows)grade.scene_shadows->actor_cast=false;if(grade.scene_shadow_override)grade.scene_shadow_override->actor_cast=false;}
 std::optional<SkinnedCharacter> counterfactual;SceneViewportTarget target;SceneRenderer renderer;
 Need(renderer.Initialize(scene->verified_owner->Geometry(),false),"actual independent exact source signed world");
 if(!id.empty()){
  const auto* row=scene->actors->Find(id);Need(row,"actual independent role");const auto* asset=&ExactAsset(scene,id);
  if(swap_rank){
   // Independent legacy-only rank sensitivity control; the retained verified
   // source, geometry, pose, cloth and main owned frame are never modified.
   counterfactual=*asset;std::vector<CharacterEyeOverlayStack*> ranks;
   for(auto& m:counterfactual->materials)if(m.eye_overlay_stack)ranks.push_back(&*m.eye_overlay_stack);
   Need(ranks.size()==2&&ranks[0]->group==ranks[1]->group&&ranks[0]->rank!=ranks[1]->rank,"actual two authored rank records");
   std::swap(ranks[0]->rank,ranks[1]->rank);asset=&*counterfactual;
  }
  std::vector<CharacterExpressionAmount> face;for(const auto& e:*row->face)face.push_back({e.id,e.weight});
  Need(renderer.SetCharacter(*asset,row->receipt.origin)&&renderer.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
       renderer.SetCharacterPoseExpression(row->pose,face,!row->receipt.published,false),"actual independent Ozz/face/raw cloth");
  renderer.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
  const auto& contacts=renderer.CharacterGarmentContactResults();
  Need(!contacts.empty()&&std::ranges::all_of(contacts,[](const auto& c){return c.remaining_pairs==0;}),"actual independent final garment");
 }
 renderer.SetCamera(reference.observation);renderer.ApplyFidelity(grade);
 Need(renderer.ApplyActorMood(grade,{})&&renderer.ApplySceneMood(grade,{}),"actual independent exact Base grade");
 renderer.SetCharacterFaceLayersEnabled(reveal);
 const auto w=reference.RawWidth(),h=reference.RawHeight();
 std::optional<std::array<float,2>> stripe;
 if(!id.empty())stripe=renderer.ProjectViewport(w,h,Center(MarkerPoints(scene,id,"Trio.OwnBlock")));
 const auto color=reference.receipt.supersample_active?
     renderer.SubmitViewport(target,reference.receipt.width,reference.receipt.height,true,nullptr,true):
     renderer.SubmitViewport(target,w,h,false);
 Need(bgfx::isValid(color)&&target.Width()==w&&target.Height()==h&&target.Samples()==1&&renderer.SceneShadowsActive()==static_world&&renderer.ActorShadowActive()==actor_cast&&
      renderer.StaticShadowBuildCount()==unsigned(static_world)&&renderer.ActorShadowBuildCount()==unsigned(actor_cast),"actual legacy 1x explicitly selected shadow mode");
 auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 struct Cleanup{bgfx::TextureHandle t;~Cleanup(){if(bgfx::isValid(t))bgfx::destroy(t);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{read};
 Need(bgfx::isValid(read),"actual independent tagged copy");
 bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});auto frame=bgfx::frame();
 Image pixels(std::size_t(w)*h);const auto ready=bgfx::read({.handle=read},pixels.data());Need(ready!=UINT32_MAX,"actual independent readback");
 do{frame=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
 auto fit=renderer.InspectLegacyShadowFit();Need(!static_world||(fit&&bool(fit->actor_map)==actor_cast),"actual completed independent tagged shadow map fit");
 return {std::move(pixels),stripe,fit};
}
std::size_t TaggedProof(const TaggedCapture& zero,const TaggedCapture& reveal,std::string_view id,bool shadows=false,
                        const StripeCoverage* coverage=nullptr,bool historical_coverage_failure=false)
{
 Need(zero.receipt.reviewed_inspection->Scene()==reveal.receipt.reviewed_inspection->Scene()&&zero.receipt.width==reveal.receipt.width&&
      zero.receipt.height==reveal.receipt.height&&zero.RawWidth()==reveal.RawWidth()&&zero.RawHeight()==reveal.RawHeight()&&zero.observation.eye==reveal.observation.eye&&zero.observation.target==reveal.observation.target,
      "actual same signed CPU tick and same close inspection");
 const auto off=TaggedLegacy(zero,id,false,false,shadows,shadows),on=TaggedLegacy(zero,id,true,false,shadows,shadows),swapped=TaggedLegacy(zero,id,false,true,shadows,shadows);
 if(shadows){
  Need(zero.receipt.shadows&&reveal.receipt.shadows,"actual combined tagged frames carry shadow evidence");
  const auto& f=*zero.receipt.shadows;const auto& q=*reveal.receipt.shadows;
  const auto slot=std::ranges::find(zero.receipt.ids,id);Need(slot!=zero.receipt.ids.end(),"actual tagged cast slot");
  const auto i=std::size_t(slot-zero.receipt.ids.begin());
  Need(f.static_fit&&q.static_fit&&f.static_fit==q.static_fit&&f.actor_cast_fit==q.actor_cast_fit&&
       off.fit&&on.fit&&swapped.fit&&off.fit->actor_map&&on.fit->actor_map&&swapped.fit->actor_map&&
       SameFit(*f.static_fit,off.fit->static_map)&&SameFit(*f.static_fit,on.fit->static_map)&&SameFit(*f.static_fit,swapped.fit->static_map)&&
       SameFit(f.actor_cast_fit[i],*off.fit->actor_map)&&SameFit(f.actor_cast_fit[i],*on.fit->actor_map)&&
       SameFit(f.actor_cast_fit[i],*swapped.fit->actor_map),"actual same-camera reveal and independent static/caster fit equality");
 }
 Need(off.stripe&&on.stripe==off.stripe&&off.pixels.size()==zero.pixels.size(),"actual same projected stripe and dimensions");
 const auto w=zero.RawWidth(),h=zero.RawHeight();
 const int x=int((*off.stripe)[0]*w),y=int((bgfx::getCaps()->originBottomLeft?1.F-(*off.stripe)[1]:(*off.stripe)[1])*h);
 Need(x>2&&x<int(w)-2&&y>2&&y<int(h)-2,"actual stripe in camera frame");
 std::size_t visible=0,legacy_visible=0,left=0,right=0,rank=0,alpha=0,mismatch=0,rank_mismatch=0,stripe_mismatch=0;
 for(std::size_t k=0;k<off.pixels.size();++k){
  const bool own=off.pixels[k]!=on.pixels[k];const bool actual=zero.pixels[k]!=reveal.pixels[k];legacy_visible+=own;
  alpha+=zero.pixels[k][3]!=reveal.pixels[k][3]||off.pixels[k][3]!=on.pixels[k][3]||off.pixels[k][3]!=swapped.pixels[k][3];
  mismatch+=actual!=own||(own&&(zero.pixels[k]!=off.pixels[k]||reveal.pixels[k]!=on.pixels[k]));
  if(actual){++visible;left+=int(k%w)<x-1;right+=int(k%w)>x+1;}
  if(off.pixels[k]!=swapped.pixels[k]){++rank;rank_mismatch+=zero.pixels[k]!=off.pixels[k];}
 }
 unsigned outside_mismatch=0,inside_mismatch=0,sample_disagreement=0;
 if(coverage)Need(coverage->x==x&&coverage->y==y,"actual independent legacy center equals projected witness");
 unsigned sample=0;
 for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx,++sample){const auto k=std::size_t(y+dy)*w+x+dx;
  const bool legacy_changed=off.pixels[k]!=on.pixels[k],actual_changed=zero.pixels[k]!=reveal.pixels[k];
  const bool disagree=zero.pixels[k]!=off.pixels[k]||reveal.pixels[k]!=on.pixels[k];
  const bool bad=legacy_changed||actual_changed||zero.pixels[k]!=off.pixels[k];
  stripe_mismatch+=bad;
  if(coverage){
   inside_mismatch+=bad&&coverage->inside[sample];outside_mismatch+=bad&&!coverage->inside[sample];
   sample_disagreement+=disagree;
   const auto rgb=[](const Pixel& p){std::cout<<unsigned(p[0])<<'/'<<unsigned(p[1])<<'/'<<unsigned(p[2])<<'/'<<unsigned(p[3]);};
   std::cout<<"CombinedStripeSample size="<<w<<'x'<<h<<",pixel="<<x+dx<<'/'<<y+dy
       <<",inside="<<coverage->inside[sample]<<",margin="<<coverage->margin[sample]
       <<",legacy_changed="<<legacy_changed<<",owned_changed="<<actual_changed<<",disagreement="<<disagree<<",legacy_off=";
   rgb(off.pixels[k]);std::cout<<",legacy_on=";rgb(on.pixels[k]);std::cout<<",owned_off=";rgb(zero.pixels[k]);
   std::cout<<",owned_on=";rgb(reveal.pixels[k]);std::cout<<'\n';
  }
 }
 std::cout<<"PhysicalTaggedRole tick="<<zero.receipt.reviewed_inspection->Scene()->tick<<",id="<<id<<",visible="<<visible<<",legacy_visible="<<legacy_visible<<",left="<<left<<",right="<<right<<",rank="<<rank<<",mismatch="<<mismatch<<",rank_mismatch="<<rank_mismatch<<",stripe_mismatch="<<stripe_mismatch<<",alpha="<<alpha<<'\n';
 const bool other_gates=visible>=16&&left>=8&&right>=8&&rank>=16&&mismatch==0&&rank_mismatch==0&&alpha==0;
 if(historical_coverage_failure){
  Need(coverage&&w==W&&h==H&&coverage->covered==6&&other_gates&&stripe_mismatch==3&&
       outside_mismatch==3&&inside_mismatch==0&&sample_disagreement==0,
       "historical strict stripe failure must reproduce exactly outside real signed projected triangles");
  std::cout<<"CombinedStripeHistoricalFailure strict_pass=false,uncovered_mismatch=3,inside_mismatch=0,legacy_owned_disagreement=0\n";
 }else{
  Need(other_gates&&stripe_mismatch==0&&(!coverage||(coverage->covered==9&&sample_disagreement==0)),
       "actual signed same-role reveal/rank/stripe and exact independent alpha pixels; no hidden occlusion substitute");
 }
 return visible;
}
void TaggedWide(const TaggedCapture& capture)
{
 const auto world=TaggedLegacy(capture).pixels;auto expected=world;std::vector<bool> used(world.size());unsigned overlaps=0;
 for(const auto& id:capture.receipt.ids){
  const auto solo=TaggedLegacy(capture,id).pixels;unsigned n=0;
  for(std::size_t k=0;k<world.size();++k)if(solo[k]!=world[k]){overlaps+=used[k];used[k]=true;expected[k]=solo[k];++n;}
  std::cout<<"PhysicalTaggedWide tick="<<capture.receipt.reviewed_inspection->Scene()->tick<<",id="<<id<<",visible="<<n<<'\n';Need(n>=16,"actual distinct physical role visible");
 }
 Need(overlaps==0&&expected==capture.pixels,"actual all active physical roles and exact independent no-reveal world union");
}
bool SameTagged(const std::optional<TaggedReceipt>& a,const std::optional<TaggedReceipt>& b){
 return bool(a)==bool(b)&&(!a||(a->color.idx==b->color.idx&&a->revision==b->revision&&a->frame==b->frame&&a->width==b->width&&a->height==b->height&&
  a->physical==b->physical&&a->reviewed_inspection==b->reviewed_inspection&&a->pose_revisions==b->pose_revisions&&a->reveal==b->reveal&&
  a->supersample_active==b->supersample_active&&a->raster_width==b->raster_width&&a->raster_height==b->raster_height));
}
void CheckTaggedPhysical(const TaggedReceipt& r,const Scene& scene,unsigned count,const std::vector<TaggedReveal>& mask,bool shadows=false)
{
 Need(r.physical&&r.physical->source==scene->actors&&r.reviewed_binding&&r.reviewed_inspection&&r.reviewed_inspection->Scene()==scene&&
      r.reviewed_binding->BoundPolicy()==(r.supersample_active?B::Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows:shadows?B::Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows:B::Policy::BoundedCpuTaggedGradeOnly1xNoShadows)&&
      !r.reviewed_binding->UsesExactSignedProfile()&&bool(r.shadows)==shadows&&
      (r.supersample_active?r.reviewed_inspection->Grade()->Source()->Technical2xWorldAndActorShadowCompatible():shadows?r.reviewed_inspection->Grade()->Source()->Technical1xWorldAndActorShadowCompatible():
        r.reviewed_inspection->Grade()->Source()->Technical1xNoShadowCompatible())&&r.reviewed_inspection->Grade()->ActorGrade().mood.empty()&&
      r.reviewed_inspection->Grade()->SceneGrade().mood.empty(),"actual exact sealed scene and Base-only tagged grade");
 const auto& source=scene->verified_owner->SelectedFidelity();const auto& omitted=r.reviewed_binding->Omitted();
 Need(omitted.selected_id==source.id&&omitted.preset_sha256==source.signed_preset_sha256&&omitted.ramp_sha256==source.signed_ramp_sha256&&
      omitted.runtime_supersample==(source.runtime_supersample&&!r.supersample_active)&&(!r.supersample_active||(source.runtime_supersample&&shadows))&&omitted.msaa==(source.viewport_samples!=1)&&
      omitted.static_shadows==!shadows&&omitted.actor_cast==!shadows,
      "actual exact source identity and explicit omitted rendering features");
 if(shadows){
  const auto& g=r.reviewed_inspection->Grade()->Source()->Profile();const auto& q=*r.shadows;
  Need(!omitted.msaa&&omitted.shadow_channels.empty()&&omitted.actor_cast_channels.empty()&&
      g.scene_shadows==source.scene_shadows&&g.scene_shadow_override==source.scene_shadow_override&&
      g.SceneKeyLight()==source.SceneKeyLight()&&g.IndependentActorKeyLight()==source.IndependentActorKeyLight()&&
      q.static_shadow_active&&q.actor_cast_active&&q.static_fit&&q.static_shadow_bounds&&q.static_shadow_depth!=bgfx::kInvalidHandle&&
      q.static_fit->width==2048&&q.static_fit->height==2048&&q.static_fit->build_count==q.static_shadow_build_count&&
      q.actor_cast_fit.size()==count&&q.actor_cast_depth.size()==count&&q.actor_cast_rebuilt.size()==count&&q.actor_cast_build_count.size()==count,
      "actual combined exact Base world/cast policy and active maps");
  std::vector<std::uint16_t> used{q.static_shadow_depth,r.color.idx};
  for(unsigned i=0;i<count;++i){
   Need(q.actor_cast_depth[i]!=bgfx::kInvalidHandle&&q.actor_cast_fit[i].width==512&&q.actor_cast_fit[i].height==512&&
       q.actor_cast_fit[i].build_count==q.actor_cast_build_count[i]&&
       std::ranges::find(used,q.actor_cast_depth[i])==used.end(),"actual distinct combined local caster maps");
   used.push_back(q.actor_cast_depth[i]);
  }
  for(auto h:r.hard_depth)Need(std::ranges::find(used,h)==used.end(),"actual combined hard/caster/static attachments independent");
 }
 const auto& e=*r.physical;Need(e.ids==r.ids&&e.ids==r.reviewed_binding->BoundedSlotIds()&&e.ids.size()==count&&e.exposure_ticks.size()==count&&
      e.garment.size()==count&&e.peer_body.size()==count*(count-1)&&r.reviewed_owner_exposure.size()==count&&
      r.pose_revisions.size()==count&&r.reveal.size()==count&&r.hard_depth.size()==count&&r.hard_framebuffer.size()==count,"actual N active IDs/maps/physical rows and N*(N-1) directed pairs");
 for(unsigned i=0;i<count;++i){
  const auto* row=scene->actors->Find(e.ids[i]);const auto& g=e.garment[i];
  Need(row&&row->raw_cloth&&g.vertices==row->raw_cloth->size()&&g.final_positions&&g.final_positions->size()==g.vertices&&
       e.exposure_ticks[i]==row->exposure_tick&&g.garment_triangles&&g.signed_body_triangles&&g.full_body_triangles>=g.signed_body_triangles&&
       g.solver.remaining_pairs==0&&g.measured_signed_pairs==0&&g.measured_full_body_pairs==0&&r.pose_revisions[i]>0&&r.reveal[i]==mask[i].reveal&&
       mask[i].owner_slot==i+1&&mask[i].id==e.ids[i]&&r.reviewed_owner_exposure[i]==r.reviewed_inspection->Grade()->ActorGrade().exposure,
       "actual final garment/pose/exposure and exact owner reveal");
  const bgfx::FrameBufferHandle fb{r.hard_framebuffer[i]};Need(bgfx::isValid(fb),"actual hard map framebuffer");
  const auto color=bgfx::getTexture(fb,0),depth=bgfx::getTexture(fb,1);
  Need(bgfx::isValid(color)&&bgfx::isValid(depth)&&depth.idx==r.hard_depth[i]&&color.idx!=depth.idx&&
      depth.idx!=r.color.idx&&color.idx!=r.color.idx,"actual unique own sampled hard depth and auxiliary color");
  for(unsigned j=0;j<i;++j){
   const bgfx::FrameBufferHandle previous{r.hard_framebuffer[j]};const auto pc=bgfx::getTexture(previous,0),pd=bgfx::getTexture(previous,1);
   Need(fb.idx!=previous.idx&&color.idx!=pc.idx&&color.idx!=pd.idx&&depth.idx!=pc.idx&&depth.idx!=pd.idx,"actual distinct per-owner all hard attachments");
  }
 }
 for(const auto& p:e.peer_body)Need(p.body_triangles&&p.pairs==0,"actual each directed peer clearance zero");
}
void TestPhysicalTags(const char* path,const char* sha,unsigned count,const char* untagged_path,const char* untagged_sha)
{
 std::string error;auto owner=OpenReviewedBoundedPhysicalSceneV2(path,sha,error);if(!owner)throw std::runtime_error(error);
 const auto foreign_owner=OpenReviewedBoundedPhysicalSceneV2(path,sha,error),old_owner=OpenReviewedBoundedPhysicalSceneV2(untagged_path,untagged_sha,error);
 Need(foreign_owner&&old_owner&&foreign_owner!=owner&&!owner->RenderAdmissionAllowed(),"actual independent verified tagged and untagged owners, no production admission");
 const auto open=[&](const Owner& o){auto s=Session::OpenBoundedDoorless(o,error);if(!s)throw std::runtime_error(error);return s;};
 auto session=open(old_owner);const auto untagged=Tick(*session);session.reset();
 session=open(owner);const auto first=Tick(*session);const auto held=Tick(*session);Scene moved;
 for(unsigned t=3;t<=31;++t)moved=Tick(*session,-1.F);
 for(const auto& row:first->actors->actors)Need(held->actors->Find(row.receipt.id)->raw_cloth==row.raw_cloth&&moved->actors->Find(row.receipt.id)->exposure_tick>row.exposure_tick,"actual held then changed source pose");
 session.reset();session=open(owner);const auto reopened=Tick(*session);session.reset();session=open(foreign_owner);const auto foreign=Tick(*session);session.reset();
 Need(first->actors->actors.size()==count&&reopened->actors->owners!=first->actors->owners&&foreign->verified_owner!=owner,"actual separate source/actor epochs");
 TaggedCapture wide,later;std::vector<std::pair<TaggedCapture,TaggedCapture>> close;
 {
  SceneRenderer reject;const auto f=bgfx::frame();
  Need(!reject.InitializeOwnedBoundedTaggedPhysicalViewport(untagged,f,error),"actual untagged source refuses tagged physical renderer");
 }
 {
  SceneRenderer renderer;const auto frame=bgfx::frame();
  Need(!renderer.InitializeOwnedBoundedReviewedInspectionViewport(first,frame,error)&&
       !renderer.InitializeOwnedBoundedReviewedShadowViewport(first,frame,error)&&
       !renderer.InitializeOwnedTrioReviewedInspectionViewport(first,B::Policy::BoundedCpuTaggedGradeOnly1xNoShadows,frame,error),"actual old no-shadow/cast/trio routes refuse tagged source");
  if(!renderer.InitializeOwnedBoundedTaggedPhysicalViewport(first,frame,error))throw std::runtime_error(error);
  TaggedHarness h{renderer,frame};const auto resources=renderer.InspectOwnedBoundedTaggedPhysicalResources();
  Need(resources&&resources->size()==count&&!renderer.InspectOwnedBoundedTaggedResources()&&!renderer.InspectOwnedBoundedResources(),"actual N resident physical tagged owners only");
  std::vector<TaggedReveal> mask;for(unsigned i=0;i<count;++i){
   const auto& g=(*resources)[i];Need(g.owner_slot==i+1&&!g.streams.empty()&&!g.indices.empty(),"actual resident role resource");
   mask.push_back({g.id,i+1,false});
   for(unsigned j=0;j<i;++j){for(auto stream:g.streams)Need(std::ranges::find((*resources)[j].streams,stream)==(*resources)[j].streams.end(),"actual distinct resident streams");}
  }
  const auto render=[&](const Scene& scene,const CameraPlacement& observation,unsigned w,unsigned height,bool adopt){
   renderer.SetCamera(observation);
   if(!renderer.PublishOwnedBoundedTaggedPhysicalScene(scene,C::Base,{},mask,error))throw std::runtime_error(error);
   auto r=renderer.SubmitOwnedBoundedTaggedPhysicalViewport(w,height,error);if(!r)throw std::runtime_error(error);
   CheckTaggedPhysical(*r,scene,count,mask);
   Need(r->width==w&&r->height==height&&r->frame==h.frame+1&&!renderer.SceneShadowsActive()&&!renderer.ActorShadowActive(),"actual true tagged 1x no shadow candidate");
   const auto prior=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();
   Need(!renderer.PublishOwnedBoundedTaggedPresentation({},error)&&!renderer.SubmitOwnedBoundedTaggedViewport(w,height,error)&&
        !renderer.PublishOwnedBoundedReviewedInspectionScene(scene,C::Base,{},error)&&!renderer.SubmitOwnedBoundedViewport(w,height,error),
        "actual dry and ordinary entrypoints cannot alter pending physical tagged candidate");
   Need(!renderer.AcknowledgeOwnedBoundedTaggedPhysicalFrame(h.frame+2,true)&&!renderer.AcknowledgeOwnedBoundedTaggedFrame(h.frame+1,true)&&
        !renderer.AcknowledgeOwnedBoundedFrame(h.frame+1,true)&&!renderer.AcknowledgeOwnedTrioFrame(h.frame+1,true)&&
        SameTagged(prior,renderer.CommittedOwnedBoundedTaggedPhysicalViewport()),"actual wrong token and dry/ordinary/trio acknowledgements refuse");
   auto pixels=h.Copy(r->color,w,height,adopt);
   if(adopt){auto committed=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();Need(committed&&committed->physical==r->physical&&committed->reviewed_inspection==r->reviewed_inspection&&committed->revision==r->revision,"actual exact complete frame adopted");}
   else Need(SameTagged(prior,renderer.CommittedOwnedBoundedTaggedPhysicalViewport()),"actual tagged physical prior frame retained");
   return TaggedCapture{std::move(pixels),*r,observation};
  };
  wide=render(first,camera,W,H,true);
  const auto held_frame=render(held,camera,W,H,true);
  for(unsigned i=0;i<count;++i){
   const auto observation=MarkerCamera(held,mask[i].id);
   const auto failed_camera=MarkerCamera(held,mask[i].id,true);
   const auto old_cosine=RevealFacingCosine(held,mask[i].id,failed_camera);
   const auto actual_cosine=RevealFacingCosine(held,mask[i].id,observation);
   const auto* row=held->actors->Find(mask[i].id);
   std::cout<<"PhysicalTaggedObservation tick="<<held->tick<<",id="<<mask[i].id<<",yaw="<<row->receipt.yaw
       <<",prior_mirrored_cosine="<<old_cosine<<",corrected_cosine="<<actual_cosine
       <<",eye="<<observation.eye[0]<<'/'<<observation.eye[1]<<'/'<<observation.eye[2]
       <<",target="<<observation.target[0]<<'/'<<observation.target[1]<<'/'<<observation.target[2]<<'\n';
   Need(actual_cosine>=.2F,"actual corrected posed head camera is within full reveal-facing domain");
   auto off=render(held,observation,W,H,true);
   mask[i].reveal=true;auto on=render(held,observation,W,H,true);mask[i].reveal=false;
   Need(off.receipt.hard_depth==on.receipt.hard_depth&&off.receipt.hard_framebuffer==on.receipt.hard_framebuffer&&
        off.receipt.pose_revisions==on.receipt.pose_revisions,"actual stable same-pose per-owner hard resources");
   close.emplace_back(std::move(off),std::move(on));
  }
  later=render(moved,camera,W,H,true);Need(Changes(wide.pixels,later.pixels)>=16,"actual moving physical scene changes pixels");
  const auto prior=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();
  const auto aborted=render(moved,camera,RW,RH,false);
  Need(SameTagged(prior,renderer.CommittedOwnedBoundedTaggedPhysicalViewport())&&h.Copy(prior->color,W,H,false)==later.pixels,"actual resized abort retains prior full pixels");
  const auto resized=render(moved,camera,RW,RH,true);Need(resized.pixels==aborted.pixels,"actual resized exact replay");
  const auto current=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();
  const auto refuse=[&](const Scene& scene,C channel,std::string_view mood,const std::vector<TaggedReveal>& reveals){
   Need(!renderer.PublishOwnedBoundedTaggedPhysicalScene(scene,channel,mood,reveals,error),"actual invalid tagged physical candidate refused");
   h.Advance(false);Need(SameTagged(current,renderer.CommittedOwnedBoundedTaggedPhysicalViewport())&&h.Copy(current->color,RW,RH,false)==resized.pixels,
      "actual refusal preserves last exact pixels");
  };
  auto invalid=mask;invalid[0].id="absent";refuse(moved,C::Base,{},invalid);
  invalid=mask;invalid.pop_back();refuse(moved,C::Base,{},invalid);
  if(count>1){invalid=mask;invalid[1].owner_slot=invalid[0].owner_slot;refuse(moved,C::Base,{},invalid);}
  refuse(moved,C::Paired,"sunny",mask);refuse(first,C::Base,{},mask);refuse(reopened,C::Base,{},mask);refuse(foreign,C::Base,{},mask);
  Need(!renderer.CommittedOwnedBoundedTaggedViewport()&&!renderer.CommittedOwnedBoundedViewport(),"actual no dry/ordinary receipt leaked");
 }
 TaggedWide(wide);TaggedWide(later);
 for(unsigned i=0;i<count;++i)TaggedProof(close[i].first,close[i].second,close[i].first.receipt.ids[i]);
 {
  SceneRenderer renderer;const auto f=bgfx::frame();
  Need(renderer.InitializeOwnedBoundedTaggedPhysicalViewport(reopened,f,error),"actual new source-owned physical renderer");
  TaggedHarness h{renderer,f};renderer.SetCamera(camera);
  std::vector<TaggedReveal> mask;for(unsigned i=0;i<count;++i)mask.push_back({wide.receipt.ids[i],i+1,false});
  Need(renderer.PublishOwnedBoundedTaggedPhysicalScene(reopened,C::Base,{},mask,error),"actual independent cold scene");
  const auto r=renderer.SubmitOwnedBoundedTaggedPhysicalViewport(W,H,error);Need(r.has_value(),"actual cold candidate");
  CheckTaggedPhysical(*r,reopened,count,mask);Need(h.Copy(r->color,W,H,true)==wide.pixels,"actual same exact source fresh actor epoch cold pixels");
 }
 std::cout<<"PhysicalTaggedActual count="<<count<<",directed_peer_pairs="<<count*(count-1)<<" | actual Base tagged physical 1x no shadows; no full signed/art/window admission\n";
}

// Independently render the actual same verified world and each bound actor
// with/without its local cast. On a wide all-off observation require every
// caster visible/direct/marginal and core equality as before. On the same
// intermediate frame as selected reveal, count only independent world
// support outside every visible actor; no overlap/occlusion substitution.
std::size_t CombinedWorldProof(const TaggedCapture& c,bool all_roles,const TaggedCapture* reveal_off=nullptr)
{
 const auto& r=c.receipt;Need(r.shadows.has_value(),"actual combined shadow witness");
 const auto& f=*r.shadows;const auto& scene=r.reviewed_inspection->Scene();const unsigned n=r.ids.size();
 const auto no_shadow=TaggedLegacy(c).pixels;const auto world=TaggedLegacy(c,{},false,false,true,false);
 Need(world.fit&&f.static_fit&&f.static_shadow_bounds&&*f.static_shadow_bounds==world.fit->static_bounds&&
     SameFit(*f.static_fit,world.fit->static_map),"actual independent same world static fit");
 std::vector<TaggedLegacyImage> casts;std::vector<std::vector<bool>> support;
 std::vector<bool> used(world.pixels.size());std::vector<std::size_t> visible(n),positive(n),marginal(n),core(n),same(n);
 for(unsigned i=0;i<n;++i){
  const auto solo=TaggedLegacy(c,r.ids[i],false,false,true,false);
  casts.push_back(TaggedLegacy(c,r.ids[i],false,false,true,true));const auto& cast=casts.back();
  Need(solo.fit&&cast.fit&&cast.fit->actor_map&&solo.fit->static_bounds==*f.static_shadow_bounds&&
     cast.fit->static_bounds==*f.static_shadow_bounds&&SameFit(*f.static_fit,solo.fit->static_map)&&
     SameFit(*f.static_fit,cast.fit->static_map)&&SameFit(f.actor_cast_fit[i],*cast.fit->actor_map),
     "actual same independent physical caster and static fit");
  support.emplace_back(world.pixels.size());
  for(std::size_t k=0;k<world.pixels.size();++k)if(solo.pixels[k]!=world.pixels[k]){
   if(all_roles)Need(!used[k],"actual wide independent actor supports disjoint");
   used[k]=support.back()[k]=true;++visible[i];
  }
 }
 // Independent selected reveal-on support is part of the actor domain,
 // not the world domain. Compare against the actual off/on delta as a
 // second, explicit disjointness gate rather than hiding any world leak.
 std::size_t reveal_support=0,reveal_outside=0;
 if(reveal_off){
  Need(!all_roles&&reveal_off->pixels.size()==c.pixels.size()&&
       reveal_off->receipt.reviewed_inspection->Scene()==scene&&
       reveal_off->observation.eye==c.observation.eye&&reveal_off->observation.target==c.observation.target,
       "actual simultaneous same scene and observation");
  const auto selected=TaggedLegacy(c,r.ids[0],true,false,true,false);
  Need(selected.fit&&selected.fit->static_bounds==*f.static_shadow_bounds&&
       SameFit(*f.static_fit,selected.fit->static_map),"actual independent selected reveal-on world static fit");
  for(std::size_t k=0;k<world.pixels.size();++k){
   if(selected.pixels[k]!=world.pixels[k])used[k]=true;
   if(reveal_off->pixels[k]!=c.pixels[k]){++reveal_support;reveal_outside+=!used[k];}
  }
  Need(reveal_support>=16&&reveal_outside==0,"actual selected reveal delta wholly in independent actor support, disjoint from world cast domain");
 }
 std::size_t outside=0,static_delta=0,cast_union=0,mismatch=0,alpha=0;
 for(std::size_t k=0;k<world.pixels.size();++k)if(!used[k]){
  ++outside;const auto w=world.pixels[k];static_delta+=w!=no_shadow[k];alpha+=w[3]!=no_shadow[k][3];
  auto expected=w;
  for(unsigned i=0;i<n;++i){
   const auto px=casts[i].pixels[k];positive[i]+=px!=w;alpha+=px[3]!=w[3];
   for(unsigned ch=0;ch<3;++ch)expected[ch]=std::min(expected[ch],px[ch]);
  }
  cast_union+=expected!=w;mismatch+=c.pixels[k]!=expected;alpha+=c.pixels[k][3]!=w[3];
  for(unsigned i=0;i<n;++i){auto without=w;for(unsigned j=0;j<n;++j)if(i!=j)
    for(unsigned ch=0;ch<3;++ch)without[ch]=std::min(without[ch],casts[j].pixels[k][ch]);
   marginal[i]+=without!=expected;}
 }
 // Independently reconstruct *logical* world receiver cells from four
 // raw taps, all outside every actor (including the selected reveal-on).
 // The actual GPU resolve is not itself the baseline or expected image.
 if(r.supersample_active){
  const unsigned lw=r.width,lh=r.height,rw=c.RawWidth();
  Need(rw==2*lw&&c.RawHeight()==2*lh&&c.logical.size()==std::size_t(lw)*lh,
       "actual independent logical world domain dimensions");
  std::size_t cells=0,expected_dark=0,actual_dark=0,logical_bad=0,brightened=0,logical_alpha=0;
  for(unsigned y=0;y<lh;++y)for(unsigned x=0;x<lw;++x){
   const std::size_t k=std::size_t(2*y)*rw+2*x;
   const std::array<std::size_t,4> taps{k,k+1,k+rw,k+rw+1};
   if(std::ranges::any_of(taps,[&](auto q){return used[q];}))continue;
   ++cells;
   std::array<unsigned,4> baseline{},expected{};
   for(auto q:taps){
    const auto w=world.pixels[q];auto e=w;
    for(const auto& cast:casts)for(unsigned ch=0;ch<3;++ch)e[ch]=std::min(e[ch],cast.pixels[q][ch]);
    for(unsigned ch=0;ch<4;++ch){baseline[ch]+=w[ch];expected[ch]+=e[ch];}
   }
   const auto& actual=c.logical[std::size_t(y)*lw+x];
   bool expected_positive=false,actual_positive=false;
   for(unsigned ch=0;ch<4;++ch){
    const unsigned base=(baseline[ch]+2)/4,exp=(expected[ch]+2)/4;
    const unsigned value=actual[ch];logical_bad+=std::abs(int(value)-int(exp))>1;
    if(ch<3){
     // A confirmed actual darkening must exceed the one-LSB resolve
     // roundoff contract and independently be predicted by raw controls.
     expected_positive|=exp+1<base;
     actual_positive|=exp+1<base&&value+1<base;
     brightened+=value>base+1;
    }else logical_alpha+=exp!=base||std::abs(int(value)-int(base))>1;
   }
   expected_dark+=expected_positive;actual_dark+=actual_positive;
  }
  std::cout<<"CombinedTagged2xLogicalWorld tick="<<scene->tick<<",count="<<n<<",wide="<<all_roles
      <<",cells="<<cells<<",expected_dark="<<expected_dark<<",actual_dark="<<actual_dark
      <<",mismatch="<<logical_bad<<",brightened="<<brightened<<",alpha="<<logical_alpha<<'\n';
  Need(cells>100&&logical_bad==0&&brightened==0&&logical_alpha==0&&
       expected_dark>=16&&actual_dark>=16,
       "actual independent four-tap logical world cast positive, no unrelated actor or alpha contribution");
 }
 if(all_roles)for(unsigned i=0;i<n;++i)for(unsigned y=1;y<c.RawHeight()-1;++y)for(unsigned x=1;x<c.RawWidth()-1;++x){
  bool inside=true;for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
   inside&=support[i][std::size_t(int(y)+dy)*c.RawWidth()+std::size_t(int(x)+dx)];
  if(inside){++core[i];same[i]+=c.pixels[std::size_t(y)*c.RawWidth()+x]==casts[i].pixels[std::size_t(y)*c.RawWidth()+x];}
 }
 std::cout<<"CombinedTaggedWorld tick="<<scene->tick<<",count="<<n<<",wide="<<all_roles<<",outside="<<outside
    <<",static="<<static_delta<<",cast_union="<<cast_union<<",mismatch="<<mismatch<<",alpha="<<alpha
    <<",reveal_support="<<reveal_support<<",reveal_in_world_domain="<<reveal_outside<<'\n';
 bool direct=true;
 for(unsigned i=0;i<n;++i){
  std::cout<<"CombinedTaggedCaster tick="<<scene->tick<<",id="<<r.ids[i]<<",visible="<<visible[i]<<",positive="<<positive[i]
      <<",marginal="<<marginal[i]<<",core="<<core[i]<<",same="<<same[i]<<'\n';
  direct&=visible[i]>=16&&positive[i]>=16&&marginal[i]>=16&&core[i]>=16&&same[i]*100>=core[i]*99;
 }
 Need(outside>100&&cast_union>=16&&mismatch==0&&alpha==0,"actual independently matched actor-cast world contribution");
 if(all_roles)Need(static_delta>=16&&direct,"actual wide static plus every independently visible/marginal caster and actor core");
 return cast_union;
}
CameraPlacement CombinedObservation(const Scene& scene,std::string_view id)
{
 // Same actual posed marker front as the corrected positive close camera.
 // Step back 4x along this normal and elevate, then look slightly downward
 // so marker and nearby receiver ground can coexist in the same observation.
 // This is only a fixed observation policy, not a geometry/pose/light edit.
 auto close=MarkerCamera(scene,id);V3 n{};
 for(unsigned k=0;k<3;++k)n[k]=close.eye[k]-close.target[k];
 auto observation=close;
 for(unsigned k=0;k<3;++k)observation.eye[k]=close.target[k]+4.F*n[k];
 observation.eye[1]+=.75F;observation.target[1]-=.55F;
 const auto facing=RevealFacingCosine(scene,id,observation);
 std::cout<<"CombinedTaggedObservation tick="<<scene->tick<<",id="<<id<<",facing="<<facing
   <<",eye="<<observation.eye[0]<<'/'<<observation.eye[1]<<'/'<<observation.eye[2]
   <<",target="<<observation.target[0]<<'/'<<observation.target[1]<<'/'<<observation.target[2]<<'\n';
 Need(facing>=.2F,"actual simultaneous observation posed front");
 return observation;
}
// Same pinned bgfx real bounded handle/capacity exhaustion previously
// accepted in D1; no artificial renderer flag or skipped resolve.
void ExhaustTaggedResolve(SceneRenderer& r,TaggedHarness& h,const Scene& scene,
    const std::vector<TaggedReveal>& mask,const TaggedCapture& accepted,std::string& error)
{
 bgfx::VertexLayout layout;layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
    .add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float).end();
 struct Handles{std::vector<bgfx::VertexBufferHandle> all;~Handles(){for(auto x:all)bgfx::destroy(x);}};
 const auto front=r.CommittedOwnedBoundedTaggedPhysicalViewport();Need(front.has_value(),"actual accepted prior logical front");
 {
  Handles occupied;const std::array<float,5> point{};
  const auto cap=bgfx::getCaps()->limits.maxVertexBuffers;Need(cap>0&&cap<=8192,"bounded actual backend handles");
  occupied.all.reserve(cap);
  for(unsigned i=0;i<cap;++i){const auto x=bgfx::createVertexBuffer(bgfx::copy(point.data(),sizeof(point)),layout);
   if(!bgfx::isValid(x))break;occupied.all.push_back(x);}
  Need(!occupied.all.empty()&&occupied.all.size()<cap,"actual backend handle cap occupied");
  const auto stride=layout.getStride();const auto minimum=bgfx::getCaps()->limits.minTransientVbSize;
  Need(stride==sizeof(point)&&minimum>0&&minimum<=8U*1024U*1024U,"actual resolve stride and minimum transient bytes");
  constexpr std::uint32_t max_vertices=65536;
  std::uint64_t bytes=0;unsigned chunks=0;
  while(bgfx::getAvailTransientVertexBuffer(1,layout)){
   std::uint32_t n=max_vertices;
   if(bgfx::getAvailTransientVertexBuffer(n,layout)!=n){std::uint32_t low=1,high=n-1;
    while(low<high){const auto mid=low+(high-low+1)/2;if(bgfx::getAvailTransientVertexBuffer(mid,layout)==mid)low=mid;else high=mid-1;}n=low;}
   const auto size=std::uint64_t(n)*stride;
   Need(n>0&&n<=max_vertices&&bytes+size<=2ULL*minimum&&chunks<32&&bgfx::getAvailTransientVertexBuffer(n,layout)==n,
        "actual bounded remaining transient chunk");
   bgfx::TransientVertexBuffer drain{};bgfx::allocTransientVertexBuffer(&drain,n,layout);
   Need(drain.data&&bgfx::isValid(drain.handle)&&drain.size==size,"actual bounded transient reservation");bytes+=size;++chunks;
  }
  Need(bytes>0&&chunks>0&&bgfx::getAvailTransientVertexBuffer(1,layout)==0&&bgfx::getAvailTransientVertexBuffer(6,layout)==0,
       "actual capacity exhausted for one and six resolve vertices");
  Need(r.PublishOwnedBoundedTaggedPhysicalScene(scene,C::Base,{},mask,error)&&
       !r.SubmitOwnedBoundedTaggedPhysicalViewport(front->width,front->height,error)&&
       error.find("resolve transient budget")!=std::string::npos&&!r.InspectPendingOwnedBoundedTaggedRaster()&&
       SameTagged(front,r.CommittedOwnedBoundedTaggedPhysicalViewport()),"actual resolve exhaustion before queue and prior logical front");
  std::cout<<"CombinedTagged2xExhaustion handles="<<occupied.all.size()<<",bytes="<<bytes<<",chunks="<<chunks<<",remaining=0"<<'\n';
  h.Advance(false);
 }
 h.Advance(false);
 Need(SameTagged(front,r.CommittedOwnedBoundedTaggedPhysicalViewport())&&
      h.Copy(front->color,front->width,front->height,false)==accepted.Logical(),"actual exhausted logical front byte-exact");
}
void TestCombinedPhysicalTags(const char* path,const char* sha,unsigned count,const char* untagged_path,const char* untagged_sha,bool doubled=false)
{
 std::string error;auto owner=OpenReviewedBoundedPhysicalSceneV2(path,sha,error);if(!owner)throw std::runtime_error(error);
 const auto original=OpenReviewedBoundedPhysicalSceneV2(untagged_path,untagged_sha,error);
 Need(original&&owner!=original&&!owner->RenderAdmissionAllowed(),"actual distinct verified sources, no product admission");
 const auto open=[&](const Owner& o){auto s=Session::OpenBoundedDoorless(o,error);if(!s)throw std::runtime_error(error);return s;};
 auto session=open(original);const auto untagged=Tick(*session);session.reset();
 session=open(owner);const auto first=Tick(*session),held=Tick(*session);Scene moved;
 for(unsigned t=3;t<=31;++t)moved=Tick(*session,-1.F);
 session.reset();Need(first->actors->actors.size()==count&&held&&moved,"actual complete physical snapshot count");
 {
  SceneRenderer r;const auto frame=bgfx::frame();
  Need(!(doubled?r.InitializeOwnedBoundedTaggedPhysicalShadowSupersampleViewport(untagged,frame,error):
        r.InitializeOwnedBoundedTaggedPhysicalShadowViewport(untagged,frame,error))&&
      !r.InitializeOwnedTrioReviewedInspectionViewport(first,doubled?B::Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows:
        B::Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows,frame,error),
      "actual untagged and old trio route refuse combined tagged shadow");
 }
 constexpr unsigned CW=1280,CH=720; // same 16:9 raw raster; logical is 640x360 only in explicit 2x
 TaggedCapture wide,later,combined_off,combined_on,historical_off,historical_on;
 StripeCoverage historical_coverage,combined_coverage;
 std::vector<std::pair<TaggedCapture,TaggedCapture>> close;
 {
  SceneRenderer r;const auto frame=bgfx::frame();
  if(!(doubled?r.InitializeOwnedBoundedTaggedPhysicalShadowSupersampleViewport(first,frame,error):
        r.InitializeOwnedBoundedTaggedPhysicalShadowViewport(first,frame,error)))throw std::runtime_error(error);
  Need(!r.EnableOwnedBoundedReviewedWindowPresentation(error)&&!r.InspectPendingOwnedBoundedTaggedRaster(),
       "actual combined route cannot open bounded window or expose nonexistent raw");
  TaggedHarness h{r,frame};const auto resources=r.InspectOwnedBoundedTaggedPhysicalResources();
  Need(resources&&resources->size()==count&&!r.InspectOwnedBoundedTaggedResources()&&!r.InspectOwnedBoundedResources(),"actual distinct combined physical active count");
  std::vector<TaggedReveal> mask;for(unsigned i=0;i<count;++i)mask.push_back({(*resources)[i].id,i+1,false});
  const auto render=[&](const Scene& scene,const CameraPlacement& observation,bool adopt,unsigned w=W,unsigned height=H){
   r.SetCamera(observation);
   if(!r.PublishOwnedBoundedTaggedPhysicalScene(scene,C::Base,{},mask,error))throw std::runtime_error(error);
   auto receipt=r.SubmitOwnedBoundedTaggedPhysicalViewport(doubled?w/2:w,doubled?height/2:height,error);if(!receipt)throw std::runtime_error(error);
   CheckTaggedPhysical(*receipt,scene,count,mask,true);
   const auto before=r.CommittedOwnedBoundedTaggedPhysicalViewport();
   Need(!r.AcknowledgeOwnedBoundedTaggedPhysicalFrame(h.frame+2,true)&&!r.AcknowledgeOwnedBoundedTaggedFrame(h.frame+1,true)&&
       !r.AcknowledgeOwnedBoundedFrame(h.frame+1,true)&&!r.AcknowledgeOwnedTrioFrame(h.frame+1,true)&&
       SameTagged(before,r.CommittedOwnedBoundedTaggedPhysicalViewport()),"actual wrong and partial route acknowledgements refuse");
   Image pixels,logical;
   if(doubled){
    const auto raw=r.InspectPendingOwnedBoundedTaggedRaster();Need(raw.has_value(),"actual pending 2x raster only");
    CheckTaggedRaster(*receipt,*raw,before);
    auto copied=CopyTaggedBoth(h,*receipt,*raw,adopt);pixels=std::move(copied.first);logical=std::move(copied.second);
   }else{
    Need(!receipt->supersample_active&&!r.InspectPendingOwnedBoundedTaggedRaster(),"actual old 1x no borrowed 2x witness");
    pixels=h.Copy(receipt->color,w,height,adopt);
   }
   if(adopt){const auto current=r.CommittedOwnedBoundedTaggedPhysicalViewport();Need(current&&current->revision==receipt->revision&&
      current->physical==receipt->physical&&current->shadows.has_value(),"actual accepted combined frame");}
   else Need(SameTagged(before,r.CommittedOwnedBoundedTaggedPhysicalViewport()),"actual combined abort retains prior front");
   TaggedCapture capture{std::move(pixels),*receipt,observation,std::move(logical)};
   if(doubled)TaggedResolveOracle(capture);
   return capture;
  };
  wide=render(first,camera,true);const auto& init=*wide.receipt.shadows;
  Need(init.static_shadow_rebuilt&&init.static_shadow_build_count==1&&
      std::ranges::all_of(init.actor_cast_rebuilt,[](bool v){return v;}),"actual first static and all active caster builds");
  const auto repeat=render(first,camera,true);
  Need(repeat.pixels==wide.pixels&&repeat.Logical()==wide.Logical()&&!repeat.receipt.shadows->static_shadow_rebuilt&&
      std::ranges::none_of(repeat.receipt.shadows->actor_cast_rebuilt,[](bool v){return v;})&&
      repeat.receipt.shadows->actor_cast_build_count==init.actor_cast_build_count,"actual same source same pose shadow cache");
  auto held_wide=render(held,camera,true);
  for(unsigned i=0;i<count;++i){
   const auto observation=MarkerCamera(held,mask[i].id);
   auto off=render(held,observation,true);mask[i].reveal=true;auto on=render(held,observation,true);mask[i].reveal=false;
   Need(!off.receipt.shadows->static_shadow_rebuilt&&!on.receipt.shadows->static_shadow_rebuilt&&
      std::ranges::none_of(off.receipt.shadows->actor_cast_rebuilt,[](bool v){return v;})&&
      std::ranges::none_of(on.receipt.shadows->actor_cast_rebuilt,[](bool v){return v;})&&
      off.receipt.hard_depth==on.receipt.hard_depth&&off.receipt.shadows->actor_cast_depth==on.receipt.shadows->actor_cast_depth&&
      off.receipt.shadows->actor_cast_build_count==held_wide.receipt.shadows->actor_cast_build_count,
      "actual camera/reveal refreshes hard raster without new world/local cast maps");
   close.emplace_back(std::move(off),std::move(on));
  }
  const auto both=CombinedObservation(held,mask[0].id);
  r.SetCamera(both);
  if(count==1&&!doubled){
   historical_coverage=ProjectStripeCoverage(r,held,mask[0].id,W,H);
   Need(historical_coverage.covered==6,"historical 960x540 exact geometry coverage negative");
   historical_off=render(held,both,true);mask[0].reveal=true;
   historical_on=render(held,both,true);mask[0].reveal=false;
  }
  combined_coverage=ProjectStripeCoverage(r,held,mask[0].id,CW,CH);
  Need(combined_coverage.covered==9,"actual all nine exact projected stripe pixel centers have positive exterior margin before fixed raw raster");
  combined_off=render(held,both,true,CW,CH);mask[0].reveal=true;
  combined_on=render(held,both,true,CW,CH);mask[0].reveal=false;
  const auto prior=r.CommittedOwnedBoundedTaggedPhysicalViewport();
  const auto aborted=render(moved,camera,false);Need(aborted.receipt.shadows->actor_cast_rebuilt[0]&&
      SameTagged(prior,r.CommittedOwnedBoundedTaggedPhysicalViewport())&&h.Copy(prior->color,prior->width,prior->height,false)==combined_on.Logical(),
      "actual changed pose overwrites candidate caster only; abort preserves old full color");
  later=render(moved,camera,true);
  Need(later.pixels==aborted.pixels&&later.Logical()==aborted.Logical()&&later.receipt.shadows->static_shadow_build_count==1&&
      !later.receipt.shadows->static_shadow_rebuilt&&!aborted.receipt.shadows->static_shadow_rebuilt,
      "actual aborted replay exact pixels and immutable static map retained");
  const auto& old_cast=*aborted.receipt.shadows;const auto& replay_cast=*later.receipt.shadows;
  for(unsigned i=0;i<count;++i){
   const bool written=old_cast.actor_cast_rebuilt[i];
   Need(replay_cast.actor_cast_rebuilt[i]==written&&
        replay_cast.actor_cast_build_count[i]==old_cast.actor_cast_build_count[i]+(written?1:0),
        "actual each overwritten caster rebuilt exactly once; unwritten caster unchanged");
  }
  if(doubled){
   const auto prior=r.CommittedOwnedBoundedTaggedPhysicalViewport();Need(prior.has_value(),"actual prior logical front");
   Need(r.PublishOwnedBoundedTaggedPhysicalScene(moved,C::Base,{},mask,error)&&
        !r.SubmitOwnedBoundedTaggedPhysicalViewport(1281,800,error)&&!r.InspectPendingOwnedBoundedTaggedRaster()&&
        SameTagged(prior,r.CommittedOwnedBoundedTaggedPhysicalViewport()),"actual oversized strict 2x refuses, never 1x fallback");
   h.Advance(false);
   Need(h.Copy(prior->color,prior->width,prior->height,false)==later.Logical(),"actual oversized refusal preserves exact prior logical pixels");
   if(count==4){
    ExhaustTaggedResolve(r,h,moved,mask,later,error);
    const auto recovered=render(moved,camera,true);
    Need(recovered.pixels==later.pixels&&recovered.Logical()==later.Logical()&&
         !recovered.receipt.shadows->static_shadow_rebuilt&&
         std::ranges::none_of(recovered.receipt.shadows->actor_cast_rebuilt,[](bool v){return v;}),
         "actual same exact raw/logical recovery without overwriting unchanged caster cache");
   }
  }
  const auto current=r.CommittedOwnedBoundedTaggedPhysicalViewport();
  Need(!r.PublishOwnedBoundedTaggedPhysicalScene(moved,C::Paired,"sunny",mask,error),"actual combined Base-only mood refusal");
  h.Advance(false);Need(SameTagged(current,r.CommittedOwnedBoundedTaggedPhysicalViewport())&&h.Copy(current->color,current->width,current->height,false)==later.Logical(),
      "actual invalid combined grade retains full front");
 }
 CombinedWorldProof(wide,true);CombinedWorldProof(later,true);
 for(unsigned i=0;i<count;++i){TaggedProof(close[i].first,close[i].second,close[i].first.receipt.ids[i],true);
  if(doubled)TaggedLogicalReveal(close[i].first,close[i].second);}
 // Same actual accepted frame, exact same tick/camera/geometry. The
 // independently proven selected reveal support and cast receiver world
 // region are disjoint (world oracle excludes every actor support).
 if(count==1&&!doubled)TaggedProof(historical_off,historical_on,historical_on.receipt.ids[0],true,&historical_coverage,true);
 const auto marker=TaggedProof(combined_off,combined_on,combined_on.receipt.ids[0],true,&combined_coverage);
 const auto cast=CombinedWorldProof(combined_on,false,&combined_off);
 if(doubled)TaggedLogicalReveal(combined_off,combined_on,false);
 Need(marker>=16&&cast>=16,"actual simultaneous same-frame reveal and world cast positive");
 std::cout<<"CombinedTaggedSimultaneous count="<<count<<",tick="<<held->tick<<",reveal="<<marker<<",world_cast="<<cast<<" | unsigned Base "<<(doubled?"2x":"1x")<<" only\n";
}

}
int main(int argc,char** argv)
{
 if(argc!=4&&(argc!=5||std::string_view(argv[4])!="--shadows")&&(argc!=7||(std::string_view(argv[4])!="--physical-tags"&&std::string_view(argv[4])!="--physical-tag-shadows"&&std::string_view(argv[4])!="--physical-tag-shadows-2x")))return 1;
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
 if(!bgfx::init(init))return 3;
 bool okay=false;
 try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");const auto count=std::stoul(argv[3]);Need(count>=1&&count<=4,"bounded exact count");if(argc==7){if(std::string_view(argv[4])=="--physical-tag-shadows"||std::string_view(argv[4])=="--physical-tag-shadows-2x")TestCombinedPhysicalTags(argv[1],argv[2],count,argv[5],argv[6],std::string_view(argv[4])=="--physical-tag-shadows-2x");else TestPhysicalTags(argv[1],argv[2],count,argv[5],argv[6]);}else if(argc==5)TestShadows(argv[1],argv[2],count);else Test(argv[1],argv[2],count);okay=true;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 bgfx::shutdown();return okay?0:4;
}
