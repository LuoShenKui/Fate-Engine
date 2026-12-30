// Original source hair band and existing eligible compatibility eye overlay:
// actual renderer A/B/A technical diagnostic, never writes signed assets.
#include "native_project.h"
#include "scene_renderer.h"
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>
#include <vector>

namespace
{
using Pixel=std::array<std::uint8_t,4>;
using Image=std::vector<Pixel>;
constexpr std::uint16_t w=320,h=320;
constexpr std::string_view f02_glb="2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2";
constexpr std::string_view f02_material="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f";
constexpr std::string_view guide_sha="497701426495d9e5348983c096e1efc1c7c19450d6c9eff34afde00f66fcd422";
constexpr std::string_view compat_asset="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5";
constexpr std::string_view compat_material="8f24d40cc5468ff4bb3e1c82a923f31b61ea7b3527a3b8850413840d6a2f8052";
struct CaptureSet {Image off,on,restored,outline_off;};

Image Capture(SceneRenderer& renderer,SceneViewportTarget& target)
{
    const auto color=renderer.SubmitViewport(target,w,h);
    if(!bgfx::isValid(color))return {};
    auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    if(!bgfx::isValid(read))return {};
    bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});bgfx::frame();
    Image pixels(std::size_t(w)*h);
    auto ready=bgfx::read({.handle=read},pixels.data());
    if(ready!=UINT32_MAX)while(bgfx::frame()<ready){}
    bgfx::destroy(read);bgfx::resetView(SceneRenderer::viewport_view+1);
    return ready==UINT32_MAX?Image{}:std::move(pixels);
}

bool Prepare(SceneRenderer& renderer,const NativeProject& p,const SkinnedCharacter& asset)
{
    if(!renderer.Initialize(p.geometry,false)||!renderer.SetCharacter(asset,p.character_position)||
        !renderer.SetCharacterPoseExpression(asset.bind_world,{}))return false;
    if(const auto* style=p.SelectedFidelity())renderer.ApplyFidelity(*style);
    else if(p.anime_ramp){renderer.SetAnimeProfile(&*p.anime_ramp);if(!renderer.SetAnimeEnabled(true))return false;}
    else return false;
    renderer.SetViewportSamples(1);
    renderer.SetOutlineEnabled(true);
    std::size_t door=0;
    for(const auto& brick:p.bricks)
        if(brick.id=="fate.door.basic"&&!renderer.SetDoorPose(PoseFromDoorHinge(brick.position,false),door++))return false;
    return true;
}

std::vector<CaptureSet> RenderStages(const NativeProject& p,const SkinnedCharacter& a,
    const std::vector<CameraPlacement>& cameras,bool eye,bool all)
{
    SceneRenderer renderer;SceneViewportTarget target;
    if(!Prepare(renderer,p,a))return {};
    const auto feature=[&](bool value){if(eye)renderer.SetCharacterEyeDetailEnabled(value);else renderer.SetCharacterHairDetailEnabled(value);};
    std::vector<CaptureSet> sets;
    for(const auto& camera:cameras)
    {
        renderer.SetCamera(camera);feature(false);
        CaptureSet s;s.off=Capture(renderer,target);if(s.off.empty())return {};
        if(all)
        {
            const auto shadows=std::array{renderer.StaticShadowBuildCount(),renderer.ActorShadowBuildCount()};
            feature(true);s.on=Capture(renderer,target);feature(false);s.restored=Capture(renderer,target);
            if(s.on.size()!=s.off.size()||s.restored!=s.off||
                shadows!=std::array{renderer.StaticShadowBuildCount(),renderer.ActorShadowBuildCount()})return {};
            if(!renderer.OutlineEnabled())return {};
            renderer.SetActorOutlineReviewEnabled(false);s.outline_off=Capture(renderer,target);
            renderer.SetActorOutlineReviewEnabled(true);
            if(s.outline_off.size()!=s.off.size()||Capture(renderer,target)!=s.off)return {};
        }
        sets.push_back(std::move(s));
    }
    bgfx::resetView(SceneRenderer::viewport_view);
    return sets;
}

