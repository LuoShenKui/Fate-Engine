#include "native_reviewed_player.h"
#include "native_reviewed_package.h"
#include "native_reviewed_classic_causal_result.h"
#include "native_verified_physical_cpu_session.h"
#include "native_window.h"
#include "scene_renderer.h"
#include "player_camera.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <vector>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <json.hpp>

namespace {
using Session=NativeVerifiedPhysicalCpuSession;
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using I=NativeActorCpuScheduler::DoorIntent;
using O=NativeActorCpuScheduler::DoorOutcome;
using B=NativeReviewedInspectionBinding;
namespace RC=fate::npr::reviewed_classic;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct HostWindow {
 SDL_Window* window{};bool sdl{},graphics{};
 ~HostWindow(){if(graphics)bgfx::shutdown();if(window)SDL_DestroyWindow(window);if(sdl)SDL_Quit();}
};
bool SizeOkay(int w,int h){return w>0&&h>0&&w<=1280&&h<=800;}
struct FrameDrain {
 SceneRenderer& renderer;std::uint32_t& frame;bool bounded=false,tagged=false,active=true;
 bool Ack(std::uint32_t f,bool adopt){return tagged?renderer.AcknowledgeOwnedBoundedTaggedPhysicalFrame(f,adopt):
  bounded?renderer.AcknowledgeOwnedBoundedFrame(f,adopt):renderer.AcknowledgeOwnedTrioFrame(f,adopt);}
 ~FrameDrain(){if(active){const auto next=bgfx::frame();(void)Ack(next,false);frame=next;}}
 bool Complete(bool adopt){
  const auto next=bgfx::frame();const bool ordered=next==frame+1;
  const bool accepted=Ack(next,adopt&&ordered);
  frame=next;active=false;return ordered&&accepted;
 }
};
std::vector<SceneRenderer::TrioPixel> CommittedOffscreenReadback(SceneRenderer& renderer,std::uint32_t& frame,
    unsigned width,unsigned height,const Scene& scene,bool bounded=false)
{
 const auto readback=[&](const auto& committed,auto&& current){
 Need(committed&&committed->width==width&&committed->height==height&&
    committed->reviewed_inspection&&committed->reviewed_inspection->Scene()==scene&&bgfx::isValid(committed->color),
    "actual committed offscreen source");
 auto read=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 struct Cleanup {bgfx::TextureHandle h;~Cleanup(){bgfx::resetView(fate::npr::viewport_resolve);if(bgfx::isValid(h))bgfx::destroy(h);}} cleanup{read};
 Need(bgfx::isValid(read),"actual offscreen readback allocation");
 const auto tick=[&]{FrameDrain drain{renderer,frame,bounded};Need(drain.Complete(false),"actual offscreen readback frame acknowledged");};
 bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=committed->color});tick();
 std::vector<SceneRenderer::TrioPixel> pixels(std::size_t(width)*height);
 const auto ready=bgfx::read({.handle=read},pixels.data());Need(ready!=UINT32_MAX,"actual offscreen readback requested");
 // Wait for the backend to finish writing before releasing pixel storage.
 // The existing CTest timeout bounds a backend that does not complete.
 bool acknowledged=true;do{FrameDrain drain{renderer,frame,bounded};acknowledged=drain.Complete(false)&&acknowledged;}
 while(!fate::npr::TrioReadbackFrameReached(frame,ready));
 Need(acknowledged,"all actual offscreen readback frames acknowledged");
 const auto n=std::ranges::count_if(pixels,[&](const auto& px){
    return !std::equal(px.begin(),px.begin()+3,pixels.front().begin());});
 const auto retained=current();
 Need(n>=16&&retained&&retained->reviewed_inspection==committed->reviewed_inspection&&
    retained->revision==committed->revision&&retained->frame==committed->frame&&retained->color.idx==committed->color.idx,
    "actual nonuniform committed offscreen pixels and retained receipt");
 std::cout<<"ReviewedPlayerOffscreen tick="<<scene->tick<<",revision="<<committed->revision<<",size="<<width<<'x'<<height
    <<",nonuniform_pixels="<<n<<'\n';
 return pixels;
 };
 if(bounded)return readback(renderer.CommittedOwnedBoundedViewport(),[&]{return renderer.CommittedOwnedBoundedViewport();});
 return readback(renderer.CommittedOwnedTrioViewport(),[&]{return renderer.CommittedOwnedTrioViewport();});
}
// The high-resolution witness is borrowed only until the actual queue
// frame. Own independent copies before ack, never retain a raw raster handle.
struct Paired2xReadback
{
 bgfx::TextureHandle low=BGFX_INVALID_HANDLE,high=BGFX_INVALID_HANDLE;
 unsigned width{},height{};std::uint64_t revision{};std::uint32_t source_frame{};std::uint16_t logical_color{};bool static_world_copy{},actor_cast_copy{};
 ~Paired2xReadback(){
  if(bgfx::isValid(low))bgfx::destroy(low);
  if(bgfx::isValid(high))bgfx::destroy(high);
  if(bgfx::isValid(low)||bgfx::isValid(high))bgfx::resetView(fate::npr::viewport_resolve);
 }
 void Queue(SceneRenderer& renderer,const SceneRenderer::OwnedTrioViewportReceipt& r,bool static_world=false,bool actor_cast=false)
 {
  const auto raw=renderer.InspectPendingOwnedTrioRaster();
  const auto front=renderer.CommittedOwnedTrioViewport();
  using Role=SceneRenderer::OwnedTrioAttachmentRole;
  Need(raw&&r.technical_supersample_active&&!r.technical_supersample_tagged_diagnostic&&
   r.reviewed_inspection&&r.reviewed_binding&&!r.technical_scene&&!r.technical_grade&&
   r.technical_static_shadow_active==static_world&&r.technical_actor_cast_active==actor_cast&&
   r.raster_width==2*r.width&&r.raster_height==2*r.height&&raw->width==r.raster_width&&
   raw->height==r.raster_height&&raw->frame==r.frame&&raw->color.idx!=r.color.idx&&raw->count<=raw->attachments.size(),
   "actual reviewed physical 2x pending raster and logical receipt");
  std::array<bool,10> roles{};std::vector<std::uint16_t> fbs,tex;
  for(unsigned i=0;i<raw->count;++i){
   const auto& a=raw->attachments[i];const auto role=static_cast<unsigned>(a.role);
   const bgfx::FrameBufferHandle fb{a.framebuffer};
   Need(role<roles.size()&&!roles[role]&&bgfx::isValid(fb),"actual unique 2x attachment role");
   roles[role]=true;
   const auto c=bgfx::getTexture(fb,0),d=bgfx::getTexture(fb,1);
   Need(bgfx::isValid(c)&&bgfx::isValid(d)&&c.idx==a.color&&d.idx==a.depth&&c.idx!=d.idx&&
    std::ranges::find(fbs,a.framebuffer)==fbs.end()&&std::ranges::find(tex,a.color)==tex.end()&&
    std::ranges::find(tex,a.depth)==tex.end()&&a.samples==1&&a.color_format==bgfx::TextureFormat::RGBA8,
    "actual distinct single-sample RGBA8 and depth attachments");
   fbs.push_back(a.framebuffer);tex.push_back(a.color);tex.push_back(a.depth);
   if(a.role==Role::Raster)Need(a.width==raw->width&&a.height==raw->height&&a.color==raw->color.idx&&
       (a.depth_format==bgfx::TextureFormat::D32FS8||a.depth_format==bgfx::TextureFormat::D24S8),"actual 2x raster stencil");
   else {
    Need(a.depth_format==bgfx::TextureFormat::D32F,"actual nonstencil auxiliary attachment");
    if(a.role==Role::Front)Need(front&&a.width==front->width&&a.height==front->height&&a.color==front->color.idx,"actual separate retained prior logical front");
    else if(a.role==Role::LogicalScratch)Need(a.width==r.width&&a.height==r.height&&a.color==r.color.idx,"actual independent logical resolve target");
    else if(a.role==Role::StaticShadow)Need(static_world&&a.width==2048&&a.height==2048&&a.depth==r.technical_static_shadow_depth,"actual static world depth attachment");
    else if(role>=static_cast<unsigned>(Role::Caster0)&&role<=static_cast<unsigned>(Role::Caster2))
      Need(actor_cast&&a.width==512&&a.height==512&&a.depth==r.technical_actor_cast_depth[role-static_cast<unsigned>(Role::Caster0)],"actual independent actor caster depth attachment");
    else Need(role>=static_cast<unsigned>(Role::Hard0)&&role<=static_cast<unsigned>(Role::Hard2)&&
        a.width==raw->width&&a.height==raw->height,"actual optional depth attachment size; no shadow roles");
   }
  }
  Need(roles[0]==bool(front)&&roles[1]&&roles[2]&&roles[3]==roles[4]&&roles[4]==roles[5]&&
     roles[6]==static_world&&roles[7]==actor_cast&&roles[8]==actor_cast&&roles[9]==actor_cast,"actual raster/logical/front, exact requested static and caster attachment roles");
  const auto flags=BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK;
  width=r.width;height=r.height;revision=r.revision;source_frame=r.frame;logical_color=r.color.idx;static_world_copy=static_world;actor_cast_copy=actor_cast;
  low=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,flags);
  high=bgfx::createTexture2D(raw->width,raw->height,false,1,bgfx::TextureFormat::RGBA8,flags);
  Need(bgfx::isValid(low)&&bgfx::isValid(high)&&low.idx!=high.idx&&
    std::ranges::find(tex,low.idx)==tex.end()&&std::ranges::find(tex,high.idx)==tex.end(),"actual separate readback copies");
  // Owned pass schedule places view4 after the actual internal 2x resolve.
  bgfx::blit(fate::npr::viewport_resolve,{.handle=low},{.handle=r.color});
  bgfx::blit(fate::npr::viewport_resolve,{.handle=high},{.handle=raw->color});
 }
 std::vector<SceneRenderer::TrioPixel> Finish(SceneRenderer& renderer,std::uint32_t& frame,const Scene& scene,std::vector<SceneRenderer::TrioPixel>* raw_copy=nullptr,RC::Capture* witness=nullptr,const CameraPlacement* camera=nullptr)
 {
  const auto committed=renderer.CommittedOwnedTrioViewport();
  Need(committed&&committed->revision==revision&&committed->frame==source_frame&&frame==source_frame&&
     committed->color.idx==logical_color&&committed->width==width&&committed->height==height&&
     committed->reviewed_inspection->Scene()==scene&&!renderer.InspectPendingOwnedTrioRaster(),
     "actual paired copies became the same acknowledged scene; no borrowed raw raster after ack");
  std::vector<SceneRenderer::TrioPixel> logical(std::size_t(width)*height),raw(std::size_t(2*width)*(2*height));
  const auto l=bgfx::read({.handle=low},logical.data()),h=bgfx::read({.handle=high},raw.data());
  // Even on a failed second request, drain any valid first request before
  // freeing its CPU storage. CTest bounds a backend that never completes.
  bool ack=true;
  if(l!=UINT32_MAX||h!=UINT32_MAX)do{
   FrameDrain drain{renderer,frame};ack=drain.Complete(false)&&ack;
  }while((l!=UINT32_MAX&&!fate::npr::TrioReadbackFrameReached(frame,l))||
         (h!=UINT32_MAX&&!fate::npr::TrioReadbackFrameReached(frame,h)));
  Need(l!=UINT32_MAX&&h!=UINT32_MAX&&ack,"actual paired GPU readback completed with all real idle acks");
  unsigned max_error=0,mixed=0;const auto rw=width*2;
  for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
   const auto k=std::size_t(y*2)*rw+2*x;
   const auto& a=raw[k];const auto& b=raw[k+1];const auto& c=raw[k+rw];const auto& d=raw[k+rw+1];
   mixed+=a!=b||a!=c||a!=d;
   for(unsigned ch=0;ch<4;++ch){
    const int mean=(unsigned(a[ch])+b[ch]+c[ch]+d[ch]+2)/4;
    const unsigned error=std::abs(int(logical[std::size_t(y)*width+x][ch])-mean);
    max_error=std::max(max_error,error);
   }
  }
  const auto n=std::ranges::count_if(logical,[&](const auto& px){return !std::equal(px.begin(),px.begin()+3,logical.front().begin());});
  const auto after=renderer.CommittedOwnedTrioViewport();
  Need(mixed>=16&&max_error<=1&&n>=16&&after&&after->revision==revision&&after->frame==source_frame&&
    after->color.idx==committed->color.idx&&after->reviewed_inspection==committed->reviewed_inspection,
    "actual all four linear RGBA taps within one LSB, positive mixed taps and retained same logical front");
  std::cout<<"ReviewedPlayerOffscreen tick="<<scene->tick<<",revision="<<revision<<",size="<<width<<'x'<<height
    <<",nonuniform_pixels="<<n<<'\n';
  std::cout<<"ReviewedPlayer2xResolve tick="<<scene->tick<<",frame="<<source_frame<<",revision="<<revision
    <<",raster="<<2*width<<'x'<<2*height<<",mixed="<<mixed<<",max_error="<<max_error<<(actor_cast_copy?" | static world + actor cast diagnostic, no full signed admission":static_world_copy?" | static world only, no actor cast/full signed":" | no shadow admission")<<"\n";
  if(witness){
   Need(camera&&committed->physical,"actual completed typed capture requires camera and physical receipt");
   auto& c=*witness;c.prepared=committed->reviewed_inspection;c.camera=*camera;c.frame=source_frame;c.revision=revision;
   c.logical_width=width;c.logical_height=height;c.raster_width=committed->raster_width;c.raster_height=committed->raster_height;
   c.compared_logical_pixels=logical.size();c.compared_raw_pixels=raw.size();c.mixed=mixed;c.nonuniform=n;c.max_resolve_error=max_error;
   const auto& physical=*committed->physical;
   for(unsigned i=0;i<3;++i){
    const auto& row=physical.garment[i];
    Need(row.final_positions&&row.final_positions->size()==row.vertices,"actual final garment positions match receipt");
    c.final_garment_vertices[i]=row.final_positions->size();c.signed_pairs[i]=row.measured_signed_pairs;c.full_body_pairs[i]=row.measured_full_body_pairs;
   }
   for(unsigned i=0;i<6;++i){c.peer_body_triangles[i]=physical.peer_body[i].body_triangles;c.peer_pairs[i]=physical.peer_body[i].pairs;}
   c.static_map=committed->technical_static_shadow_depth;c.caster_map=committed->technical_actor_cast_depth;
   c.static_builds=committed->technical_static_shadow_build_count;c.caster_builds=committed->technical_actor_cast_build_count;
  }
  if(raw_copy)*raw_copy=std::move(raw);
  return logical;
 }
};
using Image=std::vector<SceneRenderer::TrioPixel>;
using TaggedReceipt=SceneRenderer::OwnedBoundedTaggedPhysicalViewportReceipt;
using TaggedRole=SceneRenderer::OwnedBoundedTaggedAttachmentRole;
struct BoundedTaggedPair
{
 Paired2xReadback copies;
 void CheckAndQueue(SceneRenderer& renderer,const TaggedReceipt& r,bool read)
 {
  const auto raw=renderer.InspectPendingOwnedBoundedTaggedRaster();
  const auto front=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();
  const auto n=r.ids.size();
  Need(raw&&r.shadows&&r.supersample_active&&r.raster_width==2*r.width&&r.raster_height==2*r.height&&
       raw->width==r.raster_width&&raw->height==r.raster_height&&raw->frame==r.frame&&raw->color.idx!=r.color.idx&&
       n>=1&&n<=4&&r.hard_depth.size()==n&&r.hard_framebuffer.size()==n&&r.shadows->actor_cast_depth.size()==n&&
       raw->count==3+2*n+unsigned(bool(front))&&raw->count<=raw->attachments.size(),
       "actual bounded tagged 2x raw and logical attachment inventory");
  std::array<bool,12> roles{};std::vector<std::uint16_t> fbs,tex;
  for(unsigned i=0;i<raw->count;++i){
   const auto& a=raw->attachments[i];const auto role=unsigned(a.role);const bgfx::FrameBufferHandle fb{a.framebuffer};
   Need(role<roles.size()&&!roles[role]&&a.samples==1&&a.color_format==bgfx::TextureFormat::RGBA8&&
        bgfx::isValid(fb)&&bgfx::isValid(bgfx::TextureHandle{a.color})&&bgfx::isValid(bgfx::TextureHandle{a.depth})&&a.color!=a.depth&&
        std::ranges::find(fbs,a.framebuffer)==fbs.end()&&std::ranges::find(tex,a.color)==tex.end()&&std::ranges::find(tex,a.depth)==tex.end()&&
        bgfx::getTexture(fb,0).idx==a.color&&bgfx::getTexture(fb,1).idx==a.depth,"actual bounded tagged distinct attachment handles");
   roles[role]=true;fbs.push_back(a.framebuffer);tex.push_back(a.color);tex.push_back(a.depth);
   if(a.role==TaggedRole::Raster)Need(a.color==raw->color.idx&&a.width==raw->width&&a.height==raw->height&&
       (a.depth_format==bgfx::TextureFormat::D32FS8||a.depth_format==bgfx::TextureFormat::D24S8),"actual doubled raster stencil");
   else{
    Need(a.depth_format==bgfx::TextureFormat::D32F,"actual separate D32F auxiliary target");
    if(a.role==TaggedRole::Front)Need(front&&a.color==front->color.idx&&a.width==front->width&&a.height==front->height,"actual prior committed logical front");
    else if(a.role==TaggedRole::LogicalScratch)Need(a.color==r.color.idx&&a.width==r.width&&a.height==r.height,"actual logical scratch");
    else if(a.role==TaggedRole::StaticShadow)Need(a.depth==r.shadows->static_shadow_depth&&a.width==2048&&a.height==2048,"actual static map");
    else if(role>=unsigned(TaggedRole::Hard0)&&role<=unsigned(TaggedRole::Hard3)){
     const auto slot=role-unsigned(TaggedRole::Hard0);
     Need(slot<n&&a.depth==r.hard_depth[slot]&&a.framebuffer==r.hard_framebuffer[slot]&&a.width==raw->width&&a.height==raw->height,
          "actual active independent doubled hard map");
    }else{
     const auto slot=role-unsigned(TaggedRole::Caster0);
     Need(slot<n&&a.depth==r.shadows->actor_cast_depth[slot]&&a.width==512&&a.height==512,"actual active independent caster map");
    }
   }
  }
  Need(roles[unsigned(TaggedRole::Front)]==bool(front)&&roles[unsigned(TaggedRole::LogicalScratch)]&&
       roles[unsigned(TaggedRole::Raster)]&&roles[unsigned(TaggedRole::StaticShadow)],"actual active primary attachment roles");
  for(unsigned i=0;i<4;++i)Need(roles[unsigned(TaggedRole::Hard0)+i]==(i<n)&&roles[unsigned(TaggedRole::Caster0)+i]==(i<n),"actual active maps no dummy");
  if(!read)return;
  const auto flags=BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK;
  copies.width=r.width;copies.height=r.height;copies.revision=r.revision;copies.source_frame=r.frame;copies.logical_color=r.color.idx;
  copies.low=bgfx::createTexture2D(r.width,r.height,false,1,bgfx::TextureFormat::RGBA8,flags);
  copies.high=bgfx::createTexture2D(raw->width,raw->height,false,1,bgfx::TextureFormat::RGBA8,flags);
  Need(bgfx::isValid(copies.low)&&bgfx::isValid(copies.high)&&copies.low.idx!=copies.high.idx&&
       std::ranges::find(tex,copies.low.idx)==tex.end()&&std::ranges::find(tex,copies.high.idx)==tex.end(),"actual independent paired readback targets");
  // Both copies are queued while the exact raw witness is borrowed, then
  // the host's sole actual frame acknowledgement adopts this generation.
  bgfx::blit(fate::npr::viewport_resolve,{.handle=copies.low},{.handle=r.color});
  bgfx::blit(fate::npr::viewport_resolve,{.handle=copies.high},{.handle=raw->color});
 }
 Image Finish(SceneRenderer& renderer,std::uint32_t& frame,const Scene& scene)
 {
  const auto& c=copies;const auto committed=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();
  Need(committed&&committed->reviewed_inspection&&committed->reviewed_inspection->Scene()==scene&&
       committed->revision==c.revision&&committed->frame==c.source_frame&&frame==c.source_frame&&
       committed->color.idx==c.logical_color&&committed->width==c.width&&committed->height==c.height&&
       !renderer.InspectPendingOwnedBoundedTaggedRaster(),"actual paired tagged copies adopted same scene and raw revoked");
  Image logical(std::size_t(c.width)*c.height),raw(std::size_t(2*c.width)*(2*c.height));
  const auto l=bgfx::read({.handle=c.low},logical.data()),h=bgfx::read({.handle=c.high},raw.data());
  bool ack=true;if(l!=UINT32_MAX||h!=UINT32_MAX)do{
   FrameDrain drain{renderer,frame,true,true};ack=drain.Complete(false)&&ack;
  }while((l!=UINT32_MAX&&!fate::npr::TrioReadbackFrameReached(frame,l))||(h!=UINT32_MAX&&!fate::npr::TrioReadbackFrameReached(frame,h)));
  Need(l!=UINT32_MAX&&h!=UINT32_MAX&&ack,"actual both tagged GPU reads completed before releasing buffers");
  unsigned mixed=0,max_error=0;const auto rw=2*c.width;
  for(unsigned y=0;y<c.height;++y)for(unsigned x=0;x<c.width;++x){
   const auto k=std::size_t(y*2)*rw+2*x;
   const auto& a=raw[k];const auto& b=raw[k+1];const auto& d=raw[k+rw];const auto& e=raw[k+rw+1];
   mixed+=a!=b||a!=d||a!=e;
   for(unsigned ch=0;ch<4;++ch){const auto mean=(unsigned(a[ch])+b[ch]+d[ch]+e[ch]+2U)/4U;
    max_error=std::max(max_error,unsigned(std::abs(int(mean)-int(logical[std::size_t(y)*c.width+x][ch]))));}
  }
  const auto n=std::ranges::count_if(logical,[&](const auto& px){return !std::equal(px.begin(),px.begin()+3,logical.front().begin());});
  const auto after=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();
  Need(mixed>=16&&max_error<=1&&n>=16&&after&&after->revision==c.revision&&after->frame==c.source_frame&&
       after->color.idx==committed->color.idx&&after->reviewed_inspection==committed->reviewed_inspection&&
       after->physical==committed->physical&&!renderer.InspectPendingOwnedBoundedTaggedRaster(),
       "actual tagged paired all RGBA four taps within one LSB and same retained front");
  std::cout<<"ReviewedBoundedTagged2xResolve tick="<<scene->tick<<",frame="<<c.source_frame<<",revision="<<c.revision
     <<",logical="<<c.width<<'x'<<c.height<<",raster="<<2*c.width<<'x'<<2*c.height<<",mixed="<<mixed<<",max_error="<<max_error
     <<",nonuniform="<<n<<'\n';
  return logical;
 }
};
struct BoundedTaggedCacheWitness
{
 struct Key{std::array<float,3> light{},root{};float yaw{};std::uint64_t pose{};bool operator==(const Key&)const=default;};
 std::vector<std::optional<Key>> keys;std::vector<std::uint64_t> builds;std::vector<std::uint16_t> maps;
 std::optional<std::uint16_t> static_map;unsigned hits{},writes{};
 void Check(SceneRenderer& renderer,const TaggedReceipt& r,const Scene& scene)
 {
  const auto count=r.ids.size();const auto resources=renderer.InspectOwnedBoundedTaggedPhysicalResources();
  Need(resources&&resources->size()==count&&r.shadows&&r.pose_revisions.size()==count,"actual bounded tagged caster owners");
  const auto& s=*r.shadows;const auto first=!static_map;
  Need(s.static_shadow_active&&s.actor_cast_active&&s.static_shadow_depth!=bgfx::kInvalidHandle&&
       s.static_shadow_rebuilt==first&&s.static_shadow_build_count==1&&s.static_fit&&s.static_shadow_bounds&&
       s.actor_cast_rebuilt.size()==count&&s.actor_cast_build_count.size()==count&&s.actor_cast_depth.size()==count&&s.actor_cast_fit.size()==count,
       "actual static Base cache and active caster inventories");
  if(first){static_map=s.static_shadow_depth;keys.resize(count);builds.resize(count);maps=s.actor_cast_depth;}
  Need(*static_map==s.static_shadow_depth&&maps==s.actor_cast_depth&&keys.size()==count,"actual retained same static/caster handles");
  for(unsigned i=0;i<count;++i){
   const auto& resource=(*resources)[i];const auto* row=scene->actors->Find(r.ids[i]);
   Need(row&&resource.id==r.ids[i]&&resource.owner_slot==i+1&&resource.pose_revision==r.pose_revisions[i],"actual per-owner caster source pose revision");
   const Key key{r.reviewed_inspection->Grade()->SceneGrade().key,row->receipt.origin,row->receipt.yaw,resource.pose_revision};
   const bool rebuilt=keys[i]!=key;builds[i]+=rebuilt;writes+=rebuilt;hits+=!rebuilt;
   Need(s.actor_cast_rebuilt[i]==rebuilt&&s.actor_cast_build_count[i]==builds[i]&&maps[i]!=*static_map&&maps[i]!=bgfx::kInvalidHandle,
        "actual independent caster cache key and build count");
   for(unsigned j=0;j<i;++j)Need(maps[j]!=maps[i],"actual distinct active caster maps");
   keys[i]=key;
  }
 }
};
struct ActorCastCacheWitness
{
 struct Key{std::array<float,3> light{},root{};float yaw{};std::uint64_t pose{};bool operator==(const Key&)const=default;};
 std::array<std::optional<Key>,3> keys;
 std::array<std::optional<std::uint16_t>,3> maps;
 std::array<std::uint64_t,3> builds{};
 unsigned hits{},writes{};
 void Check(SceneRenderer& renderer,const SceneRenderer::OwnedTrioViewportReceipt& r,const Scene& scene)
 {
  const auto resources=renderer.InspectOwnedTrioResources();
  Need(bool(resources)&&r.technical_actor_cast_active&&r.physical&&r.physical->source==scene->actors,"actual three resident caster owners");
  for(unsigned i=0;i<3;++i){
   const auto* row=scene->actors->Find((*resources)[i].id);
   Need(row&&(*resources)[i].id==r.physical->ids[i],"actual caster slot identity");
   const Key key{r.reviewed_inspection->Grade()->SceneGrade().key,row->receipt.origin,row->receipt.yaw,(*resources)[i].pose_revision};
   const bool rebuild=keys[i]!=key;builds[i]+=rebuild;hits+=!rebuild;writes+=rebuild;
   if(!maps[i])maps[i]=r.technical_actor_cast_depth[i];
   Need(*maps[i]!=bgfx::kInvalidHandle&&*maps[i]!=r.technical_static_shadow_depth&&
     r.technical_actor_cast_depth[i]==*maps[i]&&r.technical_actor_cast_rebuilt[i]==rebuild&&
     r.technical_actor_cast_build_count[i]==builds[i],"actual per-role caster map, exact cache rebuild count");
   for(unsigned j=0;j<i;++j)Need(maps[j]!=maps[i],"three distinct actual caster maps");
   if(rebuild)keys[i]=key;
  }
 }
};
// Independently derive the expected resolved channels from the immutable
// signed selected profile, including actor/scene key-space normalization.
std::array<float,3> NormalizeReviewKey(std::array<float,3> v)
{const auto n=std::hypot(v[0],v[1],v[2]);Need(std::isfinite(n)&&n>=.001F,"actual finite authored key");for(auto& x:v)x/=n;return v;}
void CheckExactClassicProfile(const SceneRenderer::OwnedTrioViewportReceipt& r,const Scene& scene,
    std::string_view actor_mood,std::string_view scene_mood)
{
 Need(scene&&scene->verified_owner&&r.reviewed_binding&&r.reviewed_inspection&&r.reviewed_inspection->Scene()==scene&&
   r.reviewed_binding->UsesExactSignedProfile()&&r.reviewed_binding->BoundPolicy()==B::Policy::InteractiveBasicDoorExactSelectedClassic2xValidation,
   "actual exact verified signed profile binding and current scene");
 const auto& source=scene->verified_owner->SelectedFidelity();
 const auto& plan=*r.reviewed_inspection->Grade();
 const auto& profile=plan.Source()->Profile();
 const auto& omit=r.reviewed_binding->Omitted();
 Need(&profile==&source&&plan.Source()->ExactClassic2xValidationCompatible()&&profile.id=="classic-cel"&&
   profile.signed_preset_sha256==source.signed_preset_sha256&&profile.signed_ramp_sha256==source.signed_ramp_sha256&&
   omit.selected_id==source.id&&omit.preset_sha256==source.signed_preset_sha256&&omit.ramp_sha256==source.signed_ramp_sha256&&
   !omit.runtime_supersample&&!omit.msaa&&!omit.static_shadows&&!omit.actor_cast&&omit.shadow_channels.empty()&&omit.actor_cast_channels.empty()&&
   profile.runtime_supersample&&profile.viewport_samples==1&&profile.outlines&&!profile.eye&&!profile.hair&&!profile.face&&
   profile.actor_moods.size()==4&&profile.scene_moods.size()==4,"actual exact signed selected profile address, identity and requested feature flags");
 NativeOwnedFidelityGradePlan::Actor expected_actor;
 expected_actor.mood=actor_mood;
 expected_actor.key=profile.IndependentActorKeyLight();
 expected_actor.space=expected_actor.key?profile.actor_key_space:ActorKeySpace::World;
 expected_actor.shadow_tint=profile.actor_shadow_tint_linear;expected_actor.face=profile.face_key;
 expected_actor.exposure=profile.actor_exposure_linear;
 if(!actor_mood.empty()){
  const auto m=std::ranges::find(profile.actor_moods,actor_mood,&NativeActorMood::id);
  Need(m!=profile.actor_moods.end(),"actual authored actor mood");
  expected_actor.key=m->key;expected_actor.space=m->space;expected_actor.shadow_tint=m->shadow_tint_linear;
  if(m->face_key)expected_actor.face=m->face_key;
  expected_actor.exposure=m->exposure_linear;
 }
 if(expected_actor.key)expected_actor.key=NormalizeReviewKey(*expected_actor.key);
 if(expected_actor.face)expected_actor.face->direction=NormalizeReviewKey(expected_actor.face->direction);
 NativeOwnedFidelityGradePlan::Scene expected_scene;
 expected_scene.key=NormalizeReviewKey(profile.SceneKeyLight());expected_scene.shadows=profile.EffectiveSceneShadows();
 if(!scene_mood.empty()){
  const auto m=std::ranges::find(profile.scene_moods,scene_mood,&NativeSceneMood::id);
  Need(m!=profile.scene_moods.end(),"actual authored scene mood");
  expected_scene.key=NormalizeReviewKey(m->key);expected_scene.shadows=m->shadows;
  expected_scene.environment_tint=m->environment_tint_linear;expected_scene.sky_tint=m->sky_tint_linear;
  expected_scene.mood=scene_mood;
 }
 Need(plan.ActorGrade()==expected_actor&&plan.SceneGrade()==expected_scene&&expected_scene.shadows&&
   expected_scene.shadows->actor_cast&&expected_scene.shadows->strength>0.F,"actual independent signed grade channel resolution");
 for(const auto& exposure:r.reviewed_owner_exposure)Need(exposure==expected_actor.exposure,"actual three GPU owner exposures exact authored mood");
}
void VerifyReviewed2xGrade(SceneRenderer& renderer,const SceneRenderer::OwnedTrioViewportReceipt& r,
    const Scene& scene,bool static_world,std::optional<std::uint16_t>& map,ActorCastCacheWitness* caster=nullptr,bool exact_classic=false)
{
 Need(r.reviewed_binding&&r.reviewed_inspection&&scene&&scene->verified_owner,"actual reviewed 2x immutable source receipt required");
 const auto& omitted=r.reviewed_binding->Omitted();
 const auto& source=scene->verified_owner->SelectedFidelity();
 const auto& plan=*r.reviewed_inspection->Grade();
 const auto& grade=plan.Source()->Profile();
 Need(r.reviewed_inspection->Scene()==scene&&r.physical&&r.physical->source==scene->actors&&
  r.technical_supersample_active&&!r.technical_supersample_tagged_diagnostic&&r.raster_width==2*r.width&&r.raster_height==2*r.height&&
  r.technical_static_shadow_active==static_world&&r.technical_actor_cast_active==bool(caster)&&!omitted.runtime_supersample&&!omitted.msaa&&
  omitted.static_shadows!=static_world&&omitted.actor_cast!=bool(caster)&&source.runtime_supersample&&source.viewport_samples==1&&
  grade.runtime_supersample&&grade.viewport_samples==1&&omitted.selected_id==source.id&&
  omitted.preset_sha256==source.signed_preset_sha256&&omitted.ramp_sha256==source.signed_ramp_sha256&&
  (exact_classic?(&grade==&source):(grade.signed_preset_sha256.empty()&&grade.signed_ramp_sha256.empty())),"exact selected or signed-source diagnostic 2x receipt, no production admission");
 if(exact_classic)CheckExactClassicProfile(r,scene,{},{});
 if(static_world){
  auto expected=source.EffectiveSceneShadows();
  Need(expected&&expected->strength>0.F&&expected->actor_cast,"actual original signed static and actor requests");
  expected->actor_cast=bool(caster);
  Need(plan.SceneGrade().shadows==expected&&grade.EffectiveSceneShadows()==expected&&omitted.shadow_channels.empty()&&
   omitted.actor_cast_channels.empty()==bool(caster)&&renderer.SceneShadowsActive()&&!renderer.ActorShadowActive()&&
   renderer.ActorShadowBuildCount()==0&&renderer.PeerShadowBuildCount()==0&&
   r.technical_static_shadow_depth!=bgfx::kInvalidHandle&&r.technical_static_shadow_build_count==1&&
   renderer.StaticShadowBuildCount()==1&&r.technical_static_shadow_rebuilt==!map,
   "actual source static style and one immutable world map build");
  if(!map)map=r.technical_static_shadow_depth;
  Need(*map==r.technical_static_shadow_depth,"actual same-key static world cache retained across camera/actor/Door changes");
  if(caster)caster->Check(renderer,r,scene);
 }
}
struct CausalFrame {Image pixels;B::Prepared candidate;Image raw;RC::Capture capture;};
constexpr unsigned causal_w=768,causal_h=432;
// Independent prior actual static-grade calibration, same signed scene.
// This is an explicit technical observation, not the main Player camera.
const CameraPlacement causal_camera{{0.F,11.5F,-1.7F},{-1.5F,1.F,0.F},true};
std::array<CausalFrame,2> StaticComparison(const std::array<Scene,2>& scenes,bool static_world,bool actor_cast=false,bool exact_classic=false,bool typed=false)
{
 std::array<CausalFrame,2> result;
 std::string error;SceneRenderer renderer;auto frame=bgfx::frame();
 const auto policy=exact_classic?B::Policy::InteractiveBasicDoorExactSelectedClassic2xValidation:
    actor_cast?B::Policy::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows:
    static_world?B::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows:B::Policy::InteractiveBasicDoorGradeOnly2xNoShadows;
 if(!renderer.InitializeOwnedTrioReviewedInspectionViewport(scenes[0],policy,frame,error))throw std::runtime_error(error);
 renderer.SetCamera(causal_camera);std::optional<std::uint16_t> map;ActorCastCacheWitness caster;
 for(unsigned i=0;i<scenes.size();++i){
  const auto& scene=scenes[i];Paired2xReadback pair;FrameDrain drain{renderer,frame};
  if(!renderer.PublishOwnedTrioReviewedInspectionScene(scene,NativeOwnedGradeSelection::Base,{},error))throw std::runtime_error(error);
  const auto candidate=renderer.SubmitOwnedTrioViewport(causal_w,causal_h,error);
  if(!candidate)throw std::runtime_error(error);
  VerifyReviewed2xGrade(renderer,*candidate,scene,static_world,map,actor_cast?&caster:nullptr,exact_classic);
  Need(candidate->physical->ids==std::array<std::string,3>{"primary","alpha","beta"},"same actual three owners for controlled static comparison");
  for(const auto& cloth:candidate->physical->garment)Need(cloth.final_positions&&cloth.measured_signed_pairs==0&&cloth.measured_full_body_pairs==0,"actual static comparison final garment");
  for(const auto& peer:candidate->physical->peer_body)Need(peer.body_triangles&&peer.pairs==0,"actual static comparison directed peers");
  pair.Queue(renderer,*candidate,static_world,actor_cast);Need(drain.Complete(true),"actual controlled static/cast candidate adopted");
  result[i].pixels=pair.Finish(renderer,frame,scene,actor_cast?&result[i].raw:nullptr,typed?&result[i].capture:nullptr,&causal_camera);
  result[i].candidate=candidate->reviewed_inspection;
 }
 return result;
}
// Independent legacy WORLD ONLY (no actors, actual canonical signed Doors)
// raw 2x raster and CPU 4-tap logical resolve. No owned render instance may
// coexist with this oracle; never alter the source Project or world state.
Image LegacyRaw(const B::Candidate& candidate,bool static_world,const NativeActorPhysicalPresentation::ActorPresentation* row=nullptr,bool cast=false,
 const SceneGeometry* diagnostic_geometry=nullptr,SceneRenderer::LegacyShadowFitWitness* fit=nullptr)
{
 const auto& scene=candidate.Scene();const auto& grade=candidate.Grade()->Source()->Profile();
 SceneViewportTarget target;SceneRenderer renderer;
 Need(renderer.Initialize(diagnostic_geometry?*diagnostic_geometry:scene->verified_owner->Geometry(),false),"independent actual signed world geometry");
 for(const auto& door:scene->world->doors)Need(renderer.SetDoorPose({door.center,door.yaw},door.door_index),"independent actual canonical Door pose");
 if(row){
  const auto& owners=scene->actors->owners->actors;
  const auto owner=std::ranges::find(owners,row->receipt.id,&NativeActorPhysicalPresentation::SealedOwner::id);
  Need(owner!=owners.end()&&owner->asset&&row==scene->actors->Find(row->receipt.id),"exact immutable legacy single-caster role");
  std::vector<CharacterExpressionAmount> face;for(const auto& e:*row->face)face.push_back({e.id,e.weight});
  Need(renderer.SetCharacter(*owner->asset,row->receipt.origin)&&renderer.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
    renderer.SetCharacterPoseExpression(row->pose,face,!row->receipt.published,false),"actual independent final actor pose/face/cloth");
  renderer.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
  const auto& contacts=renderer.CharacterGarmentContactResults();
  Need(!contacts.empty()&&std::ranges::all_of(contacts,[](const auto& c){return c.remaining_pairs==0;}),"actual independent single-role final garment surface solver");
 }
 renderer.SetCamera(causal_camera);renderer.ApplyFidelity(grade);
 Need(renderer.ApplyActorMood(grade,candidate.Grade()->ActorGrade().mood)&&renderer.ApplySceneMood(grade,candidate.Grade()->SceneGrade().mood),"independent exact base grade");
 const auto color=renderer.SubmitViewport(target,causal_w,causal_h,true,nullptr,true);
 const unsigned rw=2*causal_w,rh=2*causal_h;
 Need(bgfx::isValid(color)&&target.Width()==rw&&target.Height()==rh&&target.HasStencil()==bool(row)&&
     renderer.SceneShadowsActive()==static_world&&renderer.ActorShadowActive()==cast&&renderer.StaticShadowBuildCount()==unsigned(static_world)&&
     renderer.ActorShadowBuildCount()==unsigned(cast),
     "independent actual world-only 2x raster and exact static activation, no fallback");
 auto read=bgfx::createTexture2D(rw,rh,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 Need(bgfx::isValid(read),"independent actual world-only readback target");
 struct Cleanup{bgfx::TextureHandle h;~Cleanup(){bgfx::resetView(fate::npr::viewport_resolve);bgfx::destroy(h);}} cleanup{read};
 bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});auto frame=bgfx::frame();
 Image raw(std::size_t(rw)*rh);
 const auto ready=bgfx::read({.handle=read},raw.data());Need(ready!=UINT32_MAX,"independent actual world-only readback");
 do{frame=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
 if(fit){const auto measured=renderer.InspectLegacyShadowFit();Need(measured&&bool(measured->actor_map)==cast,"actual completed legacy map fit witness");*fit=*measured;}
 return raw;
}
Image WorldOnly(const B::Candidate& candidate,bool static_world)
{
 const auto raw=LegacyRaw(candidate,static_world);const unsigned rw=2*causal_w;
 Image logical(std::size_t(causal_w)*causal_h);
 for(unsigned y=0;y<causal_h;++y)for(unsigned x=0;x<causal_w;++x){
  const auto k=std::size_t(2*y)*rw+2*x;
  for(unsigned ch=0;ch<4;++ch)logical[y*causal_w+x][ch]=
   (unsigned(raw[k][ch])+raw[k+1][ch]+raw[k+rw][ch]+raw[k+rw+1][ch]+2)/4;
 }
 return logical;
}
void VerifyStaticCausality(const std::array<Scene,2>& scenes,std::string_view target)
{
 Need(scenes[0]&&scenes[1]&&scenes[0]->verified_owner==scenes[1]->verified_owner&&
  scenes[0]->actors->owners==scenes[1]->actors->owners&&scenes[0]->tick<scenes[1]->tick,"retained actual same source and session snapshots");
 const auto door=[&](const Scene& s){return std::ranges::find_if(s->world->doors,[&](const auto& d){return d.id==target;});};
 const auto closed=door(scenes[0]),open=door(scenes[1]);
 Need(closed!=scenes[0]->world->doors.end()&&!closed->open&&open!=scenes[1]->world->doors.end()&&open->open&&
  closed->center!=open->center&&closed->yaw!=open->yaw,"actual moved Door retained, not a static map caster/receiver");
 // Exclusive renderers live sequentially, no second CPU simulation or source mutation.
 Need(scenes[0]->world->doors.size()==scenes[1]->world->doors.size(),"actual stable Door layout");
 for(std::size_t i=0;i<scenes[0]->world->doors.size();++i)if(scenes[0]->world->doors[i].id!=target)
    Need(scenes[0]->world->doors[i]==scenes[1]->world->doors[i],"all other Doors unchanged in world-only comparison");
 const auto on=StaticComparison(scenes,true),off=StaticComparison(scenes,false);
 std::array<Image,2> unshadowed;
 const auto near=[](const auto& a,const auto& b){for(unsigned ch=0;ch<3;++ch)if(std::abs(int(a[ch])-int(b[ch]))>1)return false;return true;};
 const auto different=[](const auto& a,const auto& b){for(unsigned ch=0;ch<3;++ch)if(std::abs(int(a[ch])-int(b[ch]))>2)return true;return false;};
 for(unsigned i=0;i<2;++i){
  const auto& a=*on[i].candidate->Grade();const auto& b=*off[i].candidate->Grade();
  auto scene_without=a.SceneGrade();scene_without.shadows=b.SceneGrade().shadows;
  Need(on[i].candidate->Scene()==scenes[i]&&off[i].candidate->Scene()==scenes[i]&&
      a.ActorGrade()==b.ActorGrade()&&scene_without==b.SceneGrade(),"same actual scene, pose, camera and nonshadow grade");
  const auto world_on=WorldOnly(*on[i].candidate,true);unshadowed[i]=WorldOnly(*off[i].candidate,false);
  const auto& world_off=unshadowed[i];
  Need(world_on.size()==world_off.size()&&world_on.size()==on[i].pixels.size()&&world_on.size()==off[i].pixels.size(),"actual matched causal image sizes");
  std::size_t changed=0,world_changed=0,receiver=0;
  for(std::size_t k=0;k<world_on.size();++k){
   changed+=different(on[i].pixels[k],off[i].pixels[k]);
   if(different(world_on[k],world_off[k])){
    ++world_changed;
    receiver+=different(on[i].pixels[k],off[i].pixels[k])&&near(on[i].pixels[k],world_on[k])&&near(off[i].pixels[k],world_off[k]);
   }
  }
  Need(changed>=16&&world_changed>=16&&receiver>=16,"positive actual static-world receiver RGB causality in matched owned and independent world-only views");
  std::cout<<"ReviewedPlayerStaticCausality tick="<<scenes[i]->tick<<",open="<<i<<",owned="<<changed
    <<",world="<<world_changed<<",matched_receiver="<<receiver<<'\n';
 }
 std::size_t door_pixels=0;for(std::size_t k=0;k<unshadowed[0].size();++k)door_pixels+=unshadowed[0][k]!=unshadowed[1][k];
 Need(door_pixels>=16,"actual visible moved Door in constant-camera world-only no-shadow images");
 std::cout<<"ReviewedPlayerStatic world-only moved Door pixels="<<door_pixels<<" | dynamic Door neither static caster nor receiver\n";
}
using Fit=SceneRenderer::LegacyShadowFitWitness;
struct MaskControls {Image world;std::array<Image,3> solo,casts;std::array<Fit,7> fit;};
struct CastOracleResult {
 Image world,owned;std::array<std::vector<bool>,3> support;std::vector<bool> used;bool direct{};
};
CastOracleResult CheckCastRaw(const CausalFrame& actual,const B::Candidate& static_control,MaskControls* evidence=nullptr,RC::CastFrame* witness=nullptr)
{
 const auto& all=*actual.candidate;const auto& scene=all.Scene();
 constexpr unsigned rw=2*causal_w,rh=2*causal_h;
  CastOracleResult result;auto& world=result.world;world=LegacyRaw(static_control,true,nullptr,false,nullptr,evidence?&evidence->fit[0]:nullptr);
  const auto& owned=actual.raw;
  Need(owned.size()==std::size_t(rw)*rh&&world.size()==owned.size(),"actual raw 2x owned and independent world dimensions");
  std::array<Image,3> solo,casts;auto& support=result.support;
  auto& used=result.used;used.resize(world.size());unsigned i=0;
  for(const auto& row:scene->actors->actors){
   Need(i<3,"actual three actor roles only");
   solo[i]=LegacyRaw(static_control,true,&row,false,nullptr,evidence?&evidence->fit[1+2*i]:nullptr);
   casts[i]=LegacyRaw(all,true,&row,true,nullptr,evidence?&evidence->fit[2+2*i]:nullptr);
   Need(solo[i].size()==world.size()&&casts[i].size()==world.size(),"actual independent raw roles equal dimensions");
   support[i].resize(world.size());unsigned visible=0;
   for(std::size_t k=0;k<world.size();++k)if(solo[i][k]!=world[k]){
    Need(!used[k],"actual independently visible role supports disjoint");
    used[k]=support[i][k]=true;++visible;
   }
   std::cout<<"ReviewedPlayerCastActor tick="<<scene->tick<<",id="<<row.receipt.id<<",visible="<<visible<<'\n';
   Need(visible>=16,"positive actual independent visible role");if(witness)witness->role[i].visible=visible;++i;
  }
  Need(i==3,"all three actual owner roles");
  std::array<unsigned,3> positive{},marginal{},core{},same{};
  std::size_t outside=0,mismatch=0,alpha_mismatch=0;
  for(std::size_t k=0;k<world.size();++k)if(!used[k]){
   ++outside;auto expected=world[k];
   for(unsigned role=0;role<3;++role){
    positive[role]+=casts[role][k]!=world[k];
    alpha_mismatch+=casts[role][k][3]!=world[k][3];
    Need(casts[role][k][3]==world[k][3],"actual independent caster alpha unchanged");
    for(unsigned ch=0;ch<3;++ch)expected[ch]=std::min(expected[ch],casts[role][k][ch]);
   }
   mismatch+=owned[k]!=expected;
   for(unsigned role=0;role<3;++role){
    auto without=world[k];
    for(unsigned other=0;other<3;++other)if(other!=role)for(unsigned ch=0;ch<3;++ch)
       without[ch]=std::min(without[ch],casts[other][k][ch]);
    marginal[role]+=without!=expected;
   }
  }
  for(unsigned role=0;role<3;++role)for(unsigned y=1;y<rh-1;++y)for(unsigned x=1;x<rw-1;++x){
   bool inner=true;for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
     inner&=support[role][std::size_t(int(y)+dy)*rw+std::size_t(int(x)+dx)];
   if(!inner)continue;++core[role];
   same[role]+=owned[std::size_t(y)*rw+x]==casts[role][std::size_t(y)*rw+x];
  }
  // Always report original measured counts before a strict failure. Static
  // occlusion or another cast hiding a role is not counted as direct proof.
  std::cout<<"ReviewedPlayerCastUnion tick="<<scene->tick<<",mood="<<all.Grade()->SceneGrade().mood<<",outside="<<outside<<",mismatch="<<mismatch<<'\n';
  for(unsigned role=0;role<3;++role)std::cout<<"ReviewedPlayerCastRole tick="<<scene->tick<<",mood="<<all.Grade()->SceneGrade().mood<<",id="<<scene->actors->actors[role].receipt.id
   <<",positive="<<positive[role]<<",marginal="<<marginal[role]<<",core="<<core[role]<<",same="<<same[role]<<'\n';
  Need(outside>100&&mismatch==0,"actual exact independent three-role raw world min union");
  result.direct=true;
  for(unsigned role=0;role<3;++role){
   Need(core[role]>=16&&same[role]*100U>=core[role]*99U,"actual actor opaque core >=16 and >=99 percent");
   result.direct&=positive[role]>=16&&marginal[role]>=16;
  }
  if(witness){witness->capture=actual.capture;witness->outside=outside;witness->union_mismatch=mismatch;witness->alpha_mismatch=alpha_mismatch;
   for(unsigned role=0;role<3;++role){auto& w=witness->role[role];w.positive=positive[role];w.marginal=marginal[role];w.core=core[role];w.same=same[role];}}
  if(evidence){evidence->world=world;evidence->solo=std::move(solo);evidence->casts=std::move(casts);}
  return result;
}
CastOracleResult VerifyActorCastCausality(const std::array<Scene,2>& scenes,std::string_view target,bool exact_classic=false,RC::Observation* witness=nullptr)
{
 Need(scenes[0]&&scenes[1]&&scenes[0]->verified_owner==scenes[1]->verified_owner&&
   scenes[0]->actors->owners==scenes[1]->actors->owners&&scenes[0]->tick<scenes[1]->tick,"retained actual signed caster scene epoch");
 const auto find=[&](const Scene& scene){return std::ranges::find_if(scene->world->doors,[&](const auto& d){return d.id==target;});};
 const auto closed=find(scenes[0]),open=find(scenes[1]);
 Need(closed!=scenes[0]->world->doors.end()&&open!=scenes[1]->world->doors.end()&&!closed->open&&open->open&&
   closed->center!=open->center&&closed->yaw!=open->yaw,"actual moved Door geometry, not a caster or receiver");
 Need(scenes[0]->world->doors.size()==scenes[1]->world->doors.size(),"same actual signed Door layout");
 for(std::size_t i=0;i<scenes[0]->world->doors.size();++i)if(scenes[0]->world->doors[i].id!=target)
   Need(scenes[0]->world->doors[i]==scenes[1]->world->doors[i],"all other Door states unchanged");
 // A single new exclusive owned renderer captures both retained scenes.
 // Then destroy it before independent legacy controls; no second CPU smoke.
 const auto actual=StaticComparison(scenes,true,true,exact_classic,witness!=nullptr);
 std::string error;
 const auto static_binding=B::Bind(scenes[0],B::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows,error);
 if(!static_binding)throw std::runtime_error(error);
 B::Prepared previous;std::array<Image,2> worlds;CastOracleResult base;
 for(unsigned f=0;f<2;++f){
  const auto& scene=scenes[f];const auto& all=*actual[f].candidate;
  const auto static_control=static_binding->Prepare(scene,NativeOwnedGradeSelection::Base,{},previous,error);
  if(!static_control)throw std::runtime_error(error);
  previous=static_control;
  auto grade_without_cast=all.Grade()->SceneGrade();
  Need(grade_without_cast.shadows&&grade_without_cast.shadows->actor_cast,"actual signed-source actor cast grade");
  grade_without_cast.shadows->actor_cast=false;
  Need(all.Scene()==scene&&static_control->Scene()==scene&&all.Grade()->ActorGrade()==static_control->Grade()->ActorGrade()&&
    grade_without_cast==static_control->Grade()->SceneGrade(),"exact independent noncast grade and source scene");
  const auto checked=CheckCastRaw(actual[f],*static_control,nullptr,witness?(f?&witness->base_open:&witness->base_closed):nullptr);
  Need(checked.direct,"actual each direct and marginal caster contribution >=16; no masked/partial substitution");
  worlds[f]=checked.world;if(f==0){base=checked;if(exact_classic)base.owned=actual[f].raw;}
 }
 std::size_t moved=0;for(std::size_t k=0;k<worlds[0].size();++k)moved+=worlds[0][k]!=worlds[1][k];
 Need(moved>=16,"actual moved dynamic Door in constant-camera static-only world raster");
 if(witness)witness->moved_door_world_pixels=moved;
 std::cout<<"ReviewedPlayerCast world-only moved Door raw pixels="<<moved<<" | dynamic Door not a caster/receiver\n";
 return base;
}
struct ExactMoodFrames {
 std::string id;CausalFrame actor,paired,scene;RC::Capture reset_paired,reset_scene;
};
struct ExactMoodRun {CausalFrame base;std::vector<ExactMoodFrames> moods;};
ExactMoodRun CaptureExactMoods(const Scene& scene,bool masking_only=false,RC::Observation* witness=nullptr)
{
 using C=NativeOwnedGradeSelection;
 ExactMoodRun result;std::string error;SceneRenderer renderer;auto frame=bgfx::frame();
 if(!renderer.InitializeOwnedTrioReviewedInspectionViewport(scene,B::Policy::InteractiveBasicDoorExactSelectedClassic2xValidation,frame,error))throw std::runtime_error(error);
 renderer.SetCamera(causal_camera);
 ActorCastCacheWitness caster;std::optional<std::array<float,3>> key;std::optional<std::uint16_t> map;std::uint64_t builds=0;
 const auto capture=[&](C channel,std::string_view mood,std::string_view actor,std::string_view world){
  Paired2xReadback pair;FrameDrain drain{renderer,frame};
  if(!renderer.PublishOwnedTrioReviewedInspectionScene(scene,channel,mood,error))throw std::runtime_error(error);
  const auto r=renderer.SubmitOwnedTrioViewport(causal_w,causal_h,error);
  if(!r)throw std::runtime_error(error);
  CheckExactClassicProfile(*r,scene,actor,world);
  Need(r->physical&&r->physical->source==scene->actors&&r->physical->ids==std::array<std::string,3>{"primary","alpha","beta"}&&
   r->technical_static_shadow_active&&r->technical_actor_cast_active&&renderer.SceneShadowsActive()&&
   !renderer.ActorShadowActive()&&renderer.ActorShadowBuildCount()==0&&renderer.PeerShadowBuildCount()==0,
   "actual same physical scene and owned shader routes while selecting signed moods");
  for(const auto& cloth:r->physical->garment)Need(cloth.final_positions&&cloth.measured_signed_pairs==0&&cloth.measured_full_body_pairs==0,"actual same source final garment in signed mood");
  for(const auto& peer:r->physical->peer_body)Need(peer.body_triangles&&peer.pairs==0,"actual same source directed peer garment in signed mood");
  const auto actual_key=r->reviewed_inspection->Grade()->SceneGrade().key;
  const bool rebuild=key!=actual_key;builds+=rebuild;
  if(!map)map=r->technical_static_shadow_depth;
  Need(*map!=bgfx::kInvalidHandle&&r->technical_static_shadow_depth==*map&&r->technical_static_shadow_rebuilt==rebuild&&
      r->technical_static_shadow_build_count==builds&&renderer.StaticShadowBuildCount()==builds,"actual exact authored key controls static cache");
  caster.Check(renderer,*r,scene);pair.Queue(renderer,*r,true,true);
  Need(drain.Complete(true),"actual signed mood candidate adopted");
  key=actual_key;CausalFrame out;out.candidate=r->reviewed_inspection;out.pixels=pair.Finish(renderer,frame,scene,&out.raw,witness?&out.capture:nullptr,&causal_camera);
  return out;
 };
 if(!masking_only)result.base=capture(C::Base,{},{},{});
 const auto& source=scene->verified_owner->SelectedFidelity();
 Need(source.actor_moods.size()==4&&source.scene_moods.size()==4,"exact authored paired mood inventory");
 for(const auto& m:source.actor_moods){
  Need(std::ranges::find(source.scene_moods,m.id,&NativeSceneMood::id)!=source.scene_moods.end(),"same exact authored paired mood ID");
  if(masking_only){
   if(m.id=="sunset-backlight"||m.id=="extreme-dramatic"){ExactMoodFrames row;row.id=m.id;row.paired=capture(C::Paired,m.id,m.id,m.id);result.moods.push_back(std::move(row));}
   continue;
  }
  ExactMoodFrames row;row.id=m.id;
  row.actor=capture(C::ActorOnly,m.id,m.id,{});
  row.paired=capture(C::Paired,m.id,m.id,m.id);
  auto reset_paired=capture(C::Base,{},{},{});
  Need(reset_paired.raw==result.base.raw,"actual exact base image reset from paired mood");row.reset_paired=reset_paired.capture;
  if(witness){const auto ix=std::size_t(std::ranges::find(RC::moods,m.id)-RC::moods.begin());Need(ix<RC::moods.size(),"actual canonical mood reset");for(std::size_t k=0;k<result.base.raw.size();++k)witness->transitions[ix].reset_paired_mismatch+=reset_paired.raw[k]!=result.base.raw[k];}
  row.scene=capture(C::SceneOnly,m.id,{},m.id);
  auto reset_scene=capture(C::Base,{},{},{});
  Need(reset_scene.raw==result.base.raw,"actual exact base image reset from scene-only mood");row.reset_scene=reset_scene.capture;
  if(witness){const auto ix=std::size_t(std::ranges::find(RC::moods,m.id)-RC::moods.begin());Need(ix<RC::moods.size(),"actual canonical scene reset");for(std::size_t k=0;k<result.base.raw.size();++k)witness->transitions[ix].reset_scene_mismatch+=reset_scene.raw[k]!=result.base.raw[k];}
  result.moods.push_back(std::move(row));
 }
 if(masking_only){Need(result.moods.size()==2,"two exact signed masking moods");return result;}
 Need(caster.hits>0&&caster.writes>=3,"actual mood cache reuse and rebuild");
 if(witness){witness->caster_cache_hits=caster.hits;witness->caster_cache_writes=caster.writes;witness->mood_base=result.base.capture;}
 std::cout<<"ReviewedExactClassic mood transition static builds="<<builds<<",caster hits="<<caster.hits<<",writes="<<caster.writes<<'\n';
 return result;
}
// Only this explicit legacy counterfactual edits a local mesh copy. No
// verified owner, grade, physical snapshot, or owned renderer is changed.
SceneGeometry MaskBlockers(const Scene& scene,bool dramatic,std::array<float,6>& eligible,std::size_t* ranges=nullptr)
{
 const auto& source=scene->verified_owner->Geometry();auto copy=source;
 const auto add=[&](std::string_view id,std::size_t first,std::size_t end){
  const auto r=scene->verified_owner->StaticCasterRange(id);
  Need(r&&r->first_index==first&&r->end_index==end,"exact reviewed named caster range");
  copy.no_scene_shadow.push_back({first,end});if(ranges)++*ranges;
  std::cout<<"ReviewedPlayerMask suppress legacy caster only "<<id<<' '<<first<<','<<end<<'\n';
 };
 if(dramatic)add("original-street-north",660,14436);
 else add("original-street-south",14436,26424);
 add("original-street-shop-identity",81522,86112);
 std::ranges::sort(copy.no_scene_shadow,{},&SceneGeometry::NoSceneShadowRange::first_index);
 std::vector<SceneGeometry::NoSceneShadowRange> merged;
 for(const auto& r:copy.no_scene_shadow){
  if(!merged.empty()&&r.first_index<=merged.back().end_index)merged.back().end_index=std::max(merged.back().end_index,r.end_index);
  else merged.push_back(r);
 }
 copy.no_scene_shadow=std::move(merged);
 const auto bounds=[](const SceneGeometry& mesh){
  std::optional<std::array<float,6>> b;
  for(std::size_t i=0;i<mesh.triangles.size();i+=3){
   if(mesh.background&&mesh.background->ContainsTriangle(i))continue;
   if(std::ranges::any_of(mesh.no_scene_shadow,[&](const auto& r){return r.first_index<=i&&i<r.end_index;}))continue;
   const SceneGeometry::ColorRange* paint=nullptr;
   const auto textured=std::ranges::find_if(mesh.texture_ranges,[&](const auto& r){return r.paint.first_index<=i&&i<r.paint.end_index;});
   if(textured!=mesh.texture_ranges.end())paint=&textured->paint;
   else{
    const auto colored=std::ranges::find_if(mesh.color_ranges,[&](const auto& r){return r.first_index<=i&&i<r.end_index;});
    if(colored!=mesh.color_ranges.end())paint=&*colored;
   }
   if(paint&&paint->blended)continue;
   for(unsigned c=0;c<3;++c){
    const auto offset=std::size_t(mesh.triangles[i+c])*3;
    Need(offset+2<mesh.positions.size(),"exact eligible caster index");
    const auto* v=mesh.positions.data()+offset;
    if(!b)b=std::array<float,6>{v[0],v[1],v[2],v[0],v[1],v[2]};
    for(unsigned a=0;a<3;++a){(*b)[a]=std::min((*b)[a],v[a]);(*b)[a+3]=std::max((*b)[a+3],v[a]);}
   }
  }
  return b;
 };
 const auto a=bounds(source),b=bounds(copy);
 Need(a&&b&&*a==*b&&copy.positions==source.positions&&copy.triangles==source.triangles,"independent exact same eligible caster bounds and geometry");
 eligible=*a;
 std::cout<<"ReviewedPlayerMask independently equal eligible bounds";for(float v:*a)std::cout<<' '<<v;std::cout<<'\n';
 return copy;
}
MaskControls CaptureMaskControls(const B::Candidate& all,const B::Candidate& no_cast,const SceneGeometry* geometry)
{
 MaskControls c;c.world=LegacyRaw(no_cast,true,nullptr,false,geometry,&c.fit[0]);
 unsigned i=0;
 for(const auto& row:all.Scene()->actors->actors){
  Need(i<3,"actual three retained roles");
  c.solo[i]=LegacyRaw(no_cast,true,&row,false,geometry,&c.fit[1+2*i]);
  c.casts[i]=LegacyRaw(all,true,&row,true,geometry,&c.fit[2+2*i]);++i;
 }
 Need(i==3,"all three retained roles");
 return c;
}
bool VerifyMaskControls(const Scene& scene,std::string_view mood,const B::Candidate& all,const B::Candidate& control,
 const CastOracleResult& checked,const MaskControls& original,RC::MaskChecks* witness=nullptr)
{
 const bool dramatic=mood=="extreme-dramatic";bool all_restored=true;
  std::array<float,6> eligible{};auto geometry=MaskBlockers(scene,dramatic,eligible,witness?&witness->named_ranges:nullptr);
  const auto alternate=CaptureMaskControls(all,control,&geometry);
  for(unsigned i=0;i<original.fit.size();++i){
   const bool a=original.fit[i].static_bounds==eligible,b=alternate.fit[i].static_bounds==eligible;
   if(witness){witness->eligible_bounds_compared+=2;witness->eligible_bounds_mismatch+=!a+!b;witness->compared_fits++;witness->fit_mismatch+=original.fit[i]!=alternate.fit[i];}
   Need(a&&b,"independent eligible bounds equal every actual completed static fit");
  }
  Need(original.fit==alternate.fit,"actual identical static AND each role actor map matrix, bias, size, depth, key, fit and pose");
  const auto n=original.world.size();Need(alternate.world.size()==n,"exact alternate raster dimensions");
  std::array<unsigned,3> positive{},marginal{},restored{},restored_marginal{},shade_bad{},alternate_positive{},alternate_marginal{};
  for(unsigned i=0;i<3;++i)Need(original.solo[i].size()==n&&original.casts[i].size()==n&&alternate.solo[i].size()==n&&alternate.casts[i].size()==n,"all actual role raster dimensions");
  for(std::size_t k=0;k<n;++k){
   if(!checked.used[k]){
    auto combined=original.world[k];
    for(unsigned i=0;i<3;++i){
     positive[i]+=original.casts[i][k]!=original.world[k];
     for(unsigned ch=0;ch<3;++ch)combined[ch]=std::min(combined[ch],original.casts[i][k][ch]);
    }
    for(unsigned i=0;i<3;++i){
     auto without=original.world[k];for(unsigned j=0;j<3;++j)if(i!=j)for(unsigned ch=0;ch<3;++ch)without[ch]=std::min(without[ch],original.casts[j][k][ch]);
     marginal[i]+=without!=combined;
    }
   }
   if(checked.used[k]||std::ranges::any_of(alternate.solo,[&](const auto& image){return image[k]!=alternate.world[k];}))continue;
   if(witness)++witness->common_receiver_pixels;
   auto combined=alternate.world[k];
   for(unsigned i=0;i<3;++i){
    if(witness)witness->receiver_alpha_mismatch+=alternate.casts[i][k][3]!=alternate.world[k][3];
    Need(alternate.casts[i][k][3]==alternate.world[k][3],"counterfactual independent receiver alpha exact");
    for(unsigned ch=0;ch<3;++ch)combined[ch]=std::min(combined[ch],alternate.casts[i][k][ch]);
   }
   for(unsigned i=0;i<3;++i){
    const auto& id=scene->actors->actors[i].receipt.id;
    bool darker=false,already=true;for(unsigned ch=0;ch<3;++ch){darker|=alternate.casts[i][k][ch]<alternate.world[k][ch];already&=original.world[k][ch]<=alternate.casts[i][k][ch];}
    const bool missing=id=="primary"||id==(dramatic?"alpha":"beta");
    if(alternate.casts[i][k]==alternate.world[k])continue;
    if(!darker){if(missing){++shade_bad[i];if(witness)++witness->role[i].not_already_shaded;}continue;}
    ++alternate_positive[i];
    auto without=alternate.world[k];for(unsigned j=0;j<3;++j)if(j!=i)for(unsigned ch=0;ch<3;++ch)without[ch]=std::min(without[ch],alternate.casts[j][k][ch]);
    alternate_marginal[i]+=without!=combined;
    if(!missing)continue;
    ++restored[i];shade_bad[i]+=!already||original.casts[i][k]!=original.world[k]||original.world[k][3]!=alternate.world[k][3];
    if(witness){auto& row=witness->role[i];row.not_already_shaded+=!already;row.original_changed+=original.casts[i][k]!=original.world[k];row.alpha_mismatch+=original.world[k][3]!=alternate.world[k][3];}
    restored_marginal[i]+=without!=combined;
   }
  }
  for(unsigned i=0;i<3;++i){
   const auto& id=scene->actors->actors[i].receipt.id;
   const bool missing=id=="primary"||id==(dramatic?"alpha":"beta");
   if(witness){witness->original_positive[i]=positive[i];witness->original_marginal[i]=marginal[i];witness->alternate_positive[i]=alternate_positive[i];witness->alternate_marginal[i]=alternate_marginal[i];witness->role[i].restored=restored[i];witness->role[i].marginal=restored_marginal[i];}
   Need(missing?(positive[i]==0&&marginal[i]==0):(positive[i]==(dramatic?5073U:834U)&&marginal[i]==positive[i]),"exact original zero masks and positive role control");
   if(missing){
    std::cout<<"ReviewedPlayerMask restored "<<mood<<' '<<id<<" direct="<<restored[i]<<" marginal="<<restored_marginal[i]<<" not_already_shaded="<<shade_bad[i]<<'\n';
    all_restored&=restored[i]>=16&&restored_marginal[i]>=16&&shade_bad[i]==0;
   }else{
    std::cout<<"ReviewedPlayerMask positive control "<<mood<<' '<<id<<" original="<<positive[i]<<" marginal="<<marginal[i]<<" alternate="<<alternate_positive[i]<<" alternate_marginal="<<alternate_marginal[i]<<'\n';
    all_restored&=alternate_positive[i]>=16&&alternate_marginal[i]>=16;
   }
  }
  const auto replay=CaptureMaskControls(all,control,nullptr);
  if(witness){
   for(unsigned i=0;i<original.fit.size();++i){++witness->replay_fits;witness->replay_fit_mismatch+=replay.fit[i]!=original.fit[i];}
   const auto compare=[&](const Image& a,const Image& b){Need(a.size()==b.size(),"actual equal replay image sizes");++witness->replay_images;witness->replay_pixels+=a.size();for(std::size_t k=0;k<a.size();++k)witness->replay_pixel_mismatch+=a[k]!=b[k];};
   compare(replay.world,original.world);for(unsigned i=0;i<3;++i){compare(replay.solo[i],original.solo[i]);compare(replay.casts[i],original.casts[i]);}
  }
  Need(replay.fit==original.fit&&replay.world==original.world&&replay.solo==original.solo&&replay.casts==original.casts,"original exact source images and fit replay after intervention");
  std::cout<<"ReviewedPlayerMask original replay exact "<<mood<<'\n';
 return all_restored;
}

