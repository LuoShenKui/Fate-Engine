// Independent candidate same-clip no-X oracle, private technical binding only.
// Uses actual signed descriptor/rig/Move and actual Ozz; never reads render logs.
#include "native_project.h"
#include "native_project_files.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
using J=nlohmann::json;
using Basis=std::array<float,9>;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
Basis Of(const CharacterMatrix& m){return {m[0],m[1],m[2],m[4],m[5],m[6],m[8],m[9],m[10]};}
double Delta(Basis a,Basis b)
{
    double result=0;
    for(unsigned i=0;i<a.size();++i)
    {
        Check(std::isfinite(a[i])&&std::isfinite(b[i]),"finite actual decoded basis");
        result=std::max(result,std::abs(double(a[i])-b[i]));
    }
    return result;
}
std::uint32_t Node(const SkinnedCharacter& rig,std::string_view name)
{
    const auto it=std::ranges::find(rig.node_names,name);
    Check(it!=rig.node_names.end()&&std::ranges::count(rig.node_names,name)==1,"unique root/armature");
    return static_cast<std::uint32_t>(it-rig.node_names.begin());
}
}
int main(int argc,char** argv)
{
    try
    {
        Check(argc==2,"usage: fullrun same-clip no-X baseline EXACT_PRIVATE_TECHNICAL_PROJECT");
        const auto path=std::filesystem::canonical(argv[1]);
        const auto bytes=ReadNativeSourceFile(path);
        Check(Hash(bytes)=="d8b35576453b8bf083f17dec372026dcd234ed4088667c1e542027ba49f874e7",
            "exact approved diagnostic only, not arbitrary project");
        const auto descriptor=J::parse(bytes);
        const auto& modes=descriptor.at("character").at("locomotion");
        const auto dir=path.parent_path();
        std::array<std::string,3> clip_hashes,clip_bytes;
        const std::array labels{"idle","move","air"};
        for(unsigned i=0;i<3;++i)
        {
            const auto& link=modes.at(labels[i]);
            const auto file=dir/link.at("path").get<std::string>();
            Check(std::filesystem::canonical(file)==file,"exact private project-local motion");
            clip_bytes[i]=ReadNativeSourceFile(file);clip_hashes[i]=Hash(clip_bytes[i]);
            Check(clip_hashes[i]==link.at("sha256").get<std::string>(),"actual signed motion bytes");
        }
        Check(clip_hashes[0]=="7082391f6f9d7cfd92a4a7b681a4dd60999735aa65a459055e69ed9de35e83b5"&&
            clip_hashes[1]=="dde578faadef802b79caa4b3878d2efa54e604fcd33ed7dc304195daf89ff6e9"&&
            clip_hashes[2]=="602cdac41e84d1a0fb52407746c77ccdd057bd61fdbbcface13d4ccd9cf5b7d7",
            "exact candidate and unchanged old Idle/Air");
        std::string error;const auto p=LoadNativeProject(path.string().c_str(),error);
        Check(p&&p->character&&p->character_locomotion,"actual private technical Project loader");
        const auto& rig=*p->character;const auto& proposed=*p->character_locomotion;
        Check(p->character_runtime_sha256=="dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9"&&
            !proposed.reviewed_move_visual_root_x_curve.empty()&&p->character_pose_hz==12&&p->character_walk_support,
            "exact reviewed private rig/profile");
        const auto root=Node(rig,"Fate_Root"),parent=Node(rig,"Fate_HeadRig_v01");
        const CharacterMatrix bind_identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        constexpr Basis identity{1,0,0,0,1,0,0,0,1};
        Check(rig.node_parents.at(root)==parent&&rig.bind_world.at(root)==bind_identity&&
            rig.bind_world.at(parent)==bind_identity,"exact actual signed bind identity frames");
        Basis base_root{},base_parent{};bool have=false;double abs_root=0,abs_parent=0,clip_relative=0;
        unsigned standalone=0,root_keys=0;
        // Capture exact new Move standalone FIRST. Never infer from old
        // no-track root or from any previous/actual renderer trace.
        for(unsigned c:{1U,0U,2U})
        {
            const auto& clip=proposed.clips[c];
            Check(std::ranges::none_of(clip.tracks,[&](const auto& t){return t.node==parent;}),
                "actual armature parent no authored rotation");
            const auto track=std::ranges::find_if(clip.tracks,[&](const auto& t){return t.node==root;});
            if(c==1)
            {
                Check(track!=clip.tracks.end()&&track->keys.size()==17,"actual candidate explicit root track");
                for(const auto& key:track->keys)
                {
                    Check(key.local_rotation_xyzw==std::array<float,4>{0,0,0,1},"actual explicit candidate root identity at every key");
                    ++root_keys;
                }
            }
            else Check(track==clip.tracks.end(),"unchanged old Idle/Air root absent");
            NativeCharacterMotion motion;
            Check(motion.Initialize(rig,clip),"actual candidate same-clip native Ozz standalone");
            for(unsigned i=0;i<33;++i)
            {
                Check(motion.SampleLoop(clip.duration_seconds*float(i)/32.F),"actual Ozz 17+16 samples");
                const auto r=Of(motion.WorldPose()[root]),q=Of(motion.WorldPose()[parent]);
                if(!have){base_root=r;base_parent=q;have=true;}
                clip_relative=std::max({clip_relative,Delta(r,base_root),Delta(q,base_parent)});
                abs_root=std::max(abs_root,Delta(r,identity));abs_parent=std::max(abs_parent,Delta(q,identity));
                for(unsigned k:{12U,13U,14U})Check(motion.WorldPose()[root][k]==0&&motion.WorldPose()[parent][k]==0,
                    "actual standalone original root/parent no hidden translation");
                ++standalone;
            }
        }
        // Disable only lateral curve in memory; the exact same candidate
        // Move, Y curve, clocks, blend, rig and all other fields remain.
        auto no_x=proposed;no_x.reviewed_move_visual_root_x_curve.clear();
        NativeCharacterMotion baseline,xy;
        Check(baseline.InitializeLocomotion(rig,no_x)&&xy.InitializeLocomotion(rig,proposed),"actual candidate X vs same candidate no-X");
        double nox_relative=0,xy_relative=0,between=0,translation_error=0;
        unsigned nonzero=0;
        for(unsigned i=0;i<200;++i)
        {
            const bool grounded=!(i>=80&&i<90);
            const float speed=(i>=15&&i<125)||(i>=150&&i<190)?proposed.move_speed_mps:0.F;
            Check(baseline.AdvanceLocomotion(1.F/60.F,speed,grounded)&&xy.AdvanceLocomotion(1.F/60.F,speed,grounded),
                "actual same candidate 60Hz cross-state sample");
            const auto a=baseline.WalkPoseSample(),b=xy.WalkPoseSample();
            Check(a&&b&&a->phase==b->phase&&a->weight==b->weight&&a->state==b->state&&
                baseline.BlendWeights()==xy.BlendWeights(),"candidate X must not affect clocks/blend");
            const auto x=SampleMoveVisualRootYCurve(proposed.reviewed_move_visual_root_x_curve,b->phase)*b->weight;
            const auto y=SampleMoveVisualRootYCurve(proposed.move_visual_root_y_curve,b->phase)*b->weight;
            nonzero+=std::abs(x)>.001F;
            for(auto node:{root,parent})
            {
                const auto expected=node==root?base_root:base_parent;
                const auto& m=baseline.WorldPose()[node];const auto& n=xy.WorldPose()[node];
                nox_relative=std::max(nox_relative,Delta(Of(m),expected));
                xy_relative=std::max(xy_relative,Delta(Of(n),expected));
                between=std::max(between,Delta(Of(m),Of(n)));
                translation_error=std::max({translation_error,std::abs(double(m[12])),std::abs(double(n[12])-x),
                    std::abs(double(m[13])-y),std::abs(double(n[13])-y),std::abs(double(m[14])),std::abs(double(n[14]))});
            }
        }
        Check(root_keys==17&&standalone==99&&nonzero>50,"actual meaningful complete candidate samples");
        Check(ReadNativeSourceFile(path)==bytes,"original private technical source unchanged");
        for(unsigned i=0;i<3;++i)Check(ReadNativeSourceFile(dir/modes.at(labels[i]).at("path").get<std::string>())==clip_bytes[i],
            "all actual motion files unchanged");
        const bool pass=clip_relative<=2e-6&&nox_relative<=2e-6&&xy_relative<=2e-6&&between==0&&translation_error<=2e-6;
        const J result={{"schema","fate.native.fullrun-same-clip-visual-root-baseline.v1"},
            {"scope","actual independent candidate same-clip no-X Ozz baseline, private technical only; no rendered trace input or gait admission"},
            {"project_sha256",Hash(bytes)},{"runtime_sha256",p->character_runtime_sha256},{"clip_sha256",clip_hashes},
            {"root_node",root},{"parent_node",parent},{"explicit_candidate_identity_root_keys",root_keys},
            {"independent_decoded_root_basis",base_root},{"independent_decoded_parent_basis",base_parent},
            {"standalone_samples",standalone},{"same_candidate_nox_and_xy_samples_each",200},
            {"standalone_relative_basis_max_error",clip_relative},{"nox_relative_basis_max_error",nox_relative},
            {"xy_relative_basis_max_error",xy_relative},{"nox_vs_xy_basis_difference_max",between},{"translation_error_max_m",translation_error},
            {"decoded_root_absolute_basis_max_error",abs_root},{"decoded_parent_absolute_basis_max_error",abs_parent},
            {"signed_bind_identity_exact",true},{"strict_absolute_decoded_basis_pass",abs_root<=2e-6&&abs_parent<=2e-6},
            {"independent_candidate_baseline_pass",pass},{"motion_admitted",false},{"artist_approved",false}};
        std::cout<<result.dump(2)<<'\n';return pass?0:1;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
