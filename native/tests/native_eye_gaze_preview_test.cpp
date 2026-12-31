#include "native_eye_gaze_preview.h"
#include "native_motion_json.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <iostream>
#include <stdexcept>
namespace {
using V=std::array<float,3>;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
CharacterMatrix T(float x=0,float y=0,float z=0){return {1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1};}
SkinnedCharacter Rig()
{
    SkinnedCharacter a;
    // Explicit invented artist names: no dependency on Fate/Shino eye naming.
    a.node_names={"root","headRig","orbitalA","orbitalB","leftLens","rightLens","lidSkin"};
    a.node_parents={std::nullopt,0U,1U,1U,0U,0U,0U};
    a.bind_local={T(),T(),T(-.032F,0,.02F),T(.032F,0,.02F),T(),T(),T()};
    a.bind_world=a.bind_local;
    a.skins={{{1,T()},{2,T(.032F,0,-.02F)},{3,T(-.032F,0,-.02F)}}};
    for(unsigned i=0;i<3;++i){
        SkinVertex v{};v.joints={i==2?0U:i+1,0,0,0};v.weights={1,0,0,0};
        v.position={i==0?-.032F:i==1?.032F:0.F,0,.05F};
        auto w=v,x=v;w.position[0]+=.005F;x.position[1]+=.004F;
        a.vertex_streams.push_back({v,w,x});
        SkinnedPrimitive p{};p.node=i+4;p.skin=0;p.vertex_stream=i;p.mesh=i;p.indices={0,1,2};a.primitives.push_back(p);
    }
    a.morph_delta_streams={{{0,-.003F,0},{0,-.003F,0},{0,-.003F,0}}};
    a.primitives[2].morph_targets={{"FATE_EXP_Blink",0.F,0U,{},{}}};
    a.expressions={{"blink",false,{{2,0,1.F}}}};
    return a;
}
float Alignment(const CharacterMatrix& m,V target)
{
    for(unsigned i=0;i<3;++i)target[i]-=m[12+i];
    const auto n=std::hypot(target[0],target[1],target[2]);
    return (m[8]*target[0]+m[9]*target[1]+m[10]*target[2])/n;
}
}
int main()
{
    try{
        const auto rig=Rig();
        const NativeEyeGazePreviewContract spec{"headRig",{{{"orbitalA","leftLens",{0,0,1},{0,1,0},30.F,20.F},
            {"orbitalB","rightLens",{0,0,1},{0,1,0},30.F,20.F}}}};
        const auto clip=DecodeNativeMotionV1(nlohmann::json::parse(R"({"version":1,"duration_seconds":1,"tracks":[
          {"node":"headRig","rotation_xyzw":[[0,0,0.08715574,0,0.99619470],[1,0,0.17364818,0,0.98480775]]},
          {"node":"orbitalA","rotation_xyzw":[[0,0,0,0,1],[1,0,0.08715574,0,0.9961947]]},
          {"node":"orbitalB","rotation_xyzw":[[0,0,0,0,1],[1,0,-0.04361939,0,0.99904822]]}
        ]})"),rig);
        NativeCharacterMotion motion;Need(motion.Initialize(rig,clip)&&motion.SampleLoop(.5F),"Actual named keyframed Ozz pose");
        const std::vector<CharacterMatrix> before(motion.WorldPose().begin(),motion.WorldPose().end());
        Need(before[1]!=rig.bind_world[1]&&before[2]!=before[3],"Authored independent named eye tracks and head actually evaluated");
        std::string error;
        const auto disabled=PreviewExplicitEyeGaze(rig,before,spec,std::nullopt,error);
        Need(disabled&&disabled->pose==before&&error.empty(),"No opt-in preserves exact original Ozz pose");
        const V target{.65F,.1F,2.F};
        const auto gaze=PreviewExplicitEyeGaze(rig,before,spec,target,error);
        Need(gaze&&error.empty(),"Explicit target preview");
        for(unsigned i=0;i<before.size();++i)if(i!=2&&i!=3)Need(gaze->pose[i]==before[i],"Head/parent/mesh/lid matrices byte exact");
        for(unsigned i:{2U,3U}){
            Need(gaze->pose[i]!=before[i]&&Alignment(gaze->pose[i],target)>.9999F,"Actual model-space forward aims at target");
            for(unsigned k=12;k<16;++k)Need(gaze->pose[i][k]==before[i][k],"Pivot translation exact");
        }
        const auto left=SkinPosition(rig.vertex_streams[0][1],rig.skins[0],before);
        const auto left_new=SkinPosition(rig.vertex_streams[0][1],rig.skins[0],gaze->pose);
        Need(left&&left_new&&*left!=*left_new,"Actual eye skin responds");
        const std::array<CharacterExpressionAmount,1> blink{{{"blink",1.F}}};
        const auto weights=CharacterExpressionWeights(rig,rig.primitives[2],blink);
        Need(weights&&weights->size()==1&&(*weights)[0]==1.F,"Actual existing eyelid expression weights");
        const auto lid=BlendCharacterVertex(rig,rig.primitives[2],1,*weights);
        Need(lid&&lid->position!=rig.vertex_streams[2][1].position,"Actual blink delta");
        const auto lid_old=SkinPosition(*lid,rig.skins[0],before),lid_new=SkinPosition(*lid,rig.skins[0],gaze->pose);
        Need(lid_old&&lid_new&&*lid_old==*lid_new&&std::ranges::equal(motion.WorldPose(),before),"Actual blink skinned point and source Ozz state exact");
        const auto bounded=PreviewExplicitEyeGaze(rig,before,spec,V{2.F,2.F,1.F},error);
        Need(bool(bounded),"Forward target clamp");for(const auto& angles:bounded->yaw_pitch_degrees)
            Need(std::abs(angles[0])<=30.0001F&&std::abs(angles[1])<=20.0001F&&
                (std::abs(angles[0])>29.9F||std::abs(angles[1])>19.9F),"Clamp actually reached");
        auto bad=rig;bad.vertex_streams[0][0].weights={.5F,.5F,0,0};bad.vertex_streams[0][0].joints={1,0,0,0};
        Need(!PreviewExplicitEyeGaze(bad,before,spec,target,error),"Mixed eye skin refused");
        bad=rig;bad.vertex_streams[2][0].joints[0]=1;
        Need(!PreviewExplicitEyeGaze(bad,before,spec,target,error),"Gaze-owned joint on lid refused");
        bad=rig;bad.node_parents[4]=2U;
        Need(!PreviewExplicitEyeGaze(bad,before,spec,target,error),"Nonleaf joint refused");
        auto invalid=spec;invalid.eyes[1].joint="orbitalA";
        Need(!PreviewExplicitEyeGaze(rig,before,invalid,target,error),"Aliased joint refused");
        invalid=spec;invalid.eyes[0].local_up=invalid.eyes[0].local_forward;
        Need(!PreviewExplicitEyeGaze(rig,before,invalid,target,error),"Invalid axes refused");
        auto scaled=before;scaled[2][0]*=2;
        Need(!PreviewExplicitEyeGaze(rig,scaled,spec,target,error),"Nonrigid basis refused");
        Need(!PreviewExplicitEyeGaze(rig,before,spec,V{0,0,-1},error),"Behind target refused");
        bad=rig;bad.vertex_streams[0][0].joints[1]=999U; // weight is zero, skin still consumes the slot
        Need(!SkinPosition(bad.vertex_streams[0][0],bad.skins[0],before)&&
            !PreviewExplicitEyeGaze(bad,before,spec,target,error),"Actual invalid zero-weight slot refused");
        bad=rig;bad.skins[0].push_back({999U,T()});bad.vertex_streams[0][0].joints[1]=3U;
        Need(!SkinPosition(bad.vertex_streams[0][0],bad.skins[0],before)&&
            !PreviewExplicitEyeGaze(bad,before,spec,target,error),"Actual invalid zero-weight joint node refused");
        bad=rig;auto broken_bind=T();broken_bind[12]=std::numeric_limits<float>::quiet_NaN();
        bad.skins[0].push_back({0U,broken_bind});bad.vertex_streams[0][0].joints[1]=3U;
        Need(!SkinPosition(bad.vertex_streams[0][0],bad.skins[0],before)&&
            !PreviewExplicitEyeGaze(bad,before,spec,target,error),"Actual nonfinite zero-weight inverse bind refused");
        auto malformed=before;malformed[4][0]=std::numeric_limits<float>::quiet_NaN();
        Need(!PreviewExplicitEyeGaze(rig,malformed,spec,target,error),"Unweighted unrelated nonfinite pose refused");
        const auto still_disabled=PreviewExplicitEyeGaze(rig,malformed,spec,std::nullopt,error);
        Need(still_disabled&&std::memcmp(still_disabled->pose.data(),malformed.data(),malformed.size()*sizeof(CharacterMatrix))==0,
            "Disabled preview remains bit-exact even with malformed unrelated matrix");
        bad=rig;bad.skins[0].push_back({0U,T()});bad.vertex_streams[2][0].joints[0]=3U;
        bad.vertex_streams[2][0].position[0]=2.F;
        auto unrelated=before;unrelated[0][0]=2.F;
        Need(SkinPosition(bad.vertex_streams[2][0],bad.skins[0],unrelated)&&
            PreviewExplicitEyeGaze(bad,unrelated,spec,target,error),"Finite unrelated scaled skin remains accepted");
        unrelated[0][0]=std::numeric_limits<float>::max();
        Need(!SkinPosition(bad.vertex_streams[2][0],bad.skins[0],unrelated)&&
            !PreviewExplicitEyeGaze(bad,unrelated,spec,target,error),"Actual finite-input skin overflow refused");
        unrelated[0][0]=std::numeric_limits<float>::quiet_NaN();
        Need(!SkinPosition(bad.vertex_streams[2][0],bad.skins[0],unrelated)&&
            !PreviewExplicitEyeGaze(bad,unrelated,spec,target,error),"Weighted unrelated nonfinite pose refused");
        std::cout<<"Actual named Ozz eye tracks, explicit bounded model-space preview and skin test PASS; exact parent/lid blink/disabled pose, unsafe ownership/axes/target/zero-weight skin and finite overflow rejected. No artist/runtime gaze admission.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