void VerifyExactClassicMask(const Scene& scene,std::string_view target)
{
 Need(scene&&scene->tick==1&&scene->verified_owner&&!scene->verified_owner->RenderAdmissionAllowed()&&scene->actors&&scene->world,
      "same verified closed B4 tick1 only, no full admission");
 const auto door=std::ranges::find_if(scene->world->doors,[&](const auto& d){return d.id==target;});
 Need(door!=scene->world->doors.end()&&!door->open&&door->locked,"exact original closed locked target");
 const auto frames=CaptureExactMoods(scene,true);
 std::string error;
 const auto binding=B::Bind(scene,B::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows,error);
 if(!binding)throw std::runtime_error(error);
 bool all_restored=true;
 for(const auto& mood:frames.moods){
  const auto& all=*mood.paired.candidate;
  const auto control=binding->Prepare(scene,NativeOwnedGradeSelection::Paired,mood.id,{},error);
  if(!control)throw std::runtime_error(error);
  auto no_cast=all.Grade()->SceneGrade();
  Need(no_cast.shadows&&no_cast.shadows->actor_cast,"actual exact signed source cast request");no_cast.shadows->actor_cast=false;
  Need(all.Scene()==scene&&control->Scene()==scene&&all.Grade()->ActorGrade()==control->Grade()->ActorGrade()&&no_cast==control->Grade()->SceneGrade(),"exact same paired source, only independent legacy control cast disabled");
  MaskControls original;
  const auto checked=CheckCastRaw(mood.paired,*control,&original);
  Need(!checked.direct,"original strict signed direct failure reproduced");
  all_restored&=VerifyMaskControls(scene,mood.id,all,*control,checked,original);
 }
 Need(all_restored,"named static-only same-fit intervention failed to explain every missing direct and marginal cast");
 std::cout<<"ReviewedPlayerMask diagnostic only; strict signed direct failure remains\n";
}

