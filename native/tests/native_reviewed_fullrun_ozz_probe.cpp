// Actual unsigned native Ozz diagnostic. No Project mutation or staging API.
#include "native_project.h"
#include "native_project_files.h"
#include "native_motion_json.h"
#include "native_original_motion_guard.h"
#include <picosha2.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <array>
#include <cmath>
#include <limits>

namespace {
using J=nlohmann::json;
namespace fs=std::filesystem;
using P=std::array<float,3>;
void Need(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
std::string Hash(std::string_view bytes){return picosha2::hash256_hex_string(bytes.begin(),bytes.end());}
std::string Read(const fs::path& p)
{
    Need(fs::is_regular_file(p)&&fs::file_size(p)>0&&fs::file_size(p)<64U*1024U*1024U,"bounded review input");
    return ReadNativeSourceFile(p);
}
bool Same(const CharacterMotionClip& a,const CharacterMotionClip& b)
{
    if(a.duration_seconds!=b.duration_seconds||a.tracks.size()!=b.tracks.size())return false;
    for(std::size_t i=0;i<a.tracks.size();++i)
    {
        const auto& x=a.tracks[i];const auto& y=b.tracks[i];
        if(x.node!=y.node||x.keys.size()!=y.keys.size())return false;
        for(std::size_t j=0;j<x.keys.size();++j)
            if(x.keys[j].time_seconds!=y.keys[j].time_seconds||x.keys[j].local_rotation_xyzw!=y.keys[j].local_rotation_xyzw)
                return false;
    }
    return true;
}
std::uint32_t Node(const SkinnedCharacter& rig,const std::string& name)
{
    const auto it=std::ranges::find(rig.node_names,name);
    Need(it!=rig.node_names.end()&&std::ranges::count(rig.node_names,name)==1,"unique named actual native bone");
    return static_cast<std::uint32_t>(it-rig.node_names.begin());
}
P Transform(const CharacterMatrix& m,P p)
{
    return {m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12],
        m[1]*p[0]+m[5]*p[1]+m[9]*p[2]+m[13],
        m[2]*p[0]+m[6]*p[1]+m[10]*p[2]+m[14]};
}
double Distance(P a,P b){return std::hypot(double(a[0]-b[0]),double(a[1]-b[1]),double(a[2]-b[2]));}
struct Metrics
{
    double basis{},joint{},sole{};std::string worst_joint,worst_basis,worst_sole;unsigned count{},marker_count{};
    void Measure(std::string_view name,const CharacterMatrix& expected,const CharacterMatrix& actual,unsigned sample)
    {
        for(auto v:expected)Need(std::isfinite(v),"finite source matrix");
        for(auto v:actual)Need(std::isfinite(v),"finite actual Ozz matrix");
        const auto point=Distance({expected[12],expected[13],expected[14]},{actual[12],actual[13],actual[14]});
        if(point>joint){joint=point;worst_joint=std::string(name)+":"+std::to_string(sample);}
        for(unsigned c=0;c<3;++c)for(unsigned r=0;r<3;++r)
        {
            const auto diff=std::abs(double(expected[c*4+r])-actual[c*4+r]);
            if(diff>basis){basis=diff;worst_basis=std::string(name)+":"+std::to_string(sample);}
        }
        ++count;
        // Exact separately validated V03 rigid sole landmarks in ankle local meters.
        if(name=="Fate_Foot.L"||name=="Fate_Foot.R")
        {
            const float side=name=="Fate_Foot.L"?-1.F:1.F;
            const std::array markers{P{side*.0021942561F,-.0019689472F,.0795630068F},
                P{0,.0781256706F,.0410046466F},P{side*.0022510723F,.1439239532F,.0052401926F}};
            for(auto v:markers)
            {
                const auto d=Distance(Transform(expected,v),Transform(actual,v));
                if(d>sole){sole=d;worst_sole=std::string(name)+":"+std::to_string(sample);}
                ++marker_count;
            }
        }
    }
    J Receipt() const{return {{"matrices",count},{"rigid_sole_markers",marker_count},{"max_joint_origin_error_m",joint},
        {"max_basis_element_error",basis},{"max_sole_marker_error_m",sole},{"worst_joint",worst_joint},
        {"worst_basis",worst_basis},{"worst_sole",worst_sole}};}
    bool Pass() const{return count==38*33&&marker_count==6*33&&joint<=.001&&sole<=.001&&basis<=.004;}
};
void Compare(Metrics& metrics,const SkinnedCharacter& rig,std::span<const CharacterMatrix> matrices,
    const J& reference,unsigned sample)
{
    Need(reference.is_object()&&reference.size()==38&&matrices.size()==rig.node_names.size(),"actual reference matrix palette");
    for(const auto& [name,raw]:reference.items())
        metrics.Measure(name,raw.get<CharacterMatrix>(),matrices[Node(rig,name)],sample);
}
}
int main(int argc,char** argv)
{
    try
    {
        Need(argc==4,"usage: unsigned fullrun probe EXISTING_SIGNED_PROJECT REVIEW_JSON PRIVATE_BLENDER_REFERENCE_JSON");
        const fs::path project_path=fs::canonical(argv[1]);
        const auto source=Read(project_path),review_bytes=Read(argv[2]),reference_bytes=Read(argv[3]);
        const auto descriptor=J::parse(source),review=J::parse(review_bytes),reference=J::parse(reference_bytes);
        Need(review.at("schema")=="fate.original-full-run-review.v1"&&review.at("status")=="unsigned_review_only"&&
            review.at("native_admitted")==false&&review.at("physical_or_visual_accepted")==false&&
            review.at("old_project_sha256")==Hash(source)&&reference.at("schema")=="fate.original-full-run-blender-pose-reference.v1"&&
            reference.at("review_sha256")==Hash(review_bytes)&&reference.at("source_sha256")==review.at("source_sha256")&&
            reference.at("old_project_sha256")==Hash(source)&&reference.at("runtime_sha256")==review.at("runtime_sha256")&&
            reference.at("actual_source_head_receipt_pairs_verified")==330,
            "unsigned review/reference provenance");
        std::string error;
        const auto p=LoadNativeProject(project_path.string().c_str(),error);
        if(!p)throw std::runtime_error(error);
        Need(p->character&&p->character_locomotion&&p->character_binds_player&&p->character_pose_hz==12&&
            p->character_runtime_sha256==review.at("runtime_sha256").get<std::string>()&&p->character_locomotion->walk_cycle_meters==1.25F,
            "actual existing signed original V03 rig/locomotion");
        const auto& rig=*p->character;
        const auto& bind=descriptor.at("character").at("locomotion").at("move");
        const auto path=project_path.parent_path()/bind.at("path").get<std::string>();
        Need(fs::canonical(path)==path,"exact project-local old Move");
        const auto old_bytes=Read(path);
        Need(Hash(old_bytes)==bind.at("sha256").get<std::string>()&&Hash(old_bytes)==review.at("old_move_sha256").get<std::string>()&&
            reference.at("old_move_sha256")==Hash(old_bytes),"old signed Move exact");
        const auto old=J::parse(old_bytes);const auto& draft=review.at("native_rotation_draft");
        // Decoder is literally identical to the production verified wrapper.
        const auto old_decoded=DecodeNativeMotionV1(old,rig),clip=DecodeNativeMotionV1(draft,rig);
        Need(Same(old_decoded,p->character_locomotion->clips[1]),"actual existing signed loader/decoder exact semantics");
        Need(clip.tracks.size()==38&&clip.duration_seconds==old_decoded.duration_seconds&&
            std::ranges::all_of(clip.tracks,[](const auto& t){return t.keys.size()==17;}),"38 original tracks ×17 exact keys");
        Need(!FateOriginalMotionGuard::Validate(old,draft,error),"legacy protected Move guard must reject new baseline");
        for(unsigned i=0;i<5;++i)
        {
            auto bad=draft;
            if(i==0)bad["version"]=2;
            else if(i==1)bad["tracks"].push_back(bad["tracks"][0]);
            else if(i==2)bad["tracks"][0]["node"]="Fate_Unknown";
            else if(i==3)bad["tracks"][0]["rotation_xyzw"][1][0]=0.0;
            else bad["tracks"][0]["rotation_xyzw"][0][1]=2.0;
            bool rejected=false;
            try{(void)DecodeNativeMotionV1(bad,rig);}catch(const std::exception&){rejected=true;}
            Need(rejected,"malformed unsigned draft must reject through exact native parser");
        }
        const auto& samples=reference.at("samples");
        Need(samples.is_array()&&samples.size()==33,"all 17 actual keys and 16 source midpoints");
        NativeCharacterMotion direct;
        Need(direct.Initialize(rig,clip),"actual native Ozz candidate build");
        Metrics base,visual;
        for(unsigned i=0;i<33;++i)
        {
            const auto& row=samples.at(i);
            const float time=row.at("time_seconds").get<float>();
            Need(row.at("sample")==i&&row.at("phase")==double(i)/32.&&direct.SampleLoop(time),"actual loop sample");
            Compare(base,rig,direct.WorldPose(),row.at("base_model_matrices"),i);
        }
        auto locomotion=*p->character_locomotion;
        locomotion.clips[1]=clip;
        locomotion.move_visual_root_y_curve=review.at("move_visual_root_y_curve").get<std::vector<std::array<float,2>>>();
        locomotion.reviewed_move_visual_root_x_curve=review.at("move_visual_root_x_curve_review_only").get<std::vector<std::array<float,2>>>();
        Need(ValidReviewedMoveVisualRootXCurve(locomotion.reviewed_move_visual_root_x_curve,locomotion.move_visual_root_y_curve),
            "actual reviewed X/Y source curves");
        NativeCharacterMotion moving;
        Need(moving.InitializeLocomotion(rig,locomotion),"actual native Ozz unsigned locomotion build");
        // Existing .12 s exponential blend settles through four whole cycles.
        // No changes to old blend, speed, phase calibration or actual pose sampling.
        for(unsigned i=0;i<128;++i)Need(moving.AdvanceLocomotion(1.F/48.F,p->player_move_speed_mps,true),
            "actual native Ozz locomotion settle");
        double max_phase_error=0,max_root_error=0;
        for(unsigned i=0;i<33;++i)
        {
            const auto live=moving.WalkPoseSample();
            Need(live&&live->state==CharacterMotionState::Moving&&live->weight>=.99999F,"actual settled Move layer");
            const float expected_phase=float(i)/32.F;
            const auto phase_error=std::abs(std::remainder(double(live->phase-expected_phase),1.));
            max_phase_error=std::max(max_phase_error,phase_error);
            Need(phase_error<=.00005,"actual normalized Move clock versus original 48Hz reference");
            const auto& row=samples.at(i);const auto expected=row.at("root_model_offset_m").get<P>();
            const P sampled{SampleMoveVisualRootYCurve(locomotion.reviewed_move_visual_root_x_curve,live->phase)*live->weight,
                SampleMoveVisualRootYCurve(locomotion.move_visual_root_y_curve,live->phase)*live->weight,0};
            max_root_error=std::max(max_root_error,Distance(expected,sampled));
            Compare(visual,rig,moving.WorldPose(),row.at("visual_model_matrices"),i);
            if(i+1<33)Need(moving.AdvanceLocomotion(1.F/48.F,p->player_move_speed_mps,true),"actual next 48Hz sample");
        }
        Need(Read(project_path)==source&&Read(path)==old_bytes,"old signed Project and Move bytes unchanged");
        const J result={{"scope","actual unsigned original V03 Ozz conversion only; no Project staging, physical, visual or gait admission"},
            {"old_project_sha256",Hash(source)},{"old_move_sha256",Hash(old_bytes)},{"review_sha256",Hash(review_bytes)},
            {"private_blender_reference_sha256",Hash(reference_bytes)},{"runtime_sha256",p->character_runtime_sha256},
            {"direct_rotation_samples",base.Receipt()},{"settled_visual_root_samples",visual.Receipt()},
            {"max_phase_error",max_phase_error},{"max_sampled_root_error_m",max_root_error},
            {"legacy_guard_rejected_unsigned_new_baseline",true},{"malformed_native_decoder_negatives_rejected",5},
            {"max_allowed_origin_and_sole_error_m",.001},{"max_allowed_basis_element_error",.004},
            {"pass",base.Pass()&&visual.Pass()&&max_root_error<=.00002}};
        std::cout<<result.dump(2)<<'\n';
        return result.at("pass").get<bool>()?0:1;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
