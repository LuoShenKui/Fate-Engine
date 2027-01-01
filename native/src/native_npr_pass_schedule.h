#pragma once

#include <array>
#include <cstdint>
#include <cstddef>

// Bounded native view assignment, not a general RenderGraph. One route
// owns each declared framebuffer slot in a graphics frame. Keep legacy
// UI/readback numbers and insert the dedicated runtime window raster
// producer/resolve before the existing comparison UI when active.
namespace fate::npr
{
using NativeViewId=std::uint16_t;
inline constexpr NativeViewId window_depth=0,window_color=1,viewport_depth=2,viewport_color=3,
    viewport_resolve=4,comparison_ui=5,probe_color=6,probe_copy=7,
    stereo_left_depth=8,stereo_left_color=9,stereo_right_depth=10,stereo_right_color=11,
    stereo_composite=12,pair_depth_a=13,pair_depth_b=14,pair_color=15,
    viewport_peer_depth=17,window_peer_depth=18,stereo_left_peer_depth=19,stereo_right_peer_depth=20,
// Separate producer targets and view states from editor/diagnostic viewport.
    window_raster_depth=21,window_raster_color=22,window_raster_resolve=23,window_raster_peer_depth=24,
    peer_shadow=29,scene_shadow=30,actor_shadow=31;
inline constexpr unsigned native_view_limit=actor_shadow+1;

// Exclusive external three-actor mono diagnostic. The original planner's
// exact 0..31 extent and ordering do not change.
inline constexpr std::array<NativeViewId,3> trio_mono_depth{32,33,34};
inline constexpr NativeViewId trio_mono_color=35,trio_mono_readback=44;
inline constexpr unsigned trio_mono_view_limit=trio_mono_readback+1;

constexpr bool SupportsWindowRasterSlots(unsigned max_views)
{return max_views>window_raster_peer_depth;}

struct NativePassOrder
{
    std::array<NativeViewId,native_view_limit> ids{};
    std::uint16_t count{};
    bool valid{};
};

constexpr NativePassOrder BuildNativePassOrder(unsigned max_views,bool owned_pair)
{
    NativePassOrder result;
    const auto limit=static_cast<unsigned>(max_views<native_view_limit?max_views:native_view_limit);
    if(!limit||(owned_pair&&limit<native_view_limit))return result;
    std::array<bool,native_view_limit> used{};
    bool unique=true;
    const auto emit=[&](NativeViewId id) {
        if(id>=limit||used[id]){unique=false;return;}
        used[id]=true;result.ids[result.count++]=id;
    };
    // Keep prior shadow fallback exact: scene-only first when view31
    // unavailable; with full slots all three explicitly precede consumers.
    if(limit>scene_shadow)emit(scene_shadow);
    if(limit>actor_shadow){emit(actor_shadow);emit(peer_shadow);}
    const bool window_raster=SupportsWindowRasterSlots(limit);
    for(NativeViewId id=0;id<limit;++id)
    {
        if(used[id])continue;
        if(owned_pair&&(id==window_peer_depth||id==viewport_peer_depth||
            id==stereo_left_peer_depth||id==stereo_right_peer_depth))continue;
        if(window_raster&&(id==window_raster_depth||id==window_raster_peer_depth||
            id==window_raster_color||id==window_raster_resolve))continue;
        if(owned_pair&&id==window_color)emit(window_peer_depth);
        if(owned_pair&&id==viewport_color)emit(viewport_peer_depth);
        if(owned_pair&&id==stereo_left_color)emit(stereo_left_peer_depth);
        if(owned_pair&&id==stereo_right_color)emit(stereo_right_peer_depth);
        if(window_raster&&id==comparison_ui)
        {
            emit(window_raster_depth);emit(window_raster_peer_depth);
            emit(window_raster_color);emit(window_raster_resolve);
        }
        emit(id);
    }
    result.valid=unique&&result.count==limit;
    return result;
}

constexpr bool Before(const NativePassOrder& order,NativeViewId producer,NativeViewId consumer)
{
    if(!order.valid)return false;
    unsigned a=order.count,b=order.count;
    for(unsigned i=0;i<order.count;++i)
    {
        if(order.ids[i]==producer)a=i;
        if(order.ids[i]==consumer)b=i;
    }
    return a<b&&b<order.count;
}

// Opt-in persistent normal viewport, with two additional exclusively
// owned depth views before the original viewport color and UI consumers.
inline constexpr std::array<NativeViewId,3> owned_trio_viewport_depth{viewport_depth,25,26};
constexpr NativePassOrder BuildOwnedTrioViewportPassOrder(unsigned max_views)
{
    NativePassOrder out;
    const auto legacy=BuildNativePassOrder(max_views,false);
    if(!legacy.valid||legacy.count!=native_view_limit)return out;
    for(unsigned i=0;i<legacy.count;++i)
    {
        const auto v=legacy.ids[i];
        if(v==owned_trio_viewport_depth[1]||v==owned_trio_viewport_depth[2])continue;
        if(v==viewport_color)
        {
            out.ids[out.count++]=owned_trio_viewport_depth[1];
            out.ids[out.count++]=owned_trio_viewport_depth[2];
        }
        out.ids[out.count++]=v;
    }
    out.valid=out.count==native_view_limit;
    return out;
}
static_assert(Before(BuildOwnedTrioViewportPassOrder(256),viewport_depth,viewport_color)&&
    Before(BuildOwnedTrioViewportPassOrder(256),25,viewport_color)&&Before(BuildOwnedTrioViewportPassOrder(256),26,viewport_color)&&
    Before(BuildOwnedTrioViewportPassOrder(256),viewport_color,viewport_resolve)&&
    Before(BuildOwnedTrioViewportPassOrder(256),viewport_color,comparison_ui));
// New exclusive owned caster route only; earlier static/pair schedules unchanged.
inline constexpr std::array<NativeViewId,3> owned_trio_cast_views{actor_shadow,peer_shadow,27};
constexpr NativePassOrder BuildOwnedTrioCastPassOrder(unsigned max_views)
{
    auto prior=BuildOwnedTrioViewportPassOrder(max_views);NativePassOrder out;
    if(!prior.valid)return out;
    for(unsigned i=0;i<prior.count;++i){
        auto id=prior.ids[i];if(id==owned_trio_cast_views[2])continue;
        if(id==viewport_depth)out.ids[out.count++]=owned_trio_cast_views[2];
        out.ids[out.count++]=id;
    }
    out.valid=out.count==native_view_limit;return out;
}
static_assert(Before(BuildOwnedTrioCastPassOrder(256),27,viewport_depth)&&
    Before(BuildOwnedTrioCastPassOrder(256),actor_shadow,viewport_color)&&
    Before(BuildOwnedTrioCastPassOrder(256),peer_shadow,viewport_color)&&
    Before(BuildOwnedTrioCastPassOrder(256),scene_shadow,viewport_color));
// Exclusive reviewed bounded caster route. Only a real fourth owner
// extends the view permutation to 33; 1..3 preserve the exact existing
// caster order. View32 cannot overlap the external trio diagnostic.
inline constexpr std::array<NativeViewId,4> owned_bounded_cast_views{actor_shadow,peer_shadow,27,32};
inline constexpr unsigned owned_bounded_cast_view_limit=33;
struct OwnedBoundedCastPassOrder
{
    std::array<NativeViewId,owned_bounded_cast_view_limit> ids{};
    std::uint16_t count{};
    bool valid{};
};
constexpr OwnedBoundedCastPassOrder BuildOwnedBoundedCastPassOrder(unsigned max_views,unsigned owners)
{
    OwnedBoundedCastPassOrder out;
    if(owners<1||owners>4||(owners==4&&max_views<owned_bounded_cast_view_limit))return out;
    const auto prior=BuildOwnedTrioCastPassOrder(max_views);
    if(!prior.valid)return out;
    for(unsigned i=0;i<prior.count;++i){
        const auto id=prior.ids[i];
        if(id==viewport_depth&&owners==4)out.ids[out.count++]=owned_bounded_cast_views[3];
        out.ids[out.count++]=id;
    }
    out.valid=out.count==(owners==4?owned_bounded_cast_view_limit:native_view_limit);
    return out;
}
constexpr bool Before(const OwnedBoundedCastPassOrder& order,NativeViewId producer,NativeViewId consumer)
{
    if(!order.valid)return false;
    unsigned a=order.count,b=order.count;
    for(unsigned i=0;i<order.count;++i){
        if(order.ids[i]==producer)a=i;
        if(order.ids[i]==consumer)b=i;
    }
    return a<b&&b<order.count;
}
constexpr unsigned OwnedBoundedCastSamplerCount(unsigned owners)
{return owners>=1&&owners<=4?(owners<=2?4U:owners+2U):0U;}
static_assert(!BuildOwnedBoundedCastPassOrder(32,4).valid&&BuildOwnedBoundedCastPassOrder(33,4).valid&&
    Before(BuildOwnedBoundedCastPassOrder(33,4),32,viewport_color)&&
    Before(BuildOwnedBoundedCastPassOrder(33,4),viewport_color,viewport_resolve));
// Exclusive dry variable-owner tagged viewport, separate from bounded cast
// and the external diagnostic. Only the actual fourth hard map uses view32.
inline constexpr std::array<NativeViewId,4> owned_bounded_tagged_depth{viewport_depth,25,26,32};
inline constexpr unsigned owned_bounded_tagged_view_limit=33;
using OwnedBoundedTaggedPassOrder=OwnedBoundedCastPassOrder;
constexpr OwnedBoundedTaggedPassOrder BuildOwnedBoundedTaggedPassOrder(unsigned max_views,unsigned owners)
{
    OwnedBoundedTaggedPassOrder out;
    if(owners<1||owners>4||(owners==4&&max_views<owned_bounded_tagged_view_limit))return out;
    const auto prior=BuildOwnedTrioViewportPassOrder(max_views);
    if(!prior.valid)return out;
    for(unsigned i=0;i<prior.count;++i){
        const auto id=prior.ids[i];
        if(id==viewport_color&&owners==4)out.ids[out.count++]=owned_bounded_tagged_depth[3];
        out.ids[out.count++]=id;
    }
    out.valid=out.count==(owners==4?owned_bounded_tagged_view_limit:native_view_limit);
    return out;
}
static_assert(!BuildOwnedBoundedTaggedPassOrder(32,4).valid&&
    Before(BuildOwnedBoundedTaggedPassOrder(33,4),32,viewport_color)&&
    Before(BuildOwnedBoundedTaggedPassOrder(33,4),viewport_color,viewport_resolve));
// Exclusive combined bounded physical tagged+caster route. Fourth caster
// retains view32, fourth camera hard-depth owns distinct view33. Existing
// single-feature permutations remain unchanged, including their view32.
inline constexpr std::array<NativeViewId,4> owned_bounded_tagged_cast_depth{viewport_depth,25,26,33};
inline constexpr unsigned owned_bounded_tagged_cast_view_limit=34;
struct OwnedBoundedTaggedCastPassOrder {
    std::array<NativeViewId,owned_bounded_tagged_cast_view_limit> ids{};
    std::uint16_t count{};
    bool valid{};
};
constexpr OwnedBoundedTaggedCastPassOrder BuildOwnedBoundedTaggedCastPassOrder(unsigned max_views,unsigned owners)
{
    OwnedBoundedTaggedCastPassOrder out;
    if(owners<1||owners>4||(owners==4&&max_views<owned_bounded_tagged_cast_view_limit))return out;
    const auto prior=BuildOwnedBoundedCastPassOrder(max_views,owners);
    if(!prior.valid)return out;
    for(unsigned i=0;i<prior.count;++i){
        const auto id=prior.ids[i];
        if(id==viewport_color&&owners==4)out.ids[out.count++]=owned_bounded_tagged_cast_depth[3];
        out.ids[out.count++]=id;
    }
    out.valid=out.count==(owners==4?owned_bounded_tagged_cast_view_limit:native_view_limit);return out;
}
constexpr bool Before(const OwnedBoundedTaggedCastPassOrder& order,NativeViewId producer,NativeViewId consumer)
{
    if(!order.valid)return false;
    unsigned a=order.count,b=order.count;
    for(unsigned i=0;i<order.count;++i){
        if(order.ids[i]==producer)a=i;
        if(order.ids[i]==consumer)b=i;
    }
    return a<b&&b<order.count;
}
constexpr unsigned OwnedBoundedTaggedCastSamplerCount(unsigned owners)
{
    const auto cast=OwnedBoundedCastSamplerCount(owners);
    return cast?(cast>5U?cast:5U):0U;
}
static_assert(!BuildOwnedBoundedTaggedCastPassOrder(33,4).valid&&
    Before(BuildOwnedBoundedTaggedCastPassOrder(34,4),32,33)&&
    Before(BuildOwnedBoundedTaggedCastPassOrder(34,4),33,viewport_color)&&
    Before(BuildOwnedBoundedTaggedCastPassOrder(34,4),viewport_color,viewport_resolve));
// Strict owned 2x route. View28 was unused by the existing owned
// viewport; move it before the existing caller copy/UI consumers.
inline constexpr NativeViewId owned_trio_resolve=28;
// Same complete combined route; view28 is moved, not added. Four owners
// still require 34 view IDs (fourth cast32, fourth hard33).
constexpr OwnedBoundedTaggedCastPassOrder BuildOwnedBoundedTaggedCastSupersamplePassOrder(unsigned max_views,unsigned owners)
{
    const auto prior=BuildOwnedBoundedTaggedCastPassOrder(max_views,owners);
    OwnedBoundedTaggedCastPassOrder out;
    if(!prior.valid)return out;
    for(unsigned i=0;i<prior.count;++i){
        const auto id=prior.ids[i];if(id==owned_trio_resolve)continue;
        out.ids[out.count++]=id;
        if(id==viewport_color)out.ids[out.count++]=owned_trio_resolve;
    }
    out.valid=out.count==prior.count;return out;
}
static_assert(!BuildOwnedBoundedTaggedCastSupersamplePassOrder(33,4).valid&&
    Before(BuildOwnedBoundedTaggedCastSupersamplePassOrder(34,4),32,33)&&
    Before(BuildOwnedBoundedTaggedCastSupersamplePassOrder(34,4),33,viewport_color)&&
    Before(BuildOwnedBoundedTaggedCastSupersamplePassOrder(34,4),viewport_color,owned_trio_resolve)&&
    Before(BuildOwnedBoundedTaggedCastSupersamplePassOrder(34,4),owned_trio_resolve,viewport_resolve)&&
    Before(BuildOwnedBoundedTaggedCastSupersamplePassOrder(34,4),owned_trio_resolve,comparison_ui));

constexpr NativePassOrder BuildOwnedTrioSupersamplePassOrder(unsigned max_views)
{
    const auto prior=BuildOwnedTrioCastPassOrder(max_views);NativePassOrder out;
    if(!prior.valid)return out;
    for(unsigned i=0;i<prior.count;++i){
        const auto id=prior.ids[i];if(id==owned_trio_resolve)continue;
        out.ids[out.count++]=id;
        if(id==viewport_color)out.ids[out.count++]=owned_trio_resolve;
    }
    out.valid=out.count==native_view_limit;return out;
}
struct OwnedTrioRasterSize {std::uint16_t width{},height{};bool valid{};};
constexpr OwnedTrioRasterSize OwnedTrioSupersampleRasterSize(unsigned width,unsigned height,unsigned cap,unsigned samples)
{
    if(samples!=1||!width||!height||width>cap/2U||height>cap/2U||
        width>UINT16_MAX/2U||height>UINT16_MAX/2U||std::uint64_t(width)*height>1280ULL*800)
        return {};
    return {static_cast<std::uint16_t>(width*2U),static_cast<std::uint16_t>(height*2U),true};
}
static_assert(Before(BuildOwnedTrioSupersamplePassOrder(256),viewport_color,owned_trio_resolve)&&
    Before(BuildOwnedTrioSupersamplePassOrder(256),owned_trio_resolve,viewport_resolve)&&
    Before(BuildOwnedTrioSupersamplePassOrder(256),owned_trio_resolve,comparison_ui));
struct TrioMonoPassOrder
{
    std::array<NativeViewId,trio_mono_view_limit> ids{};
    std::uint16_t count{};
    bool valid{};
};
constexpr TrioMonoPassOrder BuildTrioMonoPassOrder(unsigned max_views)
{
    TrioMonoPassOrder out;
    if(max_views<trio_mono_view_limit)return out;
    const auto legacy=BuildNativePassOrder(max_views,false);
    if(!legacy.valid||legacy.count!=native_view_limit)return out;
    for(unsigned i=0;i<legacy.count;++i)out.ids[out.count++]=legacy.ids[i];
    // Reserve 36..43 for exclusive stereo; mono never submits them.
    // These entries keep the complete global ordering a permutation.
    for(NativeViewId v=native_view_limit;v<trio_mono_view_limit;++v)out.ids[out.count++]=v;
    out.valid=out.count==trio_mono_view_limit;
    return out;
}
static_assert(BuildTrioMonoPassOrder(256).valid&&!BuildTrioMonoPassOrder(44).valid);
// Exclusive synchronized binocular trio. No mono/legacy producer shares
// an active frame with this route. All six hard maps precede their own eye
// color, both independent copies follow both colors.
inline constexpr std::array<std::array<NativeViewId,3>,2> trio_stereo_depth{{{36,37,38},{40,41,42}}};
inline constexpr std::array<NativeViewId,2> trio_stereo_color{39,43},trio_stereo_readback{45,46};
inline constexpr unsigned trio_stereo_view_limit=47;
struct TrioStereoPassOrder
{
    std::array<NativeViewId,trio_stereo_view_limit> ids{};
    std::uint16_t count{};
    bool valid{};
};
constexpr TrioStereoPassOrder BuildTrioStereoPassOrder(unsigned max_views)
{
    TrioStereoPassOrder out;
    if(max_views<trio_stereo_view_limit)return out;
    const auto mono=BuildTrioMonoPassOrder(max_views);
    if(!mono.valid)return out;
    for(unsigned i=0;i<mono.count;++i)out.ids[out.count++]=mono.ids[i];
    for(const auto id:trio_stereo_readback)out.ids[out.count++]=id;
    out.valid=out.count==trio_stereo_view_limit;
    return out;
}
static_assert(BuildTrioStereoPassOrder(256).valid&&!BuildTrioStereoPassOrder(46).valid);
static_assert(trio_stereo_depth[0][2]<trio_stereo_color[0]&&trio_stereo_depth[1][2]<trio_stereo_color[1]&&
    trio_stereo_color[1]<trio_stereo_readback[0]);
// Pinned bgfx read always queues and returns submitFrame+2 (uint32).
// UINT32_MAX is a legitimate frame at wrap, not a read-failure sentinel.
constexpr bool TrioReadbackFrameReached(std::uint32_t current,std::uint32_t ready)
{return std::uint32_t(current-ready)<0x80000000U;}
static_assert(!TrioReadbackFrameReached(UINT32_MAX-1,UINT32_MAX)&&TrioReadbackFrameReached(UINT32_MAX,UINT32_MAX));
static_assert(!TrioReadbackFrameReached(UINT32_MAX,0)&&TrioReadbackFrameReached(0,UINT32_MAX));


inline constexpr auto complete_mono_order=BuildNativePassOrder(native_view_limit,false);
inline constexpr auto complete_pair_order=BuildNativePassOrder(native_view_limit,true);
static_assert(complete_mono_order.valid&&complete_pair_order.valid);
static_assert(Before(complete_pair_order,scene_shadow,window_raster_depth)&&
    Before(complete_pair_order,actor_shadow,window_raster_color)&&
    Before(complete_pair_order,peer_shadow,window_raster_color)&&
    Before(complete_pair_order,window_raster_depth,window_raster_color)&&
    Before(complete_pair_order,window_raster_peer_depth,window_raster_color)&&
    Before(complete_pair_order,window_raster_color,window_raster_resolve)&&
    Before(complete_pair_order,window_raster_resolve,comparison_ui));
static_assert(Before(complete_pair_order,window_depth,window_color)&&
    Before(complete_pair_order,window_peer_depth,window_color)&&
    Before(complete_pair_order,viewport_depth,viewport_color)&&
    Before(complete_pair_order,viewport_peer_depth,viewport_color)&&
    Before(complete_pair_order,viewport_color,viewport_resolve)&&
    Before(complete_pair_order,stereo_left_depth,stereo_left_color)&&
    Before(complete_pair_order,stereo_left_peer_depth,stereo_left_color)&&
    Before(complete_pair_order,stereo_right_depth,stereo_right_color)&&
    Before(complete_pair_order,stereo_right_peer_depth,stereo_right_color)&&
    Before(complete_pair_order,stereo_right_color,stereo_composite)&&
    Before(complete_pair_order,pair_depth_a,pair_color)&&Before(complete_pair_order,pair_depth_b,pair_color));
static_assert(window_raster_depth!=viewport_depth&&window_raster_color!=viewport_color&&
    window_raster_resolve!=viewport_resolve&&window_raster_peer_depth!=viewport_peer_depth);
}
