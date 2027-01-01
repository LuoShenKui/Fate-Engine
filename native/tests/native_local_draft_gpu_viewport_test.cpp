#include "native_bounded_actor_draft.h"
#include "native_local_draft_cpu_preview.h"
#include "native_verified_physical_cpu_session.h"
#include "scene_renderer.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
namespace {
using Preview=NativeLocalDraftCpuPreview;using Receipt=SceneRenderer::LocalDraftViewportReceipt;
using Image=std::vector<SceneRenderer::TrioPixel>;using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
constexpr unsigned W=960,H=540,RW=800,RH=450;
const CameraPlacement camera{{0.F,20.F,-1.7F},{-1.5F,1.F,0.F},true},shifted{{.5F,20.F,-1.7F},{-1.5F,1.F,0.F},true};
void Need(bool ok,std::string message){if(!ok)throw std::runtime_error(message);}
struct Harness{
 SceneRenderer& r;std::uint32_t frame;
 ~Harness(){const auto f=bgfx::frame();(void)r.AcknowledgeOwnedLocalDraftFrame(f,false);}
 void Advance(bool adopt){const auto f=bgfx::frame();const bool ack=r.AcknowledgeOwnedLocalDraftFrame(f,adopt);const bool ordered=f==frame+1;frame=f;Need(ack&&ordered,"actual one local frame ack");}
 Image Copy(bgfx::TextureHandle src,unsigned w,unsigned h,bool adopt){
  const auto dst=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
  struct Cleanup{bgfx::TextureHandle t;~Cleanup(){if(bgfx::isValid(t))bgfx::destroy(t);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{dst};
  Need(bgfx::isValid(src)&&bgfx::isValid(dst),"actual separate local readback target");
  Image pixels(std::size_t(w)*h);
  bgfx::blit(fate::npr::viewport_resolve,{.handle=dst},{.handle=src});Advance(adopt);
  const auto ready=bgfx::read({.handle=dst},pixels.data());Need(ready!=UINT32_MAX,"actual local read request");
  bool ack=true;do{const auto f=bgfx::frame();const bool accepted=r.AcknowledgeOwnedLocalDraftFrame(f,false);ack&=accepted&&f==frame+1;frame=f;}
  while(!fate::npr::TrioReadbackFrameReached(frame,ready));Need(ack,"actual local readback drain");return pixels;
 }
};
bool Same(const std::optional<Receipt>& a,const std::optional<Receipt>& b){return bool(a)==bool(b)&&(!a||
 (a->SameEpoch(*b)&&a->revision==b->revision&&a->frame==b->frame&&a->tick==b->tick&&a->width==b->width&&a->height==b->height&&a->actors==b->actors&&
  a->candidate_sha256==b->candidate_sha256&&a->directed_peer_pairs==b->directed_peer_pairs));}
void Tick(Preview& p,float x=0.F){std::string error;const auto u=p.Advance(PhysicsWorld::fixed_step,x,0,false,error);Need(u.ok&&u.completed.size()==1,error);}
}
struct LocalCapture{Image pixels;Receipt receipt;Scene scene;std::shared_ptr<const SceneGeometry> geometry;NativeOwnedFidelityGradePlan::Ptr grade;CameraPlacement camera;};
// Test-only read-only friend. Production/public editor cannot obtain these
// handles or immutable pose pointers. Legacy controls use the exact scene
// only after the owned renderer is retired.
class NativeLocalDraftViewportEvidence{
public:
 static LocalCapture Read(Harness& h,const Receipt& q,const CameraPlacement& c,bool adopt){
  const auto& p=h.r.owned_bounded_pending_;const auto& b=h.r.owned_local_draft_binding_;auto scene=h.r.owned_local_draft_prepared_;
  Need(p&&b&&scene&&p->physical&&p->physical->source==scene->actors&&!p->reviewed_binding&&!p->reviewed_inspection&&
    p->frame==q.frame&&p->revision==q.revision&&p->width==q.width&&p->height==q.height,"actual same local pending immutable CPU epoch/color");
  auto pixels=h.Copy(p->color,q.width,q.height,adopt);return {std::move(pixels),q,std::move(scene),b->geometry,b->grade,c};
 }
 static Image Front(Harness& h){const auto& p=h.r.owned_bounded_front_;Need(p.has_value(),"actual accepted local internal front");return h.Copy(p->color,p->width,p->height,false);}
 static auto Resources(const SceneRenderer& r){return r.InspectOwnedBoundedResourcesImpl();}
 static bool OldAuthoritiesRefuse(const SceneRenderer& r,std::string& error){
  return !NativeReviewedInspectionBinding::Bind(r.owned_local_draft_binding_->bound,NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xNoShadows,error);
 }
};
namespace {
Image Legacy(const LocalCapture& c,const NativeActorPhysicalPresentation::ActorPresentation* row=nullptr){
 SceneViewportTarget target;SceneRenderer r;Need(r.Initialize(*c.geometry,false),"independent actual immutable local world");
 if(row){const auto& owners=c.scene->actors->owners->actors;const auto it=std::ranges::find(owners,row->receipt.id,&NativeActorPhysicalPresentation::SealedOwner::id);
  Need(it!=owners.end()&&it->asset&&row==c.scene->actors->Find(row->receipt.id),"actual independent local actor");
  std::vector<CharacterExpressionAmount> face;for(const auto& e:*row->face)face.push_back({e.id,e.weight});
  Need(r.SetCharacter(*it->asset,row->receipt.origin)&&r.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
       r.SetCharacterPoseExpression(row->pose,face,!row->receipt.published,false),"actual independent local pose and mapped garment");
  r.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
  const auto& contacts=r.CharacterGarmentContactResults();
  Need(!contacts.empty()&&std::ranges::all_of(contacts,[](const auto& v){return v.remaining_pairs==0;}),"actual independent final garment");
 }
 const auto& grade=c.grade->Source()->Profile();r.SetCamera(c.camera);r.ApplyFidelity(grade);
 Need(r.ApplyActorMood(grade,{})&&r.ApplySceneMood(grade,{}),"actual independent local Base grade");
 const auto w=c.receipt.width,h=c.receipt.height;const auto color=r.SubmitViewport(target,w,h,false);
 Need(bgfx::isValid(color)&&target.Width()==w&&target.Height()==h&&target.Samples()==1&&!r.SceneShadowsActive()&&!r.ActorShadowActive(),
      "actual independent 1x no shadow raster");
 const auto dst=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 struct Cleanup{bgfx::TextureHandle t;~Cleanup(){if(bgfx::isValid(t))bgfx::destroy(t);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{dst};
 Need(bgfx::isValid(dst),"actual independent readback dst");
 Image pixels(std::size_t(w)*h);bgfx::blit(fate::npr::viewport_resolve,{.handle=dst},{.handle=color});auto f=bgfx::frame();
 const auto ready=bgfx::read({.handle=dst},pixels.data());Need(ready!=UINT32_MAX,"actual independent readback");
 do{f=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(f,ready));return pixels;
}
void Oracle(const LocalCapture& c){
 Need(c.scene&&c.scene->local_draft_owner&&!c.scene->verified_owner&&!c.scene->technical_owner&&c.scene->tick==c.receipt.tick&&
      c.grade->Source()->Technical1xNoShadowCompatible(),"actual independent local-only evidence");
 const auto world=Legacy(c);auto expected=world;std::vector<bool> used(world.size());unsigned overlap=0;
 for(const auto& row:c.scene->actors->actors){const auto solo=Legacy(c,&row);unsigned visible=0;
  for(std::size_t i=0;i<world.size();++i)if(solo[i]!=world[i]){overlap+=used[i];used[i]=true;expected[i]=solo[i];++visible;}
  std::cout<<"LocalDraftViewportActor tick="<<c.receipt.tick<<",id="<<row.receipt.id<<",visible="<<visible<<'\n';Need(visible>=16,"actual independently visible local owner");}
 Need(overlap==0&&expected==c.pixels,"actual world and all distinct actor exact union");
 std::cout<<"LocalDraftViewportOracle tick="<<c.receipt.tick<<",overlap=0,mismatch=0\n";
}
void Test(const char* path,unsigned count,bool stale){
 std::string error;const auto draft=NativeBoundedActorDraftSession::Open(std::filesystem::absolute(std::filesystem::u8path(path)),error);Need(bool(draft),error);
 Need(!draft->PrepareLocalPreview(std::string(64,'0'),error),"wrong explicit local fingerprint");
 const auto source=draft->PrepareLocalPreview(draft->CandidateSha256(),error),other=draft->PrepareLocalPreview(draft->CandidateSha256(),error);
 Need(source&&other&&source!=other&&source->ActorCount()==count&&source->RequiresExternalReview(),"actual independent local tokens");
 auto preview=Preview::Open(source,error);Need(bool(preview),error);Tick(*preview);
 if(stale){
  std::cout<<"LocalDraftPreviewStaleReady"<<std::endl;std::string action;Need(bool(std::getline(std::cin,action))&&action=="mutated","stale challenge");
  SceneRenderer r;const auto f=bgfx::frame();
  Need(!r.InitializeOwnedLocalDraftViewport(*preview,f,error)&&error.find("dependency changed")!=std::string::npos&&!r.CommittedOwnedLocalDraftViewport(),"actual stale GPU bind refused");
  Need(!draft->PrepareLocalPreview(draft->CandidateSha256(),error)&&!Preview::Open(source,error),"actual stale local CPU reopen refused");
  std::cout<<"LocalDraftPreviewStaleRefused\n";return;
 }
 LocalCapture base,held,moved,resized;
 {
  SceneRenderer r;const auto f=bgfx::frame();Need(r.InitializeOwnedLocalDraftViewport(*preview,f,error),error);Harness h{r,f};
  Need(!r.CommittedOwnedLocalDraftViewport()&&!r.CommittedOwnedBoundedViewport()&&!r.InspectOwnedBoundedResources()&&
       !r.EnableOwnedBoundedReviewedWindowPresentation(error)&&!r.EnableOwnedTrioReviewedWindowPresentation(error)&&
       NativeLocalDraftViewportEvidence::OldAuthoritiesRefuse(r,error),"actual local no reviewed/OS authority");
  const auto resources=NativeLocalDraftViewportEvidence::Resources(r);Need(resources&&resources->size()==count,"actual resident role count");
  for(unsigned i=0;i<count;++i){Need((*resources)[i].owner_slot==i+1&&!(*resources)[i].streams.empty()&&!(*resources)[i].indices.empty(),"actual resident owner");
   for(unsigned j=0;j<i;++j){for(auto x:(*resources)[i].streams)Need(std::ranges::find((*resources)[j].streams,x)==(*resources)[j].streams.end(),"actual distinct streams");
    for(auto x:(*resources)[i].indices)Need(std::ranges::find((*resources)[j].indices,x)==(*resources)[j].indices.end(),"actual distinct indices");}}
  const auto render=[&](const CameraPlacement& c,unsigned w,unsigned height,bool adopt){
   r.SetCamera(c);Need(r.PublishOwnedLocalDraftViewport(*preview,error),error);
   const auto q=r.SubmitOwnedLocalDraftViewport(w,height,error);Need(q.has_value(),error);
   Need(q->RequiresExternalReview()&&q->candidate_sha256==source->CandidateSha256()&&q->tick==preview->LastCompleteFrame()->tick&&
        q->actors.size()==count&&q->directed_peer_pairs.size()==count*(count-1)&&q->frame==h.frame+1&&q->width==w&&q->height==height&&
        q->omitted_runtime_supersample&&q->omitted_static_shadows&&q->omitted_actor_cast&&!q->omitted_msaa&&
        std::ranges::all_of(q->directed_peer_pairs,[](auto n){return n==0;}),"actual local evidence and explicit omissions");
   for(const auto& a:q->actors)Need(a.pose_revision>0&&a.final_garment_vertices>0&&a.exposure_tick>0&&a.signed_pairs==0&&a.full_body_pairs==0,"actual final per-owner garment");
   const auto before=r.CommittedOwnedLocalDraftViewport();
   Need(!r.AcknowledgeOwnedBoundedFrame(h.frame+1,true)&&!r.AcknowledgeOwnedTrioFrame(h.frame+1,true)&&!r.AcknowledgeOwnedLocalDraftFrame(h.frame+2,true)&&
        !r.CommittedOwnedBoundedViewport()&&!r.SubmitOwnedBoundedViewport(w,height,error)&&Same(before,r.CommittedOwnedLocalDraftViewport()),"actual wrong route/ack refused");
   auto capture=NativeLocalDraftViewportEvidence::Read(h,*q,c,adopt);const auto after=r.CommittedOwnedLocalDraftViewport();
   if(adopt)Need(after&&after->SameEpoch(*q)&&after->revision==q->revision&&after->frame==q->frame,"actual local exact acknowledged adoption");
   else Need(Same(before,after),"actual local prior front abort");
   return capture;
  };
  base=render(camera,W,H,true);Tick(*preview);held=render(camera,W,H,true);
  Need(base.receipt.SameEpoch(held.receipt),"actual same local epoch");
  for(unsigned i=0;i<count;++i)Need(base.receipt.actors[i].exposure_tick==held.receipt.actors[i].exposure_tick,"actual held exposure");
  for(unsigned t=3;t<=31;++t)Tick(*preview,-1.F);
  moved=render(camera,W,H,true);unsigned changes=0;for(unsigned i=0;i<moved.pixels.size();++i)changes+=moved.pixels[i]!=base.pixels[i];Need(changes>=16,"actual moved local pixels");
  const auto prior=r.CommittedOwnedLocalDraftViewport();r.SetCamera(shifted);
  Need(r.PublishOwnedLocalDraftViewport(*preview,error)&&!r.SubmitOwnedLocalDraftViewport(0,RH,error),"actual invalid resize refusal");
  h.Advance(false);Need(Same(prior,r.CommittedOwnedLocalDraftViewport())&&NativeLocalDraftViewportEvidence::Front(h)==moved.pixels,"actual invalid resize prior pixels");
  const auto aborted=render(shifted,RW,RH,false);
  Need(Same(prior,r.CommittedOwnedLocalDraftViewport())&&NativeLocalDraftViewportEvidence::Front(h)==moved.pixels,"actual abort prior pixels");
  resized=render(shifted,RW,RH,true);Need(resized.pixels==aborted.pixels,"actual exact resized replay");
  const auto current=r.CommittedOwnedLocalDraftViewport();const auto after=NativeLocalDraftViewportEvidence::Resources(r);
  Need(after&&after->size()==count,"actual retained resident count");
  for(unsigned i=0;i<count;++i)Need((*after)[i].id==(*resources)[i].id&&(*after)[i].streams==(*resources)[i].streams&&
    (*after)[i].indices==(*resources)[i].indices&&(*after)[i].textures==(*resources)[i].textures,"actual persistent unique GPU owners");
  Need(r.PublishOwnedLocalDraftViewport(*preview,error)&&!r.SetAnimeEnabled(false)&&r.OwnedTrioFrameFailed()&&!r.SubmitOwnedLocalDraftViewport(RW,RH,error),"actual legacy mutator refused in valid candidate");
  h.Advance(false);Need(Same(current,r.CommittedOwnedLocalDraftViewport())&&NativeLocalDraftViewportEvidence::Front(h)==resized.pixels,"actual legacy mutation preserved front");
  preview.reset();preview=Preview::Open(source,error);Need(bool(preview),error);Tick(*preview);
  Need(!r.PublishOwnedLocalDraftViewport(*preview,error),"actual same source reopened epoch refused");
  h.Advance(false);Need(Same(current,r.CommittedOwnedLocalDraftViewport())&&NativeLocalDraftViewportEvidence::Front(h)==resized.pixels,"actual reopened epoch retained local front");
  preview.reset();preview=Preview::Open(other,error);Need(bool(preview),error);Tick(*preview);
  Need(!r.PublishOwnedLocalDraftViewport(*preview,error),"actual foreign source refused");
  h.Advance(false);Need(Same(current,r.CommittedOwnedLocalDraftViewport())&&NativeLocalDraftViewportEvidence::Front(h)==resized.pixels,"actual foreign source retained local front");
 }
 {
  // Real local scene marker must refuse on a fresh renderer too, not merely
  // because the previous exclusive graphics owner is still live.
  SceneRenderer old;const auto frame=bgfx::frame();
  Need(!old.InitializeOwnedTrioTechnicalSceneViewport(base.scene,frame,error)&&
       !old.InitializeOwnedTrioReviewedInspectionViewport(base.scene,NativeReviewedInspectionBinding::Policy::GradeOnly1xNoShadows,frame,error)&&
       !old.CommittedOwnedTrioViewport()&&!old.CommittedOwnedBoundedViewport(),"actual local scene cannot become technical/verified renderer");
 }
 Oracle(base);Oracle(held);Oracle(moved);Oracle(resized);
 std::cout<<"LocalDraftViewportActual count="<<count<<",directed_peer_pairs="<<count*(count-1)<<",reviewed=false,production=false,window=false\n";
}
}
int main(int argc,char** argv){
 if(argc!=3&&(argc!=4||std::string_view(argv[3])!="--stale"))return 1;
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
 if(!bgfx::init(init))return 3;bool ok=false;
 try{const auto n=std::stoul(argv[2]);Need(n>=1&&n<=4&&bgfx::getRendererType()==init.type,"actual exact Vulkan count");Test(argv[1],n,argc==4);ok=true;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 bgfx::shutdown();return ok?0:4;
}
