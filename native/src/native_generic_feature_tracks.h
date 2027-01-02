#pragma once
#include "native_generic_rig_semantics.h"
#include "native_character_motion.h"
#include <algorithm>
#include <set>
#include <stdexcept>

// Shared semantic confinement only. No asset opening, clock, preview, runtime
// or signing authority. Callers must have independently verified exact source
// asset/plan/clip identities before calling. Local candidate occupied set is
// committed only after the entire group and actual clip are validated.
inline void ValidateNativeGenericFeatureTracks(const SkinnedCharacter& asset,
    const NativeGenericRigSemantics& semantics,std::string_view id,
    const CharacterMotionClip& clip,std::set<std::uint32_t>& occupied)
{
    const auto Need=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
    auto candidate=occupied;
    const auto group=std::ranges::find_if(semantics.groups,[&](const auto& g){return g.id==id;});
    Need(group!=semantics.groups.end(),"Select an exact reviewed semantic group.");
    const auto root=std::ranges::find(semantics.bones,group->root,&NativeGenericRigSemantics::Bone::node);
    Need(root!=semantics.bones.end()&&root->parent_id.has_value()&&!group->nodes.empty()&&
         !group->protected_nodes.empty(),"Feature group must be a complete non-root deform subtree.");
    std::set<std::uint32_t> members(group->nodes.begin(),group->nodes.end());
    const auto& parents=asset.node_parents;
    Need(members.size()==group->nodes.size()&&members.contains(group->root)&&
         group->nodes.size()+group->protected_nodes.size()==parents.size(),
         "Exact complete reviewed feature subtree and complement required.");
    for(auto n:members)Need(n<parents.size()&&candidate.insert(n).second,
         "Overlapping feature subtree refused.");
    std::set<std::uint32_t> complement(group->protected_nodes.begin(),group->protected_nodes.end());
    Need(complement.size()==group->protected_nodes.size(),"Duplicate protected feature node.");
    for(std::uint32_t n=0;n<parents.size();++n)
    {
        bool inside=false;
        // Already verified acyclic source; retain a bounded ascent.
        auto k=std::optional<std::uint32_t>{n};
        for(std::size_t steps=0;k;++steps)
        {
            Need(steps<parents.size()&&*k<parents.size(),"Invalid actual source ancestry.");
            if(*k==group->root){inside=true;break;}
            k=parents[*k];
        }
        Need(inside==members.contains(n)&&inside!=complement.contains(n),
             "Actual full subtree/protected node inventory differs.");
    }
    Need(!clip.tracks.empty(),"Reviewed source motion absent.");
    for(const auto& t:clip.tracks)
        Need(members.contains(t.node)&&
             std::ranges::find(semantics.bones,t.node,&NativeGenericRigSemantics::Bone::node)!=semantics.bones.end(),
             "Actual clip track escapes its explicit semantic feature.");
    occupied.swap(candidate);
}
