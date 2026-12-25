#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// glTF explicit minification modes. Unspecified retains the engine's prior
// linear level-zero default; glTF permits the implementation to choose it.
// Khronos glTF 2.0, sections 3.8.4 and 5.26.
struct StaticMinFilter
{
    bool nearest=false;
    bool mipmaps=false;
    bool nearest_mip=false;
    bool operator==(const StaticMinFilter&) const = default;
};
inline std::optional<StaticMinFilter> DecodeStaticMinFilter(unsigned value)
{
    switch (value)
    {
    case 0: case 9729: return StaticMinFilter{};
    case 9728: return StaticMinFilter{true,false,false};
    case 9984: return StaticMinFilter{true,true,true};
    case 9985: return StaticMinFilter{false,true,true};
    case 9986: return StaticMinFilter{true,true,false};
    case 9987: return StaticMinFilter{false,true,false};
    default: return std::nullopt;
    }
}

// Packed RGBA8 mip levels in BGFX order. Bound dimensions before any
// multiplication/allocation; charge the exact full chain, not 2x level zero.
inline std::optional<std::size_t> StaticMipBytes(unsigned w,unsigned h,std::size_t budget)
{
    if (!w || !h || w>4096 || h>4096) return std::nullopt;
    std::size_t total=0;
    for (;;)
    {
        const auto bytes=std::size_t(w)*h*4;
        if (bytes>budget-total) return std::nullopt;
        total+=bytes;
        if (w==1 && h==1) break;
        w=std::max(1u,w/2); h=std::max(1u,h/2);
    }
    return total;
}
inline double StaticSrgbToLinear(double v)
{ return v<=.04045 ? v/12.92 : std::pow((v+.055)/1.055,2.4); }
inline double StaticLinearToSrgb(double v)
{ v=std::clamp(v,0.,1.); return v<=.0031308 ? 12.92*v : 1.055*std::pow(v,1./2.4)-.055; }
inline std::uint8_t StaticByte(double v)
{ return static_cast<std::uint8_t>(std::lround(std::clamp(v,0.,255.))); }

// Area-weighted downsampling, using rational pixel overlap for odd/NPOT
// dimensions. For alpha, average premultiplied linear light then restore
// straight RGB; invisible source texels cannot contaminate the colors.
// Level zero remains byte-identical. This is separate from character hair's
// coverage-preserving alpha-tested mip chain.
inline std::optional<std::vector<std::uint8_t>> TextureAreaMips(
    std::span<const std::uint8_t> rgba,unsigned w,unsigned h,std::size_t budget,bool alpha_weighted,bool srgb)
{
    const auto total=StaticMipBytes(w,h,budget);
    if (!total || rgba.size()!=std::size_t(w)*h*4) return std::nullopt;
    std::vector<std::uint8_t> chain(*total);
    std::ranges::copy(rgba,chain.begin());
    static const auto linear=[] {
        std::array<double,256> lut{};
        for (unsigned i=0;i<256;++i) lut[i]=StaticSrgbToLinear(i/255.);
        return lut;
    }();
    std::size_t src=0,dst=std::size_t(w)*h*4;
    while (w>1 || h>1)
    {
        const auto nw=std::max(1u,w/2),nh=std::max(1u,h/2);
        for (unsigned y=0;y<nh;++y)
        for (unsigned x=0;x<nw;++x)
        {
            // Destination footprint in units nw/nh per source pixel.
            const auto l=x*w,r=(x+1)*w,t=y*h,b=(y+1)*h;
            double aw=0.,area=0.,color_weight=0.;
            std::array<double,3> rgb{};
            for (unsigned sy=t/nh;sy<(b+nh-1)/nh;++sy)
            for (unsigned sx=l/nw;sx<(r+nw-1)/nw;++sx)
            {
                const auto wy=std::min(b,(sy+1)*nh)-std::max(t,sy*nh);
                const auto wx=std::min(r,(sx+1)*nw)-std::max(l,sx*nw);
                const auto weight=double(wx)*wy;
                const auto i=src+(std::size_t(sy)*w+sx)*4;
                const auto alpha=chain[i+3]*weight;
                aw+=alpha; area+=weight;
                // OPAQUE glTF materials ignore embedded alpha, so their
                // RGB must not discard texels that happen to have zero alpha.
                const auto cw=alpha_weighted ? alpha : weight;
                color_weight+=cw;
                for (unsigned c=0;c<3;++c) rgb[c]+=(srgb ? linear[chain[i+c]] : chain[i+c]/255.)*cw;
            }
            const auto i=dst+(std::size_t(y)*nw+x)*4;
            for (unsigned c=0;c<3;++c)
                chain[i+c]=color_weight>0 ? StaticByte(255.*(srgb ? StaticLinearToSrgb(rgb[c]/color_weight) : rgb[c]/color_weight)) : 0;
            chain[i+3]=StaticByte(aw/area);
        }
        src=dst;dst+=std::size_t(nw)*nh*4;w=nw;h=nh;
    }
    return chain;
}

inline std::optional<std::vector<std::uint8_t>> StaticSrgbMips(
    std::span<const std::uint8_t> rgba,unsigned w,unsigned h,std::size_t budget,bool alpha_weighted=true)
{ return TextureAreaMips(rgba,w,h,budget,alpha_weighted,true); }

// Painted mask samples raw red and does not use alpha as a color weight.
inline std::optional<std::vector<std::uint8_t>> LinearMaskMips(
    std::span<const std::uint8_t> rgba,unsigned w,unsigned h,std::size_t budget)
{ return TextureAreaMips(rgba,w,h,budget,false,false); }
