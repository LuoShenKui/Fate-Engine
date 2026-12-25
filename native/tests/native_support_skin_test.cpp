#include "native_support_skin.h"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>

namespace
{
CharacterMatrix At(float x,float y,float z)
{
    return {1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1};
}
float Length(const CharacterMatrix& a,const CharacterMatrix& b)
{
    return std::hypot(a[12]-b[12],a[13]-b[13],a[14]-b[14]);
}
}

int main()
{
    using Node=std::optional<std::uint32_t>;
    const std::array<Node,9> parents{std::nullopt,0,1,2,3,1,0,6,7};
    constexpr SupportSkinChain chain{{1,2,3},{.2F,.4F,.03F},.08F};
    NativeSupportSkin skin,other;
    if (!skin.Bind(parents,chain) || !other.Bind(parents,{{6,7,8},{.7F,.9F,.03F},.08F}) ||
        !NativeSupportSkin::Disjoint(skin,other) || NativeSupportSkin::Disjoint(skin,skin)) return 1;
    auto bad=parents;
    bad[0]=5;
    if (skin.Bind(bad,chain) || skin.Bind(parents,{{1,2,4},chain.window,.08F})) return 2;
    const std::array base{At(0,0,0),At(0,.8F,0),At(0,.4F,.15F),At(0,0,0),
        At(.02F,0,.05F),At(0,.7F,.03F),At(.4F,.8F,0),At(.4F,.4F,.15F),At(.4F,0,0)};
    auto pose=base;
    constexpr float yaw=std::numbers::pi_v<float>*.5F;
    if (skin.Apply(pose,{0,0,0},yaw,.26F,true) || pose!=base) return 3;
    if (!skin.Apply(pose,{0,0,.05F},yaw,.26F,true) ||
        std::abs(pose[3][12]+.05F)>1e-5F || std::abs(pose[3][13])>1e-5F ||
        std::abs(pose[3][14])>1e-5F) return 4;
    for (int i=0;i<12;++i) if (pose[3][i]!=base[3][i] || pose[4][i]!=base[4][i]) return 5;
    for (const auto [a,b]:std::array{std::array{1,2},std::array{2,3},std::array{3,4},std::array{1,5}})
        if (std::abs(Length(pose[a],pose[b])-Length(base[a],base[b]))>1e-5F) return 6;
    for (int i: {0,6,7,8}) if (pose[i]!=base[i]) return 7;
    pose=base;
    if (skin.Apply(pose,{0,0,.07F},yaw,.26F,false) || pose!=base ||
        skin.Apply(pose,{0,0,.1F},yaw,.26F,true) || pose!=base ||
        skin.Apply(pose,{0,0,.13F},yaw,.26F,true,true) || pose!=base) return 8;
    skin.Apply(pose,{0,0,0},yaw,.26F,true);
    pose[5][0]=std::numeric_limits<float>::infinity();
    const auto invalid=pose;
    if (skin.Apply(pose,{0,0,.05F},yaw,.26F,true) || pose!=invalid) return 9;
    skin.Reset();
    pose=base;
    constexpr HeldSupportTiming publication{1.F/60.F,true}, held{1.F/60.F,false};
    skin.Apply(pose,{0,0,0},0,.26F,true,false,base,.18F,publication);
    if (!skin.Apply(pose,{0,0,.05F},0,.28F,true,false,base,.18F,held) ||
        skin.InRelease()) return 10;
    pose=base;
    if (!skin.Apply(pose,{0,0,.12F},0,.41F,true,false,base,.18F,held) ||
        !skin.InRelease() || std::abs(pose[3][14]+.06F)>1e-5F) return 11;
    for (const auto [a,b]:std::array{std::array{1,2},std::array{2,3}})
        if (std::abs(Length(pose[a],pose[b])-Length(base[a],base[b]))>1e-5F) return 12;
    for (int i: {0,6,7,8}) if (pose[i]!=base[i]) return 13;
    pose=base;
    if (skin.Apply(pose,{0,0,.17F},0,.43F,true,false,base,.18F,publication) ||
        skin.InRelease() || pose!=base) return 14;
    skin.Reset();
    skin.Apply(pose,{0,0,0},0,.26F,true,false,base,.18F,publication);
    skin.Apply(pose,{0,0,.05F},0,.28F,true,false,base,.18F,held);
    pose=base;
    if (skin.Apply(pose,{0,0,3},0,.41F,true,true,base,.18F,held) ||
        skin.InRelease() || pose!=base) return 15;
    // An abrupt authored placement on a publication while support is still active
    // must not jump the sole. Compare the horizontal world-space ankle, not
    // model-space travel (the actor continues moving).
    skin.Reset();
    pose=base;
    skin.Apply(pose,{0,0,0},0,.26F,true,false,base,.18F,publication);
    pose=base;
    if (!skin.Apply(pose,{0,0,.03F},0,.28F,true,false,base,.18F,held)) return 16;
    const float before=pose[3][14]+.03F;
    auto authored=base;
    // New pose moves the ankle backward by 25 cm; choose a valid leg and
    // maintain the rig's actual segment lengths in the corrected result.
    authored[3][14]=-.25F; authored[4][14]=-.20F;
    pose=authored;
    if (!skin.Apply(pose,{0,0,.06F},0,.30F,true,false,authored,.18F,publication)) return 17;
    if (std::abs(pose[3][14]+.06F-before)>.06001F) return 18;
    for (const auto [a,b]:std::array{std::array{1,2},std::array{2,3}})
        if (std::abs(Length(pose[a],pose[b])-Length(authored[a],authored[b]))>1e-5F) return 19;
    for (int i: {0,6,7,8}) if (pose[i]!=authored[i]) return 20;
    pose=authored;
    if (skin.Apply(pose,{0,0,.09F},0,.43F,true,false,authored,.18F,publication) ||
        skin.InRelease() || pose!=authored) return 21;
    // A skirt chain authored under an upper-leg bone must not be
    // overwritten by the 60 Hz leg solve; the leg itself still corrects.
    constexpr std::array<std::uint32_t,1> protected_branch{5};
    NativeSupportSkin composed;
    if (!composed.Bind(parents,chain,protected_branch)) return 22;
    pose=base;
    composed.Apply(pose,{0,0,0},0,.26F,true);
    pose=base;
    if (!composed.Apply(pose,{0,0,.05F},0,.26F,true) || pose[5]!=base[5] ||
        pose[3]==base[3]) return 23;
    constexpr std::array<std::uint32_t,1> invalid_branch{2};
    if (composed.Bind(parents,chain,invalid_branch)) return 24;
    NativeSupportSkin collision_limited;
    if (!collision_limited.Bind(parents,chain,protected_branch)) return 25;
    pose=base;
    collision_limited.Apply(pose,{0,0,0},0,.26F,true);
    pose=base;
    unsigned attempts=0;
    const auto collision_limit=[&](std::span<const CharacterMatrix> m){
        ++attempts;
        return std::abs(m[3][14]-base[3][14])<=.027F;
    };
    if (!collision_limited.Apply(pose,{0,0,.06F},0,.26F,true,false,{},0.F,std::nullopt,collision_limit) ||
        attempts<2 || std::abs(pose[3][14]-base[3][14])>.027F || pose[3]==base[3] || pose[5]!=base[5]) return 26;
    for (const auto [a,b]:std::array{std::array{1,2},std::array{2,3}})
        if (std::abs(Length(pose[a],pose[b])-Length(base[a],base[b]))>1e-5F) return 27;
    // New authored toe rotates while its ankle is planted; preserve the actual
    // local contact rather than letting the toe teleport at pose publication.
    auto toe_chain=chain;
    toe_chain.contact_offset_m={0,0,.12F};
    NativeSupportSkin toe_skin;
    if (!toe_skin.Bind(parents,toe_chain)) return 28;
    auto bad_offset=toe_chain;
    bad_offset.contact_offset_m={0,0,.401F};
    if (other.Bind(parents,bad_offset)) return 29;
    pose=base;
    toe_skin.Apply(pose,{0,0,0},0,.26F,true,false,base,.18F,publication);
    pose=base;
    if (!toe_skin.Apply(pose,{0,0,.03F},0,.28F,true,false,base,.18F,held)) return 30;
    const auto toe_before=std::array{pose[3][12],pose[3][14]+.03F+.12F};
    auto turned=base;
    turned[3][0]=0;turned[3][2]=1;turned[3][8]=-1;turned[3][10]=0;
    pose=turned;
    if (!toe_skin.Apply(pose,{0,0,.06F},0,.30F,true,false,turned,.18F,publication)) return 31;
    const auto toe_after=std::array{pose[3][12]-.12F,pose[3][14]+.06F};
    if (std::hypot(toe_after[0]-toe_before[0],toe_after[1]-toe_before[1])>.0041F) return 32;
    for (int i=0;i<12;++i) if (pose[3][i]!=turned[3][i]) return 33;
    for (const auto [a,b]:std::array{std::array{1,2},std::array{2,3}})
        if (std::abs(Length(pose[a],pose[b])-Length(turned[a],turned[b]))>1e-5F) return 34;
    auto tight_chain=toe_chain;
    tight_chain.max_planted_slip_mps=.12F;
    NativeSupportSkin tight;
    if (!tight.Bind(parents,tight_chain)) return 38;
    auto invalid_slip=tight_chain;invalid_slip.max_planted_slip_mps=.02F;
    if (other.Bind(parents,invalid_slip)) return 39;
    invalid_slip.max_planted_slip_mps=.25F;
    if (other.Bind(parents,invalid_slip)) return 40;
    invalid_slip.max_planted_slip_mps=std::numeric_limits<float>::quiet_NaN();
    if (other.Bind(parents,invalid_slip)) return 41;
    pose=base;tight.Apply(pose,{0,0,0},0,.26F,true,false,base,.18F,publication);
    pose=base;if (!tight.Apply(pose,{0,0,.03F},0,.28F,true,false,base,.18F,held)) return 42;
    const auto tight_before=std::array{pose[3][12],pose[3][14]+.03F+.12F};
    pose=turned;if (!tight.Apply(pose,{0,0,.06F},0,.30F,true,false,turned,.18F,publication)) return 43;
    const auto tight_after=std::array{pose[3][12]-.12F,pose[3][14]+.06F};
    if (std::hypot(tight_after[0]-tight_before[0],tight_after[1]-tight_before[1])>.0021F) return 44;
    for (int i=0;i<12;++i) if (pose[3][i]!=turned[3][i]) return 45;
    auto edge_chain=toe_chain;
    edge_chain.max_support_edge_slip_mps=.60F;
    NativeSupportSkin edge,legacy_edge;
    if (!edge.Bind(parents,edge_chain) || !legacy_edge.Bind(parents,toe_chain)) return 46;
    for (float invalid : {.23F,3.61F,std::numeric_limits<float>::quiet_NaN()})
    {
        auto v=edge_chain;v.max_support_edge_slip_mps=invalid;if(other.Bind(parents,v)) return 47;
    }
    const auto edge_run=[&](NativeSupportSkin& test)->std::optional<float> {
        auto p=base;
        test.Apply(p,{0,0,0},0,.26F,true,false,base,.18F,publication);
        p=base;
        if (!test.Apply(p,{0,0,.03F},0,.36F,true,false,base,.18F,held)) return {};
        const auto before=std::array{p[3][12],p[3][14]+.03F+.12F};
        p=turned;
        if (!test.Apply(p,{0,0,.06F},0,.39F,true,false,turned,.18F,publication)) return {};
        const auto after=std::array{p[3][12]-.12F,p[3][14]+.06F};
        for (int i=0;i<12;++i) if (p[3][i]!=turned[3][i]) return {};
        for (const auto [a,b]:std::array{std::array{1,2},std::array{2,3}})
            if (std::abs(Length(p[a],p[b])-Length(turned[a],turned[b]))>1e-5F) return {};
        const auto travel=std::hypot(after[0]-before[0],after[1]-before[1]);
        p=base;
        if (test.Apply(p,{0,0,.1F},0,.41F,true,false,base,.18F,publication) || p!=base) return {};
        return travel;
    };
    const auto old_edge=edge_run(legacy_edge),new_edge=edge_run(edge);
    if (!old_edge || !new_edge || *new_edge>.0101F || *old_edge<=*new_edge+.005F) return 48;
    // A collision callback rejects the original bend plane, but accepts a
    // small clockwise knee swivel at the exact requested ankle. No retreat
    // or length changes are allowed in the successful alternative.
    auto swivel_chain=chain;
    swivel_chain.max_knee_swivel_degrees=12.F;
    NativeSupportSkin swivel_skin;
    if (!swivel_skin.Bind(parents,swivel_chain)) return 35;
    pose=base;
    swivel_skin.Apply(pose,{0,0,0},0,.26F,true);
    pose=base;
    const auto avoid=[&](std::span<const CharacterMatrix> m){return std::abs(m[2][12])>.012F;};
    if (!swivel_skin.Apply(pose,{0,0,.05F},0,.26F,true,false,{},0.F,std::nullopt,avoid) ||
        swivel_skin.LastSolve().swivel_degrees==0.F || swivel_skin.LastSolve().retreat_steps!=0 ||
        std::abs(pose[3][14]+.05F)>1e-5F) return 36;
    for (const auto [a,b]:std::array{std::array{1,2},std::array{2,3}})
        if (std::abs(Length(pose[a],pose[b])-Length(base[a],base[b]))>1e-5F) return 37;
    // Signed surface feedback is explicit and local to each solve. A bounded
    // micro-lift must pass the actual staged surface gate before publication.
    NativeSupportSkin surface_skin;
    if(!surface_skin.Bind(parents,chain))return 49;
    SupportPoint origin{};
    unsigned samples=0;
    const SupportSurfaceFeedback surface{[&](std::span<const CharacterMatrix> m,std::uint32_t ankle)->std::optional<SupportPoint>{
        if(ankle!=3||m.size()!=base.size())return {};
        ++samples;
        return SupportPoint{m[4][12]+origin[0],m[4][13]+origin[1],m[4][14]+origin[2]};
    },.003F};
    const auto require_lift=[](std::span<const CharacterMatrix> m){
        return m[4][13]>=.0009F&&m[4][13]<=.0015F;
    };
    pose=base;
    surface_skin.Apply(pose,origin,0,.26F,true,false,base,.18F,publication,require_lift,&surface);
    origin[2]=.03F;pose=base;
    if(!surface_skin.Apply(pose,origin,0,.28F,true,false,base,.18F,held,require_lift,&surface)||
        samples<2||!require_lift(pose))return 50;
    for(const auto [a,b]:std::array{std::array{1,2},std::array{2,3}})
        if(std::abs(Length(pose[a],pose[b])-Length(base[a],base[b]))>1e-5F)return 51;
    for(int i:{0,6,7,8})if(pose[i]!=base[i])return 52;
    auto invalid_surface=surface;invalid_surface.max_lift_m=.004F;
    pose=base;
    if(surface_skin.Apply(pose,origin,0,.30F,true,false,base,.18F,publication,require_lift,&invalid_surface)||pose!=base)return 53;
    // Without the signed-surface option the legacy callback cannot cause
    // vertical movement: preserve existing behavior on the player path.
    surface_skin.Reset();origin={};pose=base;
    surface_skin.Apply(pose,origin,0,.26F,true,false,base,.18F,publication,require_lift);
    origin[2]=.03F;pose=base;
    if(surface_skin.Apply(pose,origin,0,.28F,true,false,base,.18F,held,require_lift)||pose!=base)return 54;
    std::cout<<"skin matrix correction preserves root, joint lengths, ankle/descendant axes, and unrelated chain\n";
}
