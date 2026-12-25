#include "npr_stencil.h"
#include "scene_viewport_target.h"

#include "fs_geometry.h"
#include "vs_geometry.h"

#include <array>
#include <iostream>

namespace
{
constexpr std::uint16_t size=32;
constexpr bgfx::ViewId draw_view=0,copy_view=1;
using Pixel=std::array<std::uint8_t,4>;
using Image=std::array<Pixel,size*size>;
constexpr std::uint8_t separate=0x02;
constexpr auto both=NprStencil::outline|separate;
constexpr auto color_write=BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A;

bool Verify()
{
    SceneViewportTarget target;
    if (!target.Resize(size,size,true) || !target.HasStencil()) return false;
    const auto program=bgfx::createProgram(
        bgfx::createShader(bgfx::copy(vs_geometry,sizeof(vs_geometry))),
        bgfx::createShader(bgfx::copy(fs_geometry,sizeof(fs_geometry))),true);
    const auto color=bgfx::createUniform("u_geometryColor",bgfx::UniformType::Vec4);
    const auto ramp=bgfx::createUniform("u_rampOptions",bgfx::UniformType::Vec4);
    const auto light=bgfx::createUniform("u_rampLight",bgfx::UniformType::Vec4);
    const auto read=bgfx::createTexture2D(size,size,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal,3,bgfx::AttribType::Float).end();
    // One oversized triangle covers the target; scissors control the overlap.
    constexpr float triangle[]{-1.F,-1.F,0.5F,0,0,1, 3.F,-1.F,0.5F,0,0,1, -1.F,3.F,0.5F,0,0,1};
    const auto vertices=bgfx::createVertexBuffer(bgfx::copy(triangle,sizeof(triangle)),layout);
    bool ok=bgfx::isValid(program) && bgfx::isValid(color) && bgfx::isValid(ramp)
        && bgfx::isValid(light) && bgfx::isValid(read) && bgfx::isValid(vertices);
    if (ok)
    {
        bgfx::setViewRect(draw_view,0,0,size,size);
        bgfx::setViewFrameBuffer(draw_view,target.Framebuffer());
        bgfx::setViewClear(draw_view,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH|BGFX_CLEAR_STENCIL,0x000000ff,1.F,0);
        bgfx::setViewMode(draw_view,bgfx::ViewMode::Sequential);
        const auto submit=[&](std::uint64_t state,const std::array<float,4>& rgba){
            constexpr float base[]{0,0,0,0}, sun[]{0,0,1,0};
            bgfx::setVertexBuffer(0,vertices);
            bgfx::setState(state);
            bgfx::setUniform(color,rgba.data());
            bgfx::setUniform(ramp,base);
            bgfx::setUniform(light,sun);
            bgfx::submit(draw_view,program);
        };
        const auto outline_mark=[&]{
            bgfx::setScissor(0,0,size/2,size);
            NprStencil::Mark(NprStencil::outline);
            submit(BGFX_STATE_DEPTH_TEST_ALWAYS,{0,0,0,1});
        };
        const auto independent_mark=[&]{
            bgfx::setScissor(0,0,size,size/2);
            NprStencil::Mark(separate);
            submit(BGFX_STATE_DEPTH_TEST_ALWAYS,{0,0,0,1});
        };
        for (unsigned pass=0;pass<3 && ok;++pass)
        {
            if (pass==0) {outline_mark();independent_mark();}
            if (pass==1) {independent_mark();outline_mark();}
            // The background/outside detector only reads the outline bit; a
            // different pass's mark must not look like character coverage.
            NprStencil::Compare(NprStencil::outline,0);
            submit(color_write,{1,0,0,1});
            NprStencil::Compare(both,NprStencil::outline);
            submit(color_write,{0,0,1,1});
            NprStencil::Compare(both,both);
            submit(color_write,{0,1,0,1});
            bgfx::blit(copy_view,{.handle=read},{.handle=target.Color()});
            bgfx::frame();
            Image pixels{};
            const auto ready=bgfx::read({.handle=read},pixels.data());
            if (ready==UINT32_MAX) {ok=false;break;}
            while (bgfx::frame()<ready) {}
            unsigned red=0, green=0, blue=0;
            for (const auto& p : pixels)
            {
                red+=p==Pixel{255,0,0,255};
                green+=p==Pixel{0,255,0,255};
                blue+=p==Pixel{0,0,255,255};
            }
            std::cout << "Stencil pass=" << pass << " red=" << red << " green=" << green << " blue=" << blue << '\n';
            ok=pass<2 ? red==512 && green==256 && blue==256 : red==1024 && green==0 && blue==0;
        }
        bgfx::resetView(draw_view);
    }
    if (bgfx::isValid(vertices)) bgfx::destroy(vertices);
    if (bgfx::isValid(read)) bgfx::destroy(read);
    for (const auto uniform : {color,ramp,light}) if (bgfx::isValid(uniform)) bgfx::destroy(uniform);
    if (bgfx::isValid(program)) bgfx::destroy(program);
    return ok;
}
}

int main()
{
    bgfx::Init settings;
    settings.type=bgfx::RendererType::Vulkan;
    settings.swapChain.width=settings.swapChain.height=0;
    if (!bgfx::init(settings)) return 1;
    const bool ok=bgfx::getRendererType()==settings.type && Verify();
    bgfx::shutdown();
    return ok ? 0 : 2;
}
