#pragma once
#include "native_skinned_character.h"
#include <algorithm>
#include <cmath>

// Recolor only warm iris chroma: original hue/value/saturation, transparent
// pixels, non-warm dark shadows and alpha remain protected. Operates on
// an owned decoded RGBA buffer in sRGB bytes, before original GPU upload.
inline std::optional<std::array<float,3>> OriginalSkinMultiplier(CharacterTexturePalette palette)
{
    using Hue=CharacterTexturePalette::Hue;
    if(!std::isfinite(palette.weight)||palette.weight<0.F||palette.weight>1.F)return std::nullopt;
    std::array<float,3> endpoint{};
    if(palette.hue==Hue::OriginalSkinWarm)endpoint={1.F,.87F,.76F};
    else if(palette.hue==Hue::OriginalSkinBronze)endpoint={.62F,.43F,.32F};
    else return std::nullopt;
    for(auto& v:endpoint)v=1.F+(v-1.F)*palette.weight;
    return endpoint;
}
inline bool ApplyCharacterTexturePaletteRgb(std::span<std::uint8_t> rgba,CharacterTexturePalette palette)
{
    if(rgba.size()%4||!std::isfinite(palette.weight)||palette.weight<0.F||palette.weight>1.F)return false;
    using Hue=CharacterTexturePalette::Hue;
    if(palette.hue==Hue::OriginalSkinWarm||palette.hue==Hue::OriginalSkinBronze)
    {
        const auto multiplier=OriginalSkinMultiplier(palette);if(!multiplier)return false;
        if(palette.weight==0.F)return true;
        const auto decode=[](double x){return x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);};
        const auto encode=[](double x){return x<=.0031308?12.92*x:1.055*std::pow(x,1./2.4)-.055;};
        // Original Fate body atlas has an opaque warm skin region and cool
        // navy/white costume regions. Only warm skin pixels are transformed,
        // in linear RGB; source alpha and all clothing texels stay exact.
        for(std::size_t i=0;i<rgba.size();i+=4){
            const int r=rgba[i],g=rgba[i+1],b=rgba[i+2];
            if(!rgba[i+3]||r<=180||g<=130||r<=g+12||g<=b+8)continue;
            for(unsigned c=0;c<3;++c)rgba[i+c]=static_cast<std::uint8_t>(std::clamp(std::lround(
                encode(decode(double(rgba[i+c])/255.)*(*multiplier)[c])*255.),0L,255L));
        }
        return true;
    }
    const bool hair=palette.hue==Hue::OriginalHairBlack||palette.hue==Hue::OriginalHairHoney||palette.hue==Hue::OriginalHairSilver;
    if(hair)
    {
        // Authored original hair atlases share warm brown value structure.
        // Map that value into new pigments, retaining the hand-painted
        // lock highlights/cap contrast and all alpha. No texture geometry,
        // UV, mask, or shader variant is added.
        if(palette.weight==0.F)return true;
        const std::array<double,3> low=palette.hue==Hue::OriginalHairBlack?std::array<double,3>{7.,9.,15.}:
            palette.hue==Hue::OriginalHairHoney?std::array<double,3>{101.,67.,30.}:std::array<double,3>{84.,93.,111.};
        const std::array<double,3> high=palette.hue==Hue::OriginalHairBlack?std::array<double,3>{48.,56.,72.}:
            palette.hue==Hue::OriginalHairHoney?std::array<double,3>{240.,207.,126.}:std::array<double,3>{232.,239.,251.};
        for(std::size_t i=0;i<rgba.size();i+=4)
        {
            if(rgba[i+3]==0)continue;
            const auto hi=std::max({rgba[i],rgba[i+1],rgba[i+2]});
            const double value=std::clamp((double(hi)-10.)/100.,0.,1.);
            for(unsigned c=0;c<3;++c)
            {
                const double colored=low[c]+(high[c]-low[c])*value;
                rgba[i+c]=static_cast<std::uint8_t>(std::clamp(std::lround(rgba[i+c]+(colored-rgba[i+c])*palette.weight),0L,255L));
            }
        }
        return true;
    }
    const bool original=palette.hue==Hue::OriginalTeal||palette.hue==Hue::OriginalViolet||palette.hue==Hue::OriginalAmber;
    if(!original&&palette.hue!=Hue::Teal&&palette.hue!=Hue::Violet)return false;
    if(palette.weight==0.F)return true;
    // Original Fate atlas is blue/cyan, not the legacy warm VRM iris source.
    // A separate hue sector prevents recoloring the normal sclera, dark pupil,
    // and white catchlights. Legacy hue math is byte-for-byte unchanged.
    const double shift=original?(palette.hue==Hue::OriginalTeal?-43./256.:palette.hue==Hue::OriginalViolet?43./256.:-125./256.):
        palette.hue==Hue::Teal?106./256.:169./256.;
    auto smooth=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
    for(std::size_t i=0;i<rgba.size();i+=4)
    {
        if(rgba[i+3]==0)continue;
        const double r=rgba[i],g=rgba[i+1],b=rgba[i+2];
        const double hi=std::max({r,g,b}),lo=std::min({r,g,b}),d=hi-lo;
        if(hi<=45.||d==0.)continue;
        double h=hi==r?(g-b)/d:hi==g?2.+(b-r)/d:4.+(r-g)/d;
        h/=6.;if(h<0.)h+=1.;
        const double hu=h*255.,sat=d/hi*255.;
        const double mask=original?
            smooth((hu-107.)/10.)*smooth((187.-hu)/12.)*smooth((sat-70.)/30.)*smooth((hi-82.)/35.)*palette.weight:
            smooth((hu-2.)/6.)*smooth((45.-hu)/8.)*smooth((sat-25.)/20.)*smooth((hi-45.)/35.)*palette.weight;
        if(mask==0.)continue;
        h+=shift;h-=std::floor(h);
        const double sector=h*6.,x=d*(1.-std::abs(std::fmod(sector,2.)-1.));
        const int k=std::min(5,int(sector));
        std::array<double,3> v{};
        switch(k){case 0:v={d,x,0.};break;case 1:v={x,d,0.};break;case 2:v={0.,d,x};break;case 3:v={0.,x,d};break;case 4:v={x,0.,d};break;default:v={d,0.,x};break;}
        for(std::size_t c=0;c<3;++c)
            rgba[i+c]=static_cast<std::uint8_t>(std::clamp(std::lround(double(rgba[i+c])+(v[c]+lo-double(rgba[i+c]))*mask),0L,255L));
    }
    return true;
}


// Compatibility entry point for the original legacy iris tests and callers.
inline bool ApplyCharacterIrisPaletteRgb(std::span<std::uint8_t> rgba,CharacterIrisPalette palette)
{
    return ApplyCharacterTexturePaletteRgb(rgba,palette);
}
