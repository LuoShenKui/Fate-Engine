#include "native_character_motion.h"

#include <cmath>
#include <iostream>
#include <limits>

int main()
{
    SkinnedCharacter rig;
    rig.bind_local.push_back({1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1});
    rig.node_parents.push_back(std::nullopt);
    const CharacterMotionClip still{1.F,{{0,{{0,{0,0,0,1}}}}}};
    const float half=std::sqrt(.5F);
    const CharacterMotionClip burst{.06F,{{0,{{0,{0,0,half,half}},{.05F,{0,0,1,0}}}}}};
    CharacterLocomotion project{{still,still,still},2.2F,.025F,std::nullopt};
    constexpr float dt=1.F/60.F;
    NativeCharacterMotion pose;
    if (!pose.InitializeLocomotion(rig,project) ||
        !pose.AdvanceLocomotion(dt,5.2F,true,true) ||
        pose.State()!=CharacterMotionState::Moving || pose.BlendWeights()[3]!=0) return 1;
    project.sprint_clip=burst;
    if (!pose.InitializeLocomotion(rig,project)) return 2;
    // Speed without a committed physics tick cannot select the action.
    if (!pose.AdvanceLocomotion(dt,5.2F,true,false) ||
        pose.State()!=CharacterMotionState::Moving || pose.BlendWeights()[3]!=0) return 3;
    if (!pose.AdvanceLocomotion(dt,5.2F,true,true) ||
        pose.State()!=CharacterMotionState::Sprinting || pose.BlendWeights()[3]<.5F ||
        pose.WorldPose()[0][1]<.5F) return 4;
    for (unsigned i=0;i<18;++i) if (!pose.AdvanceLocomotion(dt,5.2F,true,true)) return 5;
    if (pose.WorldPose()[0][0]>-.98F) return 6; // keep the terminal pose, do not loop
    if (!pose.AdvanceLocomotion(dt,5.2F,false,true) ||
        pose.State()!=CharacterMotionState::Airborne) return 7;
    for (unsigned i=0;i<18;++i) if (!pose.AdvanceLocomotion(dt,2.2F,true,false)) return 8;
    if (pose.State()!=CharacterMotionState::Moving || std::abs(pose.WorldPose()[0][1])>.01F) return 9;
    if (!pose.AdvanceLocomotion(dt,5.2F,true,true) || pose.WorldPose()[0][1]<.5F) return 10;
    // Walk markers must use the same normalized phase and weight as the
    // sampled Ozz pose, including speed-scaled wrapping and non-walk states.
    project.clips[1] = CharacterMotionClip{.20F,still.tracks};
    if (!pose.InitializeLocomotion(rig,project)) return 11;
    auto sample=pose.WalkPoseSample();
    if (!sample || sample->state!=CharacterMotionState::Idle || sample->weight!=0 || sample->phase!=0) return 12;
    if (!pose.AdvanceLocomotion(.05F,4.4F,true) || !pose.WalkPoseSample()) return 13;
    sample=pose.WalkPoseSample();
    if (sample->state!=CharacterMotionState::Moving || sample->weight!=1 ||
        std::abs(sample->phase-.5F)>1e-5F) return 14;
    if (!pose.AdvanceLocomotion(.075F,4.4F,true) || !pose.WalkPoseSample()) return 15;
    if (std::abs(pose.WalkPoseSample()->phase-.25F)>1e-5F) return 16;
    if (!pose.AdvanceLocomotion(dt,2.2F,false) || !pose.WalkPoseSample() ||
        pose.WalkPoseSample()->state!=CharacterMotionState::Airborne) return 17;
    if (!pose.SampleLoop(0) || pose.WalkPoseSample()) return 18;
    // The visual profile advances normalized phase by distance / cycle length,
    // regardless of the source clip duration. It cannot select an action.
    project.walk_cycle_meters=1.25F;
    if (!pose.InitializeLocomotion(rig,project) || !pose.AdvanceLocomotion(.125F,2.2F,true) ||
        !pose.WalkPoseSample() || pose.WalkPoseSample()->state!=CharacterMotionState::Moving ||
        std::abs(pose.WalkPoseSample()->phase-.22F)>1e-5F) return 19;
    if (!pose.AdvanceLocomotion(.125F,20.F,true) || !pose.WalkPoseSample() ||
        std::abs(pose.WalkPoseSample()->phase-.595F)>1e-5F) return 20;
    if (!pose.AdvanceLocomotion(dt,5.2F,true,true) || pose.State()!=CharacterMotionState::Sprinting ||
        pose.WorldPose()[0][1]<.5F) return 21;
    for (const auto invalid: {0.F,8.01F,std::numeric_limits<float>::quiet_NaN()})
    {
        project.walk_cycle_meters=invalid;
        if (pose.InitializeLocomotion(rig,project)) return 22;
    }
    project.walk_cycle_meters.reset();
    project.clips[1]=still;
    project.move_visual_root_y_curve={{0.F,0.F},{.5F,-.08F},{1.F,0.F}};
    if (!pose.InitializeLocomotion(rig,project) || pose.WorldPose()[0][13]!=0.F) return 23;
    if (!pose.AdvanceLocomotion(.25F,4.4F,true,false) ||
        std::abs(pose.WorldPose()[0][13]+.08F)>1e-5F ||
        std::abs(pose.WalkPoseSample()->phase-.5F)>1e-5F) return 24;
    if (!pose.AdvanceLocomotion(.25F,0.F,true,false) ||
        pose.State()!=CharacterMotionState::Idle || pose.WorldPose()[0][13]!=0.F) return 25;
    for (const std::vector<std::array<float,2>> invalid : {
        std::vector<std::array<float,2>>{{0.F,0.F},{1.F,.01F}},
        std::vector<std::array<float,2>>{{0.F,0.F},{.5F,-.3F},{1.F,0.F}},
        std::vector<std::array<float,2>>{{0.F,0.F},{.5F,0.F},{.4F,0.F},{1.F,0.F}}})
    {
        project.move_visual_root_y_curve=invalid;
        if (pose.InitializeLocomotion(rig,project)) return 26;
    }
    // Air episode must be independent from prior idle/move duration, with a
    // fixed authored entry, terminal clamp, and no advance during landing fade.
    project.move_visual_root_y_curve.clear();
    project.clips[2]=burst;
    project.air_one_shot=true;
    NativeCharacterMotion a,b;
    if (!a.InitializeLocomotion(rig,project) || !b.InitializeLocomotion(rig,project) ||
        !a.AdvanceLocomotion(.01F,0,true) || !b.AdvanceLocomotion(.03F,0,true)) return 27;
    if (!a.AdvanceLocomotion(.025F,0,false) || !b.AdvanceLocomotion(.025F,0,false) ||
        !a.AirPoseSample() || !b.AirPoseSample() || a.AirPoseSample()->phase!=0 ||
        b.AirPoseSample()->phase!=0 || a.WorldPose()[0]!=b.WorldPose()[0] || a.WorldPose()[0][1]<.9F) return 28;
    for (int i=0;i<8;++i) if (!a.AdvanceLocomotion(.025F,0,false) || !b.AdvanceLocomotion(.025F,0,false) ||
        a.AirPoseSample()->phase!=b.AirPoseSample()->phase || a.WorldPose()[0]!=b.WorldPose()[0]) return 29;
    if (a.AirPoseSample()->phase!=1.F || a.WorldPose()[0][0]>-.98F) return 30;
    if (!a.AdvanceLocomotion(.01F,0,true) || a.AirPoseSample()->phase!=1.F ||
        a.AirPoseSample()->weight>=1.F || !a.AdvanceLocomotion(.025F,0,false) ||
        a.AirPoseSample()->phase!=0.F || a.WorldPose()[0][1]<.9F) return 31;
    if (!a.SampleLoop(0.F) || a.AirPoseSample()) return 32;
    project.air_one_shot=false;
    if (!a.InitializeLocomotion(rig,project) || !b.InitializeLocomotion(rig,project) ||
        !a.AdvanceLocomotion(.01F,0,true) || !b.AdvanceLocomotion(.03F,0,true) ||
        !a.AdvanceLocomotion(.025F,0,false) || !b.AdvanceLocomotion(.025F,0,false) ||
        std::abs(a.AirPoseSample()->phase-.035F/.06F)>1e-5F ||
        std::abs(b.AirPoseSample()->phase-.055F/.06F)>1e-5F) return 33;
    // The independent transition durations persist over the ordinary fade,
    // but never affect an interrupted Air/Sprint transition.
    project.air_one_shot=false;
    project.blend_seconds=.15F;
    project.transition_blend={.08F,.10F};
    if (!a.InitializeLocomotion(rig,project) || !a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.BlendWeights()[1]-dt/.08F)>1e-6F) return 34;
    const float after=a.BlendWeights()[1];
    if (!a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.BlendWeights()[1]-(after+(1-after)*dt/.08F))>1e-6F) return 35;
    const auto move=a.BlendWeights()[1];
    if (!a.AdvanceLocomotion(dt,0.F,true) ||
        std::abs(a.BlendWeights()[1]-move*(1-dt/.10F))>1e-6F) return 36;
    const auto stop=a.BlendWeights()[1];
    if (!a.AdvanceLocomotion(dt,0.F,true) ||
        std::abs(a.BlendWeights()[1]-stop*(1-dt/.10F))>1e-6F) return 37;
    if (!a.AdvanceLocomotion(dt,0.F,false) ||
        std::abs(a.BlendWeights()[2]-dt/.15F)>1e-6F) return 38;
    const float land=a.BlendWeights()[1];
    if (!a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.BlendWeights()[1]-(land+(1-land)*dt/.15F))>1e-6F) return 39;
    if (!a.AdvanceLocomotion(dt,5.2F,true,true) ||
        std::abs(a.BlendWeights()[3]-dt/.15F)>1e-6F) return 40;
    const float sprint=a.BlendWeights()[3];
    if (!a.AdvanceLocomotion(dt,0.F,true) ||
        std::abs(a.BlendWeights()[3]-sprint*(1-dt/.15F))>1e-6F) return 41;
    // No setting / explicit default must be bit-exact even when interrupted.
    project.transition_blend={};
    if (!a.InitializeLocomotion(rig,project)) return 42;
    project.transition_blend={.15F,.15F};
    if (!b.InitializeLocomotion(rig,project)) return 43;
    for (int i=0;i<90;++i)
    {
        const float speed=(i/9)%2 ? 0.F : 4.F;
        const bool grounded=i%17!=0, sprint_active=i%7==0;
        if (!a.AdvanceLocomotion(dt,speed,grounded,sprint_active) ||
            !b.AdvanceLocomotion(dt,speed,grounded,sprint_active) ||
            a.BlendWeights()!=b.BlendWeights() || a.WorldPose()[0]!=b.WorldPose()[0] ||
            a.State()!=b.State()) return 44;
    }
    for (auto bad: {0.F,.024F,2.01F,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()})
    {
        project.transition_blend={bad,.10F};
        if (a.InitializeLocomotion(rig,project)) return 45;
        project.transition_blend={.08F,bad};
        if (a.InitializeLocomotion(rig,project)) return 46;
    }
    // An authored entry phase is used only on real Idle→Move, then
    // continues at the original distance/clock; interrupts do not reset.
    project.walk_cycle_meters.reset();
    project.clips[1]=still;
    project.transition_blend={.08F,.08F,.85F};
    if (!a.InitializeLocomotion(rig,project) || !a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.WalkPoseSample()->phase-(.85F+dt))>1e-6F) return 47;
    if (!a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.WalkPoseSample()->phase-(.85F+2*dt))>1e-6F) return 48;
    if (!a.AdvanceLocomotion(dt,2.2F,false)) return 49;
    const auto before_land=a.WalkPoseSample()->phase;
    if (!a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.WalkPoseSample()->phase-(before_land+dt))>1e-6F) return 50;
    if (!a.AdvanceLocomotion(dt,5.2F,true,true)) return 51;
    const auto before_return=a.WalkPoseSample()->phase;
    if (!a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.WalkPoseSample()->phase-std::fmod(before_return+dt,1.F))>1e-6F) return 52;
    if (!a.AdvanceLocomotion(dt,0.F,true) || !a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.WalkPoseSample()->phase-(.85F+dt))>1e-6F) return 53;
    project.transition_blend.idle_to_move_phase=0.F;
    if (!a.InitializeLocomotion(rig,project) || !a.AdvanceLocomotion(dt,2.2F,true) ||
        !a.AdvanceLocomotion(dt,0.F,true) || !a.AdvanceLocomotion(dt,2.2F,true) ||
        std::abs(a.WalkPoseSample()->phase-dt)>1e-6F) return 54;
    for (auto bad: {-.01F,1.F,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()})
    {
        project.transition_blend.idle_to_move_phase=bad;
        if (a.InitializeLocomotion(rig,project)) return 55;
    }
    std::cout<<"Sprint action starts only for grounded applied burst, changes Ozz pose, holds end and restarts; legacy/no binding unchanged.\n";
}
