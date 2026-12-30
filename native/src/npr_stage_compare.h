#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

// Offscreen artist diagnostic arithmetic only; no renderer dependency.
namespace fate::npr
{
struct StagePixelDifference
{
    std::uint64_t changed_rgb{},changed_alpha{};
    unsigned maximum_rgb_delta{};
    // Inclusive pixel bounds in the output PNG's top-left coordinate convention.
    std::optional<std::array<std::uint32_t,4>> rgb_bounds;
};

inline std::optional<StagePixelDifference> CompareStagePixels(
    std::span<const std::uint8_t> a,std::span<const std::uint8_t> b,
    std::uint32_t width,std::uint32_t height,bool origin_bottom_left)
{
    if(!width||!height||std::uint64_t(width)*height>std::numeric_limits<std::size_t>::max()/4U||
        a.size()!=std::size_t(width)*height*4U||a.size()!=b.size())return {};
    StagePixelDifference result;
    for(std::uint32_t y=0;y<height;++y)
    for(std::uint32_t x=0;x<width;++x)
    {
        const auto i=(std::size_t(y)*width+x)*4U;
        unsigned delta=0;
        for(unsigned c=0;c<3;++c)
        {
            const auto av=unsigned(a[i+c]),bv=unsigned(b[i+c]);
            delta=std::max(delta,std::max(av,bv)-std::min(av,bv));
        }
        result.changed_alpha+=a[i+3]!=b[i+3];
        if(!delta)continue;
        ++result.changed_rgb;
        result.maximum_rgb_delta=std::max(delta,result.maximum_rgb_delta);
        const auto top_y=origin_bottom_left?height-1-y:y;
        if(!result.rgb_bounds)result.rgb_bounds=std::array{x,top_y,x,top_y};
        else
        {
            auto& box=*result.rgb_bounds;
            box[0]=std::min(box[0],x);box[1]=std::min(box[1],top_y);
            box[2]=std::max(box[2],x);box[3]=std::max(box[3],top_y);
        }
    }
    return result;
}

// Shared by the original PNG writer: only RGB undergoes the transfer
// curve; alpha and pre-encoding raw RGBA remain separate evidence.
inline bool EncodeLinearRgba8Srgb(std::span<std::uint8_t> pixels)
{
    if(pixels.size()%4U!=0)return false;
    for(std::size_t i=0;i<pixels.size();++i)
    {
        if(i%4U==3)continue;
        const float linear=float(pixels[i])/255.F;
        const float srgb=linear<=.0031308F?linear*12.92F:1.055F*std::pow(linear,1.F/2.4F)-.055F;
        pixels[i]=static_cast<std::uint8_t>(std::lround(srgb*255.F));
    }
    return true;
}

inline constexpr std::string_view StageReviewStatus(bool configured,bool replay_exact,
    bool color_only,const StagePixelDifference& pixels)
{
    if(!configured)return "inactive";
    if(!replay_exact||(color_only&&pixels.changed_alpha!=0))return "failed";
    return (pixels.changed_rgb||pixels.changed_alpha)?"observed":"unobserved";
}
}
