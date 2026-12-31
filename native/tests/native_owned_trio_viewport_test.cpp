// Actual regular, persistently owned renderer test. Only this harness advances
// bgfx frames or reads textures; the production viewport is a same-frame producer.
#include "native_project.h"
#include "scene_renderer.h"
#include "scene_geometry.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
namespace {
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
using Assets=std::array<const SkinnedCharacter*,3>;
using Positions=std::array<std::array<float,3>,3>;
using Poses=std::array<std::vector<CharacterMatrix>,3>;
constexpr unsigned W=640,H=360;
const CameraPlacement camera{{0,1.49F,3.6F},{0,1.49F,0},true};
void Need(bool b,const char* why){if(!b)throw std::runtime_error(why);}
SceneGeometry Floor(bool wall=false)
{
    SceneGeometry g;
    g.positions={-8,0,-8,8,0,-8,8,0,8,-8,0,8};g.triangles={0,2,1,0,3,2};
    if(wall){g.positions.insert(g.positions.end(),{-4,0,.14F,4,0,.14F,4,3,.14F,-4,3,.14F});g.triangles.insert(g.triangles.end(),{4,5,6,4,6,7});}
    return g;
}
std::size_t Changes(const Image& a,const Image& b)
{
    Need(a.size()==W*H&&a.size()==b.size(),"actual full raster image");
    std::size_t n=0;for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;
}
void Marker(const Image& off,const Image& on,unsigned owner)
{
    constexpr std::array<unsigned,3> absent{1,0,2};unsigned observed=0;
    for(std::size_t i=0;i<off.size();++i)if(off[i]!=on[i])
    {
        ++observed;
        for(unsigned c=0;c<3;++c){const int delta=int(on[i][c])-int(off[i][c]);
            Need(c==absent[owner]?delta<=0:delta>8,"distinct expected own reveal color");}
        Need(off[i][3]==on[i][3],"reveal alpha exact");
    }
    Need(observed>=16,"actual visible reveal marker");
}
Poses Rest(const Assets& a)
{
    Poses p;for(unsigned i=0;i<3;++i)p[i]=a[i]->bind_world;return p;
}
// Independent (previously validated) external diagnostic reference is used
// before resident lease exists. CPU baked geometry is separate source data.
Image External(const Assets& assets,const Poses& poses,const Positions& position,const AnimeRampProfile& ramp,
    std::array<bool,3> reveal={true,true,true},bool anime=true,bool outline=true)
{
    SceneRenderer r;CharacterGpu b,c;
    Need(r.InitializeTrioDiagnostic(Floor())&&r.SetCharacter(*assets[0],position[0])&&
        r.SetCharacterPoseExpression(poses[0],{})&&b.Initialize(*assets[1])&&c.Initialize(*assets[2])&&
        b.Update(poses[1])&&c.Update(poses[2]),"external independent CPU baked reference setup");
    r.SetCamera(camera);r.SetAnimeProfile(&ramp);r.SetAnimeEnabled(anime);r.SetOutlineEnabled(outline);
    const std::array<SceneRenderer::TrioActorSubmission,2> peers{{
        {"peer-b",2,&b,position[1],0.F,reveal[1]},{"peer-c",3,&c,position[2],0.F,reveal[2]}}};
    std::string error;auto out=r.CaptureTrioDiagnostic(peers,W,H,reveal[0],error);
    if(!out){std::cerr<<error<<'\n';throw std::runtime_error("independent baked reference raster");}
    return std::move(*out);
}
struct Harness
{
    SceneRenderer& renderer;
    std::uint32_t frame;
    // On failure, a queued candidate still needs actual caller completion
    // before owner destruction. This cleanup is in test caller, not renderer.
    ~Harness(){const auto f=bgfx::frame();(void)renderer.AcknowledgeOwnedTrioFrame(f,false);}
    void Advance(bool adopt)
    {
        const auto next=bgfx::frame();
        Need(next==frame+1U&&renderer.AcknowledgeOwnedTrioFrame(next,adopt),"only caller advances exact next bgfx frame");
        frame=next;
    }
    Image Copy(bgfx::TextureHandle texture,bool adopt)
    {
        constexpr bgfx::ViewId copy=fate::npr::viewport_resolve;
        auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        Need(bgfx::isValid(read)&&bgfx::isValid(texture),"actual external readback targets");
        bgfx::blit(copy,{.handle=read},{.handle=texture});
        Advance(adopt); // same frame producer + consumer, acknowledge only here
        Image pixels(W*H);const auto ready=bgfx::read({.handle=read},pixels.data());
        do{Advance(false);}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
        bgfx::destroy(read);bgfx::resetView(copy);
        return pixels;
    }
};
std::array<SceneRenderer::OwnedTrioPose,3> Batch(const Poses& poses,const Positions& positions,
    std::array<bool,3> reveal={true,true,true})
{
    return {{{"primary",1,poses[0],{},positions[0],0.F,{1,1,1},reveal[0]},
        {"peer-b",2,poses[1],{},positions[1],0.F,{1,1,1},reveal[1]},
        {"peer-c",3,poses[2],{},positions[2],0.F,{1,1,1},reveal[2]}}};
}
void SameResources(const std::array<SceneRenderer::OwnedTrioResourceWitness,3>& a,
    const std::array<SceneRenderer::OwnedTrioResourceWitness,3>& b)
{
    for(unsigned i=0;i<3;++i)
    {
        Need(a[i].id==b[i].id&&a[i].owner_slot==i+1&&b[i].owner_slot==i+1&&
            a[i].streams==b[i].streams&&a[i].indices==b[i].indices&&a[i].textures==b[i].textures&&
            !a[i].streams.empty()&&!a[i].indices.empty()&&!a[i].textures.empty(),"actual persistent owner GPU stream/index/texture identities");
        for(unsigned j=0;j<i;++j)Need(a[i].streams.front()!=a[j].streams.front()&&a[i].indices.front()!=a[j].indices.front(),
            "resident GPU instances independently own buffers");
    }
}
void Verify(const std::array<NativeProject,6>& p)
{
    for(const auto& v:p)Need(v.character&&v.anime_ramp,"signed project fixture admitted");
    const auto order=fate::npr::BuildOwnedTrioViewportPassOrder(256);
    Need(order.valid&&!fate::npr::BuildOwnedTrioViewportPassOrder(31).valid,"actual bounded owned viewport schedule domain");
    std::array<bool,fate::npr::native_view_limit> used{};
    for(unsigned i=0;i<order.count;++i){const auto id=order.ids[i];Need(id<used.size()&&!used[id],"owned viewport unique complete view order");used[id]=true;}
    Need(std::ranges::all_of(used,[](bool b){return b;}),"owned viewport complete order permutation");

    const auto& ramp=*p[0].anime_ramp;
    const Assets original{p[0].character.get(),p[3].character.get(),p[4].character.get()};
    std::array<SkinnedCharacter,3> active{*original[0],*original[1],*original[2]},baked=active;
    Assets ap{},bp{};std::array<float,3> shifts{};
    for(unsigned i=0;i<3;++i)
    {
        auto& a=active[i];auto& b=baked[i];shifts[i]=.075F+.025F*i;
        for(std::size_t j=0;j<a.primitives.size();++j)
        {
            auto& prim=a.primitives[j];auto& q=b.primitives[j];
            const auto target=static_cast<std::uint32_t>(prim.morph_targets.size());
            const auto delta=static_cast<std::uint32_t>(a.morph_delta_streams.size());
            const auto& base=a.vertex_streams[prim.vertex_stream];
            const std::array<float,3> shift{shifts[i],0,0};
            a.morph_delta_streams.emplace_back(base.size(),shift);
            prim.morph_targets.push_back({"Resident actor independent camera test",0.F,delta,{},{}});
            prim.camera_morphs={{0,target,a.faces_negative_z?180.F:0.F,0.F,90.F,90.F,1.F,70.F,70.F}};
            q.vertex_stream=static_cast<std::uint32_t>(b.vertex_streams.size());
            auto& stream=b.vertex_streams.emplace_back(base);
            for(auto& v:stream)v.position[0]+=shift[0];
        }
        ap[i]=&a;bp[i]=&b;
    }
    const auto rest=Rest(ap);
    const Positions positions{{{-1.35F,0,.18F},{0,0,0},{1.35F,0,-.18F}}};
    const auto baseline=External(bp,rest,positions,ramp);
    const auto neutral=External(original,Rest(original),positions,ramp);
    Need(Changes(baseline,neutral)>=100,"active camera geometry genuinely changes raster independently baked");
    // Ordinary rank oracle uses exact original signed rank variants.
    const auto rank=External(bp,rest,positions,ramp,{},false,false);
    std::array<SkinnedCharacter,3> clear=baked;
    for(auto& a:clear)for(auto& m:a.materials){m.eye_overlay_stack.reset();m.face_layer=FaceLayerRole::None;m.alpha=CharacterMaterial::Alpha::Blend;m.base_color[3]=0.F;}
    const Assets clear_assets{&clear[0],&clear[1],&clear[2]};
    for(unsigned i=0;i<3;++i)
    {
        auto only=clear_assets;only[i]=bp[i];
        const auto solo=External(only,rest,positions,ramp,{},false,false);
        const Pixel expected=i==1?Pixel{128,64,0,255}:Pixel{64,128,0,255};
        unsigned count=0;for(std::size_t k=0;k<solo.size();++k)if(solo[k]==expected)
        {++count;Need(rank[k]==expected,"independent analytic owner rank color");}
        Need(count>=16,"positive actual owner rank overlap");
    }
    std::array<Image,3> moved_oracle;
    std::array<Poses,3> moved_poses;
    for(unsigned i=0;i<3;++i)
    {
        moved_poses[i]=rest;for(auto& m:moved_poses[i][i])m[12]+=.06F;
        moved_oracle[i]=External(bp,moved_poses[i],positions,ramp);
        auto solo=clear_assets;solo[i]=bp[i];
        const auto solo_before=External(solo,rest,positions,ramp),solo_after=External(solo,moved_poses[i],positions,ramp);
        unsigned changed=0;
        for(std::size_t k=0;k<baseline.size();++k)
        {
            if(solo_before[k]!=solo_after[k])
            {
                ++changed;Need(baseline[k]==solo_before[k]&&moved_oracle[i][k]==solo_after[k],"independent baked owner pose support exact");
            }
            else Need(baseline[k]==moved_oracle[i][k],"all unrelated world/other owners exact");
        }
        Need(changed>=16,"independent baked pose positive");
    }
    const auto off_oracle=External(bp,rest,positions,ramp,{},true,true);
    std::array<Image,3> reveal_oracle;
    for(unsigned i=0;i<3;++i){std::array<bool,3> r{};r[i]=true;reveal_oracle[i]=External(bp,rest,positions,ramp,r);Marker(off_oracle,reveal_oracle[i],i);}
    const auto initial=bgfx::frame();
    SceneRenderer renderer;
    Need(renderer.InitializeOwnedTrioViewport(Floor(),initial)&&renderer.SetCharacter(*ap[0],positions[0]),"regular owned trio mode initialization");
    Harness h{renderer,initial};
    Need(!renderer.CommittedOwnedTrioViewport(),"initial no accepted front");
    std::array<SceneRenderer::OwnedTrioPeerAsset,2> peers{{{"peer-c",3,ap[2]},{"peer-b",2,ap[1]}}};
    auto duplicate=peers;duplicate[0].id=duplicate[1].id;
    Need(!renderer.BindOwnedTrioPeers(duplicate)&&!renderer.InspectOwnedTrioResources(),"duplicate transaction does not reserve partial slot");
    duplicate=peers;duplicate[0].owner_slot=duplicate[1].owner_slot;
    Need(!renderer.BindOwnedTrioPeers(duplicate)&&!renderer.InspectOwnedTrioResources(),"duplicate slot transaction refused");
    Need(renderer.BindOwnedTrioPeers(peers)&&!renderer.BindOwnedTrioPeers(peers),"fixed two resident peers bound once");
    const auto resources=renderer.InspectOwnedTrioResources();
    Need(bool(resources),"actual fixed owner buffer witness");
    renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(true);
    std::string error;
    const auto submit=[&](const Poses& pose,const Positions& roots,std::array<bool,3> reveal={true,true,true}){
        const auto batch=Batch(pose,roots,reveal);
        Need(renderer.PublishOwnedTrioPresentation(batch,error),"complete owned trio presentation publication");
        auto receipt=renderer.SubmitOwnedTrioViewport(W,H,error);
        if(!receipt){std::cerr<<error<<'\n';throw std::runtime_error("owned trio viewport actual queue failed");}
        Need(receipt->frame==h.frame+1U,"pending receipt exact next caller frame");
        return *receipt;
    };
    const auto current=[&](){auto f=renderer.CommittedOwnedTrioViewport();Need(bool(f),"actual committed prior color");return *f;};
    // Initial actual queued frame is explicitly aborted: no historic image.
    auto aborted=submit(rest,positions);
    Need(!renderer.CommittedOwnedTrioViewport()&&!renderer.AcknowledgeOwnedTrioFrame(h.frame,false)&&
        !renderer.AcknowledgeOwnedTrioFrame(h.frame+2U,false),"no front before acknowledgement; stale/skipped fake tokens rejected");
    Need(h.Copy(aborted.color,false)==baseline&&!renderer.CommittedOwnedTrioViewport(),"initial real queued image abort creates no accepted revision");
    auto first=submit(rest,positions);Need(h.Copy(first.color,true)==baseline,"first actual resident independent baked image exact");
    Need(current().revision==1&&current().color.idx==first.color.idx&&!renderer.SnapshotCharacterPublishedPose(),
        "first caller acknowledgement commits complete trio; legacy single snapshot unavailable");
    auto prior=current();
    auto moved=submit(moved_poses[0],positions);
    Need(moved.color.idx!=prior.color.idx&&current().color.idx==prior.color.idx,"candidate scratch distinct from committed front");
    Need(h.Copy(moved.color,true)==moved_oracle[0],"owner0 actual resident pose exact independently baked oracle");
    const auto target_ids=renderer.InspectOwnedTrioTargets();
    Need(bool(target_ids)&&target_ids->color[0]!=target_ids->color[1]&&target_ids->framebuffer[0]!=target_ids->framebuffer[1],"actual two color targets distinct");
    for(unsigned i=0;i<3;++i)
    {
        Need(target_ids->hard_depth[i]!=bgfx::kInvalidHandle&&target_ids->hard_depth[i]!=target_ids->color[0]&&target_ids->hard_depth[i]!=target_ids->color[1],"actual independent hard map handle");
        for(unsigned j=0;j<i;++j)Need(target_ids->hard_depth[i]!=target_ids->hard_depth[j]&&target_ids->hard_framebuffer[i]!=target_ids->hard_framebuffer[j],"distinct owner hard map framebuffer");
    }
    for(unsigned i=1;i<3;++i)
    {
        const auto before=renderer.InspectOwnedTrioResources();
        auto q=submit(moved_poses[i],positions);const auto after=renderer.InspectOwnedTrioResources();
        Need(before&&after,"resident pose revision witness");SameResources(*resources,*after);
        Need(after->at(i).pose_revision>before->at(i).pose_revision,"selected pose revision advances");
        Need(h.Copy(q.color,true)==moved_oracle[i],"each resident owner actual changed pose exact independent reference");
    }
    const auto restore=submit(rest,positions);
    Need(h.Copy(restore.color,true)==baseline,"persistent actual A/B/A restored exact");
    const auto stable=renderer.InspectOwnedTrioTargets();
    Need(stable&&stable->color==target_ids->color&&stable->framebuffer==target_ids->framebuffer&&
        stable->hard_depth==target_ids->hard_depth&&stable->hard_framebuffer==target_ids->hard_framebuffer,"actual persistent target identities stable across frames");
    prior=current();
    // Last actor's early invalid pose must not accidentally reuse its old valid GPU pose.
    auto invalid=Batch(moved_poses[0],positions);invalid[2].pose={};
    Need(!renderer.PublishOwnedTrioPresentation(invalid,error)&&renderer.OwnedTrioFrameFailed()&&
        !renderer.SubmitOwnedTrioViewport(W,H,error),"late invalid pose rejects complete batch");
    Need(!renderer.SnapshotCharacterPublishedPose()&&h.Copy(prior.color,true)==baseline&&
        current().revision==prior.revision&&current().color.idx==prior.color.idx,"preparation failure preserves prior pixels/revision; no legacy staged pose leak");
    // Late finite but singular actual pose may fail during mutable GPU skin
    // update, or the strict camera basis planner. Neither can publish a mix.
    auto singular=moved_poses[0];for(auto& m:singular[2]){m[0]=m[1]=m[2]=0.F;}
    const auto singular_batch=Batch(singular,positions);
    if(renderer.PublishOwnedTrioPresentation(singular_batch,error))
        Need(!renderer.SubmitOwnedTrioViewport(W,H,error),"strict singular pose camera geometry refused");
    Need(renderer.OwnedTrioFrameFailed()&&!renderer.SnapshotCharacterPublishedPose()&&
        h.Copy(prior.color,true)==baseline&&current().revision==prior.revision,"actual later failed skin/geometry batch preserves front without leaking staged primary");
    // Actual queued scratch, then an invalid competing route: first consumer
    // stays live through caller frame, but poisoned frame is not adopted.
    auto rejected=submit(moved_poses[1],positions);
    SceneViewportTarget legacy;std::array<SceneViewportTarget,2> stereo;
    Need(!renderer.SubmitOwnedTrioViewport(W,H,error)&&!bgfx::isValid(renderer.SubmitViewport(legacy,W,H))&&
        !renderer.SubmitStereoInspectionPair(stereo,camera,W,H)&&renderer.OwnedTrioFrameFailed(),"competing routes refuse and poison queued frame");
    Need(!renderer.SnapshotCharacterPublishedPose()&&h.Copy(rejected.color,true)==moved_oracle[1]&&
        current().revision==prior.revision,"queued scratch remains live but no poisoned adoption or legacy staged pose");
    Need(h.Copy(prior.color,false)==baseline,"previous committed front still exact after actual aborted queue");
    auto voluntary=submit(moved_poses[2],positions);
    Need(h.Copy(voluntary.color,false)==moved_oracle[2]&&current().revision==prior.revision,"explicit actual queued abort retains front");
    // Actual scratch/hard attachment resize while prior committed front
    // remains old-sized; aborted resized producer may not replace it.
    const auto resize_batch=Batch(rest,positions);
    Need(renderer.PublishOwnedTrioPresentation(resize_batch,error),"complete resize batch");
    auto resized=renderer.SubmitOwnedTrioViewport(W/2,H/2,error);
    Need(resized&&resized->width==W/2&&resized->height==H/2&&resized->color.idx!=prior.color.idx&&
        current().width==W&&current().height==H&&current().color.idx==prior.color.idx,"resized scratch distinct and prior dimensions/handle retained");
    h.Advance(false);
    Need(h.Copy(prior.color,false)==baseline&&current().revision==prior.revision,"actual resized and aborted scratch preserves previous full-size image");
    renderer.SetViewportSamples(4);
    auto batch=Batch(rest,positions);Need(renderer.PublishOwnedTrioPresentation(batch,error)&&
        !renderer.SubmitOwnedTrioViewport(W,H,error),"unsupported 4x fails before draw");
    Need(h.Copy(prior.color,true)==baseline&&current().revision==prior.revision,"unsupported route preserves prior front");
    renderer.SetViewportSamples(1);
    NativeSceneShadowStyle caster;caster.actor_cast=true;
    Need(!renderer.SetSceneShadowStyle(caster)&&renderer.OwnedTrioFrameFailed(),"explicit unsupported actor caster rejected");
    Need(h.Copy(prior.color,true)==baseline&&current().revision==prior.revision,"caster rejection preserves front");
    renderer.SetCharacterCameraMorphEnabled(false);
    Need(renderer.PublishOwnedTrioPresentation(batch,error)&&!renderer.SubmitOwnedTrioViewport(W,H,error),"active authored morph cannot be silently disabled");
    Need(h.Copy(prior.color,true)==baseline&&current().revision==prior.revision,"disabled morph rejection preserves front");
    renderer.SetCharacterCameraMorphEnabled(true);
    // Real pinned bgfx handle/resource exhaustion, no artificial capacity override.
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float).add(bgfx::Attrib::Normal,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord1,1,bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord2,1,bgfx::AttribType::Float).end();
    {
        struct Handles {std::vector<bgfx::VertexBufferHandle> all;~Handles(){for(auto h:all)bgfx::destroy(h);}} occupied;
        std::array<float,10> point{};const auto cap=bgfx::getCaps()->limits.maxVertexBuffers;
        Need(cap>0&&cap<=8192,"bounded actual backend handle capacity");occupied.all.reserve(cap);
        for(std::uint32_t i=0;i<cap;++i){const auto v=bgfx::createVertexBuffer(bgfx::copy(point.data(),sizeof(point)),layout);
            if(!bgfx::isValid(v))break;occupied.all.push_back(v);}
        Need(!occupied.all.empty(),"actual occupied vertex handles");
        std::uint32_t lo=0,hi=(1U<<30)/layout.getStride();
        while(lo<hi){const auto mid=lo+(hi-lo+1)/2;if(bgfx::getAvailTransientVertexBuffer(mid,layout)==mid)lo=mid;else hi=mid-1;}
        Need(lo<=262144,"bounded backend current chunk");
        if(lo){bgfx::TransientVertexBuffer drain{};bgfx::allocTransientVertexBuffer(&drain,lo,layout);}
        Need(bgfx::getAvailTransientVertexBuffer(1,layout)==0,"actual zero transient backend capacity");
        Need(renderer.PublishOwnedTrioPresentation(batch,error)&&!renderer.SubmitOwnedTrioViewport(W,H,error)&&
            error.find("transient budget")!=std::string::npos,"resident aggregate transient refusal before draw");
        std::cout<<"Owned trio actual exhausted "<<occupied.all.size()<<" handles, remaining chunk consumed "<<lo<<'\n';
    }
    Need(h.Copy(prior.color,true)==baseline&&current().revision==prior.revision,"actual transient exhaustion preserves committed front");
    Need(h.Copy(submit(rest,positions).color,true)==baseline,"actual transient recovery exact resident image");
    // Rank and Reveal are actual per-owner pixels from independent CPU baked references.
    renderer.SetAnimeEnabled(false);renderer.SetOutlineEnabled(false);
    Need(h.Copy(submit(rest,positions,{}).color,true)==rank,"actual signed same-group opposite rank across resident owners");
    renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(true);
    Need(h.Copy(submit(rest,positions,{}).color,true)==off_oracle,"actual no-reveal resident baseline");
    for(unsigned i=0;i<3;++i){std::array<bool,3> r{};r[i]=true;
        const auto result=h.Copy(submit(rest,positions,r).color,true);Need(result==reveal_oracle[i],"actual independent owner reveal resident raster");Marker(off_oracle,result,i);}
    // Account for actual authored x offsets so interleaving matches the
    // previously proven neutral geometry depth interval.
    renderer.SetOutlineEnabled(false);
    Positions interleaved{{{-shifts[0],0,0},{-shifts[1],0,-.04F},{-1.35F-shifts[2],0,-.30F}}};
    const auto hidden=h.Copy(submit(rest,interleaved,{}).color,true);
    Need(h.Copy(submit(rest,interleaved,{true,false,false}).color,true)==hidden,"resident owner hard depth includes foreign bangs");
    interleaved[1][0]+=1.35F;
    const auto apart=h.Copy(submit(rest,interleaved,{}).color,true);
    Marker(apart,h.Copy(submit(rest,interleaved,{true,false,false}).color,true),0);
    Need(renderer.SetDoorPose(DoorPose{{0,1.1F,-.01F},0.F}),"resident actual Door pose");
    const auto door_off=h.Copy(submit(rest,interleaved,{}).color,true);
    Need(h.Copy(submit(rest,interleaved,{true,false,false}).color,true)==door_off,"resident Door hard depth blocks reveal");
    renderer.TrimDoorPoses(0);renderer.SetOutlineEnabled(true);
    Need(h.Copy(submit(rest,positions).color,true)==baseline,"resident full restored exact final");
    const auto final=renderer.InspectOwnedTrioResources();Need(bool(final),"final actual resource witness");SameResources(*resources,*final);
    std::cout<<"Owned trio persistent frames, exact baked/owner controls, target identities, rejected/aborted front preservation PASS; accepted revision "<<current().revision<<'\n';
}
void VerifyWorld(const std::array<NativeProject,6>& p)
{
    // Both peer instances deliberately reference exactly the same immutable
    // verified GLB. They must still own independent actual GPU resources.
    const Assets a{p[0].character.get(),p[3].character.get(),p[3].character.get()};
    const auto& ramp=*p[0].anime_ramp;const auto poses=Rest(a);
    const Positions roots{{{0,0,0},{1.35F,0,-.04F},{-1.35F,0,-.30F}}};
    const auto run=[&](bool wall){
        const auto init=bgfx::frame();SceneRenderer renderer;
        Need(renderer.InitializeOwnedTrioViewport(Floor(wall),init)&&renderer.SetCharacter(*a[0],roots[0]),"new resident world lease after prior teardown");
        Harness h{renderer,init};
        const std::array<SceneRenderer::OwnedTrioPeerAsset,2> peers{{{"peer-b",2,a[1]},{"peer-c",3,a[2]}}};
        Need(renderer.BindOwnedTrioPeers(peers),"actual shared-source independent residents");
        const auto resources=renderer.InspectOwnedTrioResources();Need(bool(resources),"same-asset instance witness");
        SameResources(*resources,*resources);
        renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);
        const auto capture=[&](std::array<bool,3> reveal){
            std::string error;Need(renderer.PublishOwnedTrioPresentation(Batch(poses,roots,reveal),error),"world complete actor batch");
            auto receipt=renderer.SubmitOwnedTrioViewport(W,H,error);Need(bool(receipt),"world actual resident raster");
            return h.Copy(receipt->color,true);
        };
        std::array<Image,2> result{capture({}),capture({true,false,false})};
        return result;
    };
    const auto open=run(false),wall=run(true);
    Marker(open[0],open[1],0);
    Need(Changes(open[0],wall[0])>=100&&wall[0]==wall[1],"same resident assets, poses and roots: actual world wall blocks previously positive reveal");
}

}
int main(int argc,char** argv)
{
    if(argc!=7)return 1;
    std::array<NativeProject,6> projects;std::string error;
    for(unsigned i=0;i<projects.size();++i){auto p=LoadNativeProject(argv[i+1],error);
        if(!p){std::cerr<<error<<'\n';return 2;}projects[i]=std::move(*p);}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 3;
    bool ok=false;try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");Verify(projects);VerifyWorld(projects);ok=true;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::shutdown();return ok?0:4;
}
