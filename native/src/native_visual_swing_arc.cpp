#include "native_visual_swing_arc.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
using V=std::array<float,3>;
V Column(const CharacterMatrix&m,int i){return {m[i],m[i+1],m[i+2]};}
V Add(V a,V b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
V Sub(V a,V b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V Mul(V a,float x){return {a[0]*x,a[1]*x,a[2]*x};}
float Dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V Cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
float Length(V a){return std::sqrt(Dot(a,a));}
void Set(CharacterMatrix&m,int i,V v){std::copy(v.begin(),v.end(),m.begin()+i);}
bool Finite(const CharacterMatrix&m){return std::ranges::all_of(m,[](float v){return std::isfinite(v);});}
constexpr float rad=std::numbers::pi_v<float>/180.F;
}
bool NativeVisualSwingArc::ValidStyle(VisualSwingArcStyle s)
{
    const bool forward=s.onset_degrees>=20.F && s.onset_degrees<=75.F &&
        s.cap_degrees>=s.onset_degrees+2.F && s.cap_degrees<=85.F;
    const bool rear=(s.backward_onset_degrees==0.F&&s.backward_cap_degrees==0.F)||
        (s.backward_onset_degrees>=10.F&&s.backward_onset_degrees<=60.F&&
         s.backward_cap_degrees>=s.backward_onset_degrees+2.F&&s.backward_cap_degrees<=75.F);
    return forward&&rear;
}
bool NativeVisualSwingArc::Bind(std::span<const std::optional<std::uint32_t>> parents,
    std::uint32_t upper,std::uint32_t lower,bool negative,VisualSwingArcStyle style)
{
    if(!ValidStyle(style)||parents.empty()||parents.size()>65536||
       upper>=parents.size()||lower>=parents.size()||!parents[upper]||
       parents[lower]!=upper||*parents[upper]>=parents.size())return false;
    std::vector<std::vector<std::uint32_t>> child(parents.size());
    for(std::uint32_t i=0;i<parents.size();++i)
        if(parents[i]){if(*parents[i]>=parents.size()||*parents[i]==i)return false;child[*parents[i]].push_back(i);}
    std::vector<std::uint32_t> out{upper};std::vector<bool> seen(parents.size());seen[upper]=true;
    for(std::size_t i=0;i<out.size();++i)
        for(auto n:child[out[i]]){if(seen[n])return false;seen[n]=true;out.push_back(n);}
    if(seen[*parents[upper]])return false;
    hip_=*parents[upper];upper_=upper;lower_=lower;size_=static_cast<std::uint32_t>(parents.size());
    negative_z_=negative;style_=style;descendants_=std::move(out);Reset();
    return true;
}
bool NativeVisualSwingArc::Disjoint(const NativeVisualSwingArc&a,const NativeVisualSwingArc&b)
{
    if(a.descendants_.empty()||b.descendants_.empty()||a.hip_!=b.hip_)return false;
    return std::ranges::none_of(a.descendants_,[&](auto i){return std::ranges::find(b.descendants_,i)!=b.descendants_.end();});
}
bool NativeVisualSwingArc::Apply(std::span<CharacterMatrix> pose,bool eligible,bool publication,
    const std::function<bool(std::span<const CharacterMatrix>)>& accepts_pose)
{
    retreated_=false;
    if(pose.size()!=size_||descendants_.empty())return false;
    if(!eligible){Reset();return true;}
    if(!Finite(pose[hip_])||!Finite(pose[upper_])||!Finite(pose[lower_]))return false;
    const auto& h=pose[hip_];auto x=Column(h,0),y=Column(h,4),z=Column(h,8);
    const auto det=Dot(x,Cross(y,z)),length=Length(x);
    if(std::abs(det)<1e-8F||length<1e-6F)return false;
    const auto v=Sub(Column(pose[lower_],12),Column(pose[upper_],12));
    const V local{Dot(v,Cross(y,z))/det,Dot(v,Cross(z,x))/det,Dot(v,Cross(x,y))/det};
    if(Length(local)<1e-5F)return false;
    const float flex=std::atan2(negative_z_?-local[2]:local[2],-local[1])/rad;
    raw_flex_=flex;
    const auto onset=style_.onset_degrees,range=style_.cap_degrees-onset;
    float desired=0.F;
    if(flex>onset)
        desired=publication?std::clamp(onset+range*std::tanh((flex-onset)/range)-flex,-30.F,0.F):std::min(applied_,0.F);
    else if(style_.backward_onset_degrees>0.F&&-flex>style_.backward_onset_degrees)
    {
        const auto rear=style_.backward_onset_degrees,span=style_.backward_cap_degrees-rear;
        desired=publication?std::clamp(-flex-rear-span*std::tanh((-flex-rear)/span),0.F,30.F):std::max(applied_,0.F);
    }
    if(std::abs(desired)<1e-5F){applied_=0.F;return true;}
    x=Mul(x,1.F/length);
    const auto origin=Column(pose[upper_],12);
    std::vector<CharacterMatrix> pending(pose.begin(),pose.end());
    for(const float fraction:{1.F,.75F,.5F,.25F})
    {
        const float applied=desired*fraction;
        const float radians=applied*rad*(negative_z_?1.F:-1.F),c=std::cos(radians),s=std::sin(radians);
        const auto rotate=[&](V v){return Add(Add(Mul(v,c),Mul(Cross(x,v),s)),Mul(x,Dot(x,v)*(1.F-c)));};
        for(auto node:descendants_)
        {
            if(!Finite(pose[node]))return false;
            auto m=pose[node];
            for(int col=0;col<=8;col+=4)Set(m,col,rotate(Column(m,col)));
            Set(m,12,Add(origin,rotate(Sub(Column(m,12),origin))));
            pending[node]=m;
        }
        if(!accepts_pose||accepts_pose(pending))
        {
            for(auto node:descendants_)pose[node]=pending[node];
            applied_=applied;retreated_=fraction<1.F;
            return true;
        }
    }
    applied_=0.F;retreated_=true;
    return true;
}
