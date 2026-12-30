#include "native_transition_preview.h"
#include "character_pose_exposure.h"
#include "native_project.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
namespace {
void Need(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
using State=NativeTransitionPreviewSample::PoseState;
bool Equal(const State& a,const State& b)
{
    return a.tick==b.tick&&a.state==b.state&&a.weights==b.weights&&a.blend_seconds==b.blend_seconds&&
        bool(a.walk)==bool(b.walk)&&(!a.walk||(a.walk->phase==b.walk->phase&&a.walk->weight==b.walk->weight&&a.walk->state==b.walk->state));
}
std::vector<NativeTransitionPreviewSample> Check(const SkinnedCharacter& rig,const CharacterLocomotion& signed_set,
    int hz,std::optional<CharacterLocomotionTransitionBlend> draft,bool exhaustive)
{
    const auto saved=signed_set.transition_blend;
    auto direct_spec=signed_set;if(draft)direct_spec.transition_blend=*draft;
    NativeCharacterMotion direct;Need(direct.InitializeLocomotion(rig,direct_spec),"actual direct Ozz initialization");
    CharacterPoseExposure clock(hz);
    State shown{};
    std::vector<CharacterMatrix> pose;
    std::vector<NativeTransitionPreviewSample> selected;
    unsigned published=0,held=0;
    for(unsigned tick=0;tick<180;++tick)
    {
        const float speed=tick>=30&&tick<120?signed_set.move_speed_mps:0.F;
        Need(direct.AdvanceLocomotion(1.F/60.F,speed,true,false),"actual direct step");
        const bool publish=clock.PublishThisFrame(1.0/60.0);
        const State live{tick,direct.State(),direct.BlendWeights(),direct.ActiveBlendSeconds(),direct.WalkPoseSample()};
        if(publish)
        {
            shown=live;
            pose.assign(direct.WorldPose().begin(),direct.WorldPose().end());
            ++published;
        }
        else ++held;
        if(!exhaustive&&tick!=0&&tick!=29&&tick!=30&&tick!=31&&tick!=34&&tick!=35&&
            tick!=60&&tick!=119&&tick!=120&&tick!=121&&tick!=125&&tick!=179)continue;
        std::string error;
        const auto sample=NativeTransitionPreview::Sample(rig,signed_set,hz,draft,static_cast<int>(tick),error);
        Need(sample&&error.empty(),"bounded deterministic sample");
        Need(sample->tick==tick&&sample->synthetic_speed_mps==speed&&sample->published==publish&&
            Equal(sample->live,live)&&Equal(sample->shown,shown)&&sample->shown_pose==pose,
            "preview must equal independent real NativeCharacterMotion and exposure schedule exactly");
        if(hz==12&&!publish)Need(sample->shown.tick<sample->live.tick,"held sample retains its own state");
        selected.push_back(*sample);
    }
    Need(signed_set.transition_blend==saved,"signed settings immutable");
    Need(hz==12?(published==36&&held==144):(hz==0&&published==180&&held==0),"actual exposure count");
    return selected;
}
std::string Read(const char* path)
{std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
}
int main(int argc,char** argv)
{
    try
    {
        SkinnedCharacter rig;rig.node_names={"root","hand"};rig.node_parents={std::nullopt,0U};
        rig.bind_local={{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},{1,0,0,0,0,1,0,0,0,0,1,0,0,.4F,0,1}};
        const CharacterMotionClip idle{1.F,{{1,{{0.F,{0,0,0,1}},{1.F,{0,0,0,1}}}}}};
        const CharacterMotionClip move{1.F,{{1,{{0.F,{0,0,0,1}},{.5F,{0,0,.70710678F,.70710678F}},{1.F,{0,0,0,1}}}}}};
        CharacterLocomotion base{{idle,move,idle},1.875F,.15F};
        const CharacterLocomotionTransitionBlend draft{.08F,.10F,.65F};
        auto continuous=Check(rig,base,0,std::nullopt,true);
        auto held=Check(rig,base,12,std::nullopt,true);
        auto changed=Check(rig,base,12,draft,true);
        Need(continuous[30].live.state==CharacterMotionState::Moving&&continuous[120].live.state==CharacterMotionState::Idle,"real start and stop state");
        Need(held[31].shown.tick==30&&held[31].live.tick==31&&held[31].shown.weights!=held[31].live.weights,"actual held pose uses matching old weights");
        Need(changed[30].live.blend_seconds!=held[30].live.blend_seconds&&changed[30].live.walk->phase!=held[30].live.walk->phase&&
            changed[35].shown_pose!=held[35].shown_pose&&changed[120].live.blend_seconds!=held[120].live.blend_seconds,"draft changes real entry, Ozz poses and stop blend");
        std::string error;
        for(const auto tick:{-1,180})Need(!NativeTransitionPreview::Sample(rig,base,12,draft,tick,error),"out of range reject");
        Need(!NativeTransitionPreview::Sample(rig,base,13,draft,0,error),"bad exposure reject");
        const CharacterLocomotionTransitionBlend invalid{std::numeric_limits<float>::quiet_NaN(),.1F,1.F};
        Need(!NativeTransitionPreview::Sample(rig,base,12,invalid,30,error),"invalid draft reject");
        auto signed_override=base;signed_override.transition_blend=draft;
        const auto explicit_default=NativeTransitionPreview::Sample(rig,signed_override,12,CharacterLocomotionTransitionBlend{},35,error);
        const auto configured=NativeTransitionPreview::Sample(rig,signed_override,12,std::nullopt,35,error);
        Need(explicit_default&&configured&&explicit_default->shown_pose==held[35].shown_pose&&configured->shown_pose==changed[35].shown_pose&&
            signed_override.transition_blend==draft,"explicit empty draft clears all overrides without mutating signed settings");
        const auto forward=NativeTransitionPreview::Sample(rig,base,12,draft,125,error);
        const auto back=NativeTransitionPreview::Sample(rig,base,12,draft,30,error);
        const auto again=NativeTransitionPreview::Sample(rig,base,12,draft,125,error);
        Need(forward&&back&&again&&forward->shown_pose==again->shown_pose&&Equal(forward->shown,again->shown),"scrub order independent");
        if(argc==2)
        {
            const auto before=Read(argv[1]);Need(!before.empty(),"actual signed Project bytes");
            const auto project=LoadNativeProject(argv[1],error);
            Need(project&&project->character&&project->character_locomotion,"actual signed original loader/rig/clips");
            Need(project->character_pose_hz==12&&!project->character_pose_hz_by_state, "explicit original signed fixed12Hz base");
            const auto a=Check(*project->character,*project->character_locomotion,project->character_pose_hz,std::nullopt,false);
            const auto b=Check(*project->character,*project->character_locomotion,project->character_pose_hz,draft,false);
            Need(a.size()==b.size()&&a[4].shown_pose!=b[4].shown_pose,"actual signed rig draft differs");
            Need(Read(argv[1])==before,"actual signed Project unchanged");
            std::cout<<"Actual signed Project direct preview comparison 24 replay samples PASS\n";
        }
        else Need(argc==1,"zero or one explicit signed Project");
        std::cout<<"Actual Ozz 540 exhaustive scrub samples; signed settings immutable, 36/144 held exposure, draft and reject cases PASS\n";
        return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