void VerifyExactClassicMoods(const std::array<Scene,2>& scenes,std::string_view target,RC::Observation* witness=nullptr,const NativeReviewedPackageOrigin* package=nullptr)
{
 // Strict Base proof on both real signed closed/open snapshots; it must
 // pass independently before all moods on the retained closed snapshot.
 const auto base_checked=VerifyActorCastCausality(scenes,target,true,witness);
 const auto frames=CaptureExactMoods(scenes[0],false,witness);
 if(witness){witness->compared_recreated_base_pixels=frames.base.raw.size();Need(frames.base.raw.size()==base_checked.owned.size(),"actual recreated Base size");for(std::size_t k=0;k<frames.base.raw.size();++k)witness->recreated_base_mismatch+=frames.base.raw[k]!=base_checked.owned[k];}
 Need(frames.base.raw==base_checked.owned,"actual exact Base raw image across independently recreated same-source owned renderers");
 std::string error;const auto controls=B::Bind(scenes[0],B::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows,error);
 if(!controls)throw std::runtime_error(error);
 constexpr unsigned rw=2*causal_w,rh=2*causal_h;
 bool all_direct=true,mask_complete=true;
 for(const auto& mood:frames.moods){
  const auto static_only=controls->Prepare(scenes[0],NativeOwnedGradeSelection::Paired,mood.id,{},error);
  if(!static_only)throw std::runtime_error(error);
  const auto& paired=*mood.paired.candidate->Grade();
  auto no_cast=paired.SceneGrade();Need(no_cast.shadows&&no_cast.shadows->actor_cast,"actual original paired actor cast");
  no_cast.shadows->actor_cast=false;
  Need(paired.ActorGrade()==static_only->Grade()->ActorGrade()&&no_cast==static_only->Grade()->SceneGrade(),"independent exact same mood with only cast disabled");
  const auto m=std::ranges::find(RC::moods,mood.id);Need(m!=RC::moods.end(),"actual canonical signed mood identity");
  const auto ix=std::size_t(m-RC::moods.begin());
  const bool diagnosis=witness&&(mood.id=="sunset-backlight"||mood.id=="extreme-dramatic");
  MaskControls original;
  const auto checked=CheckCastRaw(mood.paired,*static_only,diagnosis?&original:nullptr,witness?&witness->paired[ix]:nullptr);
  if(diagnosis){
   Need(!checked.direct,"original strict direct failure still reproduced");
   auto& mask=witness->paired[ix].mask.emplace();
   mask_complete&=VerifyMaskControls(scenes[0],mood.id,*mood.paired.candidate,*static_only,checked,original,&mask);
  }
  all_direct&=checked.direct;
  // Actual independent masks for Base and this paired mood. Exclude every
  // role support in either image from the world comparison; use only the
  // common inner 3x3 opaque supports for actor-channel attribution.
  const auto& base=frames.base.raw;const auto& actor=mood.actor.raw;const auto& world=mood.scene.raw;const auto& both=mood.paired.raw;
  Need(base.size()==std::size_t(rw)*rh&&actor.size()==base.size()&&world.size()==base.size()&&both.size()==base.size(),
       "actual matched authored mood raw images");
  std::size_t outside=0,world_delta=0,actor_only_world_bad=0,paired_world_bad=0;
  for(std::size_t k=0;k<base.size();++k)if(!base_checked.used[k]&&!checked.used[k]){
   ++outside;world_delta+=world[k]!=base[k];actor_only_world_bad+=actor[k]!=base[k];paired_world_bad+=both[k]!=world[k];
  }
  if(witness){auto& t=witness->transitions[ix];t.actor_only=mood.actor.capture;t.scene_only=mood.scene.capture;t.reset_from_paired=mood.reset_paired;t.reset_from_scene=mood.reset_scene;
   t.compared_reset_pixels=frames.base.raw.size();t.outside=outside;t.world_delta=world_delta;t.actor_only_world_mismatch=actor_only_world_bad;t.paired_world_mismatch=paired_world_bad;}
  Need(outside>100&&world_delta>=16&&actor_only_world_bad==0&&paired_world_bad==0,"actual independent nonactor world grade and actor-only isolation");
  for(unsigned role=0;role<3;++role){
   unsigned core=0,scene_same=0,paired_same=0,actor_delta=0;
   for(unsigned y=1;y<rh-1;++y)for(unsigned x=1;x<rw-1;++x){
    bool inner=true;for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
      const auto k=std::size_t(int(y)+dy)*rw+std::size_t(int(x)+dx);
      inner&=base_checked.support[role][k]&&checked.support[role][k];
    }
    if(!inner)continue;++core;const auto k=std::size_t(y)*rw+x;
    scene_same+=world[k]==base[k];paired_same+=both[k]==actor[k];actor_delta+=actor[k]!=base[k];
   }
   std::cout<<"ReviewedExactClassicMood id="<<mood.id<<",role="<<scenes[0]->actors->actors[role].receipt.id
     <<",core="<<core<<",scene_same="<<scene_same<<",paired_same="<<paired_same<<",actor_delta="<<actor_delta<<'\n';
   if(witness){auto& t=witness->transitions[ix];t.core[role]=core;t.scene_same[role]=scene_same;t.paired_same[role]=paired_same;t.actor_delta[role]=actor_delta;}
   Need(core>=16&&scene_same*100U>=core*99U&&paired_same*100U>=core*99U&&actor_delta>0,"actual independent authored actor/scene color channels");
  }
  std::cout<<"ReviewedExactClassicMood id="<<mood.id<<",direct_all_roles="<<checked.direct<<",world_delta="<<world_delta
   <<" | exact signed selected source, no production admission\n";
 }
 // Historical static masking is physically plausible, but no untested
 // counterfactual or alternate pose/mood can turn a real direct failure
 // into an accepted exact signed scene. Record all measured moods first.
 if(!witness)Need(all_direct,"exact signed Classic strict direct/marginal mood validation blocked; actual measured counts retained, no masking substitution");
 else{
  std::string error;const auto receipt=RC::Receipt::Evaluate(*witness,error);
  if(!receipt)throw std::runtime_error(error);
  const auto direct=std::ranges::count(receipt->Roles(),RC::Visibility::DirectVisible);
  const auto masked=std::ranges::count(receipt->Roles(),RC::Visibility::ProvedStaticMasked);
  Need(mask_complete&&!all_direct&&!receipt->StrictDirectVisibility()&&receipt->CausalRenderCorrectness()&&direct==14&&masked==4,"actual exact scope causal correctness requires 14 direct and 4 proved static masked, not strict direct visibility");
  using Json=nlohmann::json;Json rows=Json::array();
  for(unsigned i=0;i<receipt->Roles().size();++i){
   const auto& cast=i<3?witness->base_closed:i<6?witness->base_open:witness->paired[(i-6)/3];
   const auto& role=cast.role[i%3];const auto state=receipt->Roles()[i];
   Json row={{"role",std::string(RC::roles[i%3])},{"frame",i<3?"BaseClosed":i<6?"BaseOpen":std::string(RC::moods[(i-6)/3])},
     {"state",state==RC::Visibility::DirectVisible?"DirectVisible":state==RC::Visibility::ProvedStaticMasked?"ProvedStaticMasked":"Unknown"},
     {"visible",role.visible},{"positive",role.positive},{"marginal",role.marginal},{"core",role.core},{"same",role.same}};
   if(cast.mask){const auto& m=cast.mask->role[i%3];row["restored"]=m.restored;row["restored_marginal"]=m.marginal;}
   rows.push_back(std::move(row));
  }
  Json result={{"kind","fate.reviewed.classic.causal-correctness"},{"project_sha256",receipt->ProjectSha()},{"recipe_sha256",receipt->RecipeSha()},
   {"scene_runtime_sha256",receipt->SceneRuntimeSha()},{"preset_sha256",receipt->PresetSha()},{"ramp_sha256",receipt->RampSha()},
   {"strict_direct_visibility",receipt->StrictDirectVisibility()},{"causal_correctness",receipt->CausalRenderCorrectness()},
   {"direct",direct},{"proved_static_masked",masked},{"roles",std::move(rows)},{"production_admitted",false},{"render_admitted",scenes[0]->verified_owner->RenderAdmissionAllowed()}};
  if(package){
   Need(package->Owner()==scenes[0]->verified_owner&&package->Owner()==scenes[1]->verified_owner,"actual package retains the exact verified owner throughout causal receipt");
   result["package"]={{"purpose","private-owner-reviewed-v2-not-for-redistribution"},{"manifest_sha256",package->ManifestSha()},
     {"player_sha256",package->PlayerSha()},{"kernel_sha256",package->KernelSha()},{"files",package->Files()},
     {"consumed_project_files",package->ConsumedProjectFiles()},{"closure_preflight_verified",true}};
  }
  std::cout<<"ReviewedClassicCausalReceipt "<<result.dump()<<'\n';
 }

}
// Preserve physical WASD precedence under remapped keyboard layouts:
// logical V on a movement scancode is still movement, never a face toggle.
constexpr bool FaceInspectionKey(SDL_Keycode key,SDL_Scancode scan,bool down,bool repeat)
{
 return key==SDLK_V&&down&&!repeat&&scan!=SDL_SCANCODE_W&&scan!=SDL_SCANCODE_A&&
    scan!=SDL_SCANCODE_S&&scan!=SDL_SCANCODE_D;
}
static_assert(!FaceInspectionKey(SDLK_V,SDL_SCANCODE_W,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_A,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_S,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_D,true,false)&&
 FaceInspectionKey(SDLK_V,SDL_SCANCODE_V,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_V,false,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_V,true,true));
