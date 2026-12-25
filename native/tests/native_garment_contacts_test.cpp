#include "native_garment_contacts.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <vector>

using namespace fate::npr;
int main()
{
    const std::vector<ContactVec3> rest{
        {0.F,-.04F,-.04F},{0.F,.04F,-.04F},{0.F,0.F,.04F},
        {-.01F,-.01F,-.01F},{.01F,.01F,-.01F},{.01F,0.F,.01F},
        {0.2F,0.F,0.F}};
    const std::vector<ContactUv> uv(rest.size(),{.5F,.5F});
    const std::array<std::uint32_t,3> body{0,1,2},garment{3,4,5},shared{0,4,5};
    const std::array<std::uint8_t,4> visible{255,255,255,255},hidden{};
    const std::array<ContactVec3,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
    const std::array<GarmentContactAxis,1> thigh{{{{-.04F,-.1F,0.F},{-.04F,.1F,0.F}}}};
    const GarmentContactSettings settings{.15F,.05F,.003F,.06F,30};
    const ContactVec3 pelvis{-.1F,0.F,0.F};
    const auto audit=MeasureGarmentSurfaceContacts(rest,uv,body,garment,{visible,2,2,128});
    const auto masked_audit=MeasureGarmentSurfaceContacts(rest,uv,body,garment,{hidden,2,2,128});
    if (!audit||*audit!=1||!masked_audit||*masked_audit||
        MeasureGarmentSurfaceContacts(rest,uv,body,shared,{visible,2,2,128})||
        MeasureGarmentSurfaceContacts(rest,uv,body,garment,{visible,3,2,128})) return 14;
    auto pose=rest;
    const auto corrected=ResolveGarmentContacts(pose,rest,uv,body,garment,{visible,2,2,128},pelvis,axes,thigh,settings);
    if (!corrected || corrected->initial_pairs!=1 || corrected->remaining_pairs!=0 ||
        corrected->moved_vertices!=3 || corrected->max_displacement>.06001F ||
        pose[0]!=rest[0] || pose[1]!=rest[1] || pose[2]!=rest[2] || pose[6]!=rest[6])
        return 1;
    const auto clear_audit=MeasureGarmentSurfaceContacts(pose,uv,body,garment,{visible,2,2,128});
    if (!clear_audit||*clear_audit) return 15;
    std::vector<ContactVec3> seed(rest.size());
    for (std::size_t i=0;i<rest.size();++i)
        for (std::size_t c=0;c<3;++c) seed[i][c]=pose[i][c]-rest[i][c];
    auto held=rest;
    const auto held_result=ResolveGarmentContacts(held,rest,uv,body,garment,{visible,2,2,128},pelvis,axes,thigh,settings,seed);
    if (!held_result || held_result->initial_pairs!=1 || held_result->remaining_pairs!=0 || held!=pose)
        return 8;
    auto neutral_seed=pose;
    const auto seed_ignored=ResolveGarmentContacts(neutral_seed,rest,uv,body,garment,{visible,2,2,128},pelvis,axes,thigh,settings,seed);
    if (!seed_ignored || seed_ignored->initial_pairs!=0 || neutral_seed!=pose) return 9;
    auto invalid_seed=rest;
    if (ResolveGarmentContacts(invalid_seed,rest,uv,body,garment,{visible,2,2,128},pelvis,axes,thigh,settings,std::span<const ContactVec3>(seed).first(1)) || invalid_seed!=rest)
        return 10;
    auto no_contact=pose;
    const auto neutral=ResolveGarmentContacts(no_contact,rest,uv,body,garment,{visible,2,2,128},pelvis,axes,thigh,settings);
    if (!neutral || neutral->initial_pairs!=0 || neutral->remaining_pairs!=0 || no_contact!=pose) return 2;
    pose=rest;
    const auto masked=ResolveGarmentContacts(pose,rest,uv,body,garment,{hidden,2,2,128},pelvis,axes,thigh,settings);
    if (!masked || masked->initial_pairs!=0 || pose!=rest) return 3;
    if (ResolveGarmentContacts(pose,rest,uv,body,shared,{visible,2,2,128},pelvis,axes,thigh,settings)||pose!=rest) return 4;
    auto invalid=settings;invalid.max_iterations=100;
    if (ResolveGarmentContacts(pose,rest,uv,body,garment,{visible,2,2,128},pelvis,axes,thigh,invalid)||pose!=rest) return 5;
    if (ResolveGarmentContacts(pose,rest,uv,body,garment,{visible,3,2,128},pelvis,axes,thigh,settings)||pose!=rest) return 6;
    auto limited=settings;limited.max_displacement=.003F;limited.max_iterations=1;
    const auto residual=ResolveGarmentContacts(pose,rest,uv,body,garment,{visible,2,2,128},pelvis,axes,thigh,limited);
    if (!residual || residual->remaining_pairs!=1 || residual->max_displacement>.00301F) return 7;
    // High hem on an ordinary move is recovered in pelvis-local up only;
    // accepted art delta is kept unchanged on a held exposure.
    std::vector<ContactVec3> hem_rest{{0,.70F,-.10F},{0,1.F,-.10F},{0,.85F,.10F},
        {.20F,.75F,-.02F},{.21F,.76F,.02F},{.20F,.75F,.04F},{.30F,.80F,0}};
    auto hem_pose=hem_rest;
    for (auto i:garment) hem_pose[i][1]+=.20F;
    auto raw=hem_pose;
    const GarmentContactSettings hem_settings{1.045F,.10F,.003F,.06F,30};
    const ContactVec3 hem_pelvis{0,.935F,0};
    const std::array<GarmentContactAxis,1> hem_thigh{{{{-.04F,.70F,0},{-.04F,1.F,0}}}};
    std::vector<ContactVec3> art_delta;
    auto hem=ResolveGarmentHemArt(hem_pose,raw,hem_rest,uv,body,garment,{visible,2,2,128},
        hem_pelvis,hem_pelvis,axes,hem_thigh,hem_settings,.045F,false,art_delta);
    if(!hem||hem->fallback||hem->moved_vertices!=3||hem_pose==raw||
        hem_pose[0]!=raw[0]||hem_pose[1]!=raw[1]||hem_pose[2]!=raw[2]||hem_pose[6]!=raw[6])return 11;
    auto art_held=raw;
    const auto held_art=ResolveGarmentHemArt(art_held,raw,hem_rest,uv,body,garment,{visible,2,2,128},
        hem_pelvis,hem_pelvis,axes,hem_thigh,hem_settings,.045F,true,art_delta);
    if(!held_art||held_art->fallback||art_held!=hem_pose)return 12;
    auto invalid_art=raw;
    if(ResolveGarmentHemArt(invalid_art,raw,hem_rest,uv,body,garment,{visible,2,2,128},
        hem_pelvis,hem_pelvis,axes,hem_thigh,hem_settings,.07F,false,art_delta)||invalid_art!=raw)return 13;
    std::cout<<"Garment contact and held hem art resolved, neutral and alpha-cutout preserved, invalid bindings rejected, bounded residual reported.\n";
}
