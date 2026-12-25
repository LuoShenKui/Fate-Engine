#include "native_garment_layers.h"
#include "native_presented_cloth_ticks.h"
#include <iostream>
#include <vector>
#include <cmath>
using namespace fate::npr;
using V=ContactVec3;
using I=std::uint32_t;

int body_smooth_control()
{
    // Fixed body triangle is well behind the sampled garment patch.
    // Artificial localized outward body-correction spike is an explicit
    // quality positive control, not a claim of real body penetration.
    std::vector<ContactVec3> raw{{.1F,0,0},{.1F,1,0},{.1F,0,1},
        {.4F,.80F,0},{.4F,.80F,.01F},{.4F,.81F,0},{.4F,.81F,.01F}};
    auto legacy=raw;legacy[3][0]+=.012F;
    const std::array<std::uint32_t,3> body{0,1,2};
    const std::array<std::uint32_t,6> inner{3,4,5,4,6,5};
    std::vector<ContactUv> uv(raw.size());
    std::array<std::uint8_t,1> pixel{255};
    GarmentContactSettings settings{1.04F,.1F,.003F,.06F,30};
    auto before=legacy;
    auto result=SmoothUnderLayerBodyCorrection(legacy,raw,raw,uv,body,inner,{pixel,1,1,128},settings,.30F);
    if(!result||!result->accepted||result->edge_before<.3F||result->edge_after>=result->edge_before||
        result->body_pairs||legacy[3][0]<before[3][0]||legacy[0]!=raw[0]||legacy[1]!=raw[1]||legacy[2]!=raw[2])return 21;
    // Small neutral path remains exact.
    auto neutral=raw;
    auto no=SmoothUnderLayerBodyCorrection(neutral,raw,raw,uv,body,inner,{pixel,1,1,128},settings,.30F);
    if(!no||!no->accepted||neutral!=raw)return 22;
    auto invalid=before;
    if(SmoothUnderLayerBodyCorrection(invalid,raw,raw,uv,body,inner,{pixel,1,1,128},settings,.7F)||invalid!=before)return 23;
    std::cout<<"Body correction spike edge strain "<<result->edge_before<<" -> "<<result->edge_after<<"; required displacement preserved, fixed body exact, no new contact.\n";
    return 0;
}

