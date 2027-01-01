// Optional actual reviewed physical 1x window consumer, independent of
// verified source decoding and Jolt/Rust. Existing renderer owns the front.
#include "scene_renderer.h"
#ifdef FATE_NATIVE_GEOMETRY_SHADERS
#include "vs_scene_resolve.h"
#include "fs_scene_present.h"
#endif

bool SceneRenderer::EnableOwnedTrioReviewedWindowPresentation(std::string& error)
{
    error.clear();
    const auto* stats=bgfx::getStats();
    using Policy=NativeReviewedInspectionBinding::Policy;
    const bool grade_only=owned_trio_reviewed_binding_&&
        (owned_trio_reviewed_binding_->BoundPolicy()==Policy::GradeOnly1xNoShadows||
         owned_trio_reviewed_binding_->BoundPolicy()==Policy::InteractiveBasicDoorGradeOnly1xNoShadows);
    if(!owned_trio_mode_||!owned_trio_physical_mode_||!grade_only||
        owned_trio_technical_scene_mode_||owned_trio_supersample_mode_||owned_trio_window_enabled_||
        owned_trio_attempted_||owned_trio_failed_||owned_trio_physical_poisoned_||owned_trio_front_receipt_||
        owned_trio_batch_ready_||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||
        !stats||!stats->width||!stats->height||!bgfx::isValid(scene_resolve_sampler_)){
        error="Reviewed window requires fresh reviewed 1x owned renderer and actual Vulkan backbuffer.";return false;
    }
#ifdef FATE_NATIVE_GEOMETRY_SHADERS
    const auto vs=bgfx::createShader(bgfx::makeRef(vs_scene_resolve,sizeof(vs_scene_resolve)));
    const auto fs=bgfx::createShader(bgfx::makeRef(fs_scene_present,sizeof(fs_scene_present)));
    if(!bgfx::isValid(vs)||!bgfx::isValid(fs)){
        if(bgfx::isValid(vs))bgfx::destroy(vs);if(bgfx::isValid(fs))bgfx::destroy(fs);
        error="Reviewed window exact point-copy shader unavailable.";return false;
    }
    owned_trio_window_program_=bgfx::createProgram(vs,fs,true);
    if(!bgfx::isValid(owned_trio_window_program_)){
        error="Reviewed window exact point-copy program unavailable.";return false;}
    owned_trio_window_enabled_=true;return true;
#else
    error="Reviewed window shader backend unavailable.";return false;
#endif
}
std::optional<SceneRenderer::OwnedTrioWindowReceipt> SceneRenderer::SubmitOwnedTrioCommittedWindow(
    const OwnedTrioWindowTicketPtr& ticket,std::uint16_t width,std::uint16_t height,std::string& error)
{
    error.clear();
    const auto fail=[&](std::string why)->std::optional<OwnedTrioWindowReceipt>{error=std::move(why);return {};};
    // Refusal never invalidates the previous accepted front or queues an
    // alternative draw. A pending viewport candidate is NOT a window source.
    if(owned_bounded_count_||!owned_trio_window_enabled_||!owned_trio_reviewed_binding_||owned_trio_window_queued_||
        !ticket||ticket!=owned_trio_committed_window_ticket_||!owned_trio_front_receipt_||
        ticket->Revision()!=owned_trio_front_receipt_->revision||ticket->SourceFrame()!=owned_trio_front_receipt_->frame)
        return fail("Reviewed window requires current acknowledged front ticket; pending/stale/foreign/duplicate refused.");
    const auto& front=*owned_trio_front_receipt_;
    const auto& surface=owned_trio_colors_[owned_trio_front_];
    const auto* stats=bgfx::getStats();
    const auto* caps=bgfx::getCaps();
    if(!width||!height||width!=ticket->Width()||height!=ticket->Height()||
        width!=front.width||height!=front.height||!stats||stats->width!=width||stats->height!=height||
        front.technical_supersample_active||surface.Width()!=width||surface.Height()!=height||surface.Samples()!=1||
        !bgfx::isValid(surface.Color())||surface.Color().idx!=front.color.idx||
        !bgfx::isValid(owned_trio_window_program_)||!bgfx::isValid(scene_resolve_sampler_)||!caps)
        return fail("Reviewed window requires exact current logical and actual backbuffer dimensions; no scaling fallback.");
    const auto order=fate::npr::BuildOwnedTrioViewportPassOrder(caps->limits.maxViews);
    if(!order.valid||!fate::npr::Before(order,fate::npr::viewport_color,fate::npr::viewport_resolve))
        return fail("Reviewed window actual producer/consumer order unavailable.");
    auto quad=PrepareSceneFullscreen(width,height);
    if(!quad)return fail("Reviewed window exact 1x point-copy transient budget unavailable.");
    // View4 is the exclusive caller consumer in this opt-in route. Queue
    // before candidate preparation when possible, so failure of the next
    // producer cannot discard this actual old committed display.
    constexpr auto view=fate::npr::viewport_resolve;
    bgfx::setViewOrder(0,order.count,order.ids.data());
    bgfx::setViewName(view,"Fate reviewed 1x committed window");
    bgfx::setViewMode(view,bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(view,BGFX_INVALID_HANDLE);
    bgfx::setViewRect(view,0,0,width,height);
    bgfx::setViewClear(view,BGFX_CLEAR_NONE);
    bgfx::setViewTransform(view,nullptr,quad->projection.data());
    bgfx::setTexture(0,scene_resolve_sampler_,front.color,BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|
        BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT);
    bgfx::setVertexBuffer(0,&quad->buffer);
    bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A);
    owned_trio_window_queued_=true;
    bgfx::submit(view,owned_trio_window_program_);
    owned_trio_pending_window_=OwnedTrioWindowReceipt{ticket->Revision(),ticket->SourceFrame(),owned_trio_last_frame_+1U,width,height};
    return owned_trio_pending_window_;
}

