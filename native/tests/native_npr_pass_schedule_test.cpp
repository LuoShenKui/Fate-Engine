#include "native_npr_pass_schedule.h"
#include <iostream>
using namespace fate::npr;
int main()
{
    for(unsigned cap=1;cap<=64;++cap)
    for(bool owned:{false,true})
    {
        const auto order=BuildNativePassOrder(cap,owned);
        if(owned&&cap<32){if(order.valid)return 1;continue;}
        if(!order.valid||order.count!=(cap<32?cap:32))return 2;
        std::array<bool,native_view_limit> used{};
        for(unsigned i=0;i<order.count;++i)
        {
            const auto id=order.ids[i];
            if(id>=cap||used[id])return 3;
            used[id]=true;
        }
        if(cap>scene_shadow && !Before(order,scene_shadow,window_color))return 4;
        if(SupportsWindowRasterSlots(cap)&&(!Before(order,window_raster_depth,window_raster_color)||
            !Before(order,window_raster_peer_depth,window_raster_color)||
            !Before(order,window_raster_color,window_raster_resolve)||
            !Before(order,window_raster_resolve,comparison_ui)))return 5;
        // Legacy non-window view ids retain existing relative order after
        // excluding the explicitly moved peer-depth and shadow slots.
        for(NativeViewId i=0;i<16&&i+1<order.count;++i)
            if(!Before(order,i,i+1))return 6;
        if(owned&&(!Before(order,viewport_peer_depth,viewport_color)||
            !Before(order,window_peer_depth,window_color)||
            !Before(order,stereo_left_peer_depth,stereo_left_color)||
            !Before(order,stereo_right_peer_depth,stereo_right_color)))return 7;
    }
    if(BuildNativePassOrder(0,false).valid)return 8;
    // The formerly shared mono viewport slots cannot be used by the new
    // window producer/resolve route in the same graphics frame.
    constexpr std::array regular{viewport_depth,viewport_color,viewport_resolve,viewport_peer_depth};
    constexpr std::array window{window_raster_depth,window_raster_color,window_raster_resolve,window_raster_peer_depth};
    for(auto a:regular)for(auto b:window)if(a==b)return 9;
    for(unsigned cap=0;cap<=256;++cap){
        const auto order=BuildOwnedTrioCastPassOrder(cap);
        if(cap<native_view_limit){if(order.valid)return 10;continue;}
        if(!order.valid||order.count!=native_view_limit)return 11;
        std::array<bool,native_view_limit> seen{};
        for(auto id:order.ids){if(id>=native_view_limit||seen[id])return 12;seen[id]=true;}
        for(auto caster:owned_trio_cast_views){
            if(!Before(order,scene_shadow,caster)||!Before(order,caster,viewport_color))return 13;
            for(auto depth:owned_trio_viewport_depth)
                if(caster==depth||!Before(order,caster,depth))return 14;
        }
        if(!Before(order,viewport_color,viewport_resolve)||!Before(order,viewport_color,comparison_ui))return 15;
    }
    std::cout<<"Native pass order: distinct runtime raster/viewport slots, shadow/UI/owned stereo/depth dependencies and cap permutations passed.\n";
}
