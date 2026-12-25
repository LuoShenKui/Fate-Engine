#include "native_stop_swing_clearance.h"
#include <iostream>
static CharacterMatrix M(float x,float y,float z)
{return {1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1};}
static float Distance(const CharacterMatrix&a,const CharacterMatrix&b)
{return std::hypot(a[12]-b[12],a[13]-b[13],a[14]-b[14]);}
int main()
{
    using R=NativeStopSwingClearance::Result;
    const std::array<std::optional<std::uint32_t>,8> p{std::nullopt,0,1,2,0,4,5,3};
    const std::array<std::array<std::uint32_t,3>,2> c{{{1,2,3},{4,5,6}}};
    const std::vector<CharacterMatrix> base{M(0,0,0),M(-.1F,.85F,0),M(-.07F,.52F,.16F),M(0,.29F,0),
        M(.1F,.85F,0),M(.07F,.48F,.1F),M(.025F,.04F,0),M(0,.25F,.04F)};
    NativeStopSwingClearance s;
    if(s.Bind(p,c,.07F)||!s.Bind(p,c,.03F))return 1;
    auto pose=base;
    if(s.AdvanceAndApply(pose,1.F/60.F,true,false,true,true)!=R::Unchanged||pose!=base)return 2;
    for(unsigned i=1;i<=11;++i)
    {
        pose=base;
        const auto result=s.AdvanceAndApply(pose,1.F/60.F,false,true,true,true);
        if(i==11){if(result!=R::Unchanged||pose!=base)return 3;break;}
        if(result!=R::Applied||s.Side()!=0||pose[3][12]>=base[3][12]||
            std::abs(pose[3][13]-base[3][13])>1e-5F||pose[0]!=base[0]||pose[4]!=base[4]||pose[5]!=base[5]||pose[6]!=base[6]||
            std::abs(Distance(pose[1],pose[2])-Distance(base[1],base[2]))>1e-5F||
            std::abs(Distance(pose[2],pose[3])-Distance(base[2],base[3]))>1e-5F)return 4;
        if(i==4&&std::abs(pose[3][12]+.03F)>1e-4F)return 5;
        for(unsigned k=0;k<12;++k)if(pose[3][k]!=base[3][k]||pose[7][k]!=base[7][k])return 6;
    }
    s.Reset();pose=base;
    s.AdvanceAndApply(pose,1.F/60.F,true,false,true,true);
    if(s.AdvanceAndApply(pose,1.F/60.F,false,true,true,true,[](auto){return false;})!=R::ConstraintRejected||pose!=base)return 7;
    if(s.AdvanceAndApply(pose,1.F/60.F,false,true,false,true)!=R::Unchanged||pose!=base)return 8;
    auto reverse=base;std::swap(reverse[3][13],reverse[6][13]);reverse[2]=M(-.07F,.47F,.1F);reverse[5]=M(.06F,.52F,.16F);
    // Rebuild symmetric segment geometry and swap the lifted side.
    reverse[3][12]=-.025F;reverse[6][12]=0.F;reverse[7]=M(-.025F,0,.04F);
    s.Reset();pose=reverse;s.AdvanceAndApply(pose,1.F/60.F,true,false,true,true);
    if(s.AdvanceAndApply(pose,1.F/60.F,false,true,true,true)!=R::Applied||s.Side()!=1||pose[6][12]<=reverse[6][12]||pose[3]!=reverse[3])return 9;
    auto wide=base;wide[3][12]=-.2F;wide[6][12]=.2F;
    s.Reset();pose=wide;s.AdvanceAndApply(pose,1.F/60.F,true,false,true,true);
    if(s.AdvanceAndApply(pose,1.F/60.F,false,true,true,true)!=R::Unchanged||pose!=wide)return 10;
    s.Reset();pose=base;s.AdvanceAndApply(pose,1.F/60.F,true,false,true,true);
    if(s.AdvanceAndApply(pose,1.F/60.F,false,true,true,true)!=R::Applied)return 11;
    auto shown=pose;pose=base;
    if(s.AdvanceAndApply(pose,1.F/60.F,false,true,true,false)!=R::Applied||pose!=shown)return 12;
    // A crossed ankle requires the authored reserve plus the signed
    // crossing distance, capped at the conservative six-centimeter bound.
    auto crossed=base;crossed[3][12]=.025F;crossed[6][12]=-.015F;
    s.Reset();pose=crossed;s.AdvanceAndApply(pose,1.F/60.F,true,false,true,true);
    for(unsigned i=1;i<=4;++i)
    {
        pose=crossed;
        if(s.AdvanceAndApply(pose,1.F/60.F,false,true,true,true)!=R::Applied||
            std::abs(s.EffectiveAmplitude()-.06F)>1e-6F||pose[6]!=crossed[6]||
            std::abs(pose[3][13]-crossed[3][13])>1e-5F)return 13;
    }
    if(std::abs(pose[3][12]-(crossed[3][12]-.06F))>1e-4F)return 14;
    s.Reset();if(s.EffectiveAmplitude()!=0)return 15;
    std::cout<<"Stop clearance: two directions, preserved support and lengths, 11 tick envelope, immutable held pose, reject and reset passed\n";
}