bool SceneRenderer::EnableOwnedBoundedReviewedWindowPresentation(std::string& error)
{
    error.clear();
    using Policy=NativeReviewedInspectionBinding::Policy;
    const bool grade_only=owned_trio_reviewed_binding_&&
        owned_trio_reviewed_binding_->BoundPolicy()==Policy::BoundedCpuGradeOnly1xNoShadows;
    if(!owned_trio_mode_||!owned_trio_physical_mode_||!owned_bounded_count_||!grade_only||
        owned_bounded_shadow_mode_||owned_bounded_tagged_mode_||owned_trio_technical_scene_mode_||
        owned_trio_supersample_mode_||owned_trio_window_enabled_||owned_trio_attempted_||owned_trio_queued_||
        owned_trio_failed_||owned_trio_physical_poisoned_||owned_bounded_front_||owned_trio_batch_ready_||
        bgfx::getRendererType()!=bgfx::RendererType::Vulkan||!bgfx::isValid(scene_resolve_sampler_)){
        error="Bounded window requires fresh reviewed physical 1x/no-shadow renderer.";return false;
    }
    // A real offscreen Vulkan renderer can establish ticket ownership too;
    // only Submit's exact backbuffer check can authorize actual window queue.
#ifdef FATE_NATIVE_GEOMETRY_SHADERS
    const auto vs=bgfx::createShader(bgfx::makeRef(vs_scene_resolve,sizeof(vs_scene_resolve)));
    const auto fs=bgfx::createShader(bgfx::makeRef(fs_scene_present,sizeof(fs_scene_present)));
    if(!bgfx::isValid(vs)||!bgfx::isValid(fs)){
        if(bgfx::isValid(vs))bgfx::destroy(vs);if(bgfx::isValid(fs))bgfx::destroy(fs);
        error="Reviewed window exact point-copy shader unavailable.";return false;
    }
    owned_trio_window_program_=bgfx::createProgram(vs,fs,true);
    if(!bgfx::isValid(owned_trio_window_program_)){
        error="Reviewed window exact point-copy program unavailable.";return false;}
    owned_trio_window_enabled_=true;return true;
#else
    error="Reviewed window shader backend unavailable.";return false;
#endif
}
std::optional<SceneRenderer::OwnedBoundedWindowReceipt> SceneRenderer::SubmitOwnedBoundedCommittedWindow(
    const OwnedBoundedWindowTicketPtr& ticket,std::uint16_t width,std::uint16_t height,std::string& error)
{
    error.clear();
    const auto fail=[&](std::string why)->std::optional<OwnedBoundedWindowReceipt>{error=std::move(why);return {};};
    // Refusal never invalidates the previous accepted front or queues an
    // alternative draw. A pending viewport candidate is NOT a window source.
    if(!owned_bounded_count_||owned_bounded_shadow_mode_||owned_bounded_tagged_mode_||
        !owned_trio_window_enabled_||!owned_trio_reviewed_binding_||
        owned_trio_reviewed_binding_->BoundPolicy()!=NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xNoShadows||
        owned_trio_window_queued_||owned_trio_attempted_||owned_trio_batch_ready_||owned_trio_queued_||
        !ticket||ticket!=owned_bounded_committed_window_ticket_||!owned_bounded_front_||
        ticket->Revision()!=owned_bounded_front_->revision||ticket->SourceFrame()!=owned_bounded_front_->frame)
        return fail("Reviewed window requires current acknowledged front ticket; pending/stale/foreign/duplicate refused.");
    const auto& front=*owned_bounded_front_;
    const auto& surface=owned_trio_colors_[owned_trio_front_];
    const auto* stats=bgfx::getStats();
    const auto* caps=bgfx::getCaps();
    if(!width||!height||width!=ticket->Width()||height!=ticket->Height()||
        width!=front.width||height!=front.height||!stats||stats->width!=width||stats->height!=height||
        front.static_shadow_active||front.actor_cast_active||surface.Width()!=width||surface.Height()!=height||surface.Samples()!=1||
        !bgfx::isValid(surface.Color())||surface.Color().idx!=front.color.idx||
        !bgfx::isValid(owned_trio_window_program_)||!bgfx::isValid(scene_resolve_sampler_)||!caps)
        return fail("Reviewed window requires exact current logical and actual backbuffer dimensions; no scaling fallback.");
    const auto order=fate::npr::BuildOwnedTrioViewportPassOrder(caps->limits.maxViews);
    if(!order.valid||!fate::npr::Before(order,fate::npr::viewport_color,fate::npr::viewport_resolve))
        return fail("Reviewed window actual producer/consumer order unavailable.");
    auto quad=PrepareSceneFullscreen(width,height);
    if(!quad)return fail("Reviewed window exact 1x point-copy transient budget unavailable.");
    // View4 is the exclusive caller consumer in this opt-in route. Queue
    // before candidate preparation when possible, so failure of the next
    // producer cannot discard this actual old committed display.
    constexpr auto view=fate::npr::viewport_resolve;
    bgfx::setViewOrder(0,order.count,order.ids.data());
    bgfx::setViewName(view,"Fate bounded reviewed 1x committed window");
    bgfx::setViewMode(view,bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(view,BGFX_INVALID_HANDLE);
    bgfx::setViewRect(view,0,0,width,height);
    bgfx::setViewClear(view,BGFX_CLEAR_NONE);
    bgfx::setViewTransform(view,nullptr,quad->projection.data());
    bgfx::setTexture(0,scene_resolve_sampler_,front.color,BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|
        BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT);
    bgfx::setVertexBuffer(0,&quad->buffer);
    bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A);
    owned_trio_window_queued_=true;
    bgfx::submit(view,owned_trio_window_program_);
    owned_bounded_pending_window_=OwnedBoundedWindowReceipt{ticket->Revision(),ticket->SourceFrame(),owned_trio_last_frame_+1U,width,height};
    return owned_bounded_pending_window_;
}
