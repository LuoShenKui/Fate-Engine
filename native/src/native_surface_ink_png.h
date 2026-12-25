#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

// Strict data-image envelope: only IHDR, consecutive IDAT and terminal IEND.
// The actual bimg decode subsequently verifies the deflate stream and texture
// dimensions; no gAMA, sRGB, ICC, transparency, animation or trailing payload.
inline bool ValidSurfaceInkPng(std::string_view bytes,std::uint32_t resolution)
{
    constexpr std::array<unsigned char,8> signature{137,80,78,71,13,10,26,10};
    if(resolution<64U||resolution>4096U||bytes.size()<57U||bytes.size()>4U*1024U*1024U)return false;
    for(std::size_t i=0;i<signature.size();++i)
        if(static_cast<unsigned char>(bytes[i])!=signature[i])return false;
    const auto u=[&](std::size_t i){return static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i]));};
    const auto be=[&](std::size_t i){return (u(i)<<24U)|(u(i+1)<<16U)|(u(i+2)<<8U)|u(i+3);};
    constexpr auto table=[] {
        std::array<std::uint32_t,256> t{};
        for(std::uint32_t i=0;i<256U;++i){auto c=i;for(unsigned b=0;b<8U;++b)c=(c>>1U)^((c&1U)?0xedb88320U:0U);t[i]=c;}
        return t;
    }();
    const auto crc=[&](std::size_t start,std::size_t count){
        std::uint32_t value=0xffffffffU;
        for(std::size_t i=start;i<start+count;++i)value=table[(value^u(i))&0xffU]^(value>>8U);
        return value^0xffffffffU;
    };
    std::size_t cursor=8U;bool header=false,data=false;
    while(cursor<bytes.size())
    {
        if(bytes.size()-cursor<12U)return false;
        const std::size_t n=be(cursor);
        if(n>bytes.size()-cursor-12U)return false;
        const auto tag=bytes.substr(cursor+4U,4U);
        const auto payload=cursor+8U;
        if(crc(cursor+4U,n+4U)!=be(payload+n))return false;
        if(!header)
        {
            if(tag!="IHDR"||n!=13U||be(payload)!=resolution||be(payload+4U)!=resolution||
                u(payload+8U)!=8U||u(payload+9U)!=0U||u(payload+10U)!=0U||u(payload+11U)!=0U||u(payload+12U)!=0U)
                return false;
            header=true;
        }
        else if(tag=="IDAT")
        {
            if(n>0U)data=true;
        }
        else if(tag=="IEND")
        {
            return data&&n==0U&&payload+4U==bytes.size();
        }
        else return false;
        cursor=payload+n+4U;
    }
    return false;
}
