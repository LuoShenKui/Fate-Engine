#include "native_art_pose_scale.h"
#include <algorithm>
#include <cmath>

namespace {
using V=std::array<float,3>;
constexpr V one{1.F,1.F,1.F};
V col(const CharacterMatrix& m,int i){return {m[i],m[i+1],m[i+2]};}
void set(CharacterMatrix& m,int i,V v){std::copy(v.begin(),v.end(),m.begin()+i);}
V add(V a,V b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
V sub(V a,V b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V mul(V a,float x){return {a[0]*x,a[1]*x,a[2]*x};}
float dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
bool finite(const CharacterMatrix& m)
{
    return std::ranges::all_of(m,[](float x){return std::isfinite(x);})&&
        m[3]==0.F&&m[7]==0.F&&m[11]==0.F&&m[15]==1.F;
}
bool valid(const ArtPoseScaleTrack& t)
{
    if(t.keys.size()<2||t.keys.size()>256||t.keys.front().phase!=0.F||t.keys.back().phase!=1.F||
        (t.loop&&t.keys.front().scale!=t.keys.back().scale)||
        (t.interpolation!=ArtPoseScaleInterpolation::Hold&&t.interpolation!=ArtPoseScaleInterpolation::Linear))return false;
    float prev=-1.F;
    for(const auto& k:t.keys)
    {
        if(!std::isfinite(k.phase)||k.phase<=prev||k.phase<0.F||k.phase>1.F||
            !std::ranges::all_of(k.scale,[](float s){return std::isfinite(s)&&s>=.75F&&s<=1.25F;}))return false;
        prev=k.phase;
    }
    return true;
}
V sample(const ArtPoseScaleTrack& t,float phase,float weight)
{
    auto it=std::upper_bound(t.keys.begin(),t.keys.end(),phase,[](float d,const auto& k){return d<k.phase;});
    auto v=(it-1)->scale;
    if(it!=t.keys.end()&&t.interpolation==ArtPoseScaleInterpolation::Linear)
    {
        float f=(phase-(it-1)->phase)/(it->phase-(it-1)->phase);
        for(int i=0;i<3;++i)v[i]=std::lerp(v[i],it->scale[i],f);
    }
    for(int i=0;i<3;++i)v[i]=std::lerp(1.F,v[i],weight);
    return v;
}
}

bool NativeArtPoseScale::Bind(std::span<const std::optional<std::uint32_t>> parents,
    std::span<const ArtPoseScaleTrack> tracks,std::span<const std::uint32_t> protected_nodes)
{
    if(parents.empty()||parents.size()>65536||tracks.empty()||tracks.size()>32)return false;
    std::vector<std::vector<std::uint32_t>> children(parents.size());
    std::vector<std::uint32_t> all;
    for(std::uint32_t i=0;i<parents.size();++i)
    {
        if(!parents[i])all.push_back(i);
        else if(*parents[i]>=parents.size()||*parents[i]==i)return false;
        else children[*parents[i]].push_back(i);
    }
    for(std::size_t i=0;i<all.size();++i)
        for(auto c:children[all[i]])all.push_back(c);
    if(all.size()!=parents.size())return false; // cycles or disconnected cycle
    std::vector<bool> protected_mask(parents.size()),used(parents.size());
    for(auto n:protected_nodes){if(n>=parents.size()||protected_mask[n])return false;protected_mask[n]=true;}
    std::vector<BoundTrack> bound;
    for(const auto& t:tracks)
    {
        if(t.node>=parents.size()||!parents[t.node]||!valid(t))return false;
        BoundTrack b{t,{t.node}};
        for(std::size_t i=0;i<b.branch.size();++i)
        {
            auto n=b.branch[i];
            if(protected_mask[n]||used[n])return false;
            used[n]=true;
            for(auto c:children[n])b.branch.push_back(c);
        }
        bound.push_back(std::move(b));
    }
    tracks_=std::move(bound);nodes_=parents.size();return true;
}

ArtPoseScaleResult NativeArtPoseScale::Apply(std::span<CharacterMatrix> pose,float phase,float weight,
    const std::function<bool(std::span<const CharacterMatrix>)>& accepts_pose) const
{
    if(pose.size()!=nodes_||tracks_.empty()||!std::isfinite(phase)||phase<0.F||phase>1.F||
        !std::isfinite(weight)||weight<0.F||weight>1.F)return ArtPoseScaleResult::Invalid;
    if(weight==0.F)return ArtPoseScaleResult::Unchanged;
    std::vector<CharacterMatrix> next(pose.begin(),pose.end());
    bool changed=false;
    for(const auto& b:tracks_)
    {
        auto s=sample(b.track,phase,weight);
        if(s==one)continue;
        const auto& root=pose[b.track.node];
        if(!finite(root))return ArtPoseScaleResult::Invalid;
        const auto x=col(root,0),y=col(root,4),z=col(root,8),pivot=col(root,12);
        const auto cx=cross(y,z),cy=cross(z,x),cz=cross(x,y);
        const auto det=dot(x,cx);
        if(!std::isfinite(det)||std::abs(det)<1e-8F)return ArtPoseScaleResult::Invalid;
        // Transform a direction by W * diag(scale) * W^-1 about the authored
        // bone pivot; descendant translations and basis vectors follow it.
        const auto transform=[&](V v){
            return add(add(mul(x,dot(v,cx)/det*s[0]),mul(y,dot(v,cy)/det*s[1])),mul(z,dot(v,cz)/det*s[2]));
        };
        for(auto n:b.branch)
        {
            if(!finite(pose[n]))return ArtPoseScaleResult::Invalid;
            auto m=pose[n];
            for(int c=0;c<=8;c+=4)set(m,c,transform(col(m,c)));
            set(m,12,add(pivot,transform(sub(col(m,12),pivot))));
            if(!finite(m))return ArtPoseScaleResult::Invalid;
            next[n]=m;
        }
        changed=true;
    }
    if(!changed)return ArtPoseScaleResult::Unchanged;
    if(!accepts_pose||!accepts_pose(next))return ArtPoseScaleResult::ConstraintRejected;
    std::copy(next.begin(),next.end(),pose.begin());
    return ArtPoseScaleResult::Applied;
}
