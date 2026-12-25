#pragma once
#include "native_skinned_character.h"
#include <algorithm>
#include <cmath>

// Cache only the immutable bind-space part of the original two sequential
// transforms. Never combine matrices, drop zero-weight terms, or alter
// floating-point accumulation order; these would change the reference.
struct CharacterBindPoint
{
    std::array<std::array<float,3>,4> local{};
    std::array<std::uint32_t,4> nodes{};
};
inline std::array<float,3> CharacterBindTransform(const CharacterMatrix& m,const std::array<float,3>& p)
{
    return {m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12],
        m[1]*p[0]+m[5]*p[1]+m[9]*p[2]+m[13],
        m[2]*p[0]+m[6]*p[1]+m[10]*p[2]+m[14]};
}
inline std::optional<CharacterBindPoint> MakeCharacterBindPoint(
    const SkinVertex& vertex,std::span<const SkinJoint> skin)
{
    CharacterBindPoint r;
    for(std::size_t i=0;i<4;++i)
    {
        if(vertex.joints[i]>=skin.size())return std::nullopt;
        const auto& joint=skin[vertex.joints[i]];
        r.nodes[i]=joint.node;
        r.local[i]=CharacterBindTransform(joint.inverse_bind,vertex.position);
        if(!std::ranges::all_of(r.local[i],[](float v){return std::isfinite(v);}))return std::nullopt;
    }
    return r;
}
inline std::optional<std::array<float,3>> SkinCharacterBindPoint(
    const CharacterBindPoint& point,const std::array<float,4>& weights,
    std::span<const CharacterMatrix> world)
{
    std::array<float,3> result{};
    for(std::size_t i=0;i<4;++i)
    {
        if(point.nodes[i]>=world.size())return std::nullopt;
        const auto via_joint=CharacterBindTransform(world[point.nodes[i]],point.local[i]);
        for(std::size_t c=0;c<3;++c)result[c]+=via_joint[c]*weights[i];
    }
    return std::ranges::all_of(result,[](float v){return std::isfinite(v);}) ? std::optional(result) : std::nullopt;
}
