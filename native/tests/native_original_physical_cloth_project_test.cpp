#include "native_project.h"
#include "native_character_cloth.h"
#include "physics_world.h"
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <numbers>
#include <utility>

// Headless functional gate for signed single-player projects using the original
// continuous cloth / held support profile. Unsupported policies fail closed.
int main(int argc,char** argv)
{
    auto fail=[](const char* reason,int frame=-1){std::cerr<<"FAIL "<<reason<<" frame="<<frame<<'\n';return 1;};
    if(argc!=2)return fail("expected signed cooked Project path");
    std::string error;
    auto p=LoadNativeProject(argv[1],error);
    if(!p){std::cerr<<error<<'\n';return fail("signed Project load");}
    if(!p->character || !p->character_binds_player || !p->player_spawn || !p->character_locomotion ||
       !p->character_locomotion->walk_cycle_meters || !p->character_walk_support ||
       p->character_pose_hz!=12 || p->character_pose_hz_by_state || !p->character_spring_roots.empty() ||
       !p->additional_actors.empty() || p->character_turn_drive || p->character_turn_rate_degrees_per_second ||
       p->character_visual_swing_arc || !p->character_art_pose_scale.empty())return fail("unsupported Project profile");
    auto& ch=*p->character;
    if(ch.garment_contacts.size()!=1)return fail("expected one physical garment");
    auto& g=ch.garment_contacts[0];
    if(!g.jolt_cloth || g.jolt_follow_presented_pose || g.under_layer)return fail("unsupported garment profile");
    const auto prim=std::ranges::find_if(ch.primitives,[&](const auto& v){return v.vertex_stream==g.stream;});
    if(prim==ch.primitives.end())return fail("garment stream");
    const auto& stream=ch.vertex_streams[g.stream];
    const auto& skin=ch.skins[prim->skin];
    using V=fate::npr::ContactVec3;
    std::vector<V> rest,posed;
    std::vector<fate::npr::ContactUv> uv;
    for(auto& v:stream){rest.push_back(v.position);uv.push_back(v.uv0.value_or(fate::npr::ContactUv{}));}
    bx::DefaultAllocator allocator;
    const auto& image=ch.images[g.mask_image];
    auto* rgba=bimg::imageParse(&allocator,image.encoded.data(),static_cast<std::uint32_t>(image.encoded.size()),bimg::TextureFormat::RGBA8);
    if(!rgba)return fail("decode signed body mask");
    const unsigned w=rgba->m_width,h=rgba->m_height;
    if(!w||!h||rgba->m_size!=std::size_t(w)*h*4){bimg::imageFree(rgba);return fail("body mask format");}
    std::vector<std::uint8_t> alpha(std::size_t(w)*h);
    for(std::size_t i=0;i<alpha.size();++i)alpha[i]=static_cast<const std::uint8_t*>(rgba->m_data)[4*i+3];
    bimg::imageFree(rgba);
    const fate::npr::GarmentContactMask mask{alpha,w,h,g.mask_cutoff};
    PhysicsWorld physics;
    if(!physics.AddPlayer(p->geometry,*p->player_spawn) || !physics.ConfigurePlayerMoveSpeed(p->player_move_speed_mps))return fail("player physics");
    NativeCharacterMotion motion;
    if(!motion.InitializeLocomotion(ch,*p->character_locomotion))return fail("Ozz initialization");
    NativeCharacterCloth cloth;
    if(!cloth.Initialize(ch,0,motion.WorldPose()))return fail("Jolt cloth initialization");
    std::array<NativeSupportSkin,2> support;
    for(unsigned i=0;i<2;++i)if(!support[i].Bind(ch.node_parents,(*p->character_walk_support)[i]))return fail("support bind");
    if(!NativeSupportSkin::Disjoint(support[0],support[1]))return fail("support overlap");
    const auto topology=cloth.Topology();
    if(!topology.particles||!topology.pinned||!topology.faces||topology.degenerate)return fail("cloth topology");
    CharacterPoseExposure exposure(p->character_pose_hz);
    std::vector<CharacterMatrix> base,corrected;
    std::vector<V> mapped;
    std::optional<CharacterWalkPoseSample> exposed;
    constexpr float dt=1.F/60.F;
    auto yaw=CharacterSpawnFacingYaw(ch.faces_negative_z,p->player_spawn_facing_degrees);
    auto feet=physics.PlayerFeet(),previous=feet,initial=feet;
    for(unsigned a=0;a<3;++a)previous[a]+=p->character_position[a];
    auto previous_yaw=yaw;
    float unexposed=0,max_pin=0,max_cage=0,max_map=0,min_clear=0,max_move=0,max_root=0;
    unsigned publications=0,moving=0,grounded=0,initial_contacts=0,support_applied=0;
    const auto origin=[](const CharacterMatrix& m)->V{return {m[12],m[13],m[14]};};
    std::cout<<std::setprecision(9)<<"frame,steps,published,speed,grounded,pin,cage,mapped,axis_clearance,move,initial_pairs,residual\n";
    for(int frame=0;frame<168;++frame)
    {
        physics.SetPlayerInput(frame>=12&&frame<144?-1.F:0.F,0.F,false);
        if(!physics.Advance(1./60.))return fail("physics",frame);
        auto measured=physics.ReadPlayerMotion();
        const float speed=std::hypot(measured.world_x,measured.world_z);
        moving+=speed>.16F;grounded+=measured.grounded;
        if(speed>.08F)yaw=CharacterFacingYaw(ch.faces_negative_z,measured.world_x,measured.world_z);
        feet=physics.PlayerFeet();max_root=std::max(max_root,std::hypot(feet[0]-initial[0],feet[2]-initial[2]));
        auto position=feet;for(unsigned a=0;a<3;++a)position[a]+=p->character_position[a];
        if(!motion.AdvanceLocomotion(dt,speed,measured.grounded))return fail("Ozz sampling",frame);
        if(!cloth.Advance(motion.WorldPose(),{position,yaw},dt,p->scene_wind_acceleration.value_or(V{})))return fail("Jolt cloth step",frame);
        const auto result=cloth.LastStep();
        max_pin=std::max(max_pin,result.pin_error);max_cage=std::max(max_cage,result.max_edge_strain);
        max_map=std::max(max_map,cloth.MappedStrain());min_clear=std::min(min_clear,result.min_capsule_clearance);max_move=std::max(max_move,result.max_displacement);
        const bool published=exposure.PublishThisFrame(dt);
        if(published){++publications;base.assign(motion.WorldPose().begin(),motion.WorldPose().end());exposed=motion.WalkPoseSample();mapped=cloth.DisplayMesh();}
        if(base.empty()||mapped.size()!=stream.size())return fail("missing exposed pose/cloth",frame);
        const bool discontinuity=std::hypot(position[0]-previous[0],position[1]-previous[1],position[2]-previous[2])>.35F ||
             std::abs(std::remainder(yaw-previous_yaw,2.F*std::numbers::pi_v<float>))>1.F;
        const float travel=std::hypot(position[0]-previous[0],position[2]-previous[2]);
        unexposed=published||discontinuity?0.F:std::min(.18F,unexposed+travel);
        auto sample=motion.WalkPoseSample().value_or(CharacterWalkPoseSample{}),shown=exposed.value_or(CharacterWalkPoseSample{});
        const bool eligible=measured.grounded&&motion.State()==CharacterMotionState::Moving&&sample.state==CharacterMotionState::Moving&&sample.weight>=.95F&&shown.state==CharacterMotionState::Moving&&shown.weight>=.95F;
        corrected=base;
        for(auto& s:support)
        {
            const auto before_support=corrected;
            const bool applied=s.Apply(corrected,position,yaw,sample.phase,eligible,discontinuity,motion.WorldPose(),std::min(.18F,unexposed+.015F),HeldSupportTiming{dt,published});
            support_applied+=applied;
            if(!applied && corrected!=before_support)return fail("partial rejected support mutation",frame);
        }
        previous=position;previous_yaw=yaw;
        posed.clear();
        for(auto& v:stream){auto a=SkinPosition(v,skin,corrected);if(!a)return fail("skinning",frame);posed.push_back(*a);}
        for(auto id:g.garment_indices)posed[id]=mapped[id];
        const auto before=posed;
        const auto& pelvis=corrected[g.pelvis];
        const std::array<V,3> axes{{{pelvis[0],pelvis[1],pelvis[2]},{pelvis[4],pelvis[5],pelvis[6]},{pelvis[8],pelvis[9],pelvis[10]}}};
        std::array<fate::npr::GarmentContactAxis,2> segments{};
        for(unsigned i=0;i<2;++i)segments[i]={origin(corrected[g.thighs[i][0]]),origin(corrected[g.thighs[i][1]])};
        // Physical simulation never invokes the legacy artistic hem.
        const auto resolved=fate::npr::ResolveGarmentContacts(posed,rest,uv,g.body_indices,g.garment_indices,mask,origin(ch.bind_world[g.pelvis]),axes,segments,g.settings);
        if(!resolved)return fail("presentation garment correction",frame);
        const auto measured_pairs=fate::npr::MeasureGarmentSurfaceContacts(posed,uv,g.body_indices,g.garment_indices,mask);
        initial_contacts+=resolved->initial_pairs;
        std::cout<<frame<<','<<cloth.Steps()<<','<<published<<','<<speed<<','<<measured.grounded<<','<<result.pin_error<<','<<result.max_edge_strain<<','<<cloth.MappedStrain()<<','<<result.min_capsule_clearance<<','<<result.max_displacement<<','<<resolved->initial_pairs<<','<<measured_pairs.value_or(~std::size_t{})<<std::endl;
        if(!measured_pairs||*measured_pairs||resolved->remaining_pairs)return fail("surface residual",frame);
        for(auto id:g.body_indices)if(posed[id]!=before[id])return fail("body mutation",frame);
        if(cloth.Steps()!=std::uint64_t(2*(frame+1)) || !(result.pin_error<.002F) || !(result.max_edge_strain<.5F) || !(cloth.MappedStrain()<.5F) || !(result.min_capsule_clearance>-.04F) || !(result.max_displacement<.5F))return fail("physical bound",frame);
    }
    std::cout<<"SUMMARY steps="<<cloth.Steps()<<" publications="<<publications<<" moving="<<moving<<" grounded="<<grounded<<" root="<<max_root<<" pin="<<max_pin<<" cage="<<max_cage<<" map="<<max_map<<" min_clear="<<min_clear<<" max_move="<<max_move<<" support_applied="<<support_applied<<" initial_pairs="<<initial_contacts<<" particles="<<topology.particles<<" pinned="<<topology.pinned<<'\n';
    if(cloth.Steps()!=336||publications<32||publications>35||moving<100||grounded<140||!support_applied||max_root<2.F||!(max_move>.015F))return fail("nontrivial route / exposure");
    return 0;
}
