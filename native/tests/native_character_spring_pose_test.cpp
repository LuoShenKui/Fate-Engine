#include "character_pose_exposure.h"
#include "character_secondary_clock.h"
#include "native_character_spring_pose.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>

namespace
{
constexpr CharacterMatrix At(float x,float y,float z)
{
    return {1,0,0,0, 0,1,0,0, 0,0,1,0, x,y,z,1};
}
bool Equal(std::span<const CharacterMatrix> a,std::span<const CharacterMatrix> b)
{
    return std::ranges::equal(a,b);
}
bool Synthetic()
{
    SkinnedCharacter asset;
    asset.bind_world={At(0,0,0),At(0,1,0),At(0,2,0),At(0,3,0),At(2,1,0)};
    asset.node_parents={std::nullopt,0,1,2,0};
    asset.authored_vrm0_springs=NativeVrmSpring{{{std::nullopt,{1},{},{1,0,0},25.F,8.F,.3F,.02F}},{}};
    NativeCharacterSpringPose a,b;
    constexpr std::array root{1U},wrong{4U};
    constexpr std::array duplicate{1U,1U};
    if (a.Bind(asset,wrong) || a.Bind(asset,duplicate) || !a.Bind(asset,root) || !b.Bind(asset,root) ||
        a.LinkCount()!=2 || a.Advance60({})) return false;
    auto copy_target=asset.bind_world;
    const auto copy_source=std::array{At(3,4,5),At(1,1,0),At(2,2,0),At(3,3,0),At(8,8,8)};
    if (a.CopyBranches({},copy_source) || !a.CopyBranches(copy_target,copy_source) ||
        copy_target[0]!=asset.bind_world[0] || copy_target[4]!=asset.bind_world[4] ||
        copy_target[1]!=copy_source[1] || copy_target[2]!=copy_source[2] || copy_target[3]!=copy_source[3]) return false;
    auto reparented=asset.bind_world;
    reparented[0]={0,1,0,0, -1,0,0,0, 0,0,1,0, 4,5,6,1};
    if (!a.RebaseAnimatedBranches(reparented,asset.bind_world) ||
        reparented[1]!=CharacterMatrix{0,1,0,0, -1,0,0,0, 0,0,1,0, 3,5,6,1} ||
        reparented[3][12]!=1.F || reparented[3][13]!=5.F || reparented[3][14]!=6.F ||
        reparented[4]!=asset.bind_world[4]) return false;
    auto singular=asset.bind_world;
    singular[0][0]=0;
    const auto saved_singular=singular;
    if (a.RebaseAnimatedBranches(singular,saved_singular)==false) return false; // unchanged parent path permits raw copy
    auto malformed=asset.bind_world;
    malformed[0][0]=0;
    const auto saved_target=reparented;
    if (a.RebaseAnimatedBranches(reparented,malformed) || reparented!=saved_target) return false;
    auto unsupported=asset;
    unsupported.authored_vrm0_springs->bone_groups[0].center=0;
    if (a.Bind(unsupported,root) || a.LinkCount()!=2) return false;
    unsupported=asset;
    unsupported.node_parents[4]=1;
    if (a.Bind(unsupported,root) || a.LinkCount()!=2) return false;
    const auto replay=[&]{
        for (int frame=0;frame<90;++frame)
        {
            if (!a.Advance60(asset.bind_world) || !b.Advance60(asset.bind_world) ||
                !Equal(a.Pose(),b.Pose()) || a.ResetLinksLastStep() ||
                a.Pose()[0]!=asset.bind_world[0] || a.Pose()[4]!=asset.bind_world[4] ||
                a.Pose()[1][12]!=0.F || a.Pose()[1][13]!=1.F) return false;
            for (int i=1;i<3;++i)
                if (std::abs(std::hypot(a.Pose()[i][12]-a.Pose()[i+1][12],
                    a.Pose()[i][13]-a.Pose()[i+1][13],a.Pose()[i][14]-a.Pose()[i+1][14])-1.F)>1e-5F)
                    return false;
        }
        return a.Pose()[3][12]>.1F;
    };
    if (!replay()) return false;
    const auto end=a.Pose()[3];
    a.Reset(); b.Reset();
    if (!a.Pose().empty() || !replay() || a.Pose()[3]!=end) return false;
    asset.authored_vrm0_springs->bone_groups.front().gravity=0.F;
    if (!a.Bind(asset,root) || !b.Bind(asset,root)) return false;
    // One scene-space vector must drive the same world direction for all
    // actor headings, independent of the camera. Calm stays byte identical.
    NativeCharacterSpringPose east,west,turned,calm,explicit_calm;
    if(!east.Bind(asset,root)||!west.Bind(asset,root)||!turned.Bind(asset,root)||
       !calm.Bind(asset,root)||!explicit_calm.Bind(asset,root))return false;
    const SpringActorFrame rotated{{0,0,0},std::numbers::pi_v<float>/2};
    for(unsigned frame=0;frame<90;++frame)
    {
        if(!east.Advance60(asset.bind_world,SpringActorFrame{{0,0,0},0},{2,0,0})||
           !west.Advance60(asset.bind_world,SpringActorFrame{{0,0,0},0},{-2,0,0})||
           !turned.Advance60(asset.bind_world,rotated,{2,0,0})||
           !calm.Advance60(asset.bind_world)||!explicit_calm.Advance60(asset.bind_world,std::nullopt,{0,0,0})||
           !Equal(calm.Pose(),explicit_calm.Pose())||east.ResetLinksLastStep()||west.ResetLinksLastStep()||
           turned.ResetLinksLastStep()||east.Pose()[4]!=asset.bind_world[4])return false;
    }
    const auto x=east.Pose()[3][12], mirrored=west.Pose()[3][12], z=turned.Pose()[3][14];
    const auto previous=east.Pose()[3];
    if(x<=.01F||std::abs(x+mirrored)>1e-5F||std::abs(x+z)>1e-5F||
       east.Advance60(asset.bind_world,std::nullopt,{4,0,4})||
       east.Advance60(asset.bind_world,std::nullopt,{0,std::numeric_limits<float>::quiet_NaN(),0})||
       east.Pose()[3]!=previous)return false;
    const SpringActorFrame start{{0,0,0},0};
    SpringActorFrame transform=start;
    if (!a.Advance60(asset.bind_world,start) || !b.Advance60(asset.bind_world,start)) return false;
    float left_of_root=0.F,after_halt=0.F;
    for (int n=1;n<=30;++n)
    {
        transform.origin[0]=static_cast<float>(std::min(10,n))*.03F;
        if (!a.Advance60(asset.bind_world,transform) || !b.Advance60(asset.bind_world,start)) return false;
        if (n==10) left_of_root=a.Pose()[3][12];
        if (n==11) after_halt=a.Pose()[3][12];
    }
    if (left_of_root>=-.015F || after_halt>=-.015F || b.Pose()[3]!=asset.bind_world[3]) return false;
    NativeCharacterSpringPose no_root, damped_root;
    if (no_root.Bind(asset,root,-.01F) || no_root.Bind(asset,root,1.01F) ||
        !no_root.Bind(asset,root,0.F) || !damped_root.Bind(asset,root,.25F)) return false;
    if (!no_root.Advance60(asset.bind_world,start) || !damped_root.Advance60(asset.bind_world,start)) return false;
    for (int n=1;n<=10;++n)
    {
        const SpringActorFrame moving{{static_cast<float>(n)*.03F,0,0},0.F};
        if (!no_root.Advance60(asset.bind_world,moving) || !damped_root.Advance60(asset.bind_world,moving)) return false;
    }
    if (!Equal(no_root.Pose(),asset.bind_world) || damped_root.Pose()[3][12]>=0 ||
        !(damped_root.Pose()[3][12]>left_of_root)) return false;

    transform.origin[0]=20;
    if (!a.Advance60(asset.bind_world,transform) || a.Pose()[3]!=asset.bind_world[3]) return false;
    asset.bind_world[2][12]=.25F; asset.bind_world[3][12]=.45F;
    if (!a.Bind(asset,root) || !a.Advance60(asset.bind_world,start)) return false;
    if (!a.Advance60(asset.bind_world,SpringActorFrame{{0,0,0},.15F}) || a.Pose()[3][14]>=-.02F) return false;
    const auto replay_rate=[&](unsigned rate,std::vector<CharacterMatrix>& receipt) {
        NativeCharacterSpringPose simulation;
        CharacterSecondaryClock clock;
        if (!simulation.Bind(asset,root) || !simulation.Advance60(asset.bind_world,start)) return false;
        float previous=0.F;
        for (unsigned n=1;n<=rate;++n)
        {
            const float next=std::min(.5F,static_cast<float>(n)/static_cast<float>(rate))*2.F;
            if (!clock.AdvanceInterpolated(1.0/rate,[&](float,float fraction) {
                const auto x=std::lerp(previous,next,fraction);
                if (!simulation.Advance60(asset.bind_world,SpringActorFrame{{x,0,0},0})) return false;
                receipt.push_back(simulation.Pose()[3]);
                return true;
            })) return false;
            previous=next;
        }
        return receipt.size()==60;
    };
    std::vector<CharacterMatrix> at60,at120,at144;
    if (!replay_rate(60,at60) || !replay_rate(120,at120) || !replay_rate(144,at144)) return false;
    for (std::size_t tick=0;tick<at60.size();++tick)
        for (std::size_t term=0;term<at60[tick].size();++term)
            if (std::abs(at60[tick][term]-at120[tick][term])>5e-5F ||
                std::abs(at60[tick][term]-at144[tick][term])>5e-5F) return false;
    std::cout<<"root world trajectory replays each 60 Hz pose within 0.00005 at 60/120/144 Hz display\n";
    std::cout<<"root translation creates inertial lag at motion and after halt; stationary and teleport remain neutral\n";
    return true;
}
bool Shino(const char* path)
{
    std::string error;
    const auto asset=LoadSkinnedCharacter(path,error);
    if (!asset || !asset->authored_vrm0_springs)
    {
        std::cerr<<error<<'\n'; return false;
    }
    std::vector<std::uint32_t> approved_roots;
    for (const auto& group : asset->authored_vrm0_springs->bone_groups)
        for (const auto root : group.roots)
            if (const auto& name=asset->node_names.at(root);
                name.starts_with("HairJoint-") || name.find("_Skirt")!=std::string::npos)
                approved_roots.push_back(root);
    NativeCharacterSpringPose spring;
    if (approved_roots.size()!=21 || !spring.Bind(*asset,approved_roots) || spring.LinkCount()!=54)
    {
        std::cerr<<"pinned hair/skirt rig binding failed, roots="<<approved_roots.size()<<'\n'; return false;
    }
    CharacterPoseExposure exposure(12);
    std::vector<CharacterMatrix> display;
    unsigned updates=0,hold=0,resets=0,hair_changes=0,skirt_changes=0;
    for (int frame=0;frame<60;++frame)
    {
        auto pose=asset->bind_world;
        const float x=.04F*std::sin(static_cast<float>(frame)*.13F);
        const float y=.035F*std::sin(static_cast<float>(frame)*.29F);
        for (auto& matrix : pose) { matrix[12]+=x; matrix[13]+=y; }
        if (!spring.Advance60(pose)) return false;
        resets+=spring.ResetLinksLastStep();
        for (const auto root : approved_roots)
        {
            float difference=0;
            for (int i=0;i<12;++i) difference+=std::abs(spring.Pose()[root][i]-pose[root][i]);
            if (difference>.001F)
            {
                if (asset->node_names[root].starts_with("HairJoint-")) ++hair_changes;
                else ++skirt_changes;
            }
        }
        for (std::size_t i=0;i<pose.size();++i)
        {
            const auto& name=asset->node_names[i];
            if ((name=="J_Bip_C_Head" || name.find("_Bust")!=std::string::npos) && spring.Pose()[i]!=pose[i])
                return false;
        }
        if (exposure.PublishThisFrame(1.0/60.0))
        {
            ++updates;
            display.assign(spring.Pose().begin(),spring.Pose().end());
        }
        else if (!Equal(display,spring.Pose())) ++hold;
    }
    std::cout<<"pinned roots="<<approved_roots.size()<<" links="<<spring.LinkCount()<<" pose_uploads="<<updates
        <<" held_during_internal_change="<<hold<<" hair_reactions="<<hair_changes
        <<" skirt_reactions="<<skirt_changes<<" contact_resets="<<resets<<'\n';
    // The held pose is a separate buffer; this is not a renderer or scene test.
    return updates==12 && hold==48 && hair_changes>0 && skirt_changes>0 && resets==0;
}
}

int main(int argc,char** argv)
{
    if (!Synthetic()) { std::cerr<<"native spring synthetic skeleton failed\n"; return 1; }
    std::cout<<"rig rejects unapproved/duplicate roots, preserves unaffected matrices and replay/reset is exact\n";
    return argc==1 || (argc==2 && Shino(argv[1])) ? 0 : 2;
}
