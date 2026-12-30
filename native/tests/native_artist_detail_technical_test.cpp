// Original source hair band and existing eligible compatibility eye overlay:
// actual renderer A/B/A technical diagnostic, never writes signed assets.
#include "native_project.h"
#include "scene_renderer.h"
#include <picosha2.h>
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/readerwriter.h>
#include <bx/error.h>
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

// Independent overlay support witness: copy the actual source image's
// alpha byte for byte, replace only RGB with white to avoid the old dark
// texture contrast/8-bit quantization blind spot. Texture/sampler ownership
// is cloned to keep other material users untouched. No coverage dilation,
// alpha remapping, or source/user data writes.
struct PngWriter final:bx::WriterI
{
    std::vector<std::uint8_t> bytes;
    std::int32_t write(const void* data,std::int32_t size,bx::Error*) override
    {
        if(size<0)return 0;
        const auto* first=static_cast<const std::uint8_t*>(data);
        bytes.insert(bytes.end(),first,first+size);return size;
    }
};
bool EyeWhiteAlphaWitness(SkinnedCharacter& candidate,std::size_t target)
{
    auto& material=candidate.materials.at(target);
    if(!material.base_texture||*material.base_texture>=candidate.textures.size()||material.texture_palette)return false;
    auto texture=candidate.textures.at(*material.base_texture);
    if(texture.image>=candidate.images.size())return false;
    const auto& source=candidate.images[texture.image];
    bx::DefaultAllocator allocator;
    auto* raw=bimg::imageParse(&allocator,source.encoded.data(),static_cast<std::uint32_t>(source.encoded.size()),bimg::TextureFormat::RGBA8);
    if(!raw)return false;
    const auto width=raw->m_width,height=raw->m_height;
    if(!width||!height||width>4096||height>4096||raw->m_size!=std::size_t(width)*height*4)
    {bimg::imageFree(raw);return false;}
    const auto* data=static_cast<const std::uint8_t*>(raw->m_data);
    std::vector<std::uint8_t> white(data,data+raw->m_size);
    std::size_t nonzero=0,partial=0,zero=0;
    for(std::size_t i=0;i<white.size();i+=4)
    {
        white[i]=white[i+1]=white[i+2]=255;
        nonzero+=white[i+3]!=0;partial+=white[i+3]!=0&&white[i+3]!=255;zero+=white[i+3]==0;
    }
    bimg::imageFree(raw);
    if(!nonzero||!partial||!zero)return false;
    PngWriter output;bx::Error error;
    const auto written=bimg::imageWritePng(&output,width,height,width*4,white.data(),bimg::TextureFormat::RGBA8,false,&error);
    if(!error.isOk()||written<=0||output.bytes.empty())return false;
    auto* replay=bimg::imageParse(&allocator,output.bytes.data(),static_cast<std::uint32_t>(output.bytes.size()),bimg::TextureFormat::RGBA8);
    if(!replay)return false;
    const auto* roundtrip=static_cast<const std::uint8_t*>(replay->m_data);
    const bool exact=replay->m_width==width&&replay->m_height==height&&replay->m_size==white.size()&&
        std::equal(white.begin(),white.end(),roundtrip);
    bimg::imageFree(replay);
    if(!exact)return false;
    texture.image=static_cast<std::uint32_t>(candidate.images.size());
    candidate.images.push_back({"Fate_Independent_Eye_Alpha_Witness","image/png",std::move(output.bytes)});
    material.base_texture=static_cast<std::uint32_t>(candidate.textures.size());
    candidate.textures.push_back(texture);
    std::cout<<"Eligible Eye alpha witness original nonzero/partial/zero texels="<<nonzero<<'/'<<partial<<'/'<<zero
        <<", exact alpha byte replay and cloned source sampler.\n";
    return true;
}

