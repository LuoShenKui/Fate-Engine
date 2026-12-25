#include "native_character_motion.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"turn layer check "<<__LINE__<<": "<<#x<<'\n';return EXIT_FAILURE;}}while(false)
int main()
{
    SkinnedCharacter rig;
    CharacterMatrix identity{};identity[0]=identity[5]=identity[10]=identity[15]=1;
    auto child=identity;child[12]=1;
    rig.bind_local={identity,child};
    rig.node_parents={std::nullopt,0};
    const auto make=[](float s,float c){CharacterMotionClip clip;clip.duration_seconds=.4F;
        clip.tracks.push_back({0,{{0,{0,s,0,c}},{.4F,{0,s,0,c}}}});return clip;};
    CharacterLocomotion loc;loc.clips={make(0,1),make(0,1),make(0,1)};loc.move_speed_mps=3;loc.blend_seconds=.1F;
    loc.turn_steps=std::array{make(.70710678F,.70710678F),make(-.70710678F,.70710678F)};
    NativeCharacterMotion m,legacy;
    CHECK(m.InitializeLocomotion(rig,loc));
    auto old=loc;old.turn_steps.reset();CHECK(legacy.InitializeLocomotion(rig,old));
    CHECK(m.AdvanceLocomotion(1.F/60,0,true)&&legacy.AdvanceLocomotion(1.F/60,0,true));
    CHECK(std::ranges::equal(m.WorldPose(),legacy.WorldPose()));
    CHECK(m.AdvanceLocomotion(1.F/60,0,true,false,{1,.5F,1.F}));
    auto p=m.WorldPose()[1];CHECK(std::abs(p[12])<.01F&&std::abs(std::abs(p[14])-1)<.01F);
    const float positive=p[14];
    CHECK(m.AdvanceLocomotion(1.F/60,0,true,false,{-1,.5F,1.F}));
    p=m.WorldPose()[1];CHECK(std::abs(p[12])<.01F&&std::abs(p[14]+positive)<.01F);
    CHECK(m.AdvanceLocomotion(1.F/60,0,true,false,{1,.5F,.5F}));
    p=m.WorldPose()[1];CHECK(std::abs(p[12]-.7071F)<.01F&&std::abs(std::abs(p[14])-.7071F)<.01F);
    CHECK(m.AdvanceLocomotion(1.F/60,0,true));
    CHECK(std::ranges::equal(m.WorldPose(),legacy.WorldPose()));
    CHECK(!m.AdvanceLocomotion(1.F/60,0,true,false,{0,.5F,1.F}));
    CHECK(!m.AdvanceLocomotion(1.F/60,0,true,false,{1,1.1F,1.F}));
    std::cout<<"Bilateral Ozz fifth layer: signed full blend, 45 degree half blend, exact default fallback, invalid sample rejection.\n";
}
