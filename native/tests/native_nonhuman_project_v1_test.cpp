#include "native_bundle.h"
#include "native_project.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string_view>

namespace {
using J=nlohmann::ordered_json;
using V=std::array<float,3>;
#ifdef FATE_NONHUMAN_V1_LEGACY_COMPRESSED_DIAGNOSTIC
constexpr bool legacy_diagnostic=true;
#else
constexpr bool legacy_diagnostic=false;
#endif
constexpr float strict_raw_threshold=3e-4F;
// Bounded historical diagnostic envelope, NOT an acceptance tolerance.
// Actual 8e0fa7d compressed whole-rig max skin error was 0.000688m.
constexpr float diagnostic_envelope=1e-3F;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class A> bool Close(const A& a,const A& b,float eps=3e-4F)
{return std::ranges::equal(a,b,[&](float x,float y){return std::isfinite(x)&&std::isfinite(y)&&std::abs(x-y)<=eps;});}
template<class A> float MaxError(const A& a,const A& b)
{
    Need(a.size()==b.size(),"Diagnostic oracle shape mismatch");float peak=0.F;
    for(std::size_t i=0;i<a.size();++i){
        Need(std::isfinite(a[i])&&std::isfinite(b[i]),"Nonfinite diagnostic oracle/sample");
        peak=std::max(peak,std::abs(a[i]-b[i]));
    }
    return peak;
}
V Add(V a,V b){for(unsigned i=0;i<3;++i)a[i]+=b[i];return a;}
V Sub(V a,V b){for(unsigned i=0;i<3;++i)a[i]-=b[i];return a;}
V Mul(V a,float w){for(float& x:a)x*=w;return a;}
V Origin(const CharacterMatrix& m){return {m[12],m[13],m[14]};}
std::string Hash(const J& j){const auto b=j.dump();return picosha2::hash256_hex_string(b.begin(),b.end());}

J Snapshot(const NativeProject& p)
{
    Need(p.character&&p.character_motion&&!p.character_binds_player&&!p.character_locomotion&&
        !p.character_route_goal&&!p.character_walk_support&&p.character_spring_roots.empty()&&
        p.character_pose_hz==12&&!p.player_spawn&&p.additional_actors.empty(),"Expected standalone nonhuman scene binding only");
    const auto& c=*p.character;
    Need(c.node_names.size()==19&&c.skins.size()==1&&c.skins[0].size()==18&&c.primitives.size()==1&&
        c.materials.size()==1&&c.materials[0].name=="GenericTechnical"&&c.materials[0].semantic=="Generic"&&
        c.garment_contacts.empty()&&!c.authored_vrm0_springs,"Expected original generic technical asset");
    Need(p.character_runtime_sha256=="4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a"&&
        p.character_material_sha256.size()==64&&p.character_motion_sha256.size()==64,
        "Exact signed original technical asset and material/motion hashes required");
    // Independent actual node-index witness from existing unchanged generator
    // (not glTF DFS order; tail Pivot, Link and End at indices 6,18,13).
    constexpr unsigned pivot=6, link=18, end=13;
    Need(c.node_names[pivot]=="TailPivot"&&c.node_names[link]=="TailLink"&&c.node_names[end]=="TailEnd"&&
         c.node_parents[link]==pivot&&c.node_parents[end]==link,"Actual generic named tail hierarchy");
    Need(p.character_motion->tracks.size()==1&&p.character_motion->tracks[0].node==pivot&&
        p.character_motion->tracks[0].keys.size()==3&&p.character_motion->duration_seconds==1.F,
        "Signed motion must resolve actual selected arbitrary node");
    const std::array<V,3> rest{{{0,-.75F,-.25F},{0,-1.125F,-.5F},{0,-1.5F,-.75F}}};
    Need(Close(Origin(c.bind_world[pivot]),rest[0])&&Close(Origin(c.bind_world[link]),rest[1])&&
        Close(Origin(c.bind_world[end]),rest[2]),"Independent tail rest oracle");
    const auto& prim=c.primitives[0];
    const auto& vs=c.vertex_streams.at(prim.vertex_stream);
    Need(vs.size()==54&&prim.indices.size()==54&&prim.morph_targets.size()==1&&
        prim.morph_targets[0].name=="TailAccent","Expected actual generic mesh");
    const auto is_tail=[&](unsigned n){return n==pivot||n==link||n==end;};
    NativeCharacterMotion motion;Need(motion.Initialize(c,*p.character_motion),"Actual Ozz runtime initialization");
    NativeCharacterMotion explicit_compressed;
    if constexpr(legacy_diagnostic)
        Need(explicit_compressed.Initialize(c,*p.character_motion,NativeClipSamplingMode::Compressed),
            "Explicit compressed parity initialization failed");
    unsigned skin_raw_failures=0,joint_raw_failures=0,matrix_raw_failures=0;
    float skin_raw_peak=0.F,joint_raw_peak=0.F,matrix_raw_peak=0.F;
    J first_skin_failure=nullptr;
    J frames=J::array();std::vector<CharacterMatrix> neutral;std::vector<V> neutral_vertices;
    unsigned vertex_checks=0,moved_checks=0,raw_neutral_over_old_threshold=0;
    float raw_neutral_max_component=0.F;
    for(float t:{0.F,.25F,.5F,.75F,1.F}){
        Need(motion.SampleLoop(t),"Actual Ozz signed clip sample");
        const auto pose=motion.WorldPose();Need(pose.size()==19,"Full arbitrary pose retained");
        if constexpr(legacy_diagnostic){
            Need(explicit_compressed.SampleLoop(t)&&std::ranges::equal(pose,explicit_compressed.WorldPose()),
                "Legacy default differs from explicit compressed sampling");
        }
        if(neutral.empty())neutral.assign(pose.begin(),pose.end());
        const float theta=t==.5F?std::numbers::pi_v<float>*.5F:
            (t==.25F||t==.75F)?std::numbers::pi_v<float>*.25F:0.F;
        const auto xform=[&](unsigned n,V v){
            if(!is_tail(n))return v;
            v=Sub(v,rest[0]);return Add(rest[0],{std::cos(theta)*v[0]-std::sin(theta)*v[1],
                std::sin(theta)*v[0]+std::cos(theta)*v[1],v[2]});
        };
        if constexpr(legacy_diagnostic){
            const std::array<unsigned,3> ids{pivot,link,end};
            for(unsigned k=0;k<ids.size();++k){
                const auto id=ids[k];const auto expected_origin=xform(id,rest[k]);
                const float err=MaxError(Origin(pose[id]),expected_origin);
                Need(err<=diagnostic_envelope,"Legacy diagnostic outside measured historical joint envelope");
                // The historical strict test evaluated all joint origins
                // first each sample, before the first skin failure. Do not
                // substitute a different earlier strict failure category.
                if(first_skin_failure.is_null())
                    Need(err<=strict_raw_threshold,"Earlier strict joint-origin failure differs from historical skin failure");
                joint_raw_peak=std::max(joint_raw_peak,err);joint_raw_failures+=err>strict_raw_threshold;
            }
            for(unsigned n=0;n<pose.size();++n){
                auto expected=c.bind_world[n];
                if(is_tail(n)){
                    expected[0]=std::cos(theta);expected[1]=std::sin(theta);
                    expected[4]=-std::sin(theta);expected[5]=std::cos(theta);
                    const auto o=xform(n,Origin(c.bind_world[n]));
                    std::copy(o.begin(),o.end(),expected.begin()+12);
                }
                const float err=MaxError(pose[n],expected);
                Need(err<=diagnostic_envelope,"Legacy diagnostic outside measured historical matrix envelope");
                matrix_raw_peak=std::max(matrix_raw_peak,err);matrix_raw_failures+=err>strict_raw_threshold;
            }
        }else{
            Need(Close(Origin(pose[pivot]),rest[0])&&Close(Origin(pose[link]),xform(link,rest[1]))&&
                Close(Origin(pose[end]),xform(end,rest[2])),"Tail branch actual Ozz analytical position oracle");
        }
        for(unsigned n=0;n<pose.size();++n)if(!is_tail(n))Need(pose[n]==neutral[n],"Unrelated actual Ozz branch moved");
        J skin=J::array();unsigned moved=0;
        for(std::size_t i=0;i<vs.size();++i){
            const auto& v=vs[i];
            const auto actual=SkinPosition(v,c.skins.at(prim.skin),pose);
            V expected{};bool related=false;
            for(unsigned k=0;k<4;++k)if(v.weights[k]>0){
                const auto owner=c.skins.at(prim.skin).at(v.joints[k]).node;
                related=related||is_tail(owner);
                expected=Add(expected,Mul(xform(owner,v.position),v.weights[k]));
            }
            // Ozz-compressed pose can differ slightly from raw authored bind
            // even at phase zero. Keep independent raw analytical tolerance
            // intact, but measure motion against actual phase-zero skin.
            if constexpr(legacy_diagnostic){
                Need(actual.has_value(),"Actual weighted skin position unavailable");
                const float err=MaxError(*actual,expected);
                Need(err<=diagnostic_envelope,"Legacy diagnostic outside measured historical skin envelope");
                skin_raw_peak=std::max(skin_raw_peak,err);
                if(err>strict_raw_threshold){
                    ++skin_raw_failures;
                    if(first_skin_failure.is_null())first_skin_failure={{"seconds",t},{"vertex",i},{"max_component_error_m",err}};
                }
            }else Need(actual&&Close(*actual,expected),"Actual weighted skin position differs from independent oracle");
            ++vertex_checks;
            if(t==0.F){
                neutral_vertices.push_back(*actual);
                for(unsigned k=0;k<3;++k)
                    raw_neutral_max_component=std::max(raw_neutral_max_component,std::abs((*actual)[k]-v.position[k]));
                if(!Close(*actual,v.position,1e-5F))++raw_neutral_over_old_threshold;
            }
            const auto& phase_zero=neutral_vertices.at(i);
            if(!related||theta==0.F)Need(*actual==phase_zero,"Unrelated or phase-zero-return actual skin differs from exact Ozz neutral");
            if(related&&!Close(*actual,phase_zero,1e-5F))++moved;
            skin.push_back(*actual);
        }
        Need((theta==0.F&&moved==0)||(theta!=0.F&&moved>0),"Actual selected branch must move at nonzero phase only");
        moved_checks+=moved;
        J matrices=J::array();for(const auto& m:pose)matrices.push_back(m);
        frames.push_back({{"time",t},{"matrices",matrices},{"skin",skin}});
    }
    J receipt={{"kind","native.v1.nonhuman.standalone.clip.technical"},{"scene_sha256",p.scene_runtime_sha256},
        {"recipe_sha256",p.recipe_sha256},{"glb_sha256",p.character_runtime_sha256},{"material_sha256",p.character_material_sha256},
        {"motion_sha256",p.character_motion_sha256},{"node_count",19},{"joint_count",18},{"track_node","TailPivot"},
        {"samples",5},{"weighted_vertex_oracle_checks",vertex_checks},{"moved_vertex_samples",moved_checks},
        {"unrelated_and_phase_zero_skin_exact",true},{"raw_to_actual_ozz_neutral_max_component",raw_neutral_max_component},
        {"raw_to_actual_ozz_neutral_vertices_over_old_1e_5_threshold",raw_neutral_over_old_threshold},
        {"actual_pose_skin_sha256",Hash(frames)},{"native_gameplay_accepted",false},{"art_accepted",false}};
    if constexpr(legacy_diagnostic){
        // Reproduce the actual 48ee failure numerically. A missing skin
        // failure is not silently accepted as this historical diagnostic.
        Need(skin_raw_failures>0&&skin_raw_peak>strict_raw_threshold&&!first_skin_failure.is_null(),
            "Prior signed v1 strict skin failure was not reproduced");
        receipt["kind"]="native.v1.nonhuman.legacy-compressed.diagnostic";
        receipt["sampler"]="default-compressed";
        receipt["default_explicit_compressed_pose_exact"]=true;
        receipt["strict_precision_pass"]=false;
        receipt["strict_raw_threshold"]=strict_raw_threshold;
        receipt["diagnostic_envelope_not_acceptance"]=diagnostic_envelope;
        receipt["skin_raw_failure_count"]=skin_raw_failures;
        receipt["joint_raw_failure_count"]=joint_raw_failures;
        receipt["matrix_raw_failure_count"]=matrix_raw_failures;
        receipt["skin_raw_max_component_m"]=skin_raw_peak;
        receipt["joint_raw_max_component_m"]=joint_raw_peak;
        receipt["matrix_raw_max_component"]=matrix_raw_peak;
        receipt["first_skin_strict_failure"]=first_skin_failure;
    }
    return receipt;
}
}
int main(int argc,char** argv)
{
    try{
        std::string error;
        if(argc==2&&std::string_view(argv[1])=="--check-bundle"){
            const auto executable=std::filesystem::canonical(std::filesystem::u8path(argv[0]));
            NativeBundle bundle(executable.parent_path().parent_path());
            const auto path=bundle.ProjectPath().u8string();
            const auto project=LoadNativeProjectWithFileAccess(reinterpret_cast<const char*>(path.c_str()),error,bundle);
            if(!project)throw std::runtime_error(error);
            bundle.CheckProjectClosure();
            std::cout<<Snapshot(*project).dump()<<'\n';
        }else if(argc==3&&std::string_view(argv[1])=="inspect"){
            NativeProjectSource source;
            const auto project=LoadNativeProject(argv[2],error,&source);
            if(!project)throw std::runtime_error(error);
            Need(!source.project_bytes.empty()&&!source.recipe_bytes.empty(),"Exact source snapshot must be retained");
            std::cout<<Snapshot(*project).dump()<<'\n';
        }else throw std::runtime_error("Use inspect PROJECT or --check-bundle (tiny test verifier only)");
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
