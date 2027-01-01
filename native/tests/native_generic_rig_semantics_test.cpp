#include "native_generic_rig_semantics.h"
#include "native_art_pose_scale.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
namespace {
using json=nlohmann::json;using Node=std::uint32_t;
void Need(bool b,const char* why){if(!b)throw std::runtime_error(why);}
std::string Read(const std::filesystem::path& p,const char* sha){
    std::ifstream f(p,std::ios::binary);Need(bool(f),"Read exact committed generic fixture");
    std::string raw{std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
    Need(picosha2::hash256_hex_string(raw.begin(),raw.end())==sha,"Exact committed fixture SHA mismatch");return raw;
}
Node Find(const SkinnedCharacter& a,std::string_view name){const auto i=std::ranges::find(a.node_names,name);Need(i!=a.node_names.end(),"Expected actual named node");return static_cast<Node>(i-a.node_names.begin());}
}
int main(int argc,char** argv){
    try{
        Need(argc==2,"Committed generic authoring proof directory required");const std::filesystem::path folder=argv[1];
        const auto glb=Read(folder/"actual-technical-neutral.glb","f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8");
        const auto plan_raw=Read(folder/"plan.json","18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513");
        const auto plan=json::parse(plan_raw);std::string error;const auto asset=LoadSkinnedCharacterBytes(glb,error);
        if(!asset)throw std::runtime_error(error);const auto& a=*asset;
        const auto map=InspectNativeGenericRigSemantics(a,plan_raw,error);if(!map)throw std::runtime_error(error);
        Need(a.node_names.size()==20&&map->bones.size()==18&&map->groups.size()==7&&map->shape_targets==std::vector<std::string>{"TailAccent"},"Actual 20 nodes/18 bones/7 groups/one neutral morph");
        Need(map->rig_node==Find(a,"TechnicalDeformRig")&&map->mesh_node==Find(a,"TechnicalRigMesh")&&Find(a,"Chassis")!=0,"Explicit real nonidentity node ordering");
        const auto bone=[&](std::string_view id)->const NativeGenericRigSemantics::Bone&{
            auto i=std::ranges::find(map->bones,id,&NativeGenericRigSemantics::Bone::id);Need(i!=map->bones.end(),"Actual bone ID resolved");return *i;};
        Need(bone("b:Chassis").node==Find(a,"Chassis")&&!bone("b:Chassis").parent_id&&bone("b:TailLink").parent_id=="b:TailPivot"&&
            bone("b:WingA_Ray1").parent_id=="b:WingA"&&bone("b:WingA_Ray2").parent_id=="b:WingA", "Actual stable IDs/branched parents");
        const std::map<std::string,std::vector<std::string>> expected{
            {"grasp-a",{"GraspA","GraspA_End"}},{"grasp-b",{"GraspB","GraspB_End"}},
            {"grasp-c",{"GraspC","GraspC_End"}},{"grasp-d",{"GraspD","GraspD_End"}},
            {"tail",{"TailPivot","TailLink","TailEnd"}},{"wing-a",{"WingA","WingA_Ray1","WingA_Ray2"}},
            {"wing-b",{"WingB","WingB_Ray1","WingB_Ray2"}}};
        unsigned binds=0;for(const auto& g:map->groups){
            const auto& named=expected.at(g.id);std::set<Node> actual;
            for(const auto& n:named)actual.insert(Find(a,n));
            Need(actual==std::set<Node>(g.nodes.begin(),g.nodes.end())&&g.root==Find(a,named.front()),"Independent exact expected actual subtree");
            std::set<Node> both(g.nodes.begin(),g.nodes.end());for(auto n:g.protected_nodes)Need(both.insert(n).second,"Exact protected complement disjoint");
            Need(both.size()==20&&g.protected_nodes.size()+g.nodes.size()==20,"Protect every actual unrelated node including rig+mesh");
            ArtPoseScaleTrack t{g.root,{{0,{1,1,1}},{.5F,{1.1F,1,1}},{1,{1,1,1}}},ArtPoseScaleInterpolation::Linear,true};
            NativeArtPoseScale layer;Need(layer.Bind(a.node_parents,std::array{t},g.protected_nodes),"Actual semantic subtree accepted by existing generic scale binder");++binds;
        }
        Need(InspectNativeGenericRigSemantics(a,plan_raw,error)==map,"Exact repeat map, no asset mutation");
        auto reordered=plan;std::reverse(reordered["bone_ids"].begin(),reordered["bone_ids"].end());
        std::reverse(reordered["semantic_groups"].begin(),reordered["semantic_groups"].end());
        const auto reversed=InspectNativeGenericRigSemantics(a,reordered.dump(),error);Need(bool(reversed),"Plan table ordering not hardcoded");
        for(const auto& g:reversed->groups)Need(g==*std::ranges::find(map->groups,g.id,&NativeGenericRigSemantics::Group::id),"Reordered stable group resolves exact nodes");
        auto newkind=plan;newkind["semantic_groups"][4]["kind"]="tentacle";
        const auto kind=InspectNativeGenericRigSemantics(a,newkind.dump(),error);Need(kind&&kind->groups[4].kind=="tentacle"&&kind->groups[4].nodes==map->groups[4].nodes,"Arbitrary kind is an authored label, not humanoid enum");
        auto empty=plan;empty["semantic_groups"]=json::array();const auto neutral=InspectNativeGenericRigSemantics(a,empty.dump(),error);
        Need(neutral&&neutral->groups.empty()&&neutral->bones==map->bones,"Deform hierarchy inspection without claimed branches");
        unsigned negatives=0;
        const auto refuse=[&](const SkinnedCharacter& v,std::string_view raw,const char* why){Need(!InspectNativeGenericRigSemantics(v,raw,error)&&!error.empty(),why);++negatives;};
        refuse(a,std::string("{\"schema\":\"fate.artist.generic-deform-rig.v1\",")+plan_raw.substr(1),"Duplicate JSON member rejected");
        auto bad=plan;bad["extra"]=true;refuse(a,bad.dump(),"Unknown plan member");
        bad=plan;bad["schema"]="unreviewed";refuse(a,bad.dump(),"Wrong schema");
        bad=plan;bad["rig_object"]="TechnicalRigMesh";refuse(a,bad.dump(),"Wrong object owner");
        bad=plan;bad["bone_ids"][1]["id"]=bad["bone_ids"][0]["id"];refuse(a,bad.dump(),"Duplicate stable bone ID");
        bad=plan;bad["bone_ids"][1]["bone"]="TechnicalRigMesh";refuse(a,bad.dump(),"Nonjoint mapped as bone");
        bad=plan;bad["bone_ids"][1]["bone"]="NotAnActualNode";refuse(a,bad.dump(),"Missing named bone");
        bad=plan;bad["bone_ids"].erase(1);refuse(a,bad.dump(),"Incomplete actual joint inventory");
        bad=plan;bad["semantic_groups"][0]["bones"].erase(1);refuse(a,bad.dump(),"Incomplete subtree");
        bad=plan;bad["semantic_groups"][0]["bones"][1]="b:TailEnd";refuse(a,bad.dump(),"Foreign branch member");
        bad=plan;bad["semantic_groups"][0]["bones"].push_back("b:Missing");refuse(a,bad.dump(),"Unknown group bone ID");
        bad=plan;bad["semantic_groups"][0]["bones"].push_back("b:GraspA_End");refuse(a,bad.dump(),"Duplicate group bone ID");
        bad=plan;auto overlap=bad["semantic_groups"][0];overlap["id"]="other-group";bad["semantic_groups"].push_back(overlap);refuse(a,bad.dump(),"Overlapping groups");
        bad=plan;bad["semantic_groups"].push_back(bad["semantic_groups"][0]);refuse(a,bad.dump(),"Duplicate group ID");
        bad=plan;bad["excluded_control_objects"].push_back("TailPivot");refuse(a,bad.dump(),"Excluded control appears on actual runtime rig");
        bad=plan;bad["shape_targets"][0]="FATE_EXP_Invalid";refuse(a,bad.dump(),"Unreviewed expression target");
        bad=plan;bad["shape_targets"]=json::array();refuse(a,bad.dump(),"Undeclared actual shape");
        // Actual imported asset clone only: corrupt each independently; original remains unchanged.
        auto changed=a;changed.node_names[Find(a,"WingA_Ray1")]=std::string("WingA_Ray2");refuse(changed,plan_raw,"Duplicate runtime name");
        changed=a;changed.node_parents[Find(a,"TailPivot")]=Find(a,"TailEnd");refuse(changed,plan_raw,"Invalid runtime ancestry");
        changed=a;changed.skins[0][0].node=map->mesh_node;refuse(changed,plan_raw,"Actual nonjoint palette member");
        changed=a;changed.skins[0][0].inverse_bind[12]+=.1F;refuse(changed,plan_raw,"Changed actual inverse bind");
        changed=a;changed.vertex_streams[0][0].joints[3]=999;refuse(changed,plan_raw,"Invalid zero-weight palette slot");
        changed=a;changed.vertex_streams[0][0].weights[0]=std::numeric_limits<float>::quiet_NaN();refuse(changed,plan_raw,"Nonfinite actual weights");
        changed=a;changed.vertex_streams[0][0].weights={.4F,0,0,0};refuse(changed,plan_raw,"Non-normalized actual weights");
        changed=a;changed.primitives[0].morph_targets[0].default_weight=.1F;refuse(changed,plan_raw,"Nonneutral morph default");
        changed=a;changed.materials[0].semantic="Skin";refuse(changed,plan_raw,"Unsupported material scope");
        Need(negatives==26&&binds==7&&InspectNativeGenericRigSemantics(a,plan_raw,error)==map,"Positive original preserved across 26 rejections");
        std::cout<<"actual generic semantic map nodes=20 deform_joints=18 branches=7 complete_scale_binds="<<binds<<
            " neutral_morphs=1 source_negatives="<<negatives<<" arbitrary_kind=true review_only=true production_admitted=false art=false\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
