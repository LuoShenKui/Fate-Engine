#pragma once

#include "native_skinned_character.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>

// Headless diagnostic only. Track the same four physical mesh vertices across
// every frame; a joint origin or a changing "lowest vertex" is not a sole.
class LocomotionSurfaceProbe
{
    struct Marker { std::uint32_t skin, stream, vertex; };
    struct Candidate { Marker marker; std::array<float,3> position; };
    std::array<Marker,4> markers_{};
public:
    bool Bind(const SkinnedCharacter& rig, const std::array<std::string_view,2>& feet, std::string_view sole_material)
    {
        for (std::size_t side=0; side<feet.size(); ++side)
        {
            const auto node=std::ranges::find(rig.node_names,feet[side]);
            if (node==rig.node_names.end() || std::count(rig.node_names.begin(),rig.node_names.end(),feet[side])!=1)
                return false;
            const auto foot=static_cast<std::uint32_t>(node-rig.node_names.begin());
            const auto belongs=[&](std::uint32_t joint) {
                for (std::size_t hops=0; hops<rig.node_parents.size(); ++hops)
                {
                    if (joint==foot) return true;
                    if (joint>=rig.node_parents.size() || !rig.node_parents[joint]) return false;
                    joint=*rig.node_parents[joint];
                }
                return false;
            };
            float low=std::numeric_limits<float>::infinity();
            std::vector<Candidate> candidates;
            std::set<std::array<std::uint32_t,3>> visited;
            for (const auto& primitive:rig.primitives)
            {
                // Fixture signs the shoe submesh; do not use feet under shoes,
                // skirt, or unrelated triangles sharing the same vertex stream.
                if (!primitive.material || rig.materials[*primitive.material].name!=sole_material ||
                    rig.materials[*primitive.material].alpha==CharacterMaterial::Alpha::Blend) continue;
                const auto& palette=rig.skins[primitive.skin];
                for (const auto index:primitive.indices)
                {
                    if (!visited.insert({primitive.skin,primitive.vertex_stream,index}).second) continue;
                    const auto& v=rig.vertex_streams[primitive.vertex_stream][index];
                    float support=0.F;
                    for (std::size_t i=0;i<v.joints.size();++i)
                        if (v.weights[i]>0.F && v.joints[i]<palette.size() && belongs(palette[v.joints[i]].node))
                            support+=v.weights[i];
                    if (support<.75F) continue;
                    const auto point=SkinPosition(v,palette,rig.bind_world);
                    if (!point) return false;
                    low=std::min(low,(*point)[1]);
                    candidates.push_back({{primitive.skin,primitive.vertex_stream,index},*point});
                }
            }
            std::erase_if(candidates,[&](const auto& p){return p.position[1]>low+.025F;});
            if (candidates.size()<2) return false;
            const auto along=[&](const Candidate& p){return p.position[2]*(rig.faces_negative_z ? -1.F : 1.F);};
            const auto [heel,toe]=std::ranges::minmax_element(candidates,{},along);
            if (along(*toe)-along(*heel)<.045F) return false;
            markers_[2*side]=heel->marker;
            markers_[2*side+1]=toe->marker;
        }
        return true;
    }

    bool Sample(const SkinnedCharacter& rig, std::span<const CharacterMatrix> pose,
        const CharacterMatrix& model, std::array<std::array<float,3>,4>& out) const
    {
        for (std::size_t i=0;i<markers_.size();++i)
        {
            const auto& [skin,stream,index]=markers_[i];
            const auto p=SkinPosition(rig.vertex_streams[stream][index],rig.skins[skin],pose);
            if (!p) return false;
            for (std::size_t axis=0;axis<3;++axis)
            {
                out[i][axis]=model[axis]*(*p)[0]+model[4+axis]*(*p)[1]+model[8+axis]*(*p)[2]+model[12+axis];
                if (!std::isfinite(out[i][axis])) return false;
            }
        }
        return true;
    }
};
