// Actual native SceneRenderer three-actor technical raster source.
// No human model, no separate shaders, no Project/session ownership change.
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
constexpr unsigned W=640,H=360;
constexpr Pixel black{0,0,0,255},r{128,0,0,255},g{0,128,0,255},rg{64,128,0,255},gr{128,64,0,255};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
SceneGeometry Floor(bool wall=false)
{
    SceneGeometry geometry;
    geometry.positions={-8,0,-8,8,0,-8,8,0,8,-8,0,8};
    geometry.triangles={0,2,1,0,3,2};
    if(wall) // Between own bangs z=.18 and reveal line z=.09.
    {
        geometry.positions.insert(geometry.positions.end(),{-4,0,.14F,4,0,.14F,4,3,.14F,-4,3,.14F});
        geometry.triangles.insert(geometry.triangles.end(),{4,5,6,4,6,7});
    }
    return geometry;
}
Image Capture(const Assets& assets,const Positions& positions,const AnimeRampProfile& ramp,
    std::array<bool,3> reveal={},bool anime=false,bool outline=false,bool wall=false,bool door=false,
    bool negative=false,bool reverse_peers=false,int changed_pose=-1)
{
    SceneRenderer renderer;
    CharacterGpu b,c;
    Need(renderer.InitializeTrioDiagnostic(Floor(wall))&&renderer.SetCharacter(*assets[0],positions[0])&&
        renderer.SetCharacterPoseExpression(assets[0]->bind_world,{})&&b.Initialize(*assets[1])&&c.Initialize(*assets[2])&&
        b.Update(assets[1]->bind_world)&&c.Update(assets[2]->bind_world),"three independent initialized posed instances");
    if(changed_pose>=0)
    {
        Need(changed_pose<3,"valid pose test owner");
        auto pose=assets[changed_pose]->bind_world;
        for(auto& matrix:pose)matrix[12]+=.06F;
        Need(changed_pose==0?renderer.SetCharacterPoseExpression(pose,{}):
            changed_pose==1?b.Update(pose):c.Update(pose),"actual isolated changed actor pose published");
    }
    renderer.SetCamera({{0,1.49F,3.6F},{0,1.49F,0},true});
    renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(anime);renderer.SetOutlineEnabled(outline);
        // Door front surface z=.14 lies behind visible owner bangs but in
    // front of the reveal line; stencil alone cannot reject that line.
    if(door)Need(renderer.SetDoorPose(DoorPose{{0,1.1F,-.01F},0.F}),"actual interleaved Door pose");
    std::array<SceneRenderer::TrioActorSubmission,2> peers{{
        {"peer-b",2,&b,positions[1],0.F,reveal[1]},
        {"peer-c",3,&c,positions[2],0.F,reveal[2]}}};
    std::string error;
    if(reverse_peers)std::swap(peers[0],peers[1]);
    auto pixels=renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error);
    if(!pixels){std::cerr<<"Trio positive rejected: "<<error<<'\n';throw std::runtime_error("actual trio raster failed");}
    if(negative)
    {
        SceneRenderer other;
        SceneViewportTarget legacy;
        Need(!other.Initialize(Floor(),false)&&!bgfx::isValid(renderer.SubmitViewport(legacy,W,H)),"exclusive legacy/second renderer refusal");
        renderer.Submit(W,H,true);
        Need(renderer.AdditionalActorSubmissionFailed(),"exclusive legacy window route refusal visible");
        auto bad=peers;bad[1].actor=bad[0].actor;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"duplicate GPU refusal");
        bad=peers;bad[1].owner_slot=bad[0].owner_slot;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"duplicate owner refusal");
        bad=peers;bad[1].id=bad[0].id;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"duplicate ID refusal");
        std::array excess{peers[0],peers[1],peers[1]};
        Need(!renderer.CaptureTrioDiagnostic(excess,W,H,false,error)&&!error.empty(),"four actors refused");
        CharacterGpu unready;bad=peers;bad[1].actor=&unready;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"unpublished pose refused");
        auto morph_asset=*assets[1];
        auto& primitive=morph_asset.primitives.front();
        const auto position_stream=static_cast<std::uint32_t>(morph_asset.morph_delta_streams.size());
        morph_asset.morph_delta_streams.emplace_back(morph_asset.vertex_streams[primitive.vertex_stream].size(),
            std::array<float,3>{.01F,0.F,0.F});
        primitive.morph_targets.push_back({"TrioDiagnosticMorph",0.F,position_stream,{},{}});
        primitive.camera_morphs.push_back({0,0,0.F,0.F,80.F,80.F,1.F,0.F,0.F});
        CharacterGpu authored;
        Need(authored.Initialize(morph_asset)&&authored.Update(morph_asset.bind_world),"real independently initialized authored camera morph control");
        bad=peers;bad[0].actor=&authored;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"authored camera morph refused rather than silently disabled");
        bad=peers;bad[1].position[0]=std::numeric_limits<float>::quiet_NaN();
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"nonfinite root refused");
        bad=peers;bad[1].position[0]=std::numeric_limits<float>::max();
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"finite overflowing root refused");
        bad=peers;bad[1].yaw=std::numeric_limits<float>::max();
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"finite excessive yaw refused");
        auto extreme_pose=assets[1]->bind_world;
        for(auto& m:extreme_pose)m[12]+=512.F;
        Need(b.Update(extreme_pose),"actual huge but finite pose published by legacy GPU");
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"finite out-of-domain pose refused");
        Need(b.Update(assets[1]->bind_world),"restore exact published pose");
        renderer.SetViewportSamples(4);
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"unsupported 4x refused");
        renderer.SetViewportSamples(1);
        NativeSceneShadowStyle shadow;shadow.actor_cast=true;
        Need(renderer.SetSceneShadowStyle(shadow),"actual valid actor cast configuration");
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"explicit actor cast refused");
        Need(renderer.SetSceneShadowStyle(std::nullopt),"clear independent diagnostic negative setting");
        renderer.SetCamera({{0,1.49F,3.6F},{0,1.49F,0},true,StereoEyeFrustum{0,60.F,{0,1.49F,3.6F}}});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"explicit unsupported stereo refused");
        renderer.SetCamera({{0,1,0},{0,1,0},true});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"invalid camera refused");
        const auto huge=std::numeric_limits<float>::max();
        renderer.SetCamera({{huge,1,0},{0,1,0},true});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"finite overflowing camera refused before bx");
        renderer.SetCamera({{huge,1,0},{-huge,1,0},true});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"opposite finite maxima refused before subtraction");
        renderer.SetCamera({{0,1.49F,3.6F},{0,1.49F,0},true});
        Need(renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error)==pixels,"negative controls restore exact actual raster");
    }
    return std::move(*pixels);
}
void ZeroRank(SkinnedCharacter& a,bool red,bool green)
{
    for(auto& m:a.materials)
    {
        m.eye_overlay_stack.reset();
        if((red&&m.name=="Overlay.Red")||(green&&m.name=="Overlay.Green"))m.base_color[3]=0.F;
    }
}
// Analytic marker oracle, not a nonzero-image delta. Signed fixture
// authoring explicitly encodes A=magenta, B=cyan, C=yellow. The original
// reveal shader multiplies albedo per-channel by positive ramp, then blends
// over dark gray own bangs. Missing lane must not increase; both authored
// present lanes must brighten (>8 bytes on this fixed-alpha128 interior).
// Swapping distinct textures cannot satisfy the intended owner's lanes.
void Marker(const Image& off,const Image& on,unsigned owner)
{
    constexpr std::array<unsigned,3> absent{1,0,2};
    unsigned observed=0;
    for(std::size_t i=0;i<off.size();++i)if(off[i]!=on[i])
    {
        ++observed;
        for(unsigned c=0;c<3;++c)
        {
            const int delta=int(on[i][c])-int(off[i][c]);
            Need(c==absent[owner]?delta<=0:delta>8,"intended distinct owner reveal chroma");
        }
        Need(off[i][3]==on[i][3],"reveal alpha unchanged");
    }
    Need(observed>=16,"positive distinct reveal marker support");
}
std::size_t Changes(const Image& a,const Image& b)
{
    Need(a.size()==W*H&&b.size()==a.size(),"actual full raster size");std::size_t n=0;
    for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;
}
bool Verify(const std::array<NativeProject,6>& p)
{
    for(const auto& x:p)Need(x.character&&x.anime_ramp,"verified fixture project");
    for(unsigned i=0;i<3;++i)Need(p[2*i].character_runtime_sha256==p[2*i+1].character_runtime_sha256&&
        p[2*i].character_material_sha256!=p[2*i+1].character_material_sha256,"exact geometry distinct signed ranks");
    Need(p[0].character_runtime_sha256!=p[2].character_runtime_sha256&&p[2].character_runtime_sha256!=p[4].character_runtime_sha256,
        "independent marker textures/assets");
    const auto& ramp=*p[0].anime_ramp;
    const Assets ordered{p[0].character.get(),p[3].character.get(),p[4].character.get()};
    const Assets reversed{p[1].character.get(),p[2].character.get(),p[5].character.get()};
    const Positions separated{{{-1.35F,0,.18F},{0,0,0},{1.35F,0,-.18F}}};
    const auto baseline=Capture(ordered,separated,ramp,{},false,false,false,false,true);
    Need(baseline==Capture(ordered,separated,ramp,{},false,false,false,false,false,true),"stable owner slots independent of peer input order");
    std::array<SkinnedCharacter,3> blank{*ordered[0],*ordered[1],*ordered[2]};
    for(auto& a:blank)ZeroRank(a,true,true);
    const Assets blank_ptr{&blank[0],&blank[1],&blank[2]};
    // Exercise identical camera/root/pose/route negatives with all three
    // unranked materials. The strict gate must not depend on v2 groups.
    const auto backing=Capture(blank_ptr,separated,ramp,{},false,false,false,false,true);
    std::array<SkinnedCharacter,3> clear{*ordered[0],*ordered[1],*ordered[2]};
    for(auto& asset:clear)for(auto& m:asset.materials){
        m.eye_overlay_stack.reset();m.face_layer=FaceLayerRole::None;m.alpha=CharacterMaterial::Alpha::Blend;m.base_color[3]=0.F;
    }
    const Assets clear_ptr{&clear[0],&clear[1],&clear[2]};
    for(unsigned owner=0;owner<3;++owner)
    {
        auto red=*ordered[owner],green=*ordered[owner];ZeroRank(red,false,true);ZeroRank(green,true,false);
        auto control=blank_ptr;control[owner]=&red;const auto only_red=Capture(control,separated,ramp);
        control[owner]=&green;const auto only_green=Capture(control,separated,ramp);
        auto different=ordered;different[owner]=reversed[owner];
        const auto switched=Capture(different,separated,ramp);
        unsigned support=0,changed=0,outside=0,oracle=0,alpha=0;

        for(std::size_t i=0;i<baseline.size();++i)
        {
            const bool overlap=only_red[i]!=backing[i]&&only_green[i]!=backing[i];
            const bool interior=backing[i]==black&&only_red[i]==r&&only_green[i]==g;
            if(interior){++support;oracle+=baseline[i]!=(owner==1?gr:rg)||switched[i]!=(owner==1?rg:gr);}
            if(baseline[i]!=switched[i]){++changed;outside+=!overlap;alpha+=baseline[i][3]!=switched[i][3];}
        }
        std::cout<<"Trio actor "<<owner+1<<" rank interior "<<support<<" changed "<<changed<<" outside "<<outside<<" oracle "<<oracle<<" alpha "<<alpha<<'\n';
        Need(support>=16&&changed>=16&&!outside&&!oracle&&!alpha,"three independent actor-local rank pixel oracles");
        auto solo=clear_ptr;solo[owner]=ordered[owner];
        const auto solo_before=Capture(solo,separated,ramp);
        const auto solo_after=Capture(solo,separated,ramp,{},false,false,false,false,false,false,int(owner));
        const auto motion=Capture(ordered,separated,ramp,{},false,false,false,false,false,false,int(owner));
        unsigned moved=0,foreign=0;
        for(std::size_t i=0;i<baseline.size();++i)
        {
            const bool support=solo_before[i]!=solo_after[i];
            if(support){foreign+=baseline[i]!=solo_before[i]||motion[i]!=solo_after[i];++moved;}
            else foreign+=baseline[i]!=motion[i];
        }
        Need(moved>=16&&!foreign,"only selected actor's actual pose changes exact independent solo support");
    }
    Need(baseline==Capture(ordered,separated,ramp),"exact pose and rank restored");
    const auto off=Capture(ordered,separated,ramp,{},true);
    std::array<Image,3> alone;
    for(unsigned i=0;i<3;++i)
    {
        std::array<bool,3> reveal{};reveal[i]=true;alone[i]=Capture(ordered,separated,ramp,reveal,true);
        Marker(off,alone[i],i);
    }
    const auto all=Capture(ordered,separated,ramp,{true,true,true},true);
    for(std::size_t i=0;i<off.size();++i)
    {
        unsigned active=0;Pixel expected=off[i];
        for(const auto& image:alone)if(image[i]!=off[i]){++active;expected=image[i];}
        Need(active<=1&&all[i]==expected,"no cross-owner reveal overlap, exact disjoint composition");
    }
    // Real independently opaque own blocker cannot be bypassed by owner's
    // tagged-bangs exception. Remove only its hard coverage in a private
    // diagnostic copy (not a new signed asset), demand additional reveal.
    auto no_block=*ordered[0];
    for(auto& m:no_block.materials)if(m.name=="Trio.OwnBlock"){m.alpha=CharacterMaterial::Alpha::Blend;m.base_color[3]=0.F;}
    auto without=ordered;without[0]=&no_block;
    const auto no_block_off=Capture(without,separated,ramp,{},true),no_block_on=Capture(without,separated,ramp,{true,false,false},true);
    unsigned added=0;
    for(std::size_t i=0;i<off.size();++i)added+=off[i]==alone[0][i]&&no_block_off[i]!=no_block_on[i];
    Need(added>=8,"own opaque blocker independently suppresses reveal");
    // Hard-map-specific negative: B's bangs z=.14 are *behind* the visible
    // A bangs z=.18 (A owns the stencil), but ahead of A reveal z=.09.
    // Only A's owner-excluded hard map, including foreign B bangs, can
    // reject this reveal. Moving B aside restores actual A positive pixels.
    const Positions interleaved{{{0,0,0},{0,0,-.04F},{-1.35F,0,-.30F}}};
    const auto inter_off=Capture(ordered,interleaved,ramp,{},true);
    Need(inter_off==Capture(ordered,interleaved,ramp,{true,false,false},true),"foreign bangs inside own-bangs/line depth interval block reveal");
    auto apart=interleaved;apart[1][0]=1.35F;
    Need(Changes(Capture(ordered,apart,ramp,{},true),Capture(ordered,apart,ramp,{true,false,false},true))>=16,
        "foreign bangs moved aside restores positive owner reveal");
    // Stack all three at distinct depths. Rotate actual nearest actor and
    // require its positive reveal, both farther owners exact zero. World
    // and Door in front independently block the now-visible line.
    for(unsigned front=0;front<3;++front)
    {
        Positions stack{};
        for(unsigned i=0;i<3;++i)stack[i]={0.F,0.F,-.20F*float((i+3-front)%3)};
        const auto hidden=Capture(ordered,stack,ramp,{},true);
        std::array<bool,3> reveal{};reveal[front]=true;
        const auto front_on=Capture(ordered,stack,ramp,reveal,true);
        Marker(hidden,front_on,front);
        for(unsigned i=0;i<3;++i)if(i!=front){
            std::array<bool,3> rear{};rear[i]=true;
            Need(hidden==Capture(ordered,stack,ramp,rear,true),"far actor behind other owner bangs exact blocked");
        }
        Need(front_on==Capture(ordered,stack,ramp,{true,true,true},true),"no cross-owner reveal");
        Need(Capture(ordered,stack,ramp,{},true,false,true)==Capture(ordered,stack,ramp,{true,true,true},true,false,true),"world blocks all reveal");
        Need(Capture(ordered,stack,ramp,{},true,false,false,true)==Capture(ordered,stack,ramp,{true,true,true},true,false,false,true),"Door blocks all reveal");
        std::cout<<"Trio nearest owner "<<front+1<<" reveal positive, other bangs/world/Door exact blocked\n";
    }
    // Existing global outline coverage pass remains observable for all three.
    const auto outline=Capture(ordered,separated,ramp,{},true,true);
    const auto world_only=Capture(clear_ptr,separated,ramp,{},true);
    std::array<Image,3> solo_off,solo_on;
    std::array<unsigned,3> outlines{};
    for(unsigned owner=0;owner<3;++owner)
    {
        auto solo=clear_ptr;solo[owner]=ordered[owner];
        solo_off[owner]=Capture(solo,separated,ramp,{},true);
        solo_on[owner]=Capture(solo,separated,ramp,{},true,true);
    }
    for(std::size_t i=0;i<off.size();++i)
    {
        Pixel expected=off[i];unsigned active=0;
        for(unsigned owner=0;owner<3;++owner)if(solo_off[owner][i]!=solo_on[owner][i]){
            ++active;++outlines[owner];expected=solo_on[owner][i];
        }
        Need(active<=1&&outline[i]==expected,"trio outline equals independent per-role supports");
        if(active)Need(off[i]==world_only[i],"outline may not write inside actual visible actor coverage");
    }
    Need(std::ranges::all_of(outlines,[](unsigned n){return n>=8;}),"actual outer outline positive for all three roles");
    Need(off==Capture(ordered,separated,ramp,{},true),"outline/restoration exact");
    const auto schedule=fate::npr::BuildTrioMonoPassOrder(256);
    const auto legacy=fate::npr::BuildNativePassOrder(256,false);
    Need(schedule.valid&&!fate::npr::BuildTrioMonoPassOrder(44).valid&&
        std::equal(legacy.ids.begin(),legacy.ids.begin()+legacy.count,schedule.ids.begin()),"view budget and exact legacy prefix");
    std::array<bool,fate::npr::trio_mono_view_limit> seen{};
    for(unsigned i=0;i<schedule.count;++i){const auto id=schedule.ids[i];Need(id<seen.size()&&!seen[id],"unique complete view order");seen[id]=true;}
    Need(std::ranges::all_of(seen,[](bool v){return v;}),"complete view order permutation");
    return true;
}
}
int main(int argc,char** argv)
{
    if(argc!=7)return 1;
    std::array<NativeProject,6> projects;
    std::string error;
    for(unsigned i=0;i<projects.size();++i){
        auto p=LoadNativeProject(argv[i+1],error);if(!p){std::cerr<<error<<'\n';return 2;}projects[i]=std::move(*p);
    }
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 3;
    bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&Verify(projects);}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::shutdown();return ok?0:4;
}