int coupled_control()
{
    std::vector<V> mesh;
    auto shell=[&](float r){
        const I n=mesh.size();
        mesh.insert(mesh.end(),{{-r,.35F,-r},{r,.35F,-r},{r,.35F,r},{-r,.35F,r},
            {-r,.55F,-r},{r,.55F,-r},{r,.55F,r},{-r,.55F,r}});
        std::vector<I> faces;
        for(I k=0;k<4;++k){auto j=(k+1)%4;faces.insert(faces.end(),{n+k,n+j,n+4+j,n+k,n+4+j,n+4+k});}
        return faces;
    };
    const auto body=shell(.2F),outer=shell(.5F);
    const I n=mesh.size();
    mesh.insert(mesh.end(),{{.515F,.45F,0},{.46F,.42F,.08F},{.46F,.49F,.08F},
        {.515F,.45F,0},{.46F,.49F,-.08F}});
    const std::vector<I> inner{n,n+1,n+2,n+3,n+2,n+4};
    const auto original=mesh;
    const std::vector<ContactUv> uv(mesh.size());
    const std::array<std::uint8_t,1> solid{255},empty{0};
    const GarmentContactMask mask{solid,1,1,128},no_mask{empty,1,1,128};
    const std::array<V,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
    const UnderGarmentLayerSettings settings{.4F,.003F,.04F,.12F,.25F,.04F};
    std::string_view reason;
    auto r=ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings,&reason);
    if(!r||!r->accepted||!r->outer_moved||!r->upper_pairs_before||r->upper_pairs_after||
        r->body_pairs_after||r->outer_body_after||r->outer_edge_after>=.5F||
        r->outer_flipped||r->outer_area_outside||mesh[n]!=mesh[n+3])
    {std::cerr<<"coupled failure "<<reason<<"\n";return 31;}
    for(I i=0;i<8;++i)if(mesh[i]!=original[i])return 32;
    auto stable=mesh;
    r=ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings);
    if(!r||!r->accepted||r->outer_moved||r->moved||mesh!=stable)return 33;
    auto invalid=settings;invalid.max_outward=.07F;
    mesh=original;
    if(ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,invalid)||mesh!=original)return 34;
    r=ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,no_mask,mask,{0,0,0},axes,settings);
    if(!r||r->accepted||mesh!=original)return 35;
    std::cout<<"Coupled layer acceptance, unchanged body, bounded outer compliance, neutral/rejection rollback.\n";
    return 0;
}
int opposite_edge_prestrain_control()
{
    std::vector<V> mesh;
    auto shell=[&](float r){
        const I n=mesh.size();
        mesh.insert(mesh.end(),{{-r,.35F,-r},{r,.35F,-r},{r,.35F,r},{-r,.35F,r},
            {-r,.55F,-r},{r,.55F,-r},{r,.55F,r},{-r,.55F,r}});
        std::vector<I> faces;
        for(I k=0;k<4;++k){auto j=(k+1)%4;faces.insert(faces.end(),{n+k,n+j,n+4+j,n+k,n+4+j,n+4+k});}
        return faces;
    };
    const auto body=shell(.2F);auto outer=shell(.5F);
    const I n=mesh.size();
    mesh.insert(mesh.end(),{{.515F,.45F,0},{.46F,.42F,.08F},{.46F,.49F,.08F},
        {.515F,.45F,0},{.46F,.49F,-.08F}});
    const std::vector<I> inner{n,n+1,n+2,n+3,n+2,n+4};
    const I k=mesh.size();
    // An adjacent visible face has a pre-strained short edge; its endpoints
    // are distant from the contacted area and therefore lack radial request.
    mesh.insert(mesh.end(),{{.76F,.45F,-.50F},{.76F,.47F,-.50F}});
    outer.insert(outer.end(),{9,k,k+1});
    auto rest=mesh;
    mesh[k+1][1]=.481F;
    const auto before=mesh;
    const std::vector<ContactUv> uv(mesh.size());
    const std::array<std::uint8_t,1> solid{255};
    const GarmentContactMask mask{solid,1,1,128};
    const std::array<V,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
    const UnderGarmentLayerSettings settings{.4F,.003F,.04F,.12F,.25F,.04F};
    std::string_view reason;
    auto r=ResolveUnderGarmentLayer(mesh,rest,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings,&reason);
    if(!r||!r->accepted||r->outer_edge_after>=.5F||r->outer_flipped||r->outer_area_outside||
        r->upper_pairs_after||r->body_pairs_after||r->outer_body_after>r->outer_body_before||
        r->max_outward>settings.max_outward+1e-6F||
        mesh[k]==before[k]||mesh[k+1]==before[k+1])return 51;
    for(I i=0;i<8;++i)if(mesh[i]!=before[i])return 52;
    // Same authored correction remains deterministic.
    const auto solved=mesh;mesh=before;
    r=ResolveUnderGarmentLayer(mesh,rest,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings);
    if(!r||!r->accepted||mesh!=solved)return 53;
    // Beyond the existing 5mm tangential allowance, fail atomically.
    mesh=before;mesh[k+1][1]=.510F;const auto severe=mesh;
    r=ResolveUnderGarmentLayer(mesh,rest,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings);
    if(!r||r->accepted||mesh!=severe)return 54;
    std::cout<<"Displaced face opposite-edge prestrain accepted below .5; excessive prestrain still rolls back.\n";
    return 0;
}

