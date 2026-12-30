#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>

// Artist-defined directional reference for cel-ramp lighting only. This is
// deliberately not a geometry normal, an outline normal or a face SDF.
struct CharacterRampNormalGuide
{
    std::array<float,3> direction{0.F,0.F,1.F};
    float strength=0.F;
    std::optional<std::uint32_t> node; // absent: actor local; present: posed joint local
    bool operator==(const CharacterRampNormalGuide&) const = default;
};

inline bool ValidRampNormalGuide(const CharacterRampNormalGuide& guide)
{
    const auto& d=guide.direction;
    for(float v:d)if(!std::isfinite(v)||std::abs(v)>1.F)return false;
    return std::hypot(d[0],d[1],d[2])>=.001F && std::isfinite(guide.strength) &&
        guide.strength>=0.F && guide.strength<=1.F;
}

// Use local direction, never position. A nonuniform joint scale is part of
// the authored transform's basis; this is a reference direction, not a
// physical normal requiring an inverse transpose. Degenerate runtime pose
// falls back to the natural ramp rather than submitting an invalid uniform.
inline std::array<float,4> ResolveRampNormalGuide(const CharacterRampNormalGuide& guide,
    const float* actor_to_world,std::span<const std::array<float,16>> pose_world)
{
    if(!ValidRampNormalGuide(guide)||guide.strength==0.F)return {};
    const auto transform=[](const float* m,const std::array<float,3>& v) {
        return std::array{m[0]*v[0]+m[4]*v[1]+m[8]*v[2],
            m[1]*v[0]+m[5]*v[1]+m[9]*v[2],m[2]*v[0]+m[6]*v[1]+m[10]*v[2]};
    };
    auto d=guide.direction;
    if(guide.node)
    {
        if(*guide.node>=pose_world.size())return {};
        d=transform(pose_world[*guide.node].data(),d);
    }
    d=transform(actor_to_world,d);
    const float length=std::hypot(d[0],d[1],d[2]);
    if(!std::isfinite(length)||length<1.e-6F)return {};
    return {d[0]/length,d[1]/length,d[2]/length,guide.strength};
}
