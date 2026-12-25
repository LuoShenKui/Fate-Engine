#include "static_texture_mips.h"
#include <algorithm>
#include <array>
#include <iostream>

int main()
{
    using F=StaticMinFilter;
    for (const auto v : std::array{std::pair{0u,F{}},std::pair{9728u,F{true,false,false}},
        std::pair{9729u,F{}},std::pair{9984u,F{true,true,true}},std::pair{9985u,F{false,true,true}},
        std::pair{9986u,F{true,true,false}},std::pair{9987u,F{false,true,false}}})
        if (DecodeStaticMinFilter(v.first)!=v.second) return 1;
    if (DecodeStaticMinFilter(123) || StaticMipBytes(0,1,100) || StaticMipBytes(4097,1,100) ||
        StaticMipBytes(3,5,71) || StaticMipBytes(3,5,72)!=72) return 2;
    const std::array<std::uint8_t,16> checker{0,0,0,255,255,255,255,255,255,255,255,255,0,0,0,255};
    const auto c=StaticSrgbMips(checker,2,2,20);
    if (!c || c->size()!=20 || !std::equal(checker.begin(),checker.end(),c->begin()) ||
        (*c)[16]!=188 || (*c)[17]!=188 || (*c)[18]!=188 || (*c)[19]!=255 ||
        StaticSrgbMips(checker,2,2,19) || StaticSrgbMips(checker,1,1,100)) return 3;
    const std::array<std::uint8_t,12> transparent{255,0,0,255,0,255,0,0,0,0,255,0};
    const auto alpha=StaticSrgbMips(transparent,1,3,16);
    if (!alpha || (*alpha)[12]!=255 || (*alpha)[13]!=0 || (*alpha)[14]!=0 || (*alpha)[15]!=85) return 4;
    const std::array<std::uint8_t,12> odd{255,255,255,255,255,255,255,255,0,0,0,255};
    const auto o=StaticSrgbMips(odd,3,1,16);
    if (!o || (*o)[12]!=213 || (*o)[15]!=255) return 5;
    std::vector<std::uint8_t> npot(60,0);
    for (std::size_t i=3;i<npot.size();i+=4)npot[i]=255;
    npot[56]=npot[57]=npot[58]=255;
    const auto n=StaticSrgbMips(npot,3,5,72);
    if (!n || n->size()!=72 || !std::ranges::equal(npot,std::span(*n).first(60)) ||
        (*n)[68]<70 || (*n)[68]>76 || (*n)[71]!=255) return 6;
    const std::array<std::uint8_t,8> invisible{255,0,0,0,0,255,0,0};
    const auto a=StaticSrgbMips(invisible,2,1,12);
    if (!a || !std::ranges::all_of(std::span(*a).subspan(8),[](auto v){return v==0;})) return 7;
    const auto opaque=StaticSrgbMips(invisible,2,1,12,false);
    if (!opaque || (*opaque)[8]!=188 || (*opaque)[9]!=188 || (*opaque)[10]!=0 || (*opaque)[11]!=0) return 8;
    const auto mask=LinearMaskMips(checker,2,2,20);
    if (!mask || !std::ranges::equal(checker,std::span(*mask).first(16)) ||
        (*mask)[16]!=128 || (*mask)[19]!=255 || LinearMaskMips(checker,2,2,19)) return 9;
    const auto mask_transparent=LinearMaskMips(invisible,2,1,12);
    if (!mask_transparent || (*mask_transparent)[8]!=128 || (*mask_transparent)[9]!=128 || (*mask_transparent)[11]!=0) return 10;
    const auto mask_odd=LinearMaskMips(odd,3,1,16);
    if (!mask_odd || (*mask_odd)[12]!=170 || (*mask_odd)[15]!=255) return 11;
    std::cout<<"Six explicit filters; exact byte budget, level-zero bytes, 188 sRGB checker average, alpha weighted RGB, 1x3 and 3x5 odd footprints.\n";
}