int deferred_tick_control()
{
    std::vector<int> pending{1,2,3};
    std::vector<int> called;
    const auto fail_second=[&](int tick){called.push_back(tick);return tick!=2;};
    if(ConsumePresentedClothTicks(pending,fail_second)||!pending.empty()||called!=std::vector<int>{1,2})return 41;
    if(!ConsumePresentedClothTicks(pending,fail_second)||called!=std::vector<int>{1,2})return 42;
    pending={4,5};
    if(!ConsumePresentedClothTicks(pending,[&](int tick){called.push_back(tick);return true;})||!pending.empty()||called!=std::vector<int>{1,2,4,5})return 43;
    std::cout<<"Deferred cloth ticks consume exactly once, including rejected batch and empty retry.\n";
    return 0;
}

int main()
{
    if(const auto r=opposite_edge_prestrain_control())return r;
    // Only a signed, deliberately unsimulated Plain exposure skips the solver.
    // Every authored or simulated exposure, and all legacy contacts, still solve.
    for(bool follows:{false,true})for(bool simulated:{false,true})for(bool plain:{false,true})
        if(ResolveSignedUnderLayerForExposure(follows,simulated,plain)!=
            !(follows&&!simulated&&plain))return 37;
    if(const int result=deferred_tick_control())return result;
    if(const int result=body_smooth_control())return result;
    if(const int result=coupled_control())return result;
    std::vector<V> mesh;
    auto shell=[&](float r){
        const I n=mesh.size();
        mesh.insert(mesh.end(),{{-r,0,-r},{r,0,-r},{r,0,r},{-r,0,r},{-r,1,-r},{r,1,-r},{r,1,r},{-r,1,r}});
        std::vector<I> faces;
        for(I k=0;k<4;++k){auto j=(k+1)%4;faces.insert(faces.end(),{n+k,n+j,n+4+j,n+k,n+4+j,n+4+k});}
        return faces;
    };
    const auto body=shell(.2F),outer=shell(.5F);
    const I n=mesh.size();
    mesh.insert(mesh.end(),{{.55F,.5F,0.F},{.45F,.4F,.1F},{.45F,.6F,.1F},{.55F,.5F,0.F},{.45F,.6F,-.1F}});
    const std::vector<I> inner{n,n+1,n+2,n+3,n+2,n+4};
    const auto original=mesh;
    std::vector<ContactUv> uv(mesh.size());
    const std::array<std::uint8_t,1> solid{255},empty{0};
    const GarmentContactMask mask{solid,1,1,128},no_mask{empty,1,1,128};
    const std::array<V,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
    const UnderGarmentLayerSettings settings{.3F,.005F,.06F};
    auto r=ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings);
    if(!r||!r->accepted||!r->upper_pairs_before||r->upper_pairs_after||r->body_pairs_after||r->moved<2||r->moved>5||
        mesh[n]!=mesh[n+3]||std::abs(mesh[n][0]-.495F)>1e-5F)return 1;
    for(I i=0;i<n;++i)if(mesh[i]!=original[i])return 2;
    auto corrected=mesh;
    r=ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings);
    if(!r||!r->accepted||r->moved||mesh!=corrected)return 3;
    mesh=original;r=ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,{.3F,.005F,.02F});
    if(r||mesh!=original)return 4;
    r=ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,no_mask,mask,{0,0,0},axes,settings);
    if(!r||r->accepted||r->missing!=5||mesh!=original)return 5;
    if(ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,{.3F,.025F,.06F})||mesh!=original)return 6;
    auto broken=original;broken[n+3][0]+=.001F;
    auto snapshot=broken;
    if(ResolveUnderGarmentLayer(broken,original,uv,outer,body,inner,mask,mask,{0,0,0},axes,settings)||broken!=snapshot)return 7;
    auto badAxes=axes;badAxes[0][0]=2;
    if(ResolveUnderGarmentLayer(mesh,original,uv,outer,body,inner,mask,mask,{0,0,0},badAxes,settings)||mesh!=original)return 8;
    std::cout<<"Under-layer radial order, seam welding, body/outer fixed, exact no-op and invalid/missing/conflict rollback verified.\n";
}
