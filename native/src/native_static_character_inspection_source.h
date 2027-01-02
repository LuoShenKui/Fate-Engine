#pragma once

#include "native_static_character_inspection.h"
#include "anime_ramp.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace fate::static_character_inspection
{
// Trusted quiescent local file, no external GLB resources or project admission.
// Shared by the standalone capture and the isolated Editor inspection.
inline std::string Read(const std::filesystem::path& input)
{
    namespace fs=std::filesystem;
    if(!input.is_absolute()||fs::canonical(input)!=input||input.extension()!=".glb"||
       !fs::is_regular_file(fs::symlink_status(input))||fs::file_size(input)>128U*1024U*1024U)
        throw std::runtime_error("exact canonical bounded embedded GLB required");
    const auto size=fs::file_size(input);
    if(!size||size>128U*1024U*1024U)throw std::runtime_error("source size");
    std::string bytes(static_cast<std::size_t>(size),'\0');
    std::ifstream in(input,std::ios::binary);
    if(!in.read(bytes.data(),static_cast<std::streamsize>(size))||in.peek()!=std::char_traits<char>::eof())
        throw std::runtime_error("source read");
    return bytes;
}

struct MetricFrame
{
    std::array<float,3> pivot,low,high;
    float radius{};
    float front{};
};
inline MetricFrame ValidateFrame(const NativeStaticCharacterInspectionAsset& source,
    std::array<float,3> pivot,float radius,std::string_view front_arg)
{
    if((front_arg!="+z"&&front_arg!="-z")||!std::isfinite(radius)||radius<.15F||radius>2.F||
       std::ranges::any_of(pivot,[](float x){return !std::isfinite(x)||std::abs(x)>8.F;}))
        throw std::runtime_error("bounded metric head camera required");
    MetricFrame result{pivot,{128.F,128.F,128.F},{-128.F,-128.F,-128.F},radius,front_arg=="+z"?1.F:-1.F};
    for(const auto& surface:source.Surfaces())for(const auto& v:surface.vertices)
    {
        for(unsigned k=0;k<3;++k){result.low[k]=std::min(result.low[k],v.position[k]);result.high[k]=std::max(result.high[k],v.position[k]);}
        if(std::hypot(v.position[0]-pivot[0],v.position[1]-pivot[1],v.position[2]-pivot[2])>radius*.43F)
            throw std::runtime_error("head-only source is outside fixed camera framing");
    }
    for(unsigned k=0;k<3;++k)if(result.high[k]-result.low[k]>.65F||pivot[k]<result.low[k]||pivot[k]>result.high[k])
        throw std::runtime_error("head-only metric extent/pivot required");
    return result;
}
// Same exact trigonometric values at all eight accepted CLI turntable
// angles. Other explicitly chosen bounded angles are ordinary orbit values.
inline std::array<float,2> OrbitDirection(float degrees)
{
    constexpr float q=.7071067811865475F;
    constexpr std::array<std::array<float,3>,9> angles{{
        {0,0,1},{45,q,q},{90,1,0},{135,q,-q},{180,0,-1},
        {-135,-q,-q},{-90,-1,0},{-45,-q,q},{-180,0,-1}}};
    for(const auto& a:angles)if(a[0]==degrees)return {a[1],a[2]};
    constexpr float radians=.017453292519943295F;
    return {std::sin(degrees*radians),std::cos(degrees*radians)};
}
// The existing exact unsigned pigment-only capture style; no signed profile,
// face/reveal, hair, skinning, physics or camera morph capability.
inline NativeFidelityProfile Fidelity(float front)
{
    NativeFidelityProfile style{};style.id="unsigned-static-inspection-base";style.label="Unreviewed static character inspection";
    style.ramp.id=style.id;style.ramp.default_ramp.count=2;
    style.ramp.default_ramp.colors[0]={.56F,.38F,.43F,1.F};style.ramp.default_ramp.colors[1]={1.F,1.F,1.F,1.F};
    style.ramp.default_ramp.stops[0]={.68F,.025F,0.F,0.F};style.ramp.default_ramp.antialias=true;
    AnimeRamp eyes{};eyes.count=1;eyes.colors[0]={1.F,1.F,1.F,1.F};
    style.ramp.overrides.push_back({"Eye","",eyes});
    style.key_light={.35F,.35F,.87F*front};style.actor_key_light=style.key_light;
    style.outlines=true;style.eye=false;style.hair=false;style.face=false;style.viewport_samples=1;
    return style;
}
}
