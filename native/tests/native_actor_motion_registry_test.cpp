#include "native_actor_motion_registry.h"
#include "actor_hitstop.h"

#include <cmath>
#include <iostream>

namespace
{
constexpr CharacterMatrix Identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
std::shared_ptr<SkinnedCharacter> Rig()
{
    auto asset=std::make_shared<SkinnedCharacter>();
    asset->bind_local={Identity};
    asset->node_parents={std::nullopt};
    return asset;
}
}

int main()
{
    NativeActorMotionRegistry empty;
    if(!empty.Initialize(nullptr)||empty.Size()!=0||empty.Find("primary")||empty.PeerBinding()||empty.Initialize(nullptr))return 1;
    NativeProject project;
    NativeActorInstance peer;
    peer.id="npc_1";
    peer.binding.character=Rig();
    peer.binding.character_pose_hz=24;
    project.additional_actors={peer};
    NativeActorMotionRegistry states;
    // Invalid manual in-memory projects cannot bypass the current loader's
    // primary+one-peer contract; validation publishes no partial state.
    if(states.Initialize(&project)||states.Size()!=0)return 2;
    project.character=peer.binding.character;
    project.character_pose_hz=12;
    project.additional_actors[0].id="primary";
    if(states.Initialize(&project)||states.Size()!=0)return 3;
    project.additional_actors[0].id="npc_1";
    project.additional_actors.push_back(peer);
    if(states.Initialize(&project)||states.Size()!=0)return 4;
    project.additional_actors.pop_back();
    project.additional_actors[0].binding.character.reset();
    if(states.Initialize(&project)||states.Size()!=0)return 5;
    project.additional_actors[0].binding.character=peer.binding.character;
    if(!states.Initialize(&project)||states.Size()!=2||!states.PeerBinding()||states.PeerBinding()->id!="npc_1")return 6;
    auto* primary=states.Find(NativeActorMotionRegistry::PrimaryId);
    auto* secondary=states.Find("npc_1");
    if(!primary||!secondary||primary==secondary||states.Find("NPC_1")||states.Find("npc_2")||
        primary->exposure.ActiveRate()!=12||secondary->exposure.ActiveRate()!=24)return 7;
    const auto& sealed=states;
    if(sealed.Find("npc_1")!=secondary||states.Initialize(&project)||states.Find("primary")!=primary||states.Find("npc_1")!=secondary)return 8;

    // Real Ozz samplers, not mock counters, share an immutable rig/clip but
    // each actor's live clock/sampled pose/exposure belongs to its stable key.
    const float half=std::sqrt(.5F);
    const CharacterMotionClip clip{1.F,{{0,{{0,{0,0,0,1}},{.5F,{0,0,half,half}},{1.F,{0,0,1,0}}}}}};
    if(!primary->motion.Initialize(*project.character,clip)||!secondary->motion.Initialize(*peer.binding.character,clip)||
        !primary->motion.SampleLoop(0.F)||!secondary->motion.SampleLoop(0.F))return 9;
    if(primary->motion.WorldPose().size()!=1||secondary->motion.WorldPose().size()!=1||
        primary->motion.WorldPose()[0]!=secondary->motion.WorldPose()[0])return 10;
    constexpr double dt=1.0/60.0;
    unsigned primary_publications=0,secondary_publications=0,primary_spring_steps=0,secondary_spring_steps=0;
    ActorHitstop stop;
    if(!stop.Begin(6))return 11;
    for(unsigned i=0;i<60;++i)
    {
        // Existing session policy: hitstop affects primary presentation only.
        // Do not advance primary while held; secondary keeps its own clock.
        const auto frame=stop.Advance(dt);
        if(!frame.held)
        {
            primary->clip_seconds+=float(frame.animation_delta);
            primary->facial_seconds+=frame.animation_delta;
            if(!primary->motion.SampleLoop(primary->clip_seconds)||
                !primary->spring_clock.Advance(frame.animation_delta,[&](float){++primary_spring_steps;return true;}))return 12;
            if(primary->exposure.PublishThisFrame(frame.animation_delta))++primary_publications;
        }
        secondary->clip_seconds+=float(dt);
        secondary->facial_seconds+=dt;
        if(!secondary->motion.SampleLoop(secondary->clip_seconds)||
            !secondary->spring_clock.Advance(dt,[&](float){++secondary_spring_steps;return true;}))return 13;
        if(secondary->exposure.PublishThisFrame(dt))++secondary_publications;
    }
    if(primary_spring_steps!=54||secondary_spring_steps!=60||primary_publications!=11||secondary_publications!=24||
        std::abs(primary->facial_seconds-.9)>1e-6||std::abs(secondary->facial_seconds-1.)>1e-6||
        primary->motion.WorldPose()[0]==secondary->motion.WorldPose()[0])return 14;
    const auto untouched=secondary->motion.WorldPose()[0];
    primary->display_pose.assign(primary->motion.WorldPose().begin(),primary->motion.WorldPose().end());
    primary->display_face={{"smile",.5F}};primary->display_cloth={{1,2,3}};
    secondary->display_pose.assign(secondary->motion.WorldPose().begin(),secondary->motion.WorldPose().end());
    secondary->display_face={{"blink",1.F}};secondary->display_cloth={{4,5,6}};
    primary->spring_clock.Reset();primary->display_pose.clear();primary->display_face.clear();primary->display_cloth.clear();
    if(states.Find("npc_1")!=secondary||secondary->motion.WorldPose()[0]!=untouched||
        secondary->display_pose.size()!=1||secondary->display_face.size()!=1||secondary->display_face[0].id!="blink"||
        secondary->display_cloth!=std::vector<fate::npr::ContactVec3>{{4,5,6}})return 15;
    std::cout<<"Stable keyed independent native actor pose owners: primary 54 steps/11 exposures, peer 60/24; held primary never held peer.\n";
    return 0;
}
