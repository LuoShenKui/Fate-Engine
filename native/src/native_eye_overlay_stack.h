#pragma once
#include "native_skinned_character.h"
#include "native_npr_overlay_order.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace fate::npr
{
// Read-only slot eligibility shared by the renderer validator and editor.
inline std::optional<std::uint32_t> EyeOverlayPrimitiveOwner(const SkinnedCharacter& asset,
    std::size_t slot,std::string& error)
{
    error.clear();
    if(slot>=asset.materials.size()){error="Unknown eye overlay material slot.";return std::nullopt;}
    const auto& m=asset.materials[slot];
    const auto fail_slot=[&](const char* message)->std::optional<std::uint32_t>{error=std::string(message)+": "+m.name;return std::nullopt;};
    if(m.alpha!=CharacterMaterial::Alpha::Blend||!m.base_texture||
       *m.base_texture>=asset.textures.size()||m.base_texcoord!=0||
       asset.textures[*m.base_texture].image>=asset.images.size()||
       !std::isfinite(m.base_color[3])||m.base_color[3]<=0.F||m.base_color[3]>1.F||
       m.face_layer!=FaceLayerRole::None||
       !(m.semantic=="Eye"||(m.semantic=="Generic"&&m.region=="Line")))
        return fail_slot("Eye overlay stack requires a textured blended Eye/Line without reveal role");
    std::optional<std::size_t> owner;
    for(std::size_t i=0;i<asset.primitives.size();++i)
    {
        if(asset.primitives[i].material!=slot)continue;
        if(owner)return fail_slot("Eye overlay stack v2 requires exactly one primitive per ranked material");
        owner=i;
    }
    if(!owner)return fail_slot("Eye overlay stack requires an assigned material");
    const auto& p=asset.primitives[*owner];
    if(p.vertex_stream>=asset.vertex_streams.size()||p.indices.empty()||p.indices.size()%3)
        return fail_slot("Eye overlay stack requires indexed triangles with UV0");
    const auto& vertices=asset.vertex_streams[p.vertex_stream];
    for(auto index:p.indices)
    {
        if(index>=vertices.size()||!vertices[index].uv0||
            !std::ranges::all_of(*vertices[index].uv0,[](float v){return std::isfinite(v)&&v>=0.F&&v<=1.F;}))
            return fail_slot("Eye overlay stack requires finite bounded UV0 on every indexed vertex");
    }
    return static_cast<std::uint32_t>(*owner);
}
// Shared by signed loader and direct renderer initialization. This validates
// only the explicit v2 stack, not general imported character geometry.
inline bool ValidateEyeOverlayStackBindings(const SkinnedCharacter& asset,std::string& error)
{
    error.clear();
    const bool active=std::ranges::any_of(asset.materials,[](const auto& m){return m.eye_overlay_stack.has_value();});
    if(!active)return true; // preserve all legacy ordinary material behavior
    const auto reject=[&](std::string message){error=std::move(message);return false;};
    if(asset.primitives.size()>MaxOverlayDraws||asset.materials.size()>MaxOverlayDraws)
        return reject("Eye overlay stack exceeds native draw or material budget.");
    std::unordered_set<std::string_view> material_names;
    std::vector<OverlayDrawOrder> records;
    for(std::size_t slot=0;slot<asset.materials.size();++slot)
    {
        const auto& m=asset.materials[slot];
        if(m.name.empty()||!material_names.insert(m.name).second)
            return reject("Eye overlay stack requires unique named material slots.");
        if(!m.eye_overlay_stack)continue;
        const auto& stack=*m.eye_overlay_stack;
        const auto fail_slot=[&](const char* message){return reject(std::string(message)+": "+m.name);};
        if(!ValidOverlayGroup(stack.group)||stack.rank<0||stack.rank>MaxOverlayRank)
            return fail_slot("Invalid eye overlay stack group or rank");
        const auto owner=EyeOverlayPrimitiveOwner(asset,slot,error);
        if(!owner)return false;
        records.push_back({*owner,0.F,stack.group,stack.rank});
    }
    if(!OrderActorOverlayDraws(records))
        return reject("Eye overlay stack requires complete groups with unique ranks and draws.");
    return true;
}
}
