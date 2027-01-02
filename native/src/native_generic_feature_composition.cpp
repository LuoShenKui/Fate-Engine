#include "native_generic_feature_composition.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace {
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
bool SameRig(const NativeVerifiedGenericCreator& a,const NativeVerifiedGenericCreator& b)
{
    const auto& s=a.Source();const auto& t=b.Source();
    const auto& x=a.Asset();const auto& y=b.Asset();
    return s.glb_sha256==t.glb_sha256&&s.material_sha256==t.material_sha256&&
        s.manifest_sha256==t.manifest_sha256&&s.plan_sha256==t.plan_sha256&&
        s.wrapper_sha256==t.wrapper_sha256&&a.Semantics()==b.Semantics()&&
        x.node_names==y.node_names&&x.node_parents==y.node_parents&&
        x.bind_local==y.bind_local&&x.bind_world==y.bind_world;
}
}
bool NativeGenericFeatureComposition::Configure(std::span<const Selection> requested,std::string& error)
{
    try {
        Need(!requested.empty()&&requested.size()<=3,"Select one to three reviewed feature clips.");
        std::vector<Selection> selection(requested.begin(),requested.end());
        std::ranges::sort(selection,{},&Selection::group);
        NativeGenericFeatureComposition candidate;
        std::set<std::uint32_t> occupied;
        std::set<std::string> groups,projects;
        std::vector<CharacterMotionClip> clips;
        for(const auto& s:selection)
        {
            Need(!s.group.empty()&&groups.insert(s.group).second&&
                projects.insert(s.reviewed_sha256).second,"Distinct reviewed feature groups and Project pins required.");
            Need(s.project.is_absolute()&&std::filesystem::canonical(s.project)==s.project,
                 "Canonical reviewed local Project path required.");
            const auto u=s.project.u8string();
            const std::string name(reinterpret_cast<const char*>(u.data()),u.size());
            auto owner=OpenReviewedGenericCreatorV2(name.c_str(),s.reviewed_sha256,error);
            if(!owner)return false;
            Need(candidate.owners_.empty()||SameRig(*candidate.owners_.front(),*owner),
                 "Feature clips must share the exact reviewed asset/material/semantic rig.");
            const auto& semantics=owner->Semantics();
            const auto group=std::ranges::find(semantics.groups,s.group,&NativeGenericRigSemantics::Group::id);
            Need(group!=semantics.groups.end(),"Select an exact reviewed semantic group.");
            const auto root=std::ranges::find(semantics.bones,group->root,&NativeGenericRigSemantics::Bone::node);
            Need(root!=semantics.bones.end()&&root->parent_id.has_value()&&!group->nodes.empty()&&
                 !group->protected_nodes.empty(),"Feature group must be a complete non-root deform subtree.");
            std::set<std::uint32_t> members(group->nodes.begin(),group->nodes.end());
            const auto& parents=owner->Asset().node_parents;
            Need(members.size()==group->nodes.size()&&members.contains(group->root)&&
                 group->nodes.size()+group->protected_nodes.size()==parents.size(),
                 "Exact complete reviewed feature subtree and complement required.");
            for(auto n:members)Need(n<parents.size()&&occupied.insert(n).second,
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
            Need(bool(owner->motion_)&&!owner->motion_->tracks.empty(),"Reviewed source motion absent.");
            for(const auto& t:owner->motion_->tracks)
                Need(members.contains(t.node)&&
                     std::ranges::find(semantics.bones,t.node,&NativeGenericRigSemantics::Bone::node)!=semantics.bones.end(),
                     "Actual clip track escapes its explicit semantic feature.");
            clips.push_back(*owner->motion_);
            candidate.sources_.push_back({s.group,owner->Source().project_sha256,owner->Source().motion_sha256,
                                          owner->motion_->duration_seconds});
            candidate.owners_.push_back(std::move(owner));
        }
        candidate.motion_=std::make_unique<NativeCharacterMotion>();
        Need(candidate.motion_->InitializeFeatureComposition(candidate.owners_.front()->Asset(),clips),
             "Actual authored feature tracks refused.");
        std::vector<Clock> zero;
        for(const auto& s:candidate.sources_)zero.push_back({s.group,0.F});
        if(!candidate.Sample(zero,error))return false;
        owners_.swap(candidate.owners_);sources_.swap(candidate.sources_);
        motion_.swap(candidate.motion_);current_.swap(candidate.current_);
        error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
bool NativeGenericFeatureComposition::Sample(std::span<const Clock> requested,std::string& error)
{
    try {
        Need(motion_&&!owners_.empty()&&requested.size()==sources_.size(),"Exact configured feature clock inventory required.");
        Frame next;next.clocks.assign(requested.begin(),requested.end());
        std::ranges::sort(next.clocks,{},&Clock::group);
        std::array<float,3> times{};
        for(std::size_t i=0;i<next.clocks.size();++i)
        {
            const auto& c=next.clocks[i];
            Need(c.group==sources_[i].group&&std::isfinite(c.seconds)&&c.seconds>=0.F,
                 "Exact feature clock ID and finite nonnegative time required.");
            times[i]=c.seconds;
        }
        Need(motion_->SampleFeatureComposition(std::span(times).first(sources_.size())),
             "Actual composed authored pose sample failed.");
        const auto pose=motion_->WorldPose();next.pose.assign(pose.begin(),pose.end());
        const auto& owner=*owners_.front();const auto& asset=owner.Asset();
        Need(next.pose.size()==asset.node_parents.size(),"Complete actual composed rig pose required.");
        next.skin=owner.Bind().skin;
        for(auto& row:next.skin)
        {
            const auto& vertices=asset.vertex_streams.at(row.stream);const auto& palette=asset.skins.at(row.skin);
            Need(vertices.size()==row.positions.size(),"Actual composed skin stream mismatch.");
            for(std::size_t j=0;j<vertices.size();++j)
            {
                auto v=SkinPosition(vertices[j],palette,next.pose);
                Need(v.has_value()&&std::ranges::all_of(*v,[](float x){return std::isfinite(x);}),
                     "Actual composed skin point failed.");
                row.positions[j]=*v;
            }
        }
        current_=std::move(next);error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}

bool NativeGenericFeatureComposition::MatchesInspectionSource(const NativeVerifiedGenericCreator& active)const noexcept
{
    try{
        return motion_&&current_&&!owners_.empty()&&owners_.size()==sources_.size()&&
            std::ranges::all_of(owners_,[&](const auto& owner){return owner&&SameRig(*owner,active);});
    }catch(...){return false;}
}
