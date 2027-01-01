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
    for(unsigned cap=0;cap<=256;++cap){
        const auto order=BuildOwnedTrioSupersamplePassOrder(cap);
        if(cap<native_view_limit){if(order.valid)return 16;continue;}
        if(!order.valid||order.count!=native_view_limit)return 17;
        std::array<bool,native_view_limit> seen{};
        for(auto id:order.ids){if(id>=native_view_limit||seen[id])return 18;seen[id]=true;}
        for(auto caster:owned_trio_cast_views)for(auto depth:owned_trio_viewport_depth)
            if(!Before(order,caster,depth)||!Before(order,depth,viewport_color))return 19;
        if(!Before(order,viewport_color,owned_trio_resolve)||!Before(order,owned_trio_resolve,viewport_resolve)||
            !Before(order,owned_trio_resolve,comparison_ui))return 20;
    }
    const auto dimensions=OwnedTrioSupersampleRasterSize(768,432,4096,1);
    if(!dimensions.valid||dimensions.width!=1536||dimensions.height!=864||
        OwnedTrioSupersampleRasterSize(768,432,1535,1).valid||
        OwnedTrioSupersampleRasterSize(768,432,4096,4).valid||
        OwnedTrioSupersampleRasterSize(0,432,4096,1).valid||
        OwnedTrioSupersampleRasterSize(32768,1,65536,1).valid||
        OwnedTrioSupersampleRasterSize(1281,800,4096,1).valid)return 21;
    for(unsigned cap=0;cap<=256;++cap)for(unsigned owners=0;owners<=5;++owners){
        const auto order=BuildOwnedBoundedCastPassOrder(cap,owners);
        const bool valid=owners>=1&&owners<=4&&cap>=(owners==4?33U:32U);
        if(order.valid!=valid)return 22;
        if(!valid)continue;
        const auto expected=owners==4?33U:32U;
        if(order.count!=expected||OwnedBoundedCastSamplerCount(owners)!=(owners<=2?4U:owners+2U))return 23;
        std::array<bool,owned_bounded_cast_view_limit> seen{};
        for(unsigned i=0;i<order.count;++i){const auto id=order.ids[i];if(id>=expected||seen[id])return 24;seen[id]=true;}
        for(unsigned i=0;i<owners;++i)
            if(!Before(order,scene_shadow,owned_bounded_cast_views[i])||!Before(order,owned_bounded_cast_views[i],viewport_color))return 25;
        if(!Before(order,viewport_color,viewport_resolve)||!Before(order,viewport_color,comparison_ui))return 26;
        if(owners<4){const auto old=BuildOwnedTrioCastPassOrder(cap);for(unsigned i=0;i<old.count;++i)if(old.ids[i]!=order.ids[i])return 27;}
    }
    if(OwnedBoundedCastSamplerCount(0)||OwnedBoundedCastSamplerCount(5))return 28;
    for(unsigned cap=0;cap<=256;++cap)for(unsigned owners=0;owners<=5;++owners){
        const auto order=BuildOwnedBoundedTaggedPassOrder(cap,owners);
        const bool valid=owners>=1&&owners<=4&&cap>=(owners==4?33U:32U);
        if(order.valid!=valid)return 29;
        if(!valid)continue;
        const unsigned expected=owners==4?33U:32U;
        if(order.count!=expected)return 30;
        std::array<bool,owned_bounded_tagged_view_limit> seen{};
        for(unsigned i=0;i<order.count;++i){const auto id=order.ids[i];if(id>=expected||seen[id])return 31;seen[id]=true;}
        for(unsigned i=0;i<owners;++i)if(!Before(order,owned_bounded_tagged_depth[i],viewport_color))return 32;
        if(!Before(order,viewport_color,viewport_resolve)||!Before(order,viewport_color,comparison_ui))return 33;
        if(owners<4){const auto old=BuildOwnedTrioViewportPassOrder(cap);for(unsigned i=0;i<old.count;++i)if(old.ids[i]!=order.ids[i])return 34;}
    }
    for(unsigned cap=0;cap<=256;++cap)for(unsigned owners=0;owners<=5;++owners){
        const auto order=BuildOwnedBoundedTaggedCastPassOrder(cap,owners);
        const bool valid=owners>=1&&owners<=4&&cap>=(owners==4?34U:32U);
        if(order.valid!=valid)return 35;
        if(!valid)continue;
        const unsigned expected=owners==4?34U:32U;
        if(order.count!=expected||OwnedBoundedTaggedCastSamplerCount(owners)!=(owners==4?6U:5U))return 36;
        std::array<bool,owned_bounded_tagged_cast_view_limit> seen{};
        for(unsigned i=0;i<order.count;++i){const auto id=order.ids[i];if(id>=expected||seen[id])return 37;seen[id]=true;}
        for(unsigned i=0;i<owners;++i){
            if(!Before(order,scene_shadow,owned_bounded_cast_views[i]))return 38;
            for(unsigned j=0;j<owners;++j)
                if(!Before(order,owned_bounded_cast_views[i],owned_bounded_tagged_cast_depth[j])||
                    !Before(order,owned_bounded_tagged_cast_depth[j],viewport_color))return 39;
        }
        if(!Before(order,viewport_color,viewport_resolve)||!Before(order,viewport_color,comparison_ui))return 40;
        if(owners<4){const auto old=BuildOwnedBoundedCastPassOrder(cap,owners);for(unsigned i=0;i<old.count;++i)if(old.ids[i]!=order.ids[i])return 41;}
    }
    if(OwnedBoundedTaggedCastSamplerCount(0)||OwnedBoundedTaggedCastSamplerCount(5))return 42;
    for(unsigned cap=0;cap<=256;++cap)for(unsigned owners=0;owners<=5;++owners){
        const auto order=BuildOwnedBoundedTaggedCastSupersamplePassOrder(cap,owners);
        const bool valid=owners>=1&&owners<=4&&cap>=(owners==4?34U:32U);
        if(order.valid!=valid)return 43;
        if(!valid)continue;
        const auto expected=owners==4?34U:32U;
        if(order.count!=expected)return 44;
        std::array<bool,owned_bounded_tagged_cast_view_limit> seen{};
        for(unsigned i=0;i<order.count;++i){const auto id=order.ids[i];if(id>=expected||seen[id])return 45;seen[id]=true;}
        for(unsigned i=0;i<owners;++i){
            if(!Before(order,scene_shadow,owned_bounded_cast_views[i]))return 46;
            for(unsigned j=0;j<owners;++j)
                if(!Before(order,owned_bounded_cast_views[i],owned_bounded_tagged_cast_depth[j])||
                   !Before(order,owned_bounded_tagged_cast_depth[j],viewport_color))return 47;
        }
        if(!Before(order,viewport_color,owned_trio_resolve)||!Before(order,owned_trio_resolve,viewport_resolve)||
           !Before(order,owned_trio_resolve,comparison_ui))return 48;
        const auto old=BuildOwnedBoundedTaggedCastPassOrder(cap,owners);
        unsigned j=0;for(unsigned i=0;i<order.count;++i)if(order.ids[i]!=owned_trio_resolve){
            while(j<old.count&&old.ids[j]==owned_trio_resolve)++j;
            if(j>=old.count||old.ids[j++]!=order.ids[i])return 49;
        }
    }
    std::cout<<"Native pass order: distinct runtime raster/viewport slots, shadow/UI/owned stereo/depth dependencies and cap permutations passed.\n";
}
