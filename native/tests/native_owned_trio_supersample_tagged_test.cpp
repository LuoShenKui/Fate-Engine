// Real already-signed synthetic trio assets, dry developer diagnostic only.
// Independent external high-res raster and exact CPU resolve oracle. The
// existing physical C/D1, reviewed C0/B4, and ordinary 1x routes are not used.
#include "native_project.h"
#include "scene_renderer.h"
#include "scene_geometry.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace {
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
using Assets=std::array<const SkinnedCharacter*,3>;
using Positions=std::array<std::array<float,3>,3>;
using Reveal=std::array<bool,3>;
constexpr std::uint16_t W=640,H=360,RW=W*2,RH=H*2;
constexpr CameraPlacement camera{{0,1.49F,3.6F},{0,1.49F,0},true};
void Need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
SceneGeometry Floor(bool wall)
{
    SceneGeometry g;
    g.positions={-8,0,-8,8,0,-8,8,0,8,-8,0,8};g.triangles={0,2,1,0,3,2};
    // Original actual tagged control, between own bangs z=.18 and line z=.09.
    if(wall){g.positions.insert(g.positions.end(),{-4,0,.14F,4,0,.14F,4,3,.14F,-4,3,.14F});g.triangles.insert(g.triangles.end(),{4,5,6,4,6,7});}
    return g;
}
std::size_t Changes(const Image& a,const Image& b)
{
    Need(a.size()==b.size(),"actual identical raster shape");
    std::size_t n=0;for(std::size_t k=0;k<a.size();++k)n+=a[k]!=b[k];return n;
}
Image External(const Assets& a,const Positions& roots,const AnimeRampProfile& ramp,Reveal reveal,bool wall,bool door)
{
    // Independent old external 1-sample route at 1280x720. Disable outline
    // on BOTH paths because external diagnostic outline scale is 1, while
    // the new 2x producer legitimately scales outline thickness to 2.
    SceneRenderer renderer;CharacterGpu b,c;
    Need(renderer.InitializeTrioDiagnostic(Floor(wall))&&renderer.SetCharacter(*a[0],roots[0])&&
        renderer.SetCharacterPoseExpression(a[0]->bind_world,{})&&b.Initialize(*a[1])&&c.Initialize(*a[2])&&
        b.Update(a[1]->bind_world)&&c.Update(a[2]->bind_world),"independent original signed synthetic posed instances");
    renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(false);
    if(door)Need(renderer.SetDoorPose({{0,1.1F,-.01F},0.F}),"independent actual Door in reveal depth interval");
    const std::array<SceneRenderer::TrioActorSubmission,2> peers{{
        {"peer-b",2,&b,roots[1],0.F,reveal[1]},{"peer-c",3,&c,roots[2],0.F,reveal[2]}}};
    std::string error;auto pixels=renderer.CaptureTrioDiagnostic(peers,RW,RH,reveal[0],error);
    if(!pixels)std::cerr<<error<<'\n';
    Need(pixels&&pixels->size()==std::size_t(RW)*RH,"independent actual high-res external tagged image");
    return std::move(*pixels);
}
struct Frame{Image raw,logical;};
struct Harness
{
    SceneRenderer& renderer;std::uint32_t frame;
    ~Harness(){const auto f=bgfx::frame();(void)renderer.AcknowledgeOwnedTrioFrame(f,false);}
    void Advance(bool adopt){
        const auto f=bgfx::frame();Need(f==frame+1U&&renderer.AcknowledgeOwnedTrioFrame(f,adopt),"only actual caller host frame ack");frame=f;
    }
    Image CopyLogical(bgfx::TextureHandle texture)
    {
        constexpr auto view=fate::npr::viewport_resolve;
        const auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        Need(bgfx::isValid(read)&&bgfx::isValid(texture),"actual retained logical readback");
        bgfx::blit(view,{.handle=read},{.handle=texture});Advance(false);
        Image result(std::size_t(W)*H);const auto ready=bgfx::read({.handle=read},result.data());
        do{Advance(false);}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
        bgfx::destroy(read);bgfx::resetView(view);return result;
    }
    Frame CopyBoth(const SceneRenderer::OwnedTrioViewportReceipt& r,const SceneRenderer::OwnedTrioRasterWitness& raw,bool adopt)
    {
        constexpr auto view=fate::npr::viewport_resolve;
        const auto flags=BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK;
        const auto low=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,flags);
        const auto high=bgfx::createTexture2D(RW,RH,false,1,bgfx::TextureFormat::RGBA8,flags);
        struct Cleanup{bgfx::TextureHandle a,b;~Cleanup(){if(bgfx::isValid(a))bgfx::destroy(a);if(bgfx::isValid(b))bgfx::destroy(b);}} cleanup{low,high};
        Need(bgfx::isValid(low)&&bgfx::isValid(high)&&low.idx!=high.idx&&r.frame==raw.frame&&r.color.idx!=raw.color.idx,
            "actual independent same-frame raw and logical copies after owned resolve");
        bgfx::blit(view,{.handle=low},{.handle=r.color});bgfx::blit(view,{.handle=high},{.handle=raw.color});
        Advance(adopt);
        Need(!renderer.InspectPendingOwnedTrioRaster(),"no borrowed raw raster after actual ack");
        Frame out{Image(std::size_t(RW)*RH),Image(std::size_t(W)*H)};
        const auto l=bgfx::read({.handle=low},out.logical.data()),h=bgfx::read({.handle=high},out.raw.data());
        do{Advance(false);}while(!fate::npr::TrioReadbackFrameReached(frame,l)||!fate::npr::TrioReadbackFrameReached(frame,h));
        bgfx::resetView(view);return out;
    }
};
void ResolveOracle(const Frame& f)
{
    Need(f.raw.size()==std::size_t(RW)*RH&&f.logical.size()==std::size_t(W)*H,"actual exact doubled and logical sizes");
    std::array<unsigned,4> rounded{},bad{};unsigned max_error=0,mixed=0;
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        const auto k=std::size_t(y*2)*RW+2*x;
        const auto& a=f.raw[k];const auto& b=f.raw[k+1];const auto& c=f.raw[k+RW];const auto& d=f.raw[k+RW+1];
        mixed+=a!=b||a!=c||a!=d;
        for(unsigned ch=0;ch<4;++ch){
            const int mean=(unsigned(a[ch])+b[ch]+c[ch]+d[ch]+2)/4;
            const unsigned delta=std::abs(int(f.logical[y*W+x][ch])-mean);
            max_error=std::max(max_error,delta);rounded[ch]+=delta!=0;bad[ch]+=delta>1;
        }
    }
    Need(mixed>=16&&std::ranges::all_of(bad,[](auto n){return n==0;}),"all actual four raw linear RGBA taps independently averaged");
    std::cout<<"Tagged2x Resolve mixed="<<mixed<<" max_error="<<max_error<<" rounded="<<rounded[0]<<','<<rounded[1]<<','<<rounded[2]<<','<<rounded[3]<<" bad=0\n";
}
std::array<std::uint16_t,3> Attachments(const SceneRenderer::OwnedTrioViewportReceipt& r,
    const SceneRenderer::OwnedTrioRasterWitness& raw,const std::optional<SceneRenderer::OwnedTrioViewportReceipt>& front)
{
    using Role=SceneRenderer::OwnedTrioAttachmentRole;
    Need(r.technical_supersample_active&&r.technical_supersample_tagged_diagnostic&&!r.physical&&!r.technical_scene&&!r.technical_grade&&
        !r.reviewed_binding&&!r.reviewed_inspection&&!r.technical_actor_cast_active&&!r.technical_static_shadow_active&&
        r.width==W&&r.height==H&&r.raster_width==RW&&r.raster_height==RH&&raw.width==RW&&raw.height==RH&&raw.frame==r.frame&&
        raw.count==5+unsigned(bool(front)),"explicit dry tagged receipt, all three hard maps, no false scene/physical/grade authority");
    std::array<bool,10> roles{};
    std::array<std::uint16_t,3> hard{};
    std::vector<std::uint16_t> fbs,tex;
    for(unsigned i=0;i<raw.count;++i){
        const auto& a=raw.attachments[i];const unsigned role=static_cast<unsigned>(a.role);
        const bgfx::FrameBufferHandle fb{a.framebuffer};
        Need(role<roles.size()&&!roles[role]&&bgfx::isValid(fb),"valid unique actual framebuffer role");roles[role]=true;
        const auto color=bgfx::getTexture(fb,0),depth=bgfx::getTexture(fb,1);
        Need(bgfx::isValid(color)&&bgfx::isValid(depth)&&color.idx==a.color&&depth.idx==a.depth&&color.idx!=depth.idx&&
            std::ranges::find(fbs,a.framebuffer)==fbs.end()&&std::ranges::find(tex,a.color)==tex.end()&&
            std::ranges::find(tex,a.depth)==tex.end()&&a.samples==1&&a.color_format==bgfx::TextureFormat::RGBA8,
            "all actual framebuffer color and depth/stencil attachments distinct");
        fbs.push_back(a.framebuffer);tex.push_back(a.color);tex.push_back(a.depth);
        if(a.role==Role::Raster)Need(a.width==RW&&a.height==RH&&a.color==raw.color.idx&&
            (a.depth_format==bgfx::TextureFormat::D32FS8||a.depth_format==bgfx::TextureFormat::D24S8),"actual high-res stencil attachment");
        else{
            Need(a.depth_format==bgfx::TextureFormat::D32F,"actual non-stencil D32F attachment");
            if(a.role==Role::Front)Need(front&&a.width==W&&a.height==H&&a.color==front->color.idx,"previous logical color remains separate");
            else if(a.role==Role::LogicalScratch)Need(a.width==W&&a.height==H&&a.color==r.color.idx,"actual logical resolved color");
            else{
                Need(role>=static_cast<unsigned>(Role::Hard0)&&role<=static_cast<unsigned>(Role::Hard2)&&a.width==RW&&a.height==RH,
                    "actual 2x owner depth dimensions, no static/caster roles");
                hard[role-static_cast<unsigned>(Role::Hard0)]=a.depth;
            }
        }
    }
    Need(roles[0]==bool(front)&&roles[1]&&roles[2]&&roles[3]&&roles[4]&&roles[5]&&!roles[6]&&!roles[7]&&!roles[8]&&!roles[9],
        "exact three actual owner hard roles and no shadow resources");
    std::cout<<"Tagged2x actual distinct hard IDs "<<hard[0]<<','<<hard[1]<<','<<hard[2]<<" framebuffers="<<fbs.size()<<" textures="<<tex.size()<<'\n';
    return hard;
}
std::array<SceneRenderer::OwnedTrioPose,3> Batch(const Assets& a,const Positions& roots,Reveal reveal)
{
    return {{{"primary",1,a[0]->bind_world,{},roots[0],0.F,{1,1,1},reveal[0]},
        {"peer-b",2,a[1]->bind_world,{},roots[1],0.F,{1,1,1},reveal[1]},
        {"peer-c",3,a[2]->bind_world,{},roots[2],0.F,{1,1,1},reveal[2]}}};
}
std::vector<Frame> Scenario(const Assets& a,const Positions& roots,const AnimeRampProfile& ramp,
    const std::vector<Reveal>& variants,bool wall=false,bool door=false,bool negative=false)
{
    std::vector<Image> expected;
    // Old external controls must finish before the exclusive persistent owner.
    for(auto reveal:variants)expected.push_back(External(a,roots,ramp,reveal,wall,door));
    const auto initial=bgfx::frame();SceneRenderer renderer;Harness h{renderer,initial};std::string error;
    Need(renderer.InitializeOwnedTrioSupersampleTaggedDiagnosticViewport(Floor(wall),initial,error)&&
        renderer.SetCharacter(*a[0],roots[0]),"explicit new exclusive dry tagged 2x route");
    const std::array<SceneRenderer::OwnedTrioPeerAsset,2> peers{{{"peer-b",2,a[1]},{"peer-c",3,a[2]}}};
    Need(renderer.BindOwnedTrioPeers(peers),"actual three independent resident owners");
    renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(false);
    if(door)Need(renderer.SetDoorPose({{0,1.1F,-.01F},0.F}),"actual resident Door in reveal depth interval");
    std::vector<Frame> result;
    std::optional<std::array<std::uint16_t,3>> hard;
    for(unsigned i=0;i<variants.size();++i){
        const auto prior=renderer.CommittedOwnedTrioViewport();
        Need(renderer.PublishOwnedTrioPresentation(Batch(a,roots,variants[i]),error),"actual complete three-owner dry pose");
        auto r=renderer.SubmitOwnedTrioViewport(W,H,error);if(!r)std::cerr<<error<<'\n';
        auto raw=renderer.InspectPendingOwnedTrioRaster();
        Need(r&&raw,"actual queued 2x raw and logical owner receipt");
        const auto ids=Attachments(*r,*raw,prior);
        const auto actual_targets=renderer.InspectOwnedTrioTargets();
        Need(actual_targets&&actual_targets->hard_depth==ids,"actual sampled hard-map handles equal the three queried attachments");
        if(hard)Need(ids==*hard,"actual per-owner hard depth resource stable across reveal states");else hard=ids;
        auto got=h.CopyBoth(*r,*raw,true);
        Need(got.raw==expected[i],"actual high-res owned raw byte-exact independent external raster");
        ResolveOracle(got);result.push_back(std::move(got));
    }
    if(negative){
        const auto front=renderer.CommittedOwnedTrioViewport();
        renderer.SetCharacterFaceLayersEnabled(false);
        Need(renderer.PublishOwnedTrioPresentation(Batch(a,roots,variants.back()),error)&&
            !renderer.SubmitOwnedTrioViewport(W,H,error)&&!renderer.InspectPendingOwnedTrioRaster()&&
            renderer.CommittedOwnedTrioViewport()->revision==front->revision,"strict tagged 2x disabled layer refusal, prior front retained");
        h.Advance(false);
        Need(h.CopyLogical(front->color)==result.back().logical,"actual disabled-layer rejection preserves old logical pixels");
        renderer.SetCharacterFaceLayersEnabled(true);
        renderer.SetViewportSamples(4);
        Need(renderer.PublishOwnedTrioPresentation(Batch(a,roots,variants.back()),error)&&
            !renderer.SubmitOwnedTrioViewport(W,H,error)&&!renderer.InspectPendingOwnedTrioRaster(),
            "actual tagged strict 2x refuses 4x MSAA");
        h.Advance(false);renderer.SetViewportSamples(1);
        Need(h.CopyLogical(front->color)==result.back().logical&&renderer.CommittedOwnedTrioViewport()->revision==front->revision,
            "actual MSAA rejection retains exact prior logical pixels");
        NativeSceneShadowStyle caster;caster.actor_cast=true;
        Need(!renderer.SetSceneShadowStyle(caster)&&renderer.OwnedTrioFrameFailed(),"actual tagged dry route refuses casting");
        h.Advance(false);
        Need(h.CopyLogical(front->color)==result.back().logical&&renderer.CommittedOwnedTrioViewport()->revision==front->revision,
            "actual caster rejection retains exact prior logical pixels");
        Need(renderer.PublishOwnedTrioPresentation(Batch(a,roots,variants.back()),error),"actual restored tagged batch");
        const auto r=renderer.SubmitOwnedTrioViewport(W,H,error);const auto raw=renderer.InspectPendingOwnedTrioRaster();
        Need(r&&raw&&Attachments(*r,*raw,front)==*hard,"actual tagged recovery retains independent hard map identities");
        const auto restored=h.CopyBoth(*r,*raw,true);
        Need(restored.raw==result.back().raw&&restored.logical==result.back().logical,"actual tagged rejection/recovery pixel exact");
    }
    return result;
}
void Marker(const Frame& off,const Frame& on,unsigned owner)
{
    constexpr std::array<unsigned,3> absent{1,0,2};
    unsigned observed=0,logical=0,full_cells=0;
    for(std::size_t i=0;i<off.raw.size();++i)if(off.raw[i]!=on.raw[i]){
        ++observed;
        for(unsigned c=0;c<3;++c){const int delta=int(on.raw[i][c])-int(off.raw[i][c]);
            Need(c==absent[owner]?delta<=0:delta>8,"actual independently distinct raw own reveal marker");}
        Need(off.raw[i][3]==on.raw[i][3],"actual raw reveal alpha unchanged");
    }
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        const auto k=std::size_t(y*2)*RW+2*x;
        const unsigned changed=unsigned(off.raw[k]!=on.raw[k])+unsigned(off.raw[k+1]!=on.raw[k+1])+
            unsigned(off.raw[k+RW]!=on.raw[k+RW])+unsigned(off.raw[k+RW+1]!=on.raw[k+RW+1]);
        const auto p=y*W+x;logical+=off.logical[p]!=on.logical[p];
        Need(changed||off.logical[p]==on.logical[p],"no logical reveal outside raw support");
        Need(off.logical[p][3]==on.logical[p][3],"actual logical reveal alpha unchanged");
        if(changed==4){
            ++full_cells;
            for(unsigned c=0;c<3;++c){const int delta=int(on.logical[p][c])-int(off.logical[p][c]);
                Need(c==absent[owner]?delta<=1:delta>=7,"actual fully covered logical distinct reveal marker");}
        }
    }
    Need(observed>=16&&logical>=16&&full_cells>=16,"actual raw and resolved positive reveal for selected owner");
    std::cout<<"Tagged2x owner "<<owner+1<<" raw="<<observed<<" logical="<<logical<<" full_cells="<<full_cells<<'\n';
}
void Blocked(const Frame& off,const Frame& on,const char* reason)
{
    Need(off.raw==on.raw&&off.logical==on.logical,reason);
}
void Verify(const std::array<NativeProject,6>& p)
{
    for(const auto& x:p)Need(x.character&&x.anime_ramp&&x.character->garment_contacts.empty(),"actual old signed dry synthetic fixture");
    for(unsigned i=0;i<3;++i)Need(p[2*i].character_runtime_sha256==p[2*i+1].character_runtime_sha256&&
        p[2*i].character_material_sha256!=p[2*i+1].character_material_sha256,"same signed source geometry and independently signed material ranks");
    Need(p[0].character_runtime_sha256!=p[2].character_runtime_sha256&&p[2].character_runtime_sha256!=p[4].character_runtime_sha256,
        "actual original distinct marker geometry/assets");
    const Assets a{p[0].character.get(),p[3].character.get(),p[4].character.get()};const auto& ramp=*p[0].anime_ramp;
    const Positions separated{{{-1.35F,0,.18F},{0,0,0},{1.35F,0,-.18F}}};
    constexpr Reveal off{},on{true,true,true},a_on{true,false,false};
    std::vector<Reveal> roles{off,{true,false,false},{false,true,false},{false,false,true},on};
    const auto all=Scenario(a,separated,ramp,roles,false,false,true);
    for(unsigned i=0;i<3;++i)Marker(all[0],all[i+1],i);
    for(std::size_t k=0;k<all[0].raw.size();++k){
        Pixel expected=all[0].raw[k];unsigned active=0;
        for(unsigned i=1;i<=3;++i)if(all[i].raw[k]!=all[0].raw[k]){++active;expected=all[i].raw[k];}
        Need(active<=1&&all[4].raw[k]==expected,"actual exact independent disjoint raw reveal union");
    }
    const Positions interleaved{{{0,0,0},{0,0,-.04F},{-1.35F,0,-.30F}}};
    const auto foreign=Scenario(a,interleaved,ramp,{off,a_on});
    Blocked(foreign[0],foreign[1],"foreign bangs between own bangs and eye line block reveal at 2x");
    auto apart=interleaved;apart[1][0]=1.35F;
    const auto open=Scenario(a,apart,ramp,{off,a_on});
    Marker(open[0],open[1],0);
    Need(Changes(foreign[0].raw,open[0].raw)>=16,"actual foreign blocker moved, no false zero case");
    const auto door=Scenario(a,apart,ramp,{off,a_on},false,true);
    const auto wall=Scenario(a,apart,ramp,{off,a_on},true,false);
    Need(Changes(open[0].raw,door[0].raw)>=16&&Changes(open[0].raw,wall[0].raw)>=16,"actual separate Door/world blocker geometry observable");
    Blocked(door[0],door[1],"actual independent Door blocks tagged eye line");
    Blocked(wall[0],wall[1],"actual independent world wall blocks tagged eye line");
    for(unsigned front=0;front<3;++front){
        Positions stack{};for(unsigned i=0;i<3;++i)stack[i]={0.F,0.F,-.20F*float((i+3-front)%3)};
        const auto images=Scenario(a,stack,ramp,roles);
        Marker(images[0],images[front+1],front);
        for(unsigned i=0;i<3;++i)if(i!=front)Blocked(images[0],images[i+1],"far actor exact blocked by foreign actor at 2x");
        Blocked(images[front+1],images[4],"all-reveal equals actual nearest owner only");
        std::cout<<"Tagged2x nearest owner "<<front+1<<" actual positive, both foreign rears exact zero\n";
    }
    // Negative only: explicit private unsigned material copy, never a signed
    // asset or physical owner. The route must refuse even one untagged owner.
    auto no_tags=*a[1];for(auto& m:no_tags.materials)m.face_layer=FaceLayerRole::None;
    auto bad=a;bad[1]=&no_tags;
    const auto initial=bgfx::frame();SceneRenderer renderer;Harness h{renderer,initial};std::string error;
    Need(renderer.InitializeOwnedTrioSupersampleTaggedDiagnosticViewport(Floor(false),initial,error)&&
        renderer.SetCharacter(*bad[0],separated[0]),"actual strict dry negative setup");
    const std::array<SceneRenderer::OwnedTrioPeerAsset,2> peers{{{"peer-b",2,bad[1]},{"peer-c",3,bad[2]}}};
    Need(renderer.BindOwnedTrioPeers(peers),"actual untagged independent GPU owner fixture");
    renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(false);
    Need(renderer.PublishOwnedTrioPresentation(Batch(bad,separated,on),error)&&!renderer.SubmitOwnedTrioViewport(W,H,error)&&
        error.find("three actually tagged")!=std::string::npos&&!renderer.InspectPendingOwnedTrioRaster()&&!renderer.CommittedOwnedTrioViewport(),
        "actual one untagged owner refuses before any 2x frame");
    h.Advance(false);
    std::cout<<"Tagged2x actual dry technical raw/resolve and all independent hard-depth blockers; no physical/scene/selected Fidelity or art claim\n";
}
}
int main(int argc,char** argv){
    if(argc!=7)return 1;
    std::array<NativeProject,6> p;std::string error;
    for(unsigned i=0;i<p.size();++i){auto v=LoadNativeProject(argv[i+1],error);if(!v){std::cerr<<error<<'\n';return 2;}p[i]=std::move(*v);}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 3;
    bool ok=false;try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");Verify(p);ok=true;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::shutdown();return ok?0:4;
}