struct Controls {
 bool w{},a{},s{},d{},paused{},quit{},focus=true;
 std::optional<I> door;
 void Clear(){w=a=s=d=false;door.reset();}
 // Platform-neutral command decoding. Headless smoke calls this directly
 // with explicit deterministic key intents; only the SDL host receives SDL events.
 void Key(SDL_Keycode key,SDL_Scancode scan,bool down,bool repeat,bool interactive){
  if(!focus)return;
  switch(scan){
  case SDL_SCANCODE_W:w=down;return;
  case SDL_SCANCODE_A:a=down;return;
  case SDL_SCANCODE_S:s=down;return;
  case SDL_SCANCODE_D:d=down;return;
  default:break;
  }
  if(!down||repeat)return;
  switch(key){
  case SDLK_ESCAPE:quit=true;return;
  case SDLK_P:paused=!paused;Clear();return;
  case SDLK_E:case SDLK_U:case SDLK_L:
   if(!interactive||paused||door){std::cerr<<"Reviewed input refused: Door request not available.\n";return;}
   door=key==SDLK_E?I::Interact:key==SDLK_U?I::SetUnlocked:I::SetLocked;return;
  case SDLK_C:case SDLK_SPACE:case SDLK_LSHIFT:case SDLK_RSHIFT:
  case SDLK_F6:case SDLK_F7:case SDLK_F10:
   std::cerr<<"Reviewed input refused: unsupported camera, jump, sprint or Fidelity control.\n";return;
  default:return;
  }
 }
 void Handle(const SDL_Event& e,SDL_WindowID window,PlayerCamera& camera,bool interactive){
  if(e.type==SDL_EVENT_QUIT){quit=true;return;}
  if(e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED&&e.window.windowID==window){quit=true;return;}
  if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST&&e.window.windowID==window){focus=false;Clear();return;}
  if(e.type==SDL_EVENT_WINDOW_FOCUS_GAINED&&e.window.windowID==window){focus=true;return;}
  if(e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_KEY_UP){
   if(e.key.windowID!=window||!focus)return;
   if(FaceInspectionKey(e.key.key,e.key.scancode,e.type==SDL_EVENT_KEY_DOWN,e.key.repeat)){camera.HandleEvent(e);return;}
   Key(e.key.key,e.key.scancode,e.type==SDL_EVENT_KEY_DOWN,e.key.repeat,interactive);return;
  }
  if(!focus)return;
  if(e.type==SDL_EVENT_MOUSE_MOTION&&e.motion.windowID==window&&std::isfinite(e.motion.xrel)&&std::isfinite(e.motion.yrel))camera.HandleEvent(e);
  if(e.type==SDL_EVENT_MOUSE_WHEEL&&e.wheel.windowID==window)camera.HandleEvent(e);
 }
 std::array<float,2> Movement(const PlayerCamera& camera)const{
  return camera.ReviewedHorizontalInput(float(d)-float(a),float(w)-float(s));
 }
};
void PushKey(SDL_WindowID id,SDL_Keycode key,SDL_Scancode scan,bool down=true,bool repeat=false){
 SDL_Event e{};e.type=down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;e.key.windowID=id;
 e.key.key=key;e.key.scancode=scan;e.key.down=down;e.key.repeat=repeat;
 Need(SDL_PushEvent(&e),"actual SDL test event enqueue");
}
// Same deterministic smoke state machine for actual window and offscreen CLI.
// Window dispatches SDL events, offscreen dispatches direct semantic input;
// neither invokes physics or Rust outside the shared host. Exact private
// original fixture camera yaw 45 degrees means W+A
// moves down the signed +Z corridor. No other Project is assumed to match it.
struct Smoke {
 bool interactive{},bounded{};unsigned phase{},loops{},move_loops{},presented{},resized_presented{};bool resized{},paused_seen{};
 float start_z{},blocked_z{};std::array<float,3> start_feet{};std::uint64_t paused_tick{};
 std::function<void(SDL_Keycode,SDL_Scancode,bool,bool)> dispatch;
 std::function<void()> resize;
 void Forward(bool down){dispatch(SDLK_W,SDL_SCANCODE_W,down,false);dispatch(SDLK_A,SDL_SCANCODE_A,down,false);}
 void Back(bool down){dispatch(SDLK_S,SDL_SCANCODE_S,down,false);dispatch(SDLK_D,SDL_SCANCODE_D,down,false);}
 void Key(SDL_Keycode key,SDL_Scancode scan){dispatch(key,scan,true,false);dispatch(key,scan,false,false);}
 static float Z(Session& s){return s.LastCompleteSnapshot()->inputs.Find("primary")->feet[2];}
 bool Moved(Session& s)const{
  if(!bounded)return Z(s)>=start_z+.14F;
  const auto& f=s.LastCompleteSnapshot()->inputs.Find("primary")->feet;
  return std::hypot(f[0]-start_feet[0],f[2]-start_feet[2])>=.14F;
 }
 // Returns fixed-step smoke time; real user mode uses measured elapsed time.
 double Before(Session& s){
  Need(++loops<170,"bounded actual reviewed Player smoke");
  const auto dt=PhysicsWorld::fixed_step;
  if(phase==0){start_z=Z(s);if(bounded)start_feet=s.LastCompleteSnapshot()->inputs.Find("primary")->feet;paused_tick=s.LastCompleteScene()->tick;Key(SDLK_P,SDL_SCANCODE_P);phase=1;return dt;}
  if(phase==1){Need(s.LastCompleteScene()->tick==paused_tick,"actual pause freezes tick");paused_seen=true;Key(SDLK_P,SDL_SCANCODE_P);phase=2;return dt;}
  if(!interactive){
   if(phase==2){Forward(true);phase=3;return 4*dt;}
   if(phase==3&&!Moved(s))return 4*dt;
   if(phase==3){Forward(false);phase=10;}
  }else{
   if(phase==2){Key(SDLK_E,SDL_SCANCODE_E);dispatch(SDLK_E,SDL_SCANCODE_E,true,true);phase=3;return dt;}
   if(phase==3){Key(SDLK_U,SDL_SCANCODE_U);phase=4;return dt;}
   if(phase==4){Forward(true);move_loops=0;phase=5;}
   if(phase==5&&move_loops++<12)return 4*dt;
   if(phase==5){blocked_z=Z(s);Need(blocked_z>start_z+.25F&&blocked_z<.95F,"actual closed signed collider stops Player");Key(SDLK_E,SDL_SCANCODE_E);phase=6;return 4*dt;}
   if(phase==6){Need(Z(s)>blocked_z+.04F,"actual open collider releases next fixed steps");phase=7;}
   if(phase==7&&Z(s)<1.16F)return dt;
   if(phase==7){Need(Z(s)<1.30F,"actual capsule in candidate panel");Forward(false);Key(SDLK_E,SDL_SCANCODE_E);phase=8;return dt;}
   if(phase==8){Back(true);phase=9;}
   if(phase==9&&Z(s)>.5F)return dt;
   if(phase==9){Back(false);Key(SDLK_E,SDL_SCANCODE_E);phase=11;return dt;}
   if(phase==11){Key(SDLK_L,SDL_SCANCODE_L);phase=10;return dt;}
  }
  if(phase==10&&!resized){resize();resized=true;return dt;}
  if(phase==10&&resized_presented>=2){Key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE);phase=12;}
  return dt;
 }
 void After(const NativeActorCpuScheduler::UpdateResult& r){
  if(!interactive)return;
  if(phase!=3&&phase!=4&&phase!=6&&phase!=8&&phase!=11&&phase!=10)return;
  const NativeActorCpuScheduler::PlayerDoorOutcome* outcome=nullptr;
  for(const auto& tick:r.completed)if(tick.player_door){Need(!outcome,"one actual fixed Door edge");outcome=&*tick.player_door;}
  if(!outcome){Need(phase==10,"expected actual Door outcome");return;}
  const auto event=[&](std::string_view name,std::string_view suffix){
   const auto& reply=outcome->rust_reply.at("event");
   return outcome->outcome==O::RustReply&&reply.at("event").get<std::string>()==name&&reply.at("payload").get<std::string>().ends_with(suffix);
  };
  if(phase==3)Need(event("OnDenied","reason=locked"),"actual Player locked denial");
  if(phase==4)Need(event("OnStateChanged","key=locked,value=false"),"actual Player unlock");
  if(phase==6)Need(r.completed.size()==4&&r.completed.front().player_door&&event("OnUsed","state=Open"),"actual Player first fixed open");
  if(phase==8)Need(outcome->outcome==O::BlockedByActor&&outcome->rust_reply.is_null(),"actual Player blocked close");
  if(phase==11)Need(event("OnUsed","state=Closed"),"actual Player close");
  if(phase==10)Need(event("OnStateChanged","key=locked,value=true"),"actual Player relock");
 }
};
}
static int RunReviewedNativePlayerImpl(const char* path,std::string_view sha,bool interactive,std::string_view target,bool smoke,bool headless,bool supersample,bool static_world,bool actor_cast,bool exact_classic,bool mask_diagnostic,bool causal_correctness,const NativeReviewedPackageOrigin* package,bool nearest_door,bool bounded=false,bool bounded_tagged_2x=false)
{
 try{
  Need(GetRequestedRenderer()==bgfx::RendererType::Vulkan&&(!headless||smoke)&&(!supersample||(headless&&smoke&&interactive))&&(!static_world||supersample)&&(!actor_cast||static_world)&&(!exact_classic||actor_cast)&&(!mask_diagnostic||exact_classic)&&(!causal_correctness||(exact_classic&&!mask_diagnostic)),"Reviewed Player requires Vulkan; offscreen is explicit acceptance only.");
  Need(!nearest_door||(interactive&&!smoke&&!headless&&!package&&target.empty()),"Nearest Door is explicit live reviewed input policy");
  Need(!package||(causal_correctness&&headless&&interactive&&target=="interactive-door"),"reviewed package only supports exact headless causal Player mode");
  Need(!bounded||(!interactive&&target.empty()&&!package&&!supersample&&!static_world&&!actor_cast&&!exact_classic&&!mask_diagnostic&&!causal_correctness&&!nearest_door),
       "Bounded reviewed Player supports explicit doorless 1x/no-shadow only.");
  Need(!bounded_tagged_2x||(bounded&&headless&&smoke),"Bounded tagged shadow 2x is explicit headless acceptance only.");
  std::string error;auto owner=package?package->Owner():bounded?OpenReviewedBoundedPhysicalSceneV2(path,sha,error):OpenReviewedPhysicalSceneV2(path,sha,error);
  if(!owner)throw std::runtime_error(error);
  Need(!owner->RenderAdmissionAllowed(),"Full signed render admission is not this diagnostic.");
  if(causal_correctness)Need(owner->ReviewedProjectSha256()==RC::project_sha,"exact known reviewed B4 causal source required");
  auto session=bounded?Session::OpenBoundedDoorless(owner,error):interactive?Session::OpenInteractiveBasicDoor(owner,error):Session::Open(owner,error);
  if(!session)throw std::runtime_error(error);
  const auto initial=session->InitialWorldTable();
  Need(initial&&(!interactive?target.empty()&&initial->doors.empty():
   nearest_door?!initial->doors.empty():std::ranges::any_of(initial->doors,[&](const auto& d){return d.id==target;})),"Reviewed Player requires explicit existing signed Door ID in interactive mode.");
  const auto boot=session->Advance(PhysicsWorld::fixed_step,0,0,false,error);
  if(!boot.ok||boot.completed.size()!=1)throw std::runtime_error(error);
  std::vector<std::string> bounded_ids;
  std::vector<std::array<float,3>> bounded_start;
  if(bounded){
   const auto scene=session->LastCompleteScene();Need(scene&&scene->verified_owner==owner&&scene->actors&&scene->actors->owners&&
       scene->world&&scene->world->doors.empty()&&scene->world->triggers.empty(),"actual reviewed complete bounded CPU source");
   bounded_ids.push_back("primary");
   for(const auto& row:scene->actors->owners->actors)if(row.id!="primary")bounded_ids.push_back(row.id);
   Need(bounded_ids.size()==scene->actors->owners->actors.size()&&bounded_ids.size()>=1&&bounded_ids.size()<=4&&
       std::is_sorted(bounded_ids.begin()+1,bounded_ids.end()),"actual immutable stable signed bounded ID order");
   const auto checked=B::Bind(scene,bounded_tagged_2x?B::Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows:B::Policy::BoundedCpuGradeOnly1xNoShadows,error);
   if(!checked)throw std::runtime_error(error); // unsupported source tags before GPU initialization
   Need(checked->BoundedSlotIds()==bounded_ids&&!checked->UsesExactSignedProfile(),"actual explicit partial bounded grade preflight");
   for(const auto& id:bounded_ids){
    const auto* f=session->LastCompleteSnapshot()->inputs.Find(id);Need(f,"actual source-bound physical input");bounded_start.push_back(f->feet);
   }
  }
  auto camera=session->CreateReviewedCamera();
  HostWindow host;
  NativeWindowHandles handles;int width=768,height=432;
  bgfx::Init init;init.type=bgfx::RendererType::Vulkan;
  if(!headless){
   host.sdl=SDL_Init(SDL_INIT_VIDEO);Need(host.sdl,"SDL video initialization failed");
   const std::string caption="Fate Native Player | Reviewed 1x/no-shadow diagnostic (not full signed Fidelity)"+
    (interactive?(nearest_door?std::string(" | nearest signed Door") : std::string(" | Door ")+std::string(target))+" E use, U unlock, L lock":bounded?" | Bounded 1-4 Doorless":" | Doorless");
   host.window=SDL_CreateWindow(caption.c_str(),width,height,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);
   Need(host.window,"SDL reviewed Player window failed");
   SDL_SetWindowMaximumSize(host.window,1280,800);
   Need(GetNativeWindowHandles(host.window,handles)&&SDL_GetWindowSizeInPixels(host.window,&width,&height)&&SizeOkay(width,height),"Reviewed Player drawable outside supported bounds");
   init.platformData.type=handles.handle_type;
   init.swapChain.nwh=handles.native_window;init.swapChain.ndt=handles.native_display;
   init.swapChain.width=static_cast<unsigned>(width);init.swapChain.height=static_cast<unsigned>(height);
   init.swapChain.flags=NativeWindowSwapChainFlags(NativeWindowPresentation::LinearScene);
   init.swapChain.formatDepthStencil=NativeWindowDepthFormat(init.type);init.reset=NativeWindowResetFlags;
  }else{
   init.swapChain.width=init.swapChain.height=0;init.reset=BGFX_RESET_NONE;
  }
  host.graphics=bgfx::init(init);Need(host.graphics&&bgfx::getRendererType()==init.type,"Reviewed Player Vulkan init failed");
  if(mask_diagnostic){VerifyExactClassicMask(session->LastCompleteScene(),target);return EXIT_SUCCESS;}
  std::array<Scene,2> causal_scenes;RC::Observation causal_evidence;auto* witness=causal_correctness?&causal_evidence:nullptr;unsigned door_events=0;
  {
  SceneRenderer renderer;auto frame=bgfx::frame();
  std::optional<std::uint16_t> map;ActorCastCacheWitness caster;BoundedTaggedCacheWitness tagged_cache;
  const auto policy=exact_classic?B::Policy::InteractiveBasicDoorExactSelectedClassic2xValidation:
      actor_cast?B::Policy::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows:
      static_world?B::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows:
      supersample?B::Policy::InteractiveBasicDoorGradeOnly2xNoShadows:
      interactive?B::Policy::InteractiveBasicDoorGradeOnly1xNoShadows:B::Policy::GradeOnly1xNoShadows;
  if(bounded){
   if(bounded_tagged_2x){
    if(!renderer.InitializeOwnedBoundedTaggedPhysicalShadowSupersampleViewport(session->LastCompleteScene(),frame,error))throw std::runtime_error(error);
    Need(!renderer.EnableOwnedBoundedReviewedWindowPresentation(error),"actual tagged 2x cannot acquire bounded window route");
   }else if(!renderer.InitializeOwnedBoundedReviewedInspectionViewport(session->LastCompleteScene(),frame,error)||
      (!headless&&!renderer.EnableOwnedBoundedReviewedWindowPresentation(error)))throw std::runtime_error(error);
   const auto resources=bounded_tagged_2x?renderer.InspectOwnedBoundedTaggedPhysicalResources():renderer.InspectOwnedBoundedResources();
   Need(resources&&resources->size()==bounded_ids.size()&&!renderer.InspectOwnedTrioResources()&&!renderer.InspectOwnedBoundedTaggedResources()&&
        (bounded_tagged_2x?!renderer.InspectOwnedBoundedResources():!renderer.InspectOwnedBoundedTaggedPhysicalResources()),
        "actual exclusive resident bounded renderer route");
   for(unsigned i=0;i<resources->size();++i){
    const auto& r=(*resources)[i];Need(r.id==bounded_ids[i]&&r.owner_slot==i+1&&!r.streams.empty()&&!r.indices.empty(),"actual per-ID resident geometry");
    for(unsigned j=0;j<i;++j)for(auto h:r.streams)
     Need(std::ranges::find((*resources)[j].streams,h)==(*resources)[j].streams.end(),"actual distinct actor streams");
   }
  }else if(!renderer.InitializeOwnedTrioReviewedInspectionViewport(session->LastCompleteScene(),policy,frame,error)||
     (!headless&&!renderer.EnableOwnedTrioReviewedWindowPresentation(error)))throw std::runtime_error(error);
  const auto id=headless?SDL_WindowID{}:SDL_GetWindowID(host.window);
  Need(headless||id!=0,"actual SDL window identity");
  Controls controls;Smoke test;test.interactive=interactive;test.bounded=bounded;
  int offscreen_width=width,offscreen_height=height;
  bool bounded_close_sent=false,bounded_wrong_size_checked=false,bounded_stale_checked=false,bounded_duplicate_checked=false,bounded_resize_withheld=false;
  SceneRenderer::OwnedBoundedWindowTicketPtr previous_bounded_ticket;
  test.dispatch=[&](SDL_Keycode key,SDL_Scancode scan,bool down,bool repeat){
   if(headless)controls.Key(key,scan,down,repeat,interactive);
   else if(bounded&&key==SDLK_ESCAPE){
    // Actual SDL window close event on the real live-smoke window. User
    // Escape and close use the existing Controls event path independently.
    if(down){SDL_Event e{};e.type=SDL_EVENT_WINDOW_CLOSE_REQUESTED;e.window.windowID=id;
     Need(SDL_PushEvent(&e),"actual bounded SDL close event enqueue");bounded_close_sent=true;}
   }else PushKey(id,key,scan,down,repeat);
  };
  test.resize=[&]{
   if(headless){offscreen_width=640;offscreen_height=360;}
   else Need(SDL_SetWindowSize(host.window,640,360),"actual SDL resize request");
  };
  std::uint64_t sequence=0,last_time=headless?0:SDL_GetTicksNS();bool first=true;bool resized_readback=false,moved_readback=false,open_readback=false;
  std::vector<SceneRenderer::TrioPixel> first_pixels;
  std::shared_ptr<const NativeCpuScenePresentation> rendered;
  std::cout<<"Reviewed Player source "<<owner->ReviewedProjectSha256()<<(bounded_tagged_2x?" | bounded tagged 2x world + actor cast diagnostic, no full signed admission; unsupported:":exact_classic?" | exact signed selected Classic validation, not production; unsupported:":actor_cast?" | 2x/static world + actor cast diagnostic, no full signed admission; unsupported:":static_world?" | 2x/static world shadows only, no actor cast; unsupported:":supersample?" | 2x/no shadows partial grade only; unsupported:":" | 1x/no shadows only; unsupported:")<<" jump/sprint/save/audio/full Fidelity. "<<(headless?"Offscreen deterministic input acceptance (no SDL window/input).":"WASD, RMB orbit, wheel, V face, P pause, Esc quit.")<<"\n";
  if(bounded_tagged_2x)std::cout<<"ReviewedBoundedTaggedPlayer active="<<bounded_ids.size()<<" | explicit unsigned derived Base tagged 2x world/cast; all-on smoke, no window/full signed admission\n";
  else if(bounded)std::cout<<"ReviewedBoundedPlayer active="<<bounded_ids.size()<<" | explicit unsigned derived Base 1x/no-shadow; no tagged/2x/shadow/Door/product admission; "<<(headless?"offscreen only":"reviewed window")<<"\n";
  while(!controls.quit){
   double delta=0.;if(!headless){const auto now=SDL_GetTicksNS();delta=double(now-last_time)*1e-9;last_time=now;}
   // First actual GPU candidate binds the already complete tick 1.
   if(smoke)delta=first?0.:test.Before(*session);
   if(!headless){SDL_Event e;while(SDL_PollEvent(&e))controls.Handle(e,id,camera,interactive);}
   if(controls.quit)break;
   if(headless){width=offscreen_width;height=offscreen_height;}
   else{
    int w{},h{};Need(SDL_GetWindowSizeInPixels(host.window,&w,&h),"actual drawable query failed");
    if(w<=0||h<=0){SDL_Delay(10);continue;}
    Need(SizeOkay(w,h),"Reviewed Player drawable too large; no fallback.");
    if(w!=width||h!=height){ResizeSwapChain(host.window,handles,width,height,NativeWindowPresentation::LinearScene);
     Need(width==w&&height==h,"actual drawable resize mismatch");}
   }
   Need(SizeOkay(width,height),"actual reviewed target bounds");
   Paired2xReadback pair; // declared before drain: queue consumed before copies destroyed on abort
   BoundedTaggedPair tagged_pair; // also destroyed only after the actual drain
   FrameDrain drain{renderer,frame,bounded,bounded_tagged_2x};
   const auto current=headless||bounded?SceneRenderer::OwnedTrioWindowTicketPtr{}:renderer.CommittedOwnedTrioWindowTicket();
   std::optional<SceneRenderer::OwnedTrioWindowReceipt> window_receipt;
   if(current&&current->Width()==width&&current->Height()==height){
    window_receipt=renderer.SubmitOwnedTrioCommittedWindow(current,width,height,error);
    if(!window_receipt)throw std::runtime_error(error);
   }
   std::optional<SceneRenderer::OwnedBoundedWindowReceipt> bounded_window_receipt;
   if(bounded&&!headless){
    const auto ticket=renderer.CommittedOwnedBoundedWindowTicket();
    const auto front=renderer.CommittedOwnedBoundedViewport();
    if(ticket){
     Need(front&&ticket->Revision()==front->revision&&ticket->SourceFrame()==front->frame&&ticket->Width()==front->width&&ticket->Height()==front->height,
          "actual bounded window ticket is prior acknowledged front only");
     if(ticket->Width()==width&&ticket->Height()==height){
      if(smoke&&!bounded_wrong_size_checked){
       const unsigned wrong=width==1?2:width-1;
       Need(!renderer.SubmitOwnedBoundedCommittedWindow(ticket,wrong,height,error),"actual bounded wrong drawable size refused");
       bounded_wrong_size_checked=true;
      }
      if(smoke&&!bounded_stale_checked&&previous_bounded_ticket&&previous_bounded_ticket!=ticket){
       Need(!renderer.SubmitOwnedBoundedCommittedWindow(previous_bounded_ticket,width,height,error),"actual stale bounded ticket refused before draw");
       bounded_stale_checked=true;
      }
      // Queue the actual old committed front before preparing the next
      // candidate; wrong/stale/duplicate refusal must never mutate it.
      bounded_window_receipt=renderer.SubmitOwnedBoundedCommittedWindow(ticket,width,height,error);
      if(!bounded_window_receipt)throw std::runtime_error(error);
      Need(bounded_window_receipt->revision==ticket->Revision()&&bounded_window_receipt->source_frame==ticket->SourceFrame()&&
           bounded_window_receipt->present_frame==frame+1,"actual old bounded ticket window queue");
      if(smoke&&!bounded_duplicate_checked){
       Need(!renderer.SubmitOwnedBoundedCommittedWindow(ticket,width,height,error),"actual duplicate bounded window queue refused");
       bounded_duplicate_checked=true;
      }
      previous_bounded_ticket=ticket;
     }else{
      // A resized native swapchain does not preserve the old pixels. Retain
      // old logical front, withhold mismatched presentation, produce the next
      // same-size complete candidate; never scale an old receipt.
      if(smoke){
       Need(!renderer.SubmitOwnedBoundedCommittedWindow(ticket,width,height,error),"actual resize mismatched prior ticket refused");
       bounded_resize_withheld=true;
      }
     }
    }else Need(!front,"actual bounded startup has no unissued front");
   }
   bool ok=true;std::string why;
   if(controls.door){
    bool queued=false;
    if(sequence!=std::numeric_limits<std::uint64_t>::max()){
     if(nearest_door){
      const auto selected=session->QueueNearestPlayerDoor(session->LastCompleteScene(),sequence+1,*controls.door,error);
      queued=bool(selected);
      if(selected)std::cout<<"Reviewed nearest signed Door id="<<selected->id<<",recipe_index="<<selected->recipe_index<<",selected_distance="<<selected->distance_m<<" | next tick rechecks authority\n";
     }else queued=session->QueuePlayerDoor(session->LastCompleteScene(),sequence+1,target,*controls.door,error);
    }
    if(!queued){
      if(smoke)throw std::runtime_error(error);
      std::cerr<<"Reviewed Door request refused: "<<error<<'\n';
    }else ++sequence;
    controls.door.reset();
   }
   const auto move=controls.Movement(camera);
   const auto before_tick=session->LastCompleteScene();
   const auto update=session->Advance(first?0.:delta,move[0],move[1],controls.paused||!controls.focus,error);
   if(witness&&controls.paused&&!witness->smoke.paused_before){witness->smoke.paused_before=before_tick;witness->smoke.paused_after=session->LastCompleteScene();}
   if(!update.ok){ok=false;why=error;}
   if(bounded&&ok){
    if(controls.paused)Need(update.completed.empty()&&session->LastCompleteScene()==before_tick,"actual bounded pause retained complete scene");
    for(const auto& tick:update.completed)Need(tick.scene&&tick.scene->verified_owner==owner&&tick.scene->actors&&
        tick.scene->actors->actors.size()==bounded_ids.size()&&tick.scene->world&&*tick.scene->world==*initial&&
        !tick.player_door&&tick.actions.empty()&&tick.edges.empty(),"actual complete same source immutable bounded fixed tick");
   }
   if(smoke&&!first&&ok)test.After(update);
   if(witness){Need(initial->doors.size()==2,"exact two signed B4 rows");for(const auto& tick:update.completed)Need(tick.scene&&tick.scene->world&&tick.scene->world->doors.size()==2&&tick.scene->world->doors[1]==initial->doors[1],"all actual fixed ticks retain independent remote signed Door");}
   for(const auto& tick:update.completed)if(tick.player_door){
    const auto& x=*tick.player_door;
    if(witness){Need(door_events<witness->smoke.door_events.size()&&tick.scene&&tick.scene->player_door,"actual per-fixed-tick Door scene evidence");witness->smoke.door_events[door_events++]=tick.scene;}
    std::cout<<"ReviewedPlayerDoor tick="<<tick.tick<<",sequence="<<x.sequence<<",id="<<x.id<<",outcome="<<static_cast<int>(x.outcome)<<",reply="<<x.rust_reply.dump()<<'\n';
   }
   std::optional<SceneRenderer::OwnedTrioViewportReceipt> candidate;
   std::optional<SceneRenderer::OwnedBoundedViewportReceipt> bounded_candidate;
   std::optional<TaggedReceipt> tagged_candidate;
   const auto scene=session->LastCompleteScene();std::optional<CameraPlacement> actual_camera;
   if(ok){
    const auto placement=session->PlaceReviewedCamera(camera,scene);
    if(!placement){ok=false;why="Reviewed Player camera requires actual complete physical tick.";}
    else{
     renderer.SetCamera(*placement);actual_camera=*placement;
     if(bounded_tagged_2x){
      std::vector<SceneRenderer::OwnedBoundedTaggedReveal> reveal;
      for(unsigned i=0;i<bounded_ids.size();++i)reveal.push_back({bounded_ids[i],i+1,true});
      if(!renderer.PublishOwnedBoundedTaggedPhysicalScene(scene,NativeOwnedGradeSelection::Base,{},reveal,error)){ok=false;why=error;}
      else{
       tagged_candidate=renderer.SubmitOwnedBoundedTaggedPhysicalViewport(width,height,error);
       if(!tagged_candidate){ok=false;why=error;}
       else{
        const auto& r=*tagged_candidate;const auto count=bounded_ids.size();
        Need(r.physical&&r.physical->source==scene->actors&&r.reviewed_inspection&&r.reviewed_inspection->Scene()==scene&&
             r.reviewed_binding&&r.reviewed_binding->BoundPolicy()==B::Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows&&
             !r.reviewed_binding->UsesExactSignedProfile()&&r.reviewed_inspection->Grade()->Source()->Technical2xWorldAndActorShadowCompatible()&&
             r.ids==bounded_ids&&r.physical->ids==bounded_ids&&r.physical->garment.size()==count&&r.physical->exposure_ticks.size()==count&&
             r.reviewed_owner_exposure.size()==count&&r.physical->peer_body.size()==count*(count-1)&&
             r.reveal.size()==count&&std::ranges::all_of(r.reveal,[](bool v){return v;})&&r.shadows&&
             r.width==width&&r.height==height&&r.frame==frame+1&&bgfx::isValid(r.color),
             "actual bounded tagged 2x complete all-on candidate and active IDs");
        const auto& omitted=r.reviewed_binding->Omitted();const auto& source=owner->SelectedFidelity();
        Need(omitted.selected_id==source.id&&omitted.preset_sha256==source.signed_preset_sha256&&omitted.ramp_sha256==source.signed_ramp_sha256&&
             source.runtime_supersample&&source.viewport_samples==1&&!omitted.runtime_supersample&&!omitted.msaa&&!omitted.static_shadows&&
             !omitted.actor_cast&&omitted.shadow_channels.empty()&&omitted.actor_cast_channels.empty(),
             "actual original verified source identities with no requested combined feature omitted");
        for(unsigned i=0;i<count;++i){
         const auto* row=scene->actors->Find(bounded_ids[i]);const auto& cloth=r.physical->garment[i];
         Need(row&&row->raw_cloth&&r.physical->exposure_ticks[i]==row->exposure_tick&&cloth.vertices==row->raw_cloth->size()&&
              cloth.final_positions&&cloth.final_positions->size()==cloth.vertices&&cloth.garment_triangles&&cloth.signed_body_triangles&&
              cloth.full_body_triangles>=cloth.signed_body_triangles&&cloth.solver.remaining_pairs==0&&cloth.measured_signed_pairs==0&&
              cloth.measured_full_body_pairs==0&&r.reviewed_owner_exposure[i]==r.reviewed_inspection->Grade()->ActorGrade().exposure,
              "actual bounded tagged final garment and exposure");
        }
        for(const auto& peer:r.physical->peer_body)Need(peer.body_triangles&&peer.pairs==0,"actual tagged directed peer contact evidence");
        tagged_cache.Check(renderer,r,scene);
       }
      }
     }else if(bounded){
      if(!renderer.PublishOwnedBoundedReviewedInspectionScene(scene,NativeOwnedGradeSelection::Base,{},error)){ok=false;why=error;}
      else{
       bounded_candidate=renderer.SubmitOwnedBoundedViewport(width,height,error);
       if(!bounded_candidate){ok=false;why=error;}
       else{
        const auto& r=*bounded_candidate;const auto count=bounded_ids.size();
        Need(r.physical&&r.physical->source==scene->actors&&r.reviewed_inspection&&r.reviewed_inspection->Scene()==scene&&
             r.reviewed_binding&&r.reviewed_binding->BoundPolicy()==B::Policy::BoundedCpuGradeOnly1xNoShadows&&
             !r.reviewed_binding->UsesExactSignedProfile()&&r.reviewed_inspection->Grade()->Source()->Technical1xNoShadowCompatible()&&
             r.physical->ids==bounded_ids&&r.physical->garment.size()==count&&r.physical->exposure_ticks.size()==count&&
             r.reviewed_owner_exposure.size()==count&&r.physical->peer_body.size()==count*(count-1)&&
             r.width==width&&r.height==height&&r.frame==frame+1&&bgfx::isValid(r.color)&&
             !r.static_shadow_active&&!r.actor_cast_active&&r.actor_cast_depth.empty(),"actual bounded complete no-shadow candidate and active IDs");
        const auto& omitted=r.reviewed_binding->Omitted();const auto& source=owner->SelectedFidelity();
        Need(omitted.selected_id==source.id&&omitted.preset_sha256==source.signed_preset_sha256&&omitted.ramp_sha256==source.signed_ramp_sha256&&
             omitted.runtime_supersample==source.runtime_supersample&&omitted.msaa==(source.viewport_samples!=1)&&
             omitted.static_shadows==(source.EffectiveSceneShadows()&&source.EffectiveSceneShadows()->strength>0.F||
                  std::ranges::any_of(source.scene_moods,[](const auto& m){return m.shadows.strength>0.F;}))&&
             omitted.actor_cast==(source.EffectiveSceneShadows()&&source.EffectiveSceneShadows()->actor_cast||
                  std::ranges::any_of(source.scene_moods,[](const auto& m){return m.shadows.actor_cast;})),
             "actual original signed Fidelity identity and explicit omitted features");
        for(unsigned i=0;i<count;++i){
         const auto* row=scene->actors->Find(bounded_ids[i]);const auto& cloth=r.physical->garment[i];
         Need(row&&row->raw_cloth&&r.physical->exposure_ticks[i]==row->exposure_tick&&cloth.vertices==row->raw_cloth->size()&&
              cloth.final_positions&&cloth.final_positions->size()==cloth.vertices&&cloth.garment_triangles&&cloth.signed_body_triangles&&
              cloth.full_body_triangles>=cloth.signed_body_triangles&&cloth.solver.remaining_pairs==0&&cloth.measured_signed_pairs==0&&
              cloth.measured_full_body_pairs==0&&r.reviewed_owner_exposure[i]==r.reviewed_inspection->Grade()->ActorGrade().exposure,
              "actual bounded per-ID final physical garment and exposure");
        }
        for(const auto& peer:r.physical->peer_body)Need(peer.body_triangles&&peer.pairs==0,"actual bounded directed peer contact evidence");
       }
      }
     }else if(!renderer.PublishOwnedTrioReviewedInspectionScene(scene,NativeOwnedGradeSelection::Base,{},error)) {ok=false;why=error;}
     else{
      candidate=renderer.SubmitOwnedTrioViewport(width,height,error);
      if(!candidate){ok=false;why=error;}
      else {
       Need(candidate->physical&&candidate->physical->source==scene->actors&&candidate->reviewed_inspection&&
        candidate->reviewed_inspection->Scene()==scene&&candidate->reviewed_binding&&candidate->reviewed_binding->BoundPolicy()==policy&&
        candidate->physical->ids==std::array<std::string,3>{"primary","alpha","beta"},"actual complete three-owner diagnostic candidate");
       for(const auto& cloth:candidate->physical->garment)
        Need(cloth.final_positions&&cloth.measured_signed_pairs==0&&cloth.measured_full_body_pairs==0,"actual final garment evidence");
       for(const auto& peer:candidate->physical->peer_body)Need(peer.body_triangles&&peer.pairs==0,"actual directed peer contact evidence");
      }
     }
    }
   }
   const bool read_first=headless&&first;
   const bool read_moved=headless&&ok&&!first&&!moved_readback&&width==768&&height==432&&test.Moved(*session);
   const bool read_resized=headless&&!resized_readback&&width==640&&height==360;
   const bool read_open=supersample&&!open_readback&&scene&&std::ranges::any_of(scene->world->doors,[&](const auto& row){return row.id==target&&row.open;});
   if(ok&&candidate&&supersample){
    const auto& r=*candidate;
    VerifyReviewed2xGrade(renderer,r,scene,static_world,map,actor_cast?&caster:nullptr,exact_classic);
    if(read_first||read_moved||read_open||read_resized)pair.Queue(renderer,r,static_world,actor_cast);
   }
   if(ok&&tagged_candidate)tagged_pair.CheckAndQueue(renderer,*tagged_candidate,read_first||read_moved||read_resized);
   Need(drain.Complete(ok&&(bounded_tagged_2x?bool(tagged_candidate):bounded?bool(bounded_candidate):bool(candidate))),"actual reviewed Player frame acknowledgement");
   if(window_receipt){
    const auto actual=renderer.LastAcknowledgedOwnedTrioWindow();
    Need(actual&&actual->revision==window_receipt->revision&&actual->source_frame==window_receipt->source_frame&&
     actual->present_frame==frame&&actual->width==width&&actual->height==height,"actual prior committed window receipt acknowledged");
    if(smoke){++test.presented;if(width==640&&height==360)++test.resized_presented;}
   }
   if(bounded_window_receipt){
    const auto actual=renderer.LastAcknowledgedOwnedBoundedWindow();
    Need(actual&&actual->revision==bounded_window_receipt->revision&&actual->source_frame==bounded_window_receipt->source_frame&&
         actual->present_frame==frame&&actual->width==width&&actual->height==height,"actual bounded prior window presentation acknowledged");
    if(smoke){
     ++test.presented;if(width==640&&height==360)++test.resized_presented;
     std::cout<<"ReviewedBoundedWindow displayed_revision="<<actual->revision<<",source_frame="<<actual->source_frame<<
        ",present_frame="<<actual->present_frame<<",size="<<width<<'x'<<height<<'\n';
    }
   }
   if(!ok)throw std::runtime_error(why);
   if(bounded_tagged_2x){
    const auto front=renderer.CommittedOwnedBoundedTaggedPhysicalViewport();
    Need(front&&tagged_candidate&&front->reviewed_inspection==tagged_candidate->reviewed_inspection&&front->physical==tagged_candidate->physical&&
         front->reviewed_inspection->Scene()==scene&&front->revision==tagged_candidate->revision&&front->frame==tagged_candidate->frame&&
         !renderer.CommittedOwnedBoundedViewport()&&!renderer.CommittedOwnedTrioViewport()&&!renderer.CommittedOwnedBoundedTaggedViewport()&&
         !renderer.InspectPendingOwnedBoundedTaggedRaster()&&!renderer.CommittedOwnedBoundedWindowTicket()&&!renderer.LastAcknowledgedOwnedBoundedWindow(),
         "actual tagged complete adopted scene, raw revoked and no window or other route front");
   }else if(bounded){
    const auto front=renderer.CommittedOwnedBoundedViewport();
    Need(front&&bounded_candidate&&front->reviewed_inspection==bounded_candidate->reviewed_inspection&&front->physical==bounded_candidate->physical&&
         front->reviewed_inspection->Scene()==scene&&front->revision==bounded_candidate->revision&&front->frame==bounded_candidate->frame&&
         !renderer.CommittedOwnedTrioViewport()&&!renderer.CommittedOwnedBoundedTaggedPhysicalViewport(),"actual complete bounded scene adopted");
    const auto ticket=renderer.CommittedOwnedBoundedWindowTicket();
    if(headless)Need(!ticket&&!renderer.LastAcknowledgedOwnedBoundedWindow(),"actual headless bounded render issues no window ticket");
    else Need(ticket&&ticket->Revision()==front->revision&&ticket->SourceFrame()==front->frame&&ticket->Width()==width&&ticket->Height()==height&&
        (!bounded_window_receipt||ticket->Revision()>bounded_window_receipt->revision),"actual next bounded ticket only after complete adoption");
   }else Need(renderer.CommittedOwnedTrioViewport()&&renderer.CommittedOwnedTrioViewport()->reviewed_inspection->Scene()==scene,"actual complete scene adopted");
   if(headless){
    Need(!renderer.CommittedOwnedTrioWindowTicket()&&!renderer.LastAcknowledgedOwnedTrioWindow(),
        "headless actual render never issues window ticket or acknowledgement");
    ++test.presented;if(width==640&&height==360)++test.resized_presented;
    const auto copy=[&](unsigned index){return bounded_tagged_2x?tagged_pair.Finish(renderer,frame,scene):supersample?pair.Finish(renderer,frame,scene,nullptr,witness?&witness->smoke.readbacks[index]:nullptr,actual_camera?&*actual_camera:nullptr):CommittedOffscreenReadback(renderer,frame,width,height,scene,bounded);};
    if(read_first){first_pixels=copy(0);if(static_world)causal_scenes[0]=scene;}
    else if(read_moved){
     const auto moved=copy(1);
     Need(first_pixels.size()==moved.size(),"same-size actual moved offscreen witness");
     std::size_t changes=0;for(std::size_t i=0;i<moved.size();++i)
      changes+=!std::equal(first_pixels[i].begin(),first_pixels[i].begin()+3,moved[i].begin());
     Need(changes>=16,"actual moved offscreen committed RGB changes");if(witness)witness->smoke.moved_rgb_pixels=changes;
     std::cout<<"ReviewedPlayerOffscreen moved_rgb_pixels="<<changes<<'\n';
     first_pixels.clear();moved_readback=true;
    }else if(read_open){
     (void)copy(2);open_readback=true;if(static_world)causal_scenes[1]=scene;
     std::cout<<"ReviewedPlayer2x actual open Door scene tick="<<scene->tick<<'\n';
    }else if(read_resized){
     (void)copy(3);resized_readback=true;
    }
   }
   rendered=scene;first=false;
  }
  if(smoke){
   Need(!first&&test.phase==12&&test.paused_seen&&test.presented>=3&&test.resized_presented>=2&&rendered&&(!headless||(resized_readback&&moved_readback))&&(!supersample||open_readback),"actual reviewed Player pause/movement/resize/quit/committed frame receipts");
   if(bounded){
    if(!headless){
     Need(bounded_close_sent&&controls.quit&&bounded_wrong_size_checked&&bounded_stale_checked&&bounded_duplicate_checked&&bounded_resize_withheld,
          "actual bounded window stale/size/duplicate/resize/SDL-close smoke evidence");
     std::cout<<"ReviewedBoundedWindowChecks stale=1,wrong_size=1,duplicate=1,resize_withheld=1,sdl_close=1\n";
    }
    Need(rendered==session->LastCompleteScene()&&rendered->verified_owner==owner&&*rendered->world==*initial&&test.Moved(*session),
         "actual bounded final movement and exact retained world ownership");
    for(unsigned i=0;i<bounded_ids.size();++i){
     const auto* last=session->LastCompleteSnapshot()->inputs.Find(bounded_ids[i]);const auto* row=rendered->actors->Find(bounded_ids[i]);
     Need(last&&row,"actual final bounded per-ID physical state");
     const float travel=std::hypot(last->feet[0]-bounded_start[i][0],last->feet[2]-bounded_start[i][2]);
     Need(std::isfinite(travel),"actual bounded finite movement");
     std::cout<<"ReviewedBoundedPlayerActor id="<<bounded_ids[i]<<",travel="<<travel<<",exposure="<<row->exposure_tick<<",cloth_steps="<<row->live_cloth_steps<<'\n';
    }
    if(bounded_tagged_2x){
     Need(tagged_cache.hits>0&&tagged_cache.writes>=bounded_ids.size(),"actual tagged held/moving actor cache");
     std::cout<<"ReviewedBoundedTaggedPlayerActual count="<<bounded_ids.size()<<",hard_maps="<<bounded_ids.size()<<",caster_maps="<<bounded_ids.size()
        <<",cache_hits="<<tagged_cache.hits<<",cache_writes="<<tagged_cache.writes<<" | production_admitted=false,render_admitted=false\n";
    }
    std::cout<<"ReviewedBoundedPlayerActual count="<<bounded_ids.size()<<",directed_peer_pairs="<<bounded_ids.size()*(bounded_ids.size()-1)<<
       ",frames="<<test.presented<<",resized="<<test.resized_presented<<" | headless reviewed acceptance; production_admitted=false,render_admitted=false\n";
   }
   if(interactive)Need(*session->LastCompleteScene()->world==*initial&&session->BasicDoorCollidersMatch(),"actual Player final relock and collider closure");
   if(witness){Need(door_events==witness->smoke.door_events.size(),"all six actual Door tick outcomes");witness->smoke.final=session->LastCompleteScene();witness->smoke.committed_frames=test.presented;witness->smoke.resized_frames=test.resized_presented;}
   std::cout<<(headless?"ReviewedPlayer actual offscreen Vulkan committed frames=":"ReviewedPlayer actual SDL/Vulkan window acknowledgements=")
       <<test.presented<<",resized="<<test.resized_presented<<",tick="<<rendered->tick<<" | diagnostic only\n";
  }
  if(actor_cast){
   Need(caster.hits>0&&caster.writes>=3,"actual held/moving caster cache evidence");
   std::cout<<"ReviewedPlayerCast cache writes="<<caster.writes<<",hits="<<caster.hits
    <<",builds="<<caster.builds[0]<<','<<caster.builds[1]<<','<<caster.builds[2]<<'\n';
  }
  } // previous exclusive renderer destroyed before independent comparison
  if(exact_classic)VerifyExactClassicMoods(causal_scenes,target,witness,package);
  else if(actor_cast)(void)VerifyActorCastCausality(causal_scenes,target);
  else if(static_world)VerifyStaticCausality(causal_scenes,target);
  return EXIT_SUCCESS;
 }catch(const std::exception& e){std::cerr<<"Reviewed Player: "<<e.what()<<'\n';return EXIT_FAILURE;}
}

