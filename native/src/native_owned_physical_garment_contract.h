#pragma once
#include "native_skinned_character.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

// Exact pure geometry/ownership predicate shared by the physical renderer
// and explicit read-only descriptor audit. No solver or GPU allocation.
inline bool SupportsOwnedPhysicalGarmentAsset(const SkinnedCharacter& asset)
{
    if(asset.garment_contacts.size()!=1)return false;
    const auto& g=asset.garment_contacts.front();
    if(!g.jolt_cloth||g.jolt_follow_presented_pose||g.under_layer||g.stream>=asset.vertex_streams.size()||
        g.body_slot>=asset.materials.size()||g.material_slot>=asset.materials.size()||g.body_slot==g.material_slot||
        g.mask_image>=asset.images.size()||g.body_indices.empty()||g.garment_indices.empty()||
        g.body_indices.size()%3||g.garment_indices.size()%3)return false;
    const auto& source=asset.vertex_streams[g.stream];
    if(source.empty()||source.size()>32768)return false; // also inside existing pair audit budget
    // Loader's signed contact subset need not cover all masked body-slot
    // triangles. The widened physical audit may not invent a UV at any
    // referenced body or garment corner, including outside that subset.
    const auto has_uv=[&](auto id){
        return id<source.size()&&source[id].uv0&&std::ranges::all_of(*source[id].uv0,[](float q){return std::isfinite(q);});
    };
    std::vector<bool> body_vertices(source.size());
    for(auto id:g.body_indices){if(!has_uv(id))return false;body_vertices[id]=true;}
    for(auto id:g.garment_indices)if(!has_uv(id)||body_vertices[id])return false;
    bool body=false,garment=false;
    std::optional<std::uint32_t> skin;
    std::vector<std::uint32_t> garment_indices;
    std::vector<std::array<std::uint32_t,3>> body_triangles;
    for(const auto& p:asset.primitives)
    {
        if(p.vertex_stream==g.stream&&!p.camera_morphs.empty())return false;
        if(p.material!=g.body_slot&&p.material!=g.material_slot)continue;
        if(p.vertex_stream!=g.stream||p.skin>=asset.skins.size()||(skin&&*skin!=p.skin)||p.indices.empty()||p.indices.size()%3||
            !std::ranges::all_of(p.indices,has_uv))return false;
        skin=p.skin;body|=p.material==g.body_slot;garment|=p.material==g.material_slot;
        if(p.material==g.material_slot)garment_indices.insert(garment_indices.end(),p.indices.begin(),p.indices.end());
        else for(std::size_t k=0;k<p.indices.size();k+=3)body_triangles.push_back({p.indices[k],p.indices[k+1],p.indices[k+2]});
    }
    if(!body||!garment||garment_indices!=g.garment_indices)return false;
    std::ranges::sort(body_triangles);
    for(std::size_t k=0;k<g.body_indices.size();k+=3)
        if(!std::ranges::binary_search(body_triangles,std::array{g.body_indices[k],g.body_indices[k+1],g.body_indices[k+2]}))return false;
    return true;
}
