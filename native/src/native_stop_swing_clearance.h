#pragma once
#include "native_skinned_character.h"
#include "native_support_foot.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <span>
#include <vector>

// Optional animation-only correction of a close-foot Move -> Idle transition.
// Select the lifted leg once on the actual transition, never a hard-coded
// gait phase, frame number, character name or model forward axis.
class NativeStopSwingClearance
{
    using P=SupportPoint;
    static P Add(P a,P b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
    static P Sub(P a,P b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
    static P Scale(P a,float t){return {a[0]*t,a[1]*t,a[2]*t};}
    static float Dot(P a,P b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
    static P Cross(P a,P b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
    static float Length(P a){return std::hypot(a[0],a[1],a[2]);}
    static P Pos(const CharacterMatrix& m){return {m[12],m[13],m[14]};}
    static bool Finite(P a){return std::isfinite(a[0])&&std::isfinite(a[1])&&std::isfinite(a[2]);}
    struct Rotation
    {
        P cross{};float divisor{};
        P Apply(P a)const{const auto c=Cross(cross,a);return Add(Add(a,c),Scale(Cross(cross,c),1.F/divisor));}
    };
    static std::optional<Rotation> Between(P a,P b)
    {
        const float x=Length(a),y=Length(b);
        if(!(x>1e-5F&&y>1e-5F)||!std::isfinite(x+y))return std::nullopt;
        a=Scale(a,1.F/x);b=Scale(b,1.F/y);
        const float d=1.F+Dot(a,b);
        if(!(d>1e-3F))return std::nullopt;
        return Rotation{Cross(a,b),d};
    }
public:
    enum class Result { Unchanged, Applied, ConstraintRejected, Invalid };
    static bool ValidAmplitude(float v){return std::isfinite(v)&&v>=.01F&&v<=.06F;}
    bool Bind(std::span<const std::optional<std::uint32_t>> parents,
        const std::array<std::array<std::uint32_t,3>,2>& chains,float amplitude,
        std::span<const std::uint32_t> protected_roots={})
    {
        if(!ValidAmplitude(amplitude)||parents.empty())return false;
        for(const auto& c:chains)
            if(c[0]>=parents.size()||c[1]>=parents.size()||c[2]>=parents.size()||
                c[0]==c[1]||c[1]==c[2]||c[0]==c[2]||parents[c[1]]!=c[0]||parents[c[2]]!=c[1])return false;
        std::vector<bool> protected_node(parents.size());
        for(auto n:protected_roots){if(n>=parents.size())return false;protected_node[n]=true;}
        std::vector<std::array<unsigned char,2>> roles(parents.size());
        for(std::size_t n=0;n<parents.size();++n)
        {
            bool protect=false;std::optional<std::size_t> cursor=n;
            for(std::size_t step=0;cursor;++step)
            {
                if(step>=parents.size()||*cursor>=parents.size())return false;
                protect|=protected_node[*cursor];
                for(unsigned s=0;s<2;++s)if(!roles[n][s])
                    for(unsigned j=0;j<3;++j)if(*cursor==chains[s][j])roles[n][s]=static_cast<unsigned char>(j+1);
                cursor=parents[*cursor];
            }
            if(roles[n][0]&&roles[n][1])return false;
            if(protect)
            {
                for(const auto& c:chains)if(std::ranges::find(c,n)!=c.end())return false;
                roles[n]={};
            }
        }
        roles_=std::move(roles);chains_=chains;amplitude_=amplitude;pending_.resize(parents.size());Reset();return true;
    }
    void Reset(){was_moving_=false;active_=false;elapsed_=weight_=effective_amplitude_=0;side_=0;direction_={};}
    float Weight()const{return weight_;}
    unsigned Side()const{return side_;}
    float EffectiveAmplitude()const{return effective_amplitude_;}
    // Advance logical exposure time while maintaining the last support-side
    // decision. Hold/hitstop is handled by the caller not advancing this clock.
    Result AdvanceAndApply(std::span<CharacterMatrix> pose,float dt,bool moving,bool idle,bool eligible,bool publication,
        const std::function<bool(std::span<const CharacterMatrix>)>& accepts={})
    {
        if(pose.size()!=roles_.size()||!std::isfinite(dt)||dt<0||dt>.25F)return Result::Invalid;
        if(!eligible||!idle)
        {
            Reset();was_moving_=eligible&&moving;return Result::Unchanged;
        }
        if(was_moving_&&!active_)
        {
            const auto l=Pos(pose[chains_[0][2]]),r=Pos(pose[chains_[1][2]]);
            auto axis=Sub(Pos(pose[chains_[0][0]]),Pos(pose[chains_[1][0]]));axis[1]=0;
            const float len=Length(axis);
            if(!Finite(l)||!Finite(r)||!std::isfinite(len)||len<=1e-5F)return Result::Invalid;
            axis=Scale(axis,1.F/len);
            const auto gap=Sub(l,r);
            // A close lateral landing (or crossed legs) is risky. A widely
            // separated stance or ambiguous lifted foot is left pixel-exact.
            if(Dot(gap,axis)<.10F&&std::abs(gap[1])>=.06F)
            {
                side_=gap[1]>0?0U:1U;direction_=Scale(axis,side_==0?1.F:-1.F);
                // The lift foot sometimes starts on the wrong side of the
                // support foot. Retain the authored lateral reserve, plus
                // enough bounded offset to recover that signed crossing.
                effective_amplitude_=std::min(.06F,amplitude_+std::max(0.F,-Dot(gap,axis)));
                active_=true;elapsed_=0;
            }
        }
        was_moving_=false;
        if(!active_)return Result::Unchanged;
        elapsed_+=dt;
        constexpr float peak=4.F/60.F,end=11.F/60.F;
        if(publication)
        {
            const auto u=std::clamp(elapsed_<=peak?elapsed_/peak:(end-elapsed_)/(end-peak),0.F,1.F);
            weight_=u*u*(3.F-2.F*u);
        }
        if(weight_<=1e-6F)
        {
            if(elapsed_>=end){active_=false;weight_=effective_amplitude_=0;}
            return Result::Unchanged;
        }
        const auto& c=chains_[side_];
        const SupportLeg old{Pos(pose[c[0]]),Pos(pose[c[1]]),Pos(pose[c[2]])};
        const auto target=Add(old.ankle,Scale(direction_,effective_amplitude_*weight_));
        const auto solved=SolveSupportLeg(old,target,effective_amplitude_+.0001F);
        if(!solved||Length(Sub(solved->ankle,target))>1e-4F||std::abs(solved->ankle[1]-old.ankle[1])>1e-4F)
            return Result::ConstraintRejected;
        const auto upper=Between(Sub(old.knee,old.hip),Sub(solved->knee,solved->hip));
        const auto lower=Between(Sub(old.ankle,old.knee),Sub(solved->ankle,solved->knee));
        if(!upper||!lower)return Result::ConstraintRejected;
        std::ranges::copy(pose,pending_.begin());
        for(std::size_t n=0;n<pose.size();++n)
        {
            const unsigned role=roles_[n][side_];if(!role)continue;
            auto& out=pending_[n];const auto& in=pose[n];
            const auto p=Pos(in);
            const auto translation=role==1?Add(solved->hip,upper->Apply(Sub(p,old.hip))):
                role==2?Add(solved->knee,lower->Apply(Sub(p,old.knee))):Add(solved->ankle,Sub(p,old.ankle));
            if(!Finite(translation))return Result::Invalid;
            if(role<3)for(unsigned j=0;j<3;++j)
            {
                P v{in[j*4],in[j*4+1],in[j*4+2]};
                v=role==1?upper->Apply(v):lower->Apply(v);
                if(!Finite(v))return Result::Invalid;
                for(unsigned k=0;k<3;++k)out[j*4+k]=v[k];
            }
            for(unsigned k=0;k<3;++k)out[12+k]=translation[k];
        }
        if(accepts&&!accepts(pending_))return Result::ConstraintRejected;
        std::ranges::copy(pending_,pose.begin());return Result::Applied;
    }
private:
    std::array<std::array<std::uint32_t,3>,2> chains_{};
    std::vector<std::array<unsigned char,2>> roles_;
    std::vector<CharacterMatrix> pending_;
    float amplitude_{},effective_amplitude_{},elapsed_{},weight_{};bool was_moving_{},active_{};unsigned side_{};P direction_{};
};