int RunReviewedNativePlayer(const char* path,std::string_view sha,bool interactive,std::string_view target,bool smoke,bool headless,bool supersample,bool static_world,bool actor_cast,bool exact_classic,bool mask_diagnostic,bool causal_correctness,bool nearest_door)
{
 return RunReviewedNativePlayerImpl(path,sha,interactive,target,smoke,headless,supersample,static_world,actor_cast,exact_classic,mask_diagnostic,causal_correctness,nullptr,nearest_door);
}
int RunReviewedNativePlayerCausalPackage(const NativeReviewedPackageOrigin& package)
{
 return RunReviewedNativePlayerImpl(nullptr,package.Owner()->ReviewedProjectSha256(),true,"interactive-door",true,true,true,true,true,true,false,true,&package,false);
}

int RunReviewedBoundedNativePlayerHeadless(const char* path,std::string_view sha)
{
 return RunReviewedNativePlayerImpl(path,sha,false,{},true,true,false,false,false,false,false,false,nullptr,false,true);
}

int RunReviewedBoundedNativePlayerTagged2xHeadless(const char* path,std::string_view sha)
{
 return RunReviewedNativePlayerImpl(path,sha,false,{},true,true,false,false,false,false,false,false,nullptr,false,true,true);
}

int RunReviewedBoundedNativePlayerWindow(const char* path,std::string_view sha,bool smoke)
{
 return RunReviewedNativePlayerImpl(path,sha,false,{},smoke,false,false,false,false,false,false,false,nullptr,false,true);
}