bool VerifyLocal(const NativeProject& p,const SkinnedCharacter& source,const SkinnedCharacter& edited,
    std::size_t target,const std::vector<CameraPlacement>& cameras,bool eye)
{
    auto black=source,white=source;
    auto& m0=black.materials.at(target);auto& m1=white.materials.at(target);
    // Independent actual visible material support: preserve alpha/mode and
    // geometry. Hair is opaque, so remove only its base texture in the mask
    // control; Eye is an actual blended texture, keep its exact source alpha.
    if(!eye){m0.base_texture.reset();m1.base_texture.reset();}
    for(unsigned i=0;i<3;++i){m0.base_color[i]=0.F;m1.base_color[i]=1.F;}
    m0.eye_catchlight=m1.eye_catchlight=0.F;
    m0.authored_base_rgb.reset();m1.authored_base_rgb.reset();
    const auto original=RenderStages(p,source,cameras,eye,false);
    const auto control_black=RenderStages(p,black,cameras,eye,false);
    const auto control_white=RenderStages(p,white,cameras,eye,false);
    const auto active=RenderStages(p,edited,cameras,eye,true);
    if(original.size()!=cameras.size()||control_black.size()!=cameras.size()||
        control_white.size()!=cameras.size()||active.size()!=cameras.size())return false;
    std::size_t total_rgb=0,total_alpha=0,total_outside=0,total_outline=0;
    for(std::size_t j=0;j<cameras.size();++j)
    {
        const auto& a=active[j];const auto& b=control_black[j].off;const auto& c=control_white[j].off;
        if(a.off!=original[j].off||a.off.size()!=b.size()||a.off.size()!=c.size())return false;
        std::size_t rgb=0,alpha=0,outside=0,outline=0,support=0;
        unsigned min_x=w,min_y=h,max_x=0,max_y=0;
        for(std::size_t k=0;k<a.off.size();++k)
        {
            const bool inside=b[k]!=c[k];
            support+=inside;
            const bool color= !std::equal(a.off[k].begin(),a.off[k].begin()+3,a.on[k].begin());
            const bool opacity=a.off[k][3]!=a.on[k][3];
            rgb+=color;alpha+=opacity;
            if(!color&&!opacity)continue;
            outside+=!inside;
            outline+=a.off[k]!=a.outline_off[k];
            min_x=std::min(min_x,unsigned(k%w));max_x=std::max(max_x,unsigned(k%w));
            const unsigned row=unsigned(k/w);const unsigned y=bgfx::getCaps()->originBottomLeft?h-1-row:row;
            min_y=std::min(min_y,y);max_y=std::max(max_y,y);
        }
        std::cout<<(eye?"EligibleEyeOverlay":"OriginalF02HairBand")<<",view="<<j
            <<",actual_visible_slot_support="<<support<<",rgb="<<rgb<<",final_alpha="<<alpha
            <<",outside="<<outside<<",outline_overlap="<<outline<<",bounds="<<min_x<<','<<min_y<<','<<max_x<<','<<max_y
            <<",source_disabled_exact=1,restored_exact=1\n";
        if(!support)return false;
        total_rgb+=rgb;total_alpha+=alpha;total_outside+=outside;total_outline+=outline;
    }
    // Eye overlay intentionally changes its own alpha at shader source; report
    // actual framebuffer alpha rather than falsely declare it color-only.
    return total_rgb>0&&!total_outside&&!total_outline&&(eye||total_alpha==0);
}

std::optional<std::size_t> Slot(const SkinnedCharacter& a,std::string_view name)
{
    const auto found=std::ranges::find(a.materials,name,&CharacterMaterial::name);
    if(found==a.materials.end()||std::ranges::count(a.materials,name,&CharacterMaterial::name)!=1)return {};
    return std::size_t(found-a.materials.begin());
}

