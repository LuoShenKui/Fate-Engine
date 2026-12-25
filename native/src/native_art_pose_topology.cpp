#include "native_art_pose_topology.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace {
using V=std::array<double,3>;
V sub(const std::array<float,3>& a,const std::array<float,3>& b)
{return {double(a[0])-b[0],double(a[1])-b[1],double(a[2])-b[2]};}
V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
}
std::optional<ArtPoseTopologyResult> MeasureArtPoseSkinTopology(const SkinnedCharacter& asset,
    std::span<const CharacterMatrix> original,std::span<const CharacterMatrix> candidate)
{
    if(original.size()!=asset.node_parents.size()||candidate.size()!=original.size())return {};
    ArtPoseTopologyResult result{};
    using Point=std::array<float,3>;
    std::vector<bool> changed_node(original.size());
    for(std::size_t i=0;i<original.size();++i)changed_node[i]=original[i]!=candidate[i];
    struct Stream{std::vector<std::optional<Point>> before,after;std::vector<bool> affected;};
    std::map<std::pair<std::uint32_t,std::uint32_t>,Stream> streams;
    for(const auto& p:asset.primitives)
    {
        if(p.vertex_stream>=asset.vertex_streams.size()||p.skin>=asset.skins.size()||
            p.indices.size()%3)return {};
        const auto& vertices=asset.vertex_streams[p.vertex_stream];
        const auto& skin=asset.skins[p.skin];
        auto [entry,new_stream]=streams.try_emplace({p.vertex_stream,p.skin});
        auto& s=entry->second;
        if(new_stream)
        {
            s.before.resize(vertices.size());s.after.resize(vertices.size());s.affected.resize(vertices.size());
            for(std::size_t i=0;i<vertices.size();++i)
            {
                const auto& v=vertices[i];
                for(std::size_t k=0;k<v.joints.size();++k)
                {
                    if(v.weights[k]==0.F)continue;
                    if(v.joints[k]>=skin.size()||skin[v.joints[k]].node>=changed_node.size())return {};
                    s.affected[i]=s.affected[i]||changed_node[skin[v.joints[k]].node];
                }
            }
        }
        const auto ensure=[&](std::uint32_t i){
            if(s.before[i])return true;
            s.before[i]=SkinPosition(vertices[i],skin,original);
            if(!s.before[i])return false;
            s.after[i]=s.affected[i]?SkinPosition(vertices[i],skin,candidate):s.before[i];
            return s.after[i].has_value();
        };
        for(std::size_t k=0;k<p.indices.size();k+=3)
        {
            const auto a=p.indices[k],b=p.indices[k+1],c=p.indices[k+2];
            if(a>=vertices.size()||b>=vertices.size()||c>=vertices.size())return {};
            ++result.tested;
            if(!s.affected[a]&&!s.affected[b]&&!s.affected[c])continue;
            if(!ensure(a)||!ensure(b)||!ensure(c))return {};
            if(s.before[a]==s.after[a]&&s.before[b]==s.after[b]&&s.before[c]==s.after[c])continue;
            ++result.changed;
            const auto old=cross(sub(*s.before[b],*s.before[a]),sub(*s.before[c],*s.before[a]));
            const auto now=cross(sub(*s.after[b],*s.after[a]),sub(*s.after[c],*s.after[a]));
            const auto a2=dot(old,old),b2=dot(now,now);
            if(!std::isfinite(a2)||!std::isfinite(b2))return {};
            // Tiny baseline triangles below 1e-12 square metres are already
            // degenerate for this skin audit. They are not silently counted
            // as valid: only if both remain tiny is no new defect counted.
            constexpr double epsilon=1e-24;
            if(a2<=epsilon||b2<=epsilon)
            {
                if((a2<=epsilon)!=(b2<=epsilon))++result.degenerate_changed;
                continue;
            }
            if(dot(old,now)<=0.)++result.flipped;
            if(b2<a2*.09||b2>a2*9.)++result.area_outside;
        }
    }
    return result;
}
