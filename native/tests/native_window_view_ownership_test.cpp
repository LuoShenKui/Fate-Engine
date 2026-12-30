// Actual offscreen GPU same-frame test of independently owned runtime
// raster and ordinary viewport routes, using a signed Project fixture.
#include "native_project.h"
#include "scene_renderer.h"
#include "native_npr_pass_schedule.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <vector>

namespace
{
using Pixel=std::array<std::uint8_t,4>;
using Image=std::vector<Pixel>;
constexpr std::uint16_t window_w=160,window_h=120,preview_w=196,preview_h=128;
constexpr bgfx::ViewId read_window=25,read_preview=26;
struct Pending
{
    bgfx::TextureHandle handle=BGFX_INVALID_HANDLE;
    Image image;
    std::uint32_t ready=UINT32_MAX;
    ~Pending(){if(bgfx::isValid(handle))bgfx::destroy(handle);}
    bool Queue(bgfx::TextureHandle source,bgfx::ViewId view,std::uint16_t w,std::uint16_t h)
    {
        if(!bgfx::isValid(source))return false;
        handle=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        if(!bgfx::isValid(handle))return false;
        image.resize(std::size_t(w)*h);
        bgfx::blit(view,{.handle=handle},{.handle=source});
        return true;
    }
    bool Kick(){ready=bgfx::read({.handle=handle},image.data());return ready!=UINT32_MAX;}
};
Image ReadOne(bgfx::TextureHandle color,bgfx::ViewId view,std::uint16_t w,std::uint16_t h)
{
    Pending pending;
    if(!pending.Queue(color,view,w,h))return {};
    bgfx::frame();
    if(!pending.Kick())return {};
    while(bgfx::frame()<pending.ready){}
    bgfx::resetView(view);
    return std::move(pending.image);
}
bool Varied(const Image& image)
{
    if(image.empty())return false;
    const auto first=image.front();
    return std::ranges::count_if(image,[&](const auto& p){return p!=first;})>100;
}

bool Verify(const NativeProject& project)
{
    if(!project.character||!project.SelectedFidelity()||project.SelectedFidelity()->viewport_samples!=1||
        project.additional_actors.size()>1)return false;
    SceneRenderer renderer;
    SceneViewportTarget window,preview,legacy_raster;
    const auto p=project.character_position;
    if(!renderer.Initialize(project.geometry,false)||!renderer.SetCharacter(*project.character,p)||
        !renderer.SetCharacterPoseExpression(project.character->bind_world,{}))return false;
    auto center=p;
    if(!project.additional_actors.empty())
    {
        const auto& peer=project.additional_actors.front();
        if(!peer.binding.character||
            !renderer.SetAdditionalActor(peer.id,*peer.binding.character,peer.binding.character_position,peer.yaw_degrees*.0174532925199433F)||
            !renderer.SetAdditionalActorPoseExpression(peer.id,peer.binding.character->bind_world,{}))return false;
        for(unsigned i=0;i<3;++i)center[i]=(center[i]+peer.binding.character_position[i])*.5F;
    }
    renderer.ApplyFidelity(*project.SelectedFidelity());
    if(!renderer.RuntimeSupersampling())return false;
    const bool layers=renderer.SupportsCharacterFaceLayerPreview();
    const float front=project.character->faces_negative_z?-1.F:1.F;
    const auto target=std::array{center[0],center[1]+.95F,center[2]};
    const CameraPlacement a{{center[0],center[1]+1.48F,center[2]+front*2.8F},target,true};
    const CameraPlacement b{{center[0]+.63F,center[1]+1.65F,center[2]+front*2.45F},target,true};
    renderer.SetCamera(a);
    // Historical isolated producer worked when viewport view3 had only one
    // owner. It is the positive same-camera/material/stencil reference.
    const auto legacy_window=ReadOne(renderer.SubmitViewport(legacy_raster,window_w,window_h,true,nullptr,true),
        read_window,window_w*2,window_h*2);
    const auto separately_window=ReadOne(renderer.SubmitWindowRasterViewport(window,window_w,window_h),
        read_window,window_w*2,window_h*2);
    if(!Varied(legacy_window)||legacy_raster.Width()!=window_w*2||legacy_raster.Height()!=window_h*2||
        legacy_window!=separately_window)
    {std::cerr<<"New dedicated raster differs from legacy isolated 2x viewport producer.\n";return false;}
    renderer.SetCamera(b);
    const auto separately_preview=ReadOne(renderer.SubmitViewport(preview,preview_w,preview_h),
        read_preview,preview_w,preview_h);
    if(!Varied(separately_window)||!Varied(separately_preview)||
        window.Width()!=window_w*2||window.Height()!=window_h*2||
        preview.Width()!=preview_w||preview.Height()!=preview_h)return false;
    std::cout<<"Dedicated window raster exact to legacy isolated 2x renderer control.\n";
    const auto shadow=std::array{renderer.StaticShadowBuildCount(),renderer.ActorShadowBuildCount()};
    for(bool preview_first:{false,true})
    {
        // Actual same graphics frame with two different view transforms,
        // attachment sizes and borrowed framebuffer/texture owners.
        bgfx::TextureHandle window_color=BGFX_INVALID_HANDLE,preview_color=BGFX_INVALID_HANDLE;
        const auto submit_window=[&]{renderer.SetCamera(a);window_color=renderer.SubmitWindowRasterViewport(window,window_w,window_h);};
        const auto submit_preview=[&]{renderer.SetCamera(b);preview_color=renderer.SubmitViewport(preview,preview_w,preview_h);};
        if(preview_first){submit_preview();submit_window();}else{submit_window();submit_preview();}
        if(!bgfx::isValid(window_color)||!bgfx::isValid(preview_color)||window_color.idx==preview_color.idx||
            window.Framebuffer().idx==preview.Framebuffer().idx)return false;
        Pending read_a,read_b;
        if(!read_a.Queue(window_color,read_window,window_w*2,window_h*2)||
            !read_b.Queue(preview_color,read_preview,preview_w,preview_h))return false;
        bgfx::frame();
        if(!read_a.Kick()||!read_b.Kick())return false;
        while(bgfx::frame()<std::max(read_a.ready,read_b.ready)){}
        bgfx::resetView(read_window);bgfx::resetView(read_preview);
        if(read_a.image!=separately_window||read_b.image!=separately_preview||
            shadow!=std::array{renderer.StaticShadowBuildCount(),renderer.ActorShadowBuildCount()})
        {
            std::cerr<<"Native same-frame view owner mismatch: preview_first="<<preview_first
                <<", window_exact="<<(read_a.image==separately_window)
                <<", preview_exact="<<(read_b.image==separately_preview)<<'\n';
            return false;
        }
        std::cout<<"Independent window 2x and viewport 1x actual GPU targets exact; preview_first="<<preview_first
            <<", roles="<<1+project.additional_actors.size()<<", face-layer capability="<<layers
            <<", shadow builds unchanged="<<shadow[0]<<'/'<<shadow[1]<<'\n';
    }
    // Reject the same-owner read/write resolve without changing dimensions,
    // handle, texture bytes, or publishing a new attachment.
    const auto framebuffer=preview.Framebuffer();const auto color=preview.Color();
    if(bgfx::isValid(renderer.SubmitResolvedViewport(preview,preview,77,55))||
        preview.Framebuffer().idx!=framebuffer.idx||preview.Color().idx!=color.idx||
        preview.Width()!=preview_w||preview.Height()!=preview_h||
        ReadOne(preview.Color(),read_preview,preview_w,preview_h)!=separately_preview)return false;
    std::cout<<"Aliased native resolve rejected before any attachment mutation; existing viewport pixels exact.\n";
    bgfx::resetView(SceneRenderer::viewport_view);
    return true;
}
}

int main(int argc,char** argv)
{
    if(argc!=2&&argc!=3)return 2;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 1;
    bool ok=bgfx::getRendererType()==init.type;
    for(int i=1;i<argc&&ok;++i)
    {
        std::string error;const auto p=LoadNativeProject(argv[i],error);
        if(!p){std::cerr<<error<<'\n';ok=false;}
        else ok=Verify(*p);
    }
    bgfx::shutdown();
    return ok?0:1;
}
