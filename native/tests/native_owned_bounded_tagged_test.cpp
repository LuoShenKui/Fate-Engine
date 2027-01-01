// Actual SHA-pinned dry technical marker actors only. No verified physical
// scene, garment, shadow, 2x or product/art admission.
#include "native_project.h"
#include "scene_renderer.h"
#include "scene_geometry.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace {
using Pixel=SceneRenderer::TrioPixel;using Image=std::vector<Pixel>;
using Asset=std::shared_ptr<const SkinnedCharacter>;using V=std::array<float,3>;
using Assets=std::vector<Asset>;using Positions=std::vector<V>;using Mask=std::vector<bool>;
using Receipt=SceneRenderer::OwnedBoundedTaggedViewportReceipt;
constexpr unsigned W=640,H=360;
const CameraPlacement camera{{0,1.49F,3.6F},{0,1.49F,0},true};
const CameraPlacement reverse{{0,1.49F,-3.6F},{0,1.49F,0},true};
const std::array<std::string_view,4> ids{"primary","peer-b","peer-c","peer-d"};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::size_t Changes(const Image& a,const Image& b){Need(a.size()==b.size(),"same image dimensions");std::size_t n=0;for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;}
SceneGeometry Floor(bool wall){
 SceneGeometry g;g.positions={-8,0,-8,8,0,-8,8,0,8,-8,0,8};g.triangles={0,2,1,0,3,2};
 if(wall){g.positions.insert(g.positions.end(),{-4,0,.14F,4,0,.14F,4,3,.14F,-4,3,.14F});g.triangles.insert(g.triangles.end(),{4,5,6,4,6,7});}
 return g;
}
struct ReadTarget{
 bgfx::TextureHandle h;
 ReadTarget(unsigned w=W,unsigned height=H):h(bgfx::createTexture2D(w,height,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK)){
  Need(bgfx::isValid(h),"actual readback allocation");}
 ~ReadTarget(){if(bgfx::isValid(h))bgfx::destroy(h);bgfx::resetView(fate::npr::viewport_resolve);}
 void Copy(bgfx::TextureHandle color){Need(bgfx::isValid(color),"actual color target");bgfx::blit(fate::npr::viewport_resolve,{.handle=h},{.handle=color});}
};
struct Harness{
 SceneRenderer& r;std::uint32_t frame;
 ~Harness(){const auto f=bgfx::frame();(void)r.AcknowledgeOwnedBoundedTaggedFrame(f,false);}
 void Advance(bool adopt){
  const auto f=bgfx::frame();const bool ordered=f==frame+1;const bool acknowledged=r.AcknowledgeOwnedBoundedTaggedFrame(f,adopt);
  frame=f;Need(ordered&&acknowledged,"actual caller ack");
 }
 Image Copy(bgfx::TextureHandle color,bool adopt){
  ReadTarget target;target.Copy(color);Advance(adopt);Image out(std::size_t(W)*H);
  const auto ready=bgfx::read({.handle=target.h},out.data());Need(ready!=UINT32_MAX,"actual tagged readback submitted");bool ack=true;
  do{const auto f=bgfx::frame();const bool accepted=r.AcknowledgeOwnedBoundedTaggedFrame(f,false);ack&=f==frame+1&&accepted;frame=f;}
  while(!fate::npr::TrioReadbackFrameReached(frame,ready));Need(ack,"actual readback drain ack");return out;
 }
};
struct LegacyImage {Image pixels;std::optional<std::array<float,2>> stripe;};
LegacyImage Legacy(const AnimeRampProfile& ramp,const Asset& a={},V pos={},bool reveal=false,
 const CameraPlacement& observation=camera,bool wall=false,bool door=false)
{
 SceneRenderer r;SceneViewportTarget out;
 Need(r.Initialize(Floor(wall),false),"actual independent old world");
 if(a){
  Need(r.SetCharacter(*a,pos)&&r.SetCharacterPoseExpression(a->bind_world,{}),"actual independent old single signed actor");
  r.PlaceCharacter(pos,0.F);
 }
 r.SetCamera(observation);r.SetAnimeProfile(&ramp);r.SetAnimeEnabled(true);r.SetOutlineEnabled(false);
 r.SetCharacterFaceLayersEnabled(reveal);
 if(door)Need(r.SetDoorPose({{0.F,1.1F,-.01F},0.F}),"actual independent Door geometry");
 std::optional<std::array<float,2>> stripe;
 if(a)stripe=r.ProjectViewport(W,H,{pos[0],pos[1]+1.165F,pos[2]+.13F});
 const auto color=r.SubmitViewport(out,W,H,false);
 Need(bgfx::isValid(color)&&out.Width()==W&&out.Height()==H&&out.Samples()==1&&!r.SceneShadowsActive(),"old true 1x independent color");
 ReadTarget read;read.Copy(color);auto f=bgfx::frame();Image result(std::size_t(W)*H);
 const auto ready=bgfx::read({.handle=read.h},result.data());Need(ready!=UINT32_MAX,"actual independent legacy readback submitted");
 do{f=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(f,ready));
 return {std::move(result),stripe};
}
std::vector<SceneRenderer::OwnedBoundedTaggedAsset> Bindings(const Assets& assets){
 std::vector<SceneRenderer::OwnedBoundedTaggedAsset> out;
 for(unsigned i=0;i<assets.size();++i)out.push_back({ids[i],i+1,assets[i]});return out;
}
std::vector<SceneRenderer::OwnedTrioPose> Batch(const Assets& assets,const Positions& pos,const Mask& reveal){
 std::vector<SceneRenderer::OwnedTrioPose> out;
 for(unsigned i=0;i<assets.size();++i)out.push_back({ids[i],i+1,assets[i]->bind_world,{},pos[i],0.F,{1,1,1},reveal[i]});
 return out;
}
void Marker(const Image& off,const Image& on,unsigned owner){
 constexpr bool lanes[4][3]={{true,false,true},{false,true,true},{true,true,false},{true,false,false}};
 unsigned n=0;
 for(std::size_t i=0;i<off.size();++i)if(off[i]!=on[i]){
  ++n;Need(off[i][3]==on[i][3],"actual reveal alpha unchanged");
  for(unsigned c=0;c<3;++c){
   const int delta=int(on[i][c])-int(off[i][c]);Need(lanes[owner][c]?delta>8:delta<=0,"actual owner-specific authored reveal chroma");
  }
 }
 Need(n>=16,"positive actual owner reveal support");
 std::cout<<"BoundedTagged owner="<<owner+1<<" marker_pixels="<<n<<'\n';
}
void Stripe(const LegacyImage& off,const LegacyImage& on){
 Need(off.stripe&&on.stripe==off.stripe,"actual projected own hard stripe");
 const int x=int((*off.stripe)[0]*W),y=int((bgfx::getCaps()->originBottomLeft?1.F-(*off.stripe)[1]:(*off.stripe)[1])*H);
 Need(x>2&&x<int(W)-2&&y>2&&y<int(H)-2,"actual stripe in image");
 for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i)
  Need(off.pixels[std::size_t(y+j)*W+x+i]==on.pixels[std::size_t(y+j)*W+x+i],"actual own hard stripe blocks reveal");
 unsigned left=0,right=0;
 for(unsigned j=0;j<H;++j)for(unsigned i=0;i<W;++i)if(off.pixels[std::size_t(j)*W+i]!=on.pixels[std::size_t(j)*W+i]){
  left+=int(i)<x-1;right+=int(i)>x+1;
 }
 Need(left>=8&&right>=8,"actual reveal positive both sides of projected own hard stripe");
}
bool SameFront(const std::optional<Receipt>& a,const std::optional<Receipt>& b){
 return bool(a)==bool(b)&&(!a||(a->revision==b->revision&&a->frame==b->frame&&a->color.idx==b->color.idx&&a->ids==b->ids&&
   a->pose_revisions==b->pose_revisions&&a->hard_depth==b->hard_depth));
}
std::vector<Image> Scenario(const Assets& assets,const Positions& pos,const AnimeRampProfile& ramp,const std::vector<Mask>& variants,
 const CameraPlacement& observation=camera,bool wall=false,bool door=false,bool negatives=false)
{
 SceneRenderer r;const auto initial=bgfx::frame();std::string error;const auto bindings=Bindings(assets);
 if(!r.InitializeOwnedBoundedTaggedDiagnosticViewport(Floor(wall),bindings,initial,error))throw std::runtime_error(error);
 Harness h{r,initial};r.SetCamera(observation);r.SetAnimeProfile(&ramp);r.SetAnimeEnabled(true);r.SetOutlineEnabled(false);
 if(door)Need(r.SetDoorPose({{0.F,1.1F,-.01F},0.F}),"actual independent Door geometry");
 Need(!r.InspectOwnedTrioResources()&&!r.InspectOwnedBoundedResources()&&!r.CommittedOwnedTrioViewport()&&!r.CommittedOwnedBoundedViewport(),"distinct tagged dry typed route");
 const auto resources=r.InspectOwnedBoundedTaggedResources();Need(resources&&resources->size()==assets.size(),"actual resident count no dummy");
 for(unsigned i=0;i<assets.size();++i){
  const auto& a=(*resources)[i];Need(a.id==ids[i]&&a.owner_slot==i+1&&!a.indices.empty()&&!a.streams.empty(),"actual named resident GPU owner");
  for(unsigned j=0;j<i;++j){
   for(auto q:a.indices)Need(std::ranges::find((*resources)[j].indices,q)==(*resources)[j].indices.end(),"actual distinct index resources");
   for(auto q:a.streams)Need(std::ranges::find((*resources)[j].streams,q)==(*resources)[j].streams.end(),"actual distinct vertex resources");
  }
 }
 std::optional<std::vector<std::uint16_t>> maps;std::vector<Image> captures;
 const auto render=[&](const Mask& reveal,bool adopt){
  if(!r.PublishOwnedBoundedTaggedPresentation(Batch(assets,pos,reveal),error))throw std::runtime_error(error);
  const auto before=r.CommittedOwnedBoundedTaggedViewport();const auto q=r.SubmitOwnedBoundedTaggedViewport(W,H,error);if(!q)throw std::runtime_error(error);
  Need(q->frame==h.frame+1&&q->ids.size()==assets.size()&&q->reveal==reveal&&q->pose_revisions.size()==assets.size()&&
   q->hard_depth.size()==assets.size()&&q->hard_framebuffer.size()==assets.size(),"actual active per-owner hard-map receipt");
  // Inspect numeric attachment witnesses only for this actual pending
  // same-size queued frame. They are historical IDs in an adopted receipt,
  // not borrowable/live depth handles across later resize or submission.
  std::vector<std::uint16_t> all_textures{q->color.idx},all_fbs;
  if(before)all_textures.push_back(before->color.idx);
  for(unsigned i=0;i<assets.size();++i){
   const bgfx::FrameBufferHandle fb{q->hard_framebuffer[i]};Need(bgfx::isValid(fb),"actual hard framebuffer");
   const auto color=bgfx::getTexture(fb,0),depth=bgfx::getTexture(fb,1);
   Need(q->ids[i]==ids[i]&&bgfx::isValid(color)&&bgfx::isValid(depth)&&depth.idx==q->hard_depth[i]&&color.idx!=depth.idx&&
    std::ranges::find(all_textures,color.idx)==all_textures.end()&&std::ranges::find(all_textures,depth.idx)==all_textures.end()&&
    std::ranges::find(all_fbs,fb.idx)==all_fbs.end(),"actual unique per-owner sampled depth and all hard attachments");
   all_fbs.push_back(fb.idx);all_textures.push_back(color.idx);all_textures.push_back(depth.idx);
  }
  if(maps)Need(q->hard_depth==*maps,"actual persistent independent hard maps");else maps=q->hard_depth;
  Need(!r.AcknowledgeOwnedBoundedTaggedFrame(h.frame+2,true)&&!r.AcknowledgeOwnedTrioFrame(h.frame+1,true)&&
   !r.AcknowledgeOwnedBoundedFrame(h.frame+1,true)&&SameFront(before,r.CommittedOwnedBoundedTaggedViewport()),"wrong/old ack cannot adopt");
  auto image=h.Copy(q->color,adopt);
  if(adopt){const auto adopted=r.CommittedOwnedBoundedTaggedViewport();Need(adopted&&adopted->revision==q->revision,"actual adopted exact typed frame");}
  else Need(SameFront(before,r.CommittedOwnedBoundedTaggedViewport()),"actual abort retains old front");
  return image;
 };
 for(const auto& mask:variants)captures.push_back(render(mask,true));
 if(negatives){
  const auto prior=r.CommittedOwnedBoundedTaggedViewport();Need(bool(prior),"actual old front");const Mask off(assets.size(),false);
  Need(render(off,false)==captures[0]&&h.Copy(prior->color,false)==captures.back(),"actual aborted different reveal retains prior pixels");
  auto invalid=Batch(assets,pos,variants.back());invalid.back().owner_slot=0;
  Need(!r.PublishOwnedBoundedTaggedPresentation(invalid,error)&&!r.SubmitOwnedBoundedTaggedViewport(W,H,error),"invalid owner rejected before queue");
  h.Advance(false);Need(SameFront(prior,r.CommittedOwnedBoundedTaggedViewport())&&h.Copy(prior->color,false)==captures.back(),"invalid owner leaves old front");
  r.SetCharacterFaceLayersEnabled(false);Need(r.PublishOwnedBoundedTaggedPresentation(Batch(assets,pos,variants.back()),error)&&
   !r.SubmitOwnedBoundedTaggedViewport(W,H,error),"actual disabled tagged layer refusal");
  h.Advance(false);r.SetCharacterFaceLayersEnabled(true);
  r.SetViewportSamples(4);Need(r.PublishOwnedBoundedTaggedPresentation(Batch(assets,pos,variants.back()),error)&&!r.SubmitOwnedBoundedTaggedViewport(W,H,error),"actual MSAA refusal");
  h.Advance(false);r.SetViewportSamples(1);
  NativeSceneShadowStyle cast;cast.actor_cast=true;Need(!r.SetSceneShadowStyle(cast),"actual cast refusal");
  h.Advance(false);Need(SameFront(prior,r.CommittedOwnedBoundedTaggedViewport())&&h.Copy(prior->color,false)==captures.back(),"all refusals preserve exact front");
  Need(render(variants.back(),true)==captures.back(),"exact restored tagged frame");
 }
 return captures;
}
Positions Separated(unsigned count){Positions p;for(unsigned i=0;i<count;++i)p.push_back({(float(i)-float(count-1)*.5F)*1.35F,0.F,.15F-.1F*i});return p;}
std::vector<Mask> Variants(unsigned n){std::vector<Mask> out{Mask(n,false)};for(unsigned i=0;i<n;++i){Mask x(n,false);x[i]=true;out.push_back(x);}out.push_back(Mask(n,true));return out;}
Image Union(const Image& world,const std::vector<Image>& solos){
 auto expected=world;std::vector<bool> touched(world.size());
 for(const auto& a:solos){
  Need(a.size()==world.size(),"actual solo dimensions");
  for(std::size_t k=0;k<a.size();++k)if(a[k]!=world[k]){Need(!touched[k],"actual disjoint independent owner supports");touched[k]=true;expected[k]=a[k];}
 }
 return expected;
}
void SeparatedOracle(const Assets& assets,const Positions& pos,const AnimeRampProfile& ramp,const CameraPlacement& observation,bool front,
 const std::vector<Image>& images)
{
 const auto world=Legacy(ramp,{}, {},false,observation).pixels;
 std::vector<LegacyImage> off,on;
 for(unsigned i=0;i<assets.size();++i){
  off.push_back(Legacy(ramp,assets[i],pos[i],false,observation));on.push_back(Legacy(ramp,assets[i],pos[i],true,observation));
  Need(Changes(world,off.back().pixels)>=16,"actual independent actor visibility");
  if(front){Marker(off.back().pixels,on.back().pixels,i);Stripe(off.back(),on.back());Marker(images[0],images[i+1],i);}
 }
 const auto masks=Variants(assets.size());
 for(unsigned j=0;j<masks.size();++j){
  std::vector<Image> solos;for(unsigned i=0;i<assets.size();++i)solos.push_back(masks[j][i]?on[i].pixels:off[i].pixels);
  Need(images[j]==Union(world,solos),"actual exact independent old single world/owner raster union");
 }
 std::cout<<"BoundedTagged count="<<assets.size()<<" camera="<<(front?"front":"reverse")<<" exact legacy solo union\n";
}
void Verify(const std::array<NativeProject,8>& projects){
 for(const auto& p:projects)Need(p.character&&p.anime_ramp&&p.character->garment_contacts.empty(),"actual loaded SHA-pinned dry technical source");
 Assets all,flipped;for(unsigned i=0;i<4;++i){
  Need(projects[2*i].character_runtime_sha256==projects[2*i+1].character_runtime_sha256&&
   projects[2*i].character_material_sha256!=projects[2*i+1].character_material_sha256,"actual source geometry same and signed rank variants distinct");
  for(unsigned j=0;j<i;++j)Need(projects[2*i].character_runtime_sha256!=projects[2*j].character_runtime_sha256,"distinct actual marker asset hashes");
  all.push_back(projects[2*i+(i%2)].character);flipped.push_back(projects[2*i+1-(i%2)].character);
 }
 const auto& ramp=*projects[0].anime_ramp;
 for(unsigned count=1;count<=4;++count){
  Assets a(all.begin(),all.begin()+count);const auto pos=Separated(count);const auto masks=Variants(count);
  const auto images=Scenario(a,pos,ramp,masks,camera,false,false,count==4);
  SeparatedOracle(a,pos,ramp,camera,true,images);
  if(count==4)SeparatedOracle(a,pos,ramp,reverse,false,Scenario(a,pos,ramp,masks,reverse));
 }
 const auto pos=Separated(4);const auto mask=Mask(4,false);const auto base=Scenario(all,pos,ramp,{mask})[0];
 // One independently signed rank variant swapped at a time, all other
 // active roles remain exact. Match complete actual independent solo union.
 const auto world=Legacy(ramp).pixels;std::vector<Image> solos;
 for(unsigned i=0;i<4;++i)solos.push_back(Legacy(ramp,all[i],pos[i],false).pixels);
 for(unsigned i=0;i<4;++i){
  auto a=all;a[i]=flipped[i];auto expected=solos;expected[i]=Legacy(ramp,a[i],pos[i],false).pixels;
  const auto actual=Scenario(a,pos,ramp,{mask})[0];
  Need(Changes(expected[i],solos[i])>=16&&actual==Union(world,expected)&&Changes(actual,base)>=16,"actual independently signed actor-local rank swap pixels");
 }
 // Each owner becomes nearest once; all actual foreign rear reveals exactly
 // blocked, including the fourth when far. No dummy or hidden actor.
 const auto masks=Variants(4);
 for(unsigned front=0;front<4;++front){
  Positions stack(4);for(unsigned i=0;i<4;++i)stack[i]={0.F,0.F,-.2F*float((i+4-front)%4)};
  const auto images=Scenario(all,stack,ramp,masks);
  Marker(images[0],images[front+1],front);
  for(unsigned i=0;i<4;++i)if(i!=front)Need(images[0]==images[i+1],"actual foreign nearest blocks rear reveal");
  Need(images[front+1]==images.back(),"actual all reveals only nearest owner");
 }
 // Fourth owner positive/foreign bangs interleaved/world/Door blockers.
 Mask fourth(4,false);fourth[3]=true;
 Positions hidden{{{0,0,-.04F},{-1.35F,0,-.3F},{1.35F,0,-.3F},{0,0,0}}};
 const auto inter=Scenario(all,hidden,ramp,{mask,fourth});Need(inter[0]==inter[1],"actual foreign bangs prevent fourth reveal");
 auto open=hidden;open[0]={-2.55F,0,-.04F};
 const auto visible=Scenario(all,open,ramp,{mask,fourth});Marker(visible[0],visible[1],3);
 Need(Changes(inter[0],visible[0])>=16,"actual foreign blocker moved in independent scene");
 for(bool door:{false,true}){
  const auto blocked=Scenario(all,open,ramp,{mask,fourth},camera,!door,door);
  Need(blocked[0]==blocked[1]&&Changes(blocked[0],visible[0])>=16,"actual world or Door blocks fourth reveal");
 }
 // Pure negative asset copy only: not a signed source or physical admission.
 auto bad=std::make_shared<SkinnedCharacter>(*all[3]);for(auto& m:bad->materials)m.face_layer=FaceLayerRole::None;
 auto a=all;a[3]=bad;SceneRenderer r;std::string error;
 Need(!r.InitializeOwnedBoundedTaggedDiagnosticViewport(Floor(false),Bindings(a),bgfx::frame(),error)&&
   !r.CommittedOwnedBoundedTaggedViewport(),"actual untagged fourth refused before any queued frame");
 std::cout<<"Bounded tagged actual dry 1x independent owner hard-depth/eye rank diagnostic only\n";
}
}
int main(int argc,char** argv){
 if(argc!=9)return 1;
 std::array<NativeProject,8> projects;std::string error;
 for(unsigned i=0;i<projects.size();++i){auto p=LoadNativeProject(argv[i+1],error);if(!p){std::cerr<<error<<'\n';return 2;}projects[i]=std::move(*p);}
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
 if(!bgfx::init(init))return 3;bool ok=false;
 try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");Verify(projects);ok=true;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 bgfx::shutdown();return ok?0:4;
}
