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
