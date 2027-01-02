#pragma once
#include "scene_renderer.h"
#include "native_npr_pass_schedule.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <exception>
#include <cstdint>
#include <vector>
#include <utility>
#include <string>

// Called only from a host's completed-frame boundary, never inside Draw.
// No Project publication or mode/renderer creation in this helper. Each
// frame has exactly one candidate scene producer or one readback copy.
namespace fate::editor_environment_frame
{
inline bool Supports(unsigned w,unsigned h)
{
    const auto* caps=bgfx::getCaps();
    return caps&&w&&h&&w<=caps->limits.maxTextureSize&&h<=caps->limits.maxTextureSize&&
        w<=UINT16_MAX&&h<=UINT16_MAX&&std::uint64_t(w)*h<=1280ULL*800&&
        // Pinned bgfx exposes format/usage validation, not the older
        // global BLIT/READ_BACK capability bits. Check both actual RGBA8
        // render-target and exact copy/readback creation usages, matching
        // the existing native diagnostic admission; actual allocation,
        // submission and completed readback are still separately required.
        (caps->formats[bgfx::TextureFormat::RGBA8]&BGFX_CAPS_FORMAT_TEXTURE_2D)&&
        (caps->formats[bgfx::TextureFormat::RGBA8]&BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER)&&
        bgfx::isTextureValid(0,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_RT)&&
        bgfx::isTextureValid(0,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK)&&
        fate::npr::Before(fate::npr::BuildNativePassOrder(caps->limits.maxViews,true),
            fate::npr::viewport_color,fate::npr::probe_copy);
}

inline bool Submit(SceneRenderer& renderer,SceneViewportTarget& target,unsigned w,unsigned h,
    std::uint32_t& completed,std::string& error)
{
    if(!Supports(w,h)){error="Candidate native 1x viewport capacity is unsupported.";return false;}
    const auto order=fate::npr::BuildNativePassOrder(bgfx::getCaps()->limits.maxViews,renderer.HasAdditionalActor());
    bgfx::TextureHandle texture=BGFX_INVALID_HANDLE;
    std::exception_ptr failure;
    try{texture=renderer.SubmitViewport(target,w,h,false);}
    catch(...){failure=std::current_exception();}
    // Even an invalid return OR exception can have queued partial work.
    // Complete the candidate epoch before its target/borrowed source can
    // be released. Defer diagnostics (which themselves may allocate) until
    // the actual producer frame has been drained and its view reset.
    bgfx::setViewOrder(0,order.count,order.ids.data());
    completed=bgfx::frame();
    bgfx::resetView(fate::npr::viewport_color);
    renderer.EndFrame(completed);
    if(failure){
        try{std::rethrow_exception(failure);}
        catch(const std::exception& e){error=std::string("Actual candidate native viewport submission exception: ")+e.what();}
        catch(...){error="Actual candidate native viewport submission failed with an unknown exception.";}
        return false;
    }
    if(!bgfx::isValid(texture)||texture.idx!=target.Color().idx||target.Width()!=w||target.Height()!=h||target.Samples()!=1||
       renderer.EyeOverlaySubmissionFailed()||renderer.AdditionalActorSubmissionFailed()){
        error="Actual candidate native viewport submission refused.";return false;
    }
    return true;
}

using RgbaPixel=std::array<std::uint8_t,4>;
inline bool Read(SceneRenderer& renderer,const SceneViewportTarget& target,std::uint32_t& completed,
    std::string& error,std::vector<RgbaPixel>* accepted_pixels=nullptr)
{
    using Pixel=RgbaPixel;
    const unsigned w=target.Width(),h=target.Height();
    if(!Supports(w,h)||target.Samples()!=1||!bgfx::isValid(target.Color())){
        error="Candidate actual native readback target is unavailable.";return false;
    }
    // Allocate the CPU destination before queueing a read, and never release
    // it until the actual GPU readback frame completes, including wrap.
    std::vector<Pixel> pixels(std::size_t(w)*h);
    const auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    if(!bgfx::isValid(read)){error="Actual candidate native readback allocation refused.";return false;}
    const auto order=fate::npr::BuildNativePassOrder(bgfx::getCaps()->limits.maxViews,renderer.HasAdditionalActor());
    bgfx::setViewOrder(0,order.count,order.ids.data());
    bgfx::setViewMode(fate::npr::probe_copy,bgfx::ViewMode::Sequential);
    bgfx::blit(fate::npr::probe_copy,{.handle=read},{.handle=target.Color()});
    completed=bgfx::frame();renderer.EndFrame(completed);
    const auto ready=bgfx::read({.handle=read},pixels.data());
    unsigned advances=0;
    const auto begin=std::chrono::steady_clock::now();
    while(!fate::npr::TrioReadbackFrameReached(completed,ready)){
        completed=bgfx::frame();renderer.EndFrame(completed);
        if(advances<33)++advances;
    }
    bgfx::destroy(read);bgfx::resetView(fate::npr::probe_copy);
    // A late backend is rejected after safe drain, never by freeing queued
    // CPU storage. bgfx itself owns the GPU/device wait within frame().
    if(advances>32||std::chrono::steady_clock::now()-begin>std::chrono::seconds(3)){
        error="Actual candidate native readback exceeded the bounded acceptance time; drained safely.";return false;
    }
    constexpr Pixel clear{0x26,0x34,0x45,0xff};
    const auto visible=std::ranges::count_if(pixels,[&](const Pixel& p){return p!=clear;});
    const auto anchor=pixels.front();
    const auto varied=std::ranges::count_if(pixels,[&](const Pixel& p){return p[0]!=anchor[0]||p[1]!=anchor[1]||p[2]!=anchor[2];});
    if(visible<=100||varied<=32){error="Actual candidate native readback has insufficient visible scene content.";return false;}
    if(accepted_pixels)*accepted_pixels=std::move(pixels);
    error.clear();return true;
}
}
