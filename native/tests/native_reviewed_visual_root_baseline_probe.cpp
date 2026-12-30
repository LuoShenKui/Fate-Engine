// Independent no-X native Ozz baseline. Does not alter original strict
// signed bind identity condition or approve any runtime pose/physical gate.
#include "native_project.h"
#include "native_project_files.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
using J=nlohmann::json;
using Basis=std::array<float,9>;
constexpr Basis identity{1,0,0,0,1,0,0,0,1};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
Basis Of(const CharacterMatrix& m){return {m[0],m[1],m[2],m[4],m[5],m[6],m[8],m[9],m[10]};}
double Delta(Basis a,Basis b)
{
    double result=0;
    for(unsigned i=0;i<a.size();++i)
    {
        Need(std::isfinite(a[i])&&std::isfinite(b[i]),"finite native baseline matrix basis");
        result=std::max(result,std::abs(double(a[i])-b[i]));
    }
    return result;
}
bool Same(const CharacterMotionClip& a,const CharacterMotionClip& b)
{
    if(a.duration_seconds!=b.duration_seconds||a.tracks.size()!=b.tracks.size())return false;
    for(std::size_t i=0;i<a.tracks.size();++i)
    {
        const auto& x=a.tracks[i];const auto& y=b.tracks[i];
        if(x.node!=y.node||x.keys.size()!=y.keys.size())return false;
        for(std::size_t k=0;k<x.keys.size();++k)
            if(x.keys[k].time_seconds!=y.keys[k].time_seconds||x.keys[k].local_rotation_xyzw!=y.keys[k].local_rotation_xyzw)
                return false;
    }
    return true;
}
std::uint32_t Node(const SkinnedCharacter& rig,std::string_view name)
{
    const auto it=std::ranges::find(rig.node_names,name);
    Need(it!=rig.node_names.end()&&std::ranges::count(rig.node_names,name)==1,"unique original root/parent");
    return static_cast<std::uint32_t>(it-rig.node_names.begin());
}
}
int main(int argc,char** argv)
{
    try
    {
        Need(argc==4,"usage: baseline probe ORIGINAL_NO_X_REVIEWED_PROJECT OLD_MOVE_XY_DIAGNOSTIC actual-trace.log");
        const auto old_bytes=ReadNativeSourceFile(argv[1]),new_bytes=ReadNativeSourceFile(argv[2]),log=ReadNativeSourceFile(argv[3]);
        Need(Hash(old_bytes)=="2dc102f405cdc6ba480d167972505c70108daf4fc3443933f5df44c9b1b4d5aa"&&
             Hash(new_bytes)=="e6a3dbd555013d52f096cd461f4d767ae31606bd5aa9aa3a70f044a3353cf183","exact existing no-X and X/Y diagnostic fixture bytes");
        std::string error;const auto a=LoadNativeProject(argv[1],error),b=LoadNativeProject(argv[2],error);
        Need(a&&b&&a->character&&b->character&&a->character_locomotion&&b->character_locomotion,"actual signed Projects load");
        const auto& rig=*a->character;const auto& old=*a->character_locomotion;const auto& xy=*b->character_locomotion;
        Need(a->character_runtime_sha256==b->character_runtime_sha256&&
             a->character_runtime_sha256=="dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9"&&
             rig.node_names==b->character->node_names&&rig.node_parents==b->character->node_parents&&
             rig.bind_world==b->character->bind_world&&old.reviewed_move_visual_root_x_curve.empty()&&
             !xy.reviewed_move_visual_root_x_curve.empty(),"actual same original bind rig and old no-X vs explicit diagnostic X");
        const auto root=Node(rig,"Fate_Root"),parent=Node(rig,"Fate_HeadRig_v01");
        Need(rig.node_parents.at(root)==parent,"actual direct root parent");
        // Absolute bind identity remains strictly meaningful and exact.
        const CharacterMatrix bind_identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        Need(rig.bind_world.at(root)==bind_identity&&rig.bind_world.at(parent)==bind_identity,
            "exact actual source native bind root/parent identity");
        Basis base_root{},base_parent{};bool have=false;double decoded_root_abs=0,decoded_parent_abs=0;
        double clip_reference_max=0,old_reference_max=0,new_reference_max=0,actual_reference_max=0;
        unsigned clip_samples=0;
        for(unsigned c=0;c<3;++c)
        {
            Need(Same(old.clips[c],xy.clips[c]),"no new motion data in diagnostic");
            Need(std::ranges::none_of(old.clips[c].tracks,[&](const auto& track){return track.node==root||track.node==parent;}),
                "actual original clip has no authored root/parent rotation track");
            NativeCharacterMotion clip;
            Need(clip.Initialize(rig,old.clips[c]),"actual native Ozz no-X standalone old clip");
            for(unsigned i=0;i<33;++i)
            {
                Need(clip.SampleLoop(old.clips[c].duration_seconds*float(i)/32.F),"actual 33 old clip samples");
                const auto pose=clip.WorldPose();const auto r=Of(pose[root]),p=Of(pose[parent]);
                if(!have){base_root=r;base_parent=p;have=true;}
                clip_reference_max=std::max({clip_reference_max,Delta(r,base_root),Delta(p,base_parent)});
                decoded_root_abs=std::max(decoded_root_abs,Delta(r,identity));
                decoded_parent_abs=std::max(decoded_parent_abs,Delta(p,identity));
                for(unsigned k:{12U,13U,14U})Need(pose[root][k]==0.F&&pose[parent][k]==0.F,
                    "standalone old clip contains no root/parent translations");
                ++clip_samples;
            }
        }
        NativeCharacterMotion baseline,diagnostic;
        Need(baseline.InitializeLocomotion(rig,old)&&diagnostic.InitializeLocomotion(rig,xy),"actual old no-X and X/Y locomotion");
        unsigned nonzero=0;
        double basis_between_paths=0,translation_error=0;
        for(unsigned i=0;i<200;++i)
        {
            const bool grounded=!(i>=80&&i<90);
            const float speed=(i>=15&&i<125)||(i>=150&&i<190)?old.move_speed_mps:0.F;
            Need(baseline.AdvanceLocomotion(1.F/60.F,speed,grounded)&&diagnostic.AdvanceLocomotion(1.F/60.F,speed,grounded),
                "actual old no-X and X/Y 60Hz state transition");
            const auto s=baseline.WalkPoseSample(),d=diagnostic.WalkPoseSample();
            Need(s&&d&&s->phase==d->phase&&s->weight==d->weight&&s->state==d->state&&
                baseline.BlendWeights()==diagnostic.BlendWeights(),"visual curves cannot affect state/clock");
            const auto x=SampleMoveVisualRootYCurve(xy.reviewed_move_visual_root_x_curve,d->phase)*d->weight;
            const auto y0=SampleMoveVisualRootYCurve(old.move_visual_root_y_curve,s->phase)*s->weight;
            const auto y1=SampleMoveVisualRootYCurve(xy.move_visual_root_y_curve,d->phase)*d->weight;
            nonzero+=std::abs(x)>.001F;
            for(auto pair:{std::pair{root,base_root},std::pair{parent,base_parent}})
            {
                const auto& m=baseline.WorldPose()[pair.first];const auto& n=diagnostic.WorldPose()[pair.first];
                old_reference_max=std::max(old_reference_max,Delta(Of(m),pair.second));
                new_reference_max=std::max(new_reference_max,Delta(Of(n),pair.second));
                basis_between_paths=std::max(basis_between_paths,Delta(Of(m),Of(n)));
                translation_error=std::max({translation_error,std::abs(double(m[12])),
                    std::abs(double(m[13])-y0),std::abs(double(m[14])),std::abs(double(n[12])-x),
                    std::abs(double(n[13])-y1),std::abs(double(n[14]))});
            }
        }
        Need(nonzero>50,"meaningful new X sample path");
        // Compare actual submitted X/Y trace to independently captured no-X
        // native Ozz reference, never deriving expectation from trace values.
        unsigned actual_rows=0;double actual_root_abs=0,actual_parent_abs=0;
        bool contract=false;std::istringstream lines(log);std::string line;
        while(std::getline(lines,line))
        {
            if(line.starts_with("ReviewedVisualRootContract,"))
            {
                const auto j=J::parse(line.substr(std::string_view("ReviewedVisualRootContract,").size()));
                Need(!contract&&j.at("project_sha256")==Hash(new_bytes)&&j.at("root_node")==root&&j.at("parent_node")==parent,
                    "exact actual trace contract");
                contract=true;
            }
            if(!line.starts_with("ReviewedVisualRootPose,"))continue;
            const auto j=J::parse(line.substr(std::string_view("ReviewedVisualRootPose,").size()));
            Need(j.at("frame")==actual_rows++,"actual ordered submitted root rows");
            const auto r=Of(j.at("root_pose").get<CharacterMatrix>()),p=Of(j.at("parent_pose").get<CharacterMatrix>());
            actual_reference_max=std::max({actual_reference_max,Delta(r,base_root),Delta(p,base_parent)});
            actual_root_abs=std::max(actual_root_abs,Delta(r,identity));actual_parent_abs=std::max(actual_parent_abs,Delta(p,identity));
        }
        Need(contract&&actual_rows==168,"complete actual trace root rows");
        const bool baseline_relative=clip_reference_max<=2e-6&&old_reference_max<=2e-6&&new_reference_max<=2e-6&&
            actual_reference_max<=2e-6&&basis_between_paths==0&&translation_error<=2e-6;
        const bool strict_absolute=actual_root_abs<=2e-6&&actual_parent_abs<=2e-6;
        Need(ReadNativeSourceFile(argv[1])==old_bytes&&ReadNativeSourceFile(argv[2])==new_bytes,"source diagnostic Projects unchanged");
        // This private baseline contains only nine decoded basis scalars each;
        // do not publish private matrices. Publish digests and error metrics.
        const J result={{"schema","fate.native.reviewed-visual-root-baseline-probe.v1"},
            {"scope","actual original no-X Ozz independent decoder baseline, not old strict bind gate waiver or gait admission"},
            {"old_project_sha256",Hash(old_bytes)},{"xy_project_sha256",Hash(new_bytes)},{"actual_trace_sha256",Hash(log)},
            {"runtime_sha256",a->character_runtime_sha256},{"root_node",root},{"parent_node",parent},
            {"independent_decoded_root_basis",base_root},{"independent_decoded_parent_basis",base_parent},
            {"old_standalone_clip_samples",clip_samples},{"old_and_XY_locomotion_samples_each",200},{"actual_rendered_root_rows",actual_rows},
            {"decoded_root_absolute_basis_max_error",decoded_root_abs},{"decoded_parent_absolute_basis_max_error",decoded_parent_abs},
            {"old_standalone_relative_basis_max_error",clip_reference_max},{"old_locomotion_relative_basis_max_error",old_reference_max},
            {"xy_locomotion_relative_basis_max_error",new_reference_max},{"actual_trace_relative_basis_max_error",actual_reference_max},
            {"old_vs_XY_basis_difference_max",basis_between_paths},{"old_XY_translation_error_max_m",translation_error},
            {"actual_trace_absolute_root_basis_max_error",actual_root_abs},{"actual_trace_absolute_parent_basis_max_error",actual_parent_abs},
            {"strict_absolute_presented_basis_pass",strict_absolute},{"independent_baseline_relative_basis_pass",baseline_relative},
            {"signed_bind_identity_exact",true},{"motion_admitted",false}};
        std::cout<<result.dump(2)<<'\n';
        return baseline_relative?0:1;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