bool Hair(const NativeProject& p,const char* map)
{
    if(!p.character||p.character_runtime_sha256!=f02_glb||p.character_material_sha256!=f02_material||
        !p.SelectedFidelity()||!p.SelectedFidelity()->hair||!p.additional_actors.empty())return false;
    const auto& base=*p.character;const auto slot=Slot(base,"Fate_Hair_Base");
    const auto eye=Slot(base,"Fate_Eye_Surface");
    if(!slot||!eye)return false;
    const auto& m=base.materials[*slot];const auto& e=base.materials[*eye];
    // Explicitly refuse the original opaque eye as a catchlight owner.
    if(e.alpha!=CharacterMaterial::Alpha::Opaque||e.eye_catchlight!=0.F||
        m.semantic!="Hair"||m.alpha!=CharacterMaterial::Alpha::Opaque||!m.base_texture||m.hair_image||
        m.hair_band!=std::array<float,4>{})return false;
    std::size_t owners=0;
    for(const auto& primitive:base.primitives)if(primitive.material==*slot)
    {
        if(primitive.node>=base.node_names.size()||
            (base.node_names[primitive.node]!="Fate_Hair_BackSideShell_Study"&&
             base.node_names[primitive.node]!="Fate_Hair_AsymmetricFringe_Study")||
            primitive.vertex_stream>=base.vertex_streams.size()||
            !std::ranges::all_of(base.vertex_streams[primitive.vertex_stream],[](const auto& v){return bool(v.uv0);}))
            return false;
        ++owners;
    }
    if(owners!=2)return false;
    std::ifstream input(map,std::ios::binary);
    if(!input)return false;
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
    if(input.bad()||picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=guide_sha)return false;
    auto candidate=base;auto& hmat=candidate.materials[*slot];
    if(std::ranges::any_of(candidate.images,[](const auto& i){return i.name=="Fate_F02_Unsigned_Technical_Hair_Guide";}))return false;
    hmat.hair_image=static_cast<std::uint32_t>(candidate.images.size());
    candidate.images.push_back({"Fate_F02_Unsigned_Technical_Hair_Guide","image/png",std::move(bytes)});
    hmat.hair_band={.69F,.16F,.04F,.55F};hmat.hair_view_response=0.F;
    hmat.hair_highlight_tint={.24F,.16F,.12F};hmat.hair_mask_mips=false;
    const auto p0=p.character_position;
    const float front=base.faces_negative_z?-1.F:1.F;
    const auto target=std::array{p0[0],p0[1]+1.53F,p0[2]};
    const std::vector<CameraPlacement> cameras{
        {{target[0],target[1]+.018F,target[2]+front*.55F},target,true},
        {{target[0]+.3889087F,target[1]+.018F,target[2]+front*.3889087F},target,true},
        {{target[0],target[1]+.018F,target[2]-front*.55F},target,true}};
    std::cout<<"Original F02 Eye remains opaque/unavailable; only exact reviewed technical UV guide on HairBase copy.\n";
    return VerifyLocal(p,base,candidate,*slot,cameras,false);
}

bool Eye(const NativeProject& p)
{
    if(!p.character||p.character_runtime_sha256!=compat_asset||p.character_material_sha256!=compat_material||
        !p.anime_ramp||!p.additional_actors.empty())return false;
    const auto& base=*p.character;const auto slot=Slot(base,"F00_000_00_EyeHighlight_00_EYE");
    if(!slot)return false;
    const auto& m=base.materials[*slot];
    if(m.semantic!="Eye"||m.alpha!=CharacterMaterial::Alpha::Blend||!m.base_texture||
        std::abs(m.eye_catchlight-.85F)>1e-6F)return false;
    if(!std::ranges::all_of(base.materials,[&](const auto& q){return &q==&m||q.eye_catchlight==0.F;}))return false;
    const auto p0=p.character_position;const float front=base.faces_negative_z?-1.F:1.F;
    const auto target=std::array{p0[0],p0[1]+1.39F,p0[2]};
    const std::vector<CameraPlacement> cameras{
        {{p0[0]-.12F,p0[1]+1.48F,p0[2]+front*.72F},target,true},
        {{p0[0]+.12F,p0[1]+1.48F,p0[2]+front*.72F},target,true}};
    return VerifyLocal(p,base,base,*slot,cameras,true);
}
}

int main(int argc,char** argv)
{
    if(argc!=4)return 2;
    std::string error;
    const auto hair=LoadNativeProject(argv[1],error);if(!hair){std::cerr<<error<<'\n';return 1;}
    const auto eye=LoadNativeProject(argv[3],error);if(!eye){std::cerr<<error<<'\n';return 1;}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 1;
    const bool ok=bgfx::getRendererType()==init.type&&Hair(*hair,argv[2])&&Eye(*eye);
    bgfx::shutdown();return ok?0:1;
}