bool VerifyLocal(const NativeProject& p,const SkinnedCharacter& source,const SkinnedCharacter& edited,
    std::size_t target,const std::vector<CameraPlacement>& cameras,bool eye)
{
    auto white=source;
    if(eye&&!EyeWhiteAlphaWitness(white,target))return false;
    auto black=white;
    std::optional<SkinnedCharacter> absent;
    if(eye)absent=white;
    auto& m0=black.materials.at(target);auto& m1=white.materials.at(target);
    // Independent actual visible material support: preserve alpha/mode and
    // geometry. Hair is opaque, so remove only its base texture in the mask
    // control. Eye uses the exact alpha-preserving white texture above;
    // its independent color extremes include both authored alpha response
    // states and are tested against a zero-opacity overlay control.
    if(!eye){m0.base_texture.reset();m1.base_texture.reset();}
    for(unsigned i=0;i<3;++i){m0.base_color[i]=0.F;m1.base_color[i]=1.F;}
    if(!eye)m0.eye_catchlight=m1.eye_catchlight=0.F;
    m0.authored_base_rgb.reset();m1.authored_base_rgb.reset();
    if(absent){auto& no=absent->materials.at(target);no.base_color[3]=0.F;no.eye_catchlight=0.F;}
    const auto original=RenderStages(p,source,cameras,eye,false);
    const auto control_black=RenderStages(p,black,cameras,eye,eye);
    const auto control_white=RenderStages(p,white,cameras,eye,eye);
    const auto control_absent=absent?RenderStages(p,*absent,cameras,eye,false):std::vector<CaptureSet>{};
    std::vector<CaptureSet> old_black,old_white;
    if(eye)
    {
        // Retain the exact failed first oracle as evidence, not as a gate
        // or a source of mask pixels.
        auto dark=source,light=source;
        for(unsigned i=0;i<3;++i){dark.materials[target].base_color[i]=0.F;light.materials[target].base_color[i]=1.F;}
        for(auto* m:{&dark.materials[target],&light.materials[target]})
        {m->eye_catchlight=0.F;m->authored_base_rgb.reset();}
        old_black=RenderStages(p,dark,cameras,eye,false);
        old_white=RenderStages(p,light,cameras,eye,false);
    }
    const auto active=RenderStages(p,edited,cameras,eye,true);
    if(original.size()!=cameras.size()||control_black.size()!=cameras.size()||
        control_white.size()!=cameras.size()||active.size()!=cameras.size()||
        (eye&&(control_absent.size()!=cameras.size()||old_black.size()!=cameras.size()||old_white.size()!=cameras.size())))return false;
    std::size_t total_rgb=0,total_alpha=0,total_outside=0,total_outline=0;
    for(std::size_t j=0;j<cameras.size();++j)
    {
        const auto& a=active[j];const auto& b=control_black[j].off;const auto& c=control_white[j].off;
        if(a.off!=original[j].off||a.off.size()!=b.size()||a.off.size()!=c.size())return false;
        if(eye&&(control_absent[j].off.size()!=a.off.size()||control_black[j].on.size()!=a.off.size()||
            control_white[j].on.size()!=a.off.size()||
            old_black[j].off.size()!=a.off.size()||old_white[j].off.size()!=a.off.size()))return false;
        std::size_t rgb=0,alpha=0,outside=0,outline=0,support=0,disabled_support=0,alpha_aware_only=0;
        std::size_t old_support=0,old_outside=0,only_alpha_response=0;
        unsigned min_x=w,min_y=h,max_x=0,max_y=0;
        for(std::size_t k=0;k<a.off.size();++k)
        {
            bool inside=b[k]!=c[k];
            disabled_support+=inside;
            bool old_inside=inside,alpha_response_only=false;
            if(eye)
            {
                old_inside=old_black[j].off[k]!=old_white[j].off[k];
                old_support+=old_inside;
                // Compare extreme RGB sentinels against independent zero-
                // opacity overlay, in both original and authored alpha-
                // response states. Every sentinel still uses exact UV,
                // alpha, sampler, scene depth/stencil/lid, and blend order.
                // Never union the feature-under-test's changed pixels.
                const auto& empty=control_absent[j].off[k];
                const bool coverage_disabled=b[k]!=empty||c[k]!=empty;
                const bool coverage=coverage_disabled||control_black[j].on[k]!=empty||control_white[j].on[k]!=empty;
                alpha_response_only=coverage&&!coverage_disabled;
                alpha_aware_only+=coverage&&!inside;inside=coverage;
            }
            support+=inside;
            const bool color= !std::equal(a.off[k].begin(),a.off[k].begin()+3,a.on[k].begin());
            const bool opacity=a.off[k][3]!=a.on[k][3];
            rgb+=color;alpha+=opacity;
            if(!color&&!opacity)continue;
            outside+=!inside;
            if(eye){old_outside+=!old_inside;only_alpha_response+=alpha_response_only;}
            outline+=a.off[k]!=a.outline_off[k];
            min_x=std::min(min_x,unsigned(k%w));max_x=std::max(max_x,unsigned(k%w));
            const unsigned row=unsigned(k/w);const unsigned y=bgfx::getCaps()->originBottomLeft?h-1-row:row;
            min_y=std::min(min_y,y);max_y=std::max(max_y,y);
        }
        std::cout<<(eye?"EligibleEyeOverlay":"OriginalF02HairBand")<<",view="<<j
            <<",actual_visible_slot_support="<<support<<",disabled_rgb_support="<<disabled_support
            <<",alpha_aware_only="<<alpha_aware_only<<",legacy_support="<<old_support<<",legacy_outside="<<old_outside
            <<",changed_only_in_alpha_response_support="<<only_alpha_response<<",rgb="<<rgb<<",final_alpha="<<alpha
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
