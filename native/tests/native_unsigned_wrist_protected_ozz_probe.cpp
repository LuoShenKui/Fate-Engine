// Read-only independent native protected-track and actual matrix comparison
// of base unsigned fullrun and derivative wrist source. No staging/signing.
#include "native_project.h"
#include "native_project_files.h"
#include "native_motion_json.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using J=nlohmann::json;
using P=std::array<float,3>;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
bool Same(const CharacterRotationTrack& a,const CharacterRotationTrack& b)
{
    if(a.node!=b.node||a.keys.size()!=b.keys.size())return false;
    for(std::size_t i=0;i<a.keys.size();++i)
        if(a.keys[i].time_seconds!=b.keys[i].time_seconds||a.keys[i].local_rotation_xyzw!=b.keys[i].local_rotation_xyzw)return false;
    return true;
}
P Transform(const CharacterMatrix& m,P p)
{return {m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12],m[1]*p[0]+m[5]*p[1]+m[9]*p[2]+m[13],m[2]*p[0]+m[6]*p[1]+m[10]*p[2]+m[14]};}
std::uint32_t Node(const SkinnedCharacter& rig,std::string_view name)
{
    auto it=std::ranges::find(rig.node_names,name);
    Need(it!=rig.node_names.end()&&std::ranges::count(rig.node_names,name)==1,"actual unique source node");
    return static_cast<std::uint32_t>(it-rig.node_names.begin());
}
struct Audit
{
    unsigned protected_count{},marker_count{},owned_changed{};
    void Compare(const SkinnedCharacter& rig,const std::set<std::uint32_t>& protected_nodes,const std::set<std::uint32_t>& owned,
        std::span<const CharacterMatrix> a,std::span<const CharacterMatrix> b)
    {
        Need(a.size()==b.size(),"actual native pose palette exact");
        for(auto node:protected_nodes){Need(a[node]==b[node],"actual protected native model matrix changed");++protected_count;}
        for(auto node:owned)owned_changed+=a[node]!=b[node];
        for(auto suffix:{".L",".R"})
        {
            const auto n=Node(rig,std::string("Fate_Foot")+suffix);
            const float s=suffix[1]=='L'?-1.F:1.F;
            for(auto v:std::array{P{s*.0021942561F,-.0019689472F,.0795630068F},
                    P{0,.0781256706F,.0410046466F},P{s*.0022510723F,.1439239532F,.0052401926F}})
            {Need(Transform(a[n],v)==Transform(b[n],v),"actual rigid source sole point changed");++marker_count;}
        }
    }
    J Detail() const{return {{"protected_model_matrices_exact",protected_count},{"rigid_sole_markers_exact",marker_count},
        {"owned_model_matrices_changed",owned_changed}};}
};
}
int main(int argc,char** argv)
{
    try
    {
        Need(argc==5,"usage: unsigned wrist proof ORIGINAL_SIGNED_PROJECT BASE_REVIEW WRIST_REVIEW EXPECTED_WRIST_REVIEW_SHA256");
        const auto project=ReadNativeSourceFile(argv[1]),base_bytes=ReadNativeSourceFile(argv[2]),wrist_bytes=ReadNativeSourceFile(argv[3]);
        Need(Hash(project)=="78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6"&&
            Hash(base_bytes)=="f1578bac59b5889c4ebf52552b29494a176ebe0fd43b39f67be0747a6803be6f"&&Hash(wrist_bytes)==argv[4],
            "exact signed original source and explicit unsigned review digests");
        const auto base=J::parse(base_bytes),wrist=J::parse(wrist_bytes);
        Need(wrist.at("review_variant")=="wrist_halfgrip_candidate"&&
            wrist.at("base_fullrun_review_sha256")==Hash(base_bytes)&&wrist.at("native_admitted")==false&&
            wrist.at("physical_or_visual_accepted")==false&&wrist.at("wrist_source_recipe_sha256")==
            "d1953dee4c4cf0d43cf3132e661a252fb91ef51c29e40c52b69ca7658c8dc5d8"&&
            wrist.at("move_visual_root_y_curve")==base.at("move_visual_root_y_curve")&&
            wrist.at("move_visual_root_x_curve_review_only")==base.at("move_visual_root_x_curve_review_only"),"same unsigned root curve and wrist source");
        std::string error;const auto p=LoadNativeProject(argv[1],error);
        Need(p&&p->character&&p->character_locomotion&&p->character_runtime_sha256==
             "dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9","actual existing exact native rig");
        const auto& rig=*p->character;
        const auto a=DecodeNativeMotionV1(base.at("native_rotation_draft"),rig);
        const auto b=DecodeNativeMotionV1(wrist.at("native_rotation_draft"),rig);
        std::set<std::uint32_t> owned,protected_nodes;
        for(const auto s:{".L",".R"})
        {
            owned.insert(Node(rig,std::string("Fate_Hand")+s));
            for(const auto d:{"Thumb","Index","Middle","Ring","Little"})
                for(const auto i:{"1","2"})owned.insert(Node(rig,std::string("Fate_")+d+i+s));
        }
        Need(owned.size()==22&&a.tracks.size()==38&&b.tracks.size()==38&&a.duration_seconds==b.duration_seconds,
            "exact source ownership and original clock");
        unsigned changed_tracks=0;
        for(const auto& old:a.tracks)
        {
            const auto next=std::ranges::find(b.tracks,old.node,&CharacterRotationTrack::node);
            Need(next!=b.tracks.end()&&next->keys.size()==old.keys.size(),"exact source node/key ownership");
            for(std::size_t k=0;k<old.keys.size();++k)Need(old.keys[k].time_seconds==next->keys[k].time_seconds,"original exact key clock");
            if(!owned.contains(old.node)){Need(Same(old,*next),"actual protected native source track changed");protected_nodes.insert(old.node);}
            else if(!Same(old,*next))++changed_tracks;
        }
        Need(protected_nodes.size()==16&&changed_tracks>0&&changed_tracks<=22,"meaningful owned-only source tracks");
        NativeCharacterMotion direct_a,direct_b;
        Need(direct_a.Initialize(rig,a)&&direct_b.Initialize(rig,b),"actual native Ozz source candidates decode");
        Audit direct,held;
        for(unsigned i=0;i<33;++i)
        {
            const float t=a.duration_seconds*float(i)/32.F;
            Need(direct_a.SampleLoop(t)&&direct_b.SampleLoop(t),"actual Ozz key/midpoint samples");
            direct.Compare(rig,protected_nodes,owned,direct_a.WorldPose(),direct_b.WorldPose());
        }
        auto x=*p->character_locomotion;
        x.clips[1]=a;x.move_visual_root_y_curve=base.at("move_visual_root_y_curve").get<std::vector<std::array<float,2>>>();
        x.reviewed_move_visual_root_x_curve=base.at("move_visual_root_x_curve_review_only").get<std::vector<std::array<float,2>>>();
        auto y=x;y.clips[1]=b;
        NativeCharacterMotion moving_a,moving_b;
        Need(moving_a.InitializeLocomotion(rig,x)&&moving_b.InitializeLocomotion(rig,y),"actual native Ozz same source root/locomotion");
        for(unsigned i=0;i<200;++i)
        {
            const bool grounded=!(i>=80&&i<90);
            const auto speed=(i>=15&&i<125)||(i>=150&&i<190)?p->player_move_speed_mps:0.F;
            Need(moving_a.AdvanceLocomotion(1.F/60.F,speed,grounded)&&moving_b.AdvanceLocomotion(1.F/60.F,speed,grounded),
                "actual 60Hz cross-state unsigned comparison");
            const auto s=moving_a.WalkPoseSample(),t=moving_b.WalkPoseSample();
            Need(s&&t&&s->phase==t->phase&&s->weight==t->weight&&s->state==t->state&&
                moving_a.BlendWeights()==moving_b.BlendWeights(),"actual original clock, blend, state exact");
            held.Compare(rig,protected_nodes,owned,moving_a.WorldPose(),moving_b.WorldPose());
        }
        Need(direct.owned_changed>300&&held.owned_changed>1000&&ReadNativeSourceFile(argv[1])==project,
            "actual meaningful local wrist/finger motion, original source unchanged");
        const J result={{"scope","actual unsigned wrist derivative independent native protected equality; no Project staging or runtime/visual acceptance"},
            {"old_project_sha256",Hash(project)},{"base_review_sha256",Hash(base_bytes)},{"wrist_review_sha256",Hash(wrist_bytes)},
            {"protected_native_source_tracks_exact",protected_nodes.size()},{"owned_native_source_tracks_changed",changed_tracks},
            {"direct33",direct.Detail()},{"cross_state200",held.Detail()},{"motion_admitted",false},{"artist_approved",false},{"pass",true}};
        std::cout<<result.dump(2)<<'\n';return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
