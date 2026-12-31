// Independent actual linear-raster alpha order proof using signed synthetic
// profiles and original CharacterGpu. No human assets or shader replacements.
#include "native_project.h"
#include "character_gpu.h"
#include "scene_viewport_target.h"
#include "scene_renderer.h"
#include <bx/math.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <optional>
#include <vector>

namespace
{
using Pixel=std::array<std::uint8_t,4>;
using Image=std::vector<Pixel>;
constexpr std::uint16_t Size=128;
constexpr Pixel black{0,0,0,255},red{128,0,0,255},green{0,128,0,255};
constexpr Pixel rg{64,128,0,255},gr{128,64,0,255};
struct TestRaster
{
    SceneViewportTarget target;
    bgfx::TextureHandle read=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle color=BGFX_INVALID_HANDLE,ramp=BGFX_INVALID_HANDLE,light=BGFX_INVALID_HANDLE;
    bool Init()
    {
        if(!target.Resize(Size,Size,false,1))return false;
        read=bgfx::createTexture2D(Size,Size,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        color=bgfx::createUniform("u_geometryColor",bgfx::UniformType::Vec4);
        ramp=bgfx::createUniform("u_rampOptions",bgfx::UniformType::Vec4);
        light=bgfx::createUniform("u_rampLight",bgfx::UniformType::Vec4);
        return bgfx::isValid(read)&&bgfx::isValid(color)&&bgfx::isValid(ramp)&&bgfx::isValid(light);
    }
    ~TestRaster()
    {
        bgfx::resetView(0);bgfx::resetView(1);
        if(bgfx::isValid(read))bgfx::destroy(read);
        for(auto u:{color,ramp,light})if(bgfx::isValid(u))bgfx::destroy(u);
    }
    Image Capture(CharacterGpu& actor,int angle)
    {
        const float yaw=static_cast<float>(angle)*std::numbers::pi_v<float>/180.F;
        const std::array<float,3> eye{2.F*std::sin(yaw),1.49F,2.F*std::cos(yaw)};
        const std::array<float,3> forward{-std::sin(yaw),0.F,-std::cos(yaw)};
        constexpr std::array<float,3> position{};
        float view[16],projection[16];
        bx::mtxLookAt(view,{eye[0],eye[1],eye[2]},{0.F,1.49F,0.F});
        bx::mtxOrtho(projection,-.8F,.8F,-.8F,.8F,.1F,4.F,0.F,bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewFrameBuffer(0,target.Framebuffer());
        bgfx::setViewRect(0,0,0,Size,Size);
        bgfx::setViewClear(0,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH,0x000000ff,1.F,0);
        bgfx::setViewMode(0,bgfx::ViewMode::Sequential);bgfx::setViewTransform(0,view,projection);bgfx::touch(0);
        const auto bind=[&](const float* rgba,const char*,const char*) {
            constexpr float options[]{0,0,0,0},key[]{0,0,1,0};
            bgfx::setUniform(color,rgba);bgfx::setUniform(ramp,options);bgfx::setUniform(light,key);
        };
        // Rank must be asset semantics in ordinary shaded Color even with
        // illustration effects off. Actual source-over/LESS remains unchanged.
        if(!actor.CanOrderEyeOverlays(position,0,eye,forward,nullptr)||
           !actor.Submit(0,position,0,eye,forward,false,false,false,false,false,bind)||
           !actor.Submit(0,position,0,eye,forward,true,false,false,false,false,bind))
            return {};
        bgfx::blit(1,{.handle=read},{.handle=target.Color()});bgfx::frame();
        Image pixels(std::size_t(Size)*Size);
        const auto ready=bgfx::read({.handle=read},pixels.data());
        if(ready==UINT32_MAX)return {};
        while(bgfx::frame()<ready){}
        return pixels;
    }
};
bool VerifyStickyRoute(const NativeProject& project)
{
    if(!project.character)return false;
    SceneRenderer renderer;SceneViewportTarget target;
    if(!renderer.Initialize(project.geometry,false)||!renderer.SetCharacter(*project.character,project.character_position)||
       !renderer.SetCharacterPoseExpression(project.character->bind_world,{}))return false;
    renderer.SetViewportSamples(1);
    renderer.ResetEyeOverlaySubmissionFailure();
    const auto p=project.character_position;
    const std::array<float,3> center{p[0],p[1]+1.49F,p[2]};
    const std::array<float,3> eye{center[0],center[1],center[2]+2.F};
    // A zero look direction fails actual grouped Color preflight before
    // constructing the invalid view matrix. Same-frame valid camera must
    // NOT turn this into a successful fallback.
    renderer.SetCamera({eye,eye,true});
    if(bgfx::isValid(renderer.SubmitViewport(target,Size,Size))||!renderer.EyeOverlaySubmissionFailed())return false;
    renderer.SetCamera({eye,center,true});
    if(bgfx::isValid(renderer.SubmitViewport(target,Size,Size))||!renderer.EyeOverlaySubmissionFailed())return false;
    renderer.EndFrame(bgfx::frame());
    if(!renderer.EyeOverlaySubmissionFailed())return false;
    renderer.ResetEyeOverlaySubmissionFailure();
    const auto good=renderer.SubmitViewport(target,Size,Size);
    const bool ok=bgfx::isValid(good)&&!renderer.EyeOverlaySubmissionFailed();
    renderer.EndFrame(bgfx::frame());
    std::cout<<"Actual eye overlay failure latch: invalid probe then same-frame valid blocked, new frame recovery="<<ok<<'\n';
    return ok;
}

bool Verify(const NativeProject& old,const NativeProject& first,const NativeProject& second)
{
    if(!old.character||!first.character||!second.character||
       old.character_runtime_sha256!=first.character_runtime_sha256||
       old.character_runtime_sha256!=second.character_runtime_sha256||
       old.character_material_sha256==first.character_material_sha256||
       first.character_material_sha256==second.character_material_sha256)return false;
    const auto& ordinary=*old.character;
    auto base=ordinary,red_only=ordinary,green_only=ordinary;
    const auto zero=[](SkinnedCharacter& asset,std::string_view name) {
        const auto i=std::ranges::find(asset.materials,name,&CharacterMaterial::name);
        if(i==asset.materials.end())return false;
        i->base_color[3]=0.F;return true;
    };
    if(!zero(base,"Overlay.Red")||!zero(base,"Overlay.Green")||
       !zero(red_only,"Overlay.Green")||!zero(green_only,"Overlay.Red"))return false;
    TestRaster raster;
    if(!raster.Init())return false;
    CharacterGpu legacy,ordered,reverse,empty,only_r,only_g;
    if(!legacy.Initialize(ordinary)||!ordered.Initialize(*first.character)||!reverse.Initialize(*second.character)||
       !empty.Initialize(base)||!only_r.Initialize(red_only)||!only_g.Initialize(green_only)||
       legacy.HasEyeOverlayStacks()||!ordered.HasEyeOverlayStacks()||!reverse.HasEyeOverlayStacks())return false;
    // Preflight finite invalid camera control without actual draw.
    if(ordered.CanOrderEyeOverlays({},0,{0,1.49F,2},{0,0,0},nullptr))return false;
    unsigned visible=0;
    for(int angle=0;angle<360;angle+=45)
    {
        const auto a=raster.Capture(ordered,angle),b=raster.Capture(reverse,angle),a2=raster.Capture(ordered,angle);
        const auto ordinary_pixels=raster.Capture(legacy,angle),bg=raster.Capture(empty,angle);
        const auto r=raster.Capture(only_r,angle),g=raster.Capture(only_g,angle);
        if(a.empty()||a!=a2||b.size()!=a.size()||ordinary_pixels.size()!=a.size()||
           bg.size()!=a.size()||r.size()!=a.size()||g.size()!=a.size())return false;
        std::size_t interior=0,changed=0,outside=0,bad=0,alpha=0;
        for(std::size_t i=0;i<a.size();++i)
        {
            // Independent actual isolated controls, never infer scope from
            // ordered-versus-reverse changed pixels themselves.
            const bool support_r=r[i]!=bg[i],support_g=g[i]!=bg[i];
            if(a[i]!=b[i])
            {
                ++changed;
                if(!(support_r&&support_g))++outside;
            }
            if(a[i][3]!=b[i][3])++alpha;
            if(bg[i]==black&&r[i]==red&&g[i]==green)
            {
                ++interior;
                if(a[i]!=rg||b[i]!=gr)++bad;
            }
            if(!(support_r&&support_g)&&(a[i]!=ordinary_pixels[i]||b[i]!=ordinary_pixels[i]))++bad;
        }
        // Fixture authored invisible-lobe centroid depth reverses with
        // yaw; legacy must match the correct rank variant at rank-sensitive
        // overlap pixels. Use independent source-space centers, not render diff.
        const float yaw=static_cast<float>(angle)*std::numbers::pi_v<float>/180.F;
        const float dr=(-.25F)*(-std::sin(yaw))+.1675F*(-std::cos(yaw));
        const float dg=.25F*(-std::sin(yaw))-.0575F*(-std::cos(yaw));
        if(dr!=dg)
            for(std::size_t i=0;i<a.size();++i)if(bg[i]==black&&r[i]==red&&g[i]==green&&
                ordinary_pixels[i]!=(dr>dg?rg:gr))++bad;
        const bool front_or_oblique=angle==0||angle==45||angle==315;
        if(front_or_oblique&&interior<16)return false;
        if(angle==180&&changed!=0)return false;
        if(interior)++visible;
        std::cout<<"Eye stack actual yaw="<<angle<<" interior="<<interior<<" changed="<<changed
            <<" outside="<<outside<<" alpha="<<alpha<<" oracle_bad="<<bad<<" restored=1\n";
        if(outside||alpha||bad)return false;
    }
    return visible>=3;
}
}

int main(int argc,char** argv)
{
    if(argc!=4)return 1;
    std::string error;
    auto ordinary=LoadNativeProject(argv[1],error),first=LoadNativeProject(argv[2],error),
         second=LoadNativeProject(argv[3],error);
    if(!ordinary||!first||!second){std::cerr<<error<<'\n';return 2;}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 3;
    const bool ok=bgfx::getRendererType()==init.type&&VerifyStickyRoute(*first)&&Verify(*ordinary,*first,*second);
    bgfx::shutdown();return ok?0:4;
}
