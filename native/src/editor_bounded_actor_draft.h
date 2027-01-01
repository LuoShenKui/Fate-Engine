#pragma once
#include "native_edit_session.h"
#include "locomotion_surface_probe.h"
#include <map>
#include <set>
#include <algorithm>
#include <cmath>

// UI advisory checks; the native transaction is the authority for the
// complete saved dependency seal, supported profile and actual Recast routes.
inline std::string BoundedActorDraftBlockReason(const NativeEditSession& source,bool busy)
{
    if(busy)return "Finish the active editor operation before creating a draft.";
    if(!source.HasSource()||source.IsDirty())return "Save and reopen the local source Project before creating a draft.";
    if(source.Project().SelectedFidelity()!=source.SavedFidelity()||source.ActorOutlinePreview()||
       !source.PresentationMoodPreview().empty()||source.SceneKeyLightPreview()||
       source.SceneWindPreview()||source.SceneShadowPreview()||source.ActorKeyLightPreview()||
       source.ActorKeySpacePreview()||source.FaceKeyPreview())
        return "Apply or discard active presentation previews before creating a draft.";
    const auto& p=source.Project();
    if(p.empty_scene||!p.character||!p.character_binds_player||!p.player_spawn||!p.bricks.empty()||!p.additional_actors.empty())
        return "Draft requires one saved compatible player actor, no additional actors and no Bricks.";
    if(!p.character_locomotion||!p.character_walk_support||!p.character_locomotion->walk_cycle_meters)
        return "Draft requires saved authored locomotion, walk support chains and stride length.";
    return {};
}

// Same actual named-material uniqueness and heel/toe probe used by the
// existing routed support decoder. This is an explicit on-demand advisory
// list from the loaded source, never a signing or compatibility override.
inline std::vector<std::string> InspectBoundedDraftSoleChoices(const NativeProject& project,std::string& error)
{
    std::vector<std::string> choices;
    if(!project.character||!project.character_walk_support){error="No saved rig/walk support.";return choices;}
    const auto& c=*project.character;const auto& chains=*project.character_walk_support;
    if(chains[0].nodes[2]>=c.node_names.size()||chains[1].nodes[2]>=c.node_names.size()){
        error="Saved support foot nodes are invalid.";return choices;
    }
    const std::array<std::string_view,2> feet{c.node_names[chains[0].nodes[2]],c.node_names[chains[1].nodes[2]]};
    std::map<std::string,unsigned> names;
    for(const auto& material:c.materials)++names[material.name];
    std::set<std::string> candidates;
    for(const auto& primitive:c.primitives){
        if(!primitive.material||*primitive.material>=c.materials.size())continue;
        const auto& m=c.materials[*primitive.material];
        if(m.name.empty()||m.name.size()>256||names.at(m.name)!=1||m.alpha==CharacterMaterial::Alpha::Blend)continue;
        candidates.insert(m.name);
    }
    // Prevent a huge imported material catalog from turning an editor
    // inspection into an unbounded series of mesh scans. It is not a change
    // to native admission; report the unsupported UI catalog explicitly.
    if(candidates.size()>128){error="Too many material slots for this bounded sole inspection.";return choices;}
    for(const auto& name:candidates){LocomotionSurfaceProbe probe;if(probe.Bind(c,feet,name))choices.push_back(name);}
    error=choices.empty()?"No uniquely named saved material has distinct heel/toe surface markers on both feet.":std::string{};
    return choices;
}

inline bool BoundedDraftRowsReady(const std::vector<NativeBoundedActorDraftPeer>& peers,
    bool confirmed,const std::vector<std::string>& choices,std::string& error)
{
    if(!confirmed){error="Confirm the start and goal of every routed peer.";return false;}
    if(peers.size()>3){error="At most three routed peers.";return false;}
    std::set<std::string> ids{"primary"};
    for(const auto& p:peers){
        if(p.id.empty()||p.id.size()>64||!std::ranges::all_of(p.id,[](unsigned char c){
                return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';})||!ids.insert(p.id).second){
            error="Peer IDs must be unique lowercase a-z, 0-9, -, _; primary is reserved.";return false;
        }
        if(!std::ranges::all_of(p.start,[](float v){return std::isfinite(v);})||
           !std::ranges::all_of(p.goal,[](float v){return std::isfinite(v);})||p.start==p.goal){
            error="Each peer needs finite, different start and goal world coordinates.";return false;
        }
        if(std::ranges::find(choices,p.support_sole_material)==choices.end()){
            error="Choose an inspected sole material for each routed peer.";return false;
        }
    }
    error.clear();return true;
}
