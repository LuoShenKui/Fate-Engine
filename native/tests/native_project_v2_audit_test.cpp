#include "native_project_v2_audit.h"
#include "native_verified_generic_creator.h"
#include <json.hpp>
#include <cmath>
#include <limits>
#include "native_project.h"
#include "native_project_files.h"
#include "native_verified_physical_scene.h"
#include "editor_reviewed_actor_roster.h"
#include "navigation_mesh.h"
#include <type_traits>
#include <utility>
#include <iostream>
#include <string_view>
struct Observer final:NativeProjectFileAccess {
    unsigned reads{};
    void BeforeRead(const std::filesystem::path&)override{}
    void AfterRead(const std::filesystem::path&,std::string_view)override{++reads;}
};
static_assert(!std::is_default_constructible_v<NativeVerifiedPhysicalScene>);
static_assert(!std::is_copy_constructible_v<NativeVerifiedPhysicalScene>);
static_assert(std::is_same_v<decltype(std::declval<const NativeVerifiedPhysicalScene&>().Geometry()),const SceneGeometry&>);
static_assert(std::is_same_v<decltype(std::declval<const NativeVerifiedPhysicalScene&>().SelectedFidelity()),const NativeFidelityProfile&>);
static std::string OwnerWitness(const NativeVerifiedPhysicalScene& owner)
{
    const auto& g=owner.Geometry();const auto& f=owner.SelectedFidelity();
    // Independent direct measurements from retained decoded geometry, not
    // merely reprinting cached audit JSON. Full texture/material ownership
    // remains the immutable loader object's responsibility.
    const auto render=NavigationMesh::GeometryDigest(g.positions,g.triangles);
    const auto collision=NavigationMesh::GeometryDigest(g.CollisionPositions(),g.CollisionTriangles());
    std::string out="{\"render_geometry_sha256\":\""+render+"\",\"collision_geometry_sha256\":\""+collision+
        "\",\"render_vertices\":"+std::to_string(g.positions.size()/3)+
        ",\"collision_triangles\":"+std::to_string(g.CollisionTriangles().size()/3)+
        ",\"static_partition_count\":"+std::to_string(g.CollisionPartitions().size())+
        ",\"selected_fidelity_requests_shadows\":"+(owner.SelectedFidelityRequestsShadows()?"true":"false")+
        ",\"selected_fidelity_runtime_supersample\":"+(f.runtime_supersample?"true":"false")+
        ",\"selected_fidelity_viewport_samples\":"+std::to_string(f.viewport_samples)+
        ",\"selected_actor_moods\":"+std::to_string(f.actor_moods.size())+
        ",\"selected_scene_moods\":"+std::to_string(f.scene_moods.size())+
        ",\"render_admission_allowed\":"+(owner.RenderAdmissionAllowed()?"true":"false")+
        ",\"render_admission_reason\":\""+std::string(owner.RenderAdmissionReason())+"\""+
        ",\"receipt\":"+owner.AuditReceipt()+"}";
    return out;
}
static_assert(!std::is_default_constructible_v<NativeVerifiedGenericCreator>);
static_assert(!std::is_copy_constructible_v<NativeVerifiedGenericCreator>);
static_assert(std::is_same_v<decltype(std::declval<const NativeVerifiedGenericCreator&>().Asset()),const SkinnedCharacter&>);
static_assert(std::is_same_v<decltype(std::declval<const NativeVerifiedGenericCreator&>().Semantics()),const NativeGenericRigSemantics&>);
static_assert(std::is_same_v<decltype(std::declval<const NativeVerifiedGenericCreator&>().Keys()),std::span<const NativeReviewedGenericFrame>>);
static nlohmann::json GenericOwnerWitness(const NativeVerifiedGenericCreator& owner)
{
    using nlohmann::json;const auto& source=owner.Source();const auto& semantic=owner.Semantics();const auto& asset=owner.Asset();
    const auto frame=[](const auto& f){
        json rows=json::array();
        for(const auto& r:f.skin)rows.push_back({{"stream",r.stream},{"skin",r.skin},{"positions",r.positions}});
        return json{{"seconds",f.seconds},{"pose",f.pose},{"skin",std::move(rows)}};
    };
    json samples=json::array(),bones=json::array(),groups=json::array(),fit=json::array();
    for(const auto& f:owner.Keys())samples.push_back(frame(f));
    for(const auto& b:semantic.bones)bones.push_back({{"id",b.id},{"name",b.name},{"node",b.node},
        {"parent",b.parent_id?json(*b.parent_id):json(nullptr)}});
    for(const auto& g:semantic.groups)groups.push_back({{"id",g.id},{"kind",g.kind},{"root",g.root},{"nodes",g.nodes},{"protected",g.protected_nodes}});
    const auto& bounds=owner.Bounds();
    for(double aspect:{.4,1.,1.777777777777,4.}){
        const auto distance=bounds.FitDistance(aspect);
        fit.push_back({{"aspect",aspect},{"distance",distance?json(*distance):json(nullptr)}});
    }
    auto invalid=bounds;invalid.radius=120.;
    if(invalid.FitDistance(1.)||bounds.FitDistance(0.)||bounds.FitDistance(std::numeric_limits<double>::infinity()))
        throw std::runtime_error("Invalid inspection fit unexpectedly accepted");
    return {{"project_sha256",source.project_sha256},{"manifest_sha256",source.manifest_sha256},{"glb_sha256",source.glb_sha256},
        {"material_sha256",source.material_sha256},{"motion_sha256",source.motion_sha256},{"wrapper_sha256",source.wrapper_sha256},
        {"plan_sha256",source.plan_sha256},{"scene_sha256",source.scene_sha256},{"recipe_sha256",source.recipe_sha256},
        {"dependency_sha256",source.dependency_sha256},{"motion_track_bone_ids",source.motion_track_bone_ids},
        {"samples",samples},{"bind",frame(owner.Bind())},{"node_names",asset.node_names},{"rig_node",semantic.rig_node},{"mesh_node",semantic.mesh_node},
        {"bones",bones},{"groups",groups},{"neutral_shape_targets",semantic.shape_targets},
        {"bounds",{{"center",bounds.center},{"radius",bounds.radius},{"fit",fit}}}};
}
int main(int argc,char** argv)
{
    if(argc!=4)return 2;
    std::string error;NativeProjectSource source;
    if(std::string_view(argv[1])=="legacy"){
        const auto p=LoadNativeProject(argv[2],error);
        if(!p){std::cerr<<error<<'\n';return 1;}
        std::cout<<"Legacy v1 decode passed\n";return 0;
    }
    // Independent fixture witness for genuinely valid legacy garment
    // variants before the stricter new physical capability rejects them.
    if(std::string_view(argv[1])=="legacy-garment-review"){
        const auto p=LoadNativeProject(argv[2],error);
        if(!p||!p->character){std::cerr<<error<<'\n';return 1;}
        const auto& contacts=p->character->garment_contacts;
        const auto expected=std::string_view(argv[3]);
        if((expected=="non-jolt"&&contacts.size()==1&&!contacts[0].jolt_cloth)||
            (expected=="none"&&contacts.empty())){
            std::cout<<"Actual legacy garment inventory verified\n";return 0;
        }
        std::cerr<<"Legacy garment inventory differs from explicit fixture expectation\n";return 1;
    }
    const auto mode=std::string_view(argv[1]);
    if(mode!="editor-roster"&&mode!="audit"&&mode!="physical-owner"&&mode!="physical-owner-retained"&&mode!="generic-owner"&&mode!="generic-owner-retained")return 2;
    const auto refused=[&]{return error.find("Fate Project: unsupported version")!=std::string::npos;};
    if(LoadNativeProject(argv[2],error)||!refused()||
       LoadNativeProjectForEdit(argv[2],error,source)||!refused()){
        std::cerr<<"Ordinary runtime/editor did not refuse v2: "<<error<<'\n';return 3;}
    Observer gate;
    if(LoadNativeProjectWithFileAccess(argv[2],error,gate)||!refused()||gate.reads!=1){
        std::cerr<<"Ordinary bundle did not refuse v2: "<<error<<'\n';return 3;}
    if(mode=="editor-roster"){
        using nlohmann::json;
        if(ReviewEditorActorRoster("relative.project.json",argv[3],error)||
           ReviewEditorActorRoster(argv[2],"unreviewed",error))return 3;
        const auto owner=ReviewEditorActorRoster(argv[2],argv[3],error);
        if(!owner){std::cerr<<error<<'\n';return 1;}
        if(owner->Profile()!=NativeVerifiedPhysicalScene::OwnerProfile::BoundedCpu||owner->RenderAdmissionAllowed())return 3;
        json rows=json::array();
        for(const auto& r:owner->ActorRoster())rows.push_back({{"id",r.id},{"primary",r.primary},
            {"runtime_sha256",r.runtime_sha256},{"material_sha256",r.material_sha256},
            {"world_start",r.world_start},{"model_offset",r.model_offset},
            {"route_goal",r.route_goal?json(*r.route_goal):json(nullptr)}});
        std::cout<<json{{"reviewed_sha",owner->ReviewedProjectSha256()},{"selected_fidelity",owner->SelectedFidelity().id},
            {"rows",rows},{"render_admitted",false}}.dump()<<'\n';return 0;
    }
    if(mode=="generic-owner"||mode=="generic-owner-retained"){
        auto owner=OpenReviewedGenericCreatorV2(argv[2],argv[3],error);
        if(!owner){std::cerr<<error<<'\n';return 1;}
        const auto first=GenericOwnerWitness(*owner);
        std::cout<<first.dump()<<std::endl;
        if(mode=="generic-owner-retained"){
            std::string command;
            if(!std::getline(std::cin,command)||command!="source-mutated")return 3;
            if(OpenReviewedGenericCreatorV2(argv[2],argv[3],error)||error.empty()||GenericOwnerWitness(*owner)!=first)return 3;
            std::cout<<"retained-stale-source-refused"<<std::endl;
            if(!std::getline(std::cin,command)||command.empty())return 3;
            const auto relocated=OpenReviewedGenericCreatorV2(command.c_str(),argv[3],error);
            if(!relocated||relocated==owner||&relocated->Asset()==&owner->Asset()||
                GenericOwnerWitness(*relocated)!=first||GenericOwnerWitness(*owner)!=first)return 3;
            std::cout<<"relocated-distinct-owner-exact"<<std::endl;
        }
        return 0;
    }
    if(mode!="audit"){
        auto owner=OpenReviewedPhysicalSceneV2(argv[2],argv[3],error);
        if(!owner){std::cerr<<error<<'\n';return 1;}
        if(owner->ReviewedProjectSha256()!=std::string_view(argv[3])||owner->RenderAdmissionAllowed()||
            owner->Geometry().positions.empty()||owner->Geometry().CollisionTriangles().empty())return 3;
        const auto first=OwnerWitness(*owner);
        std::cout<<first<<std::endl;
        if(mode=="physical-owner-retained"){
            // Test controller alone mutates its disposable source and then
            // relocates it. The real owner must survive stale disk bytes
            // without silently reloading or altering its owned geometry.
            std::string command;
            if(!std::getline(std::cin,command)||command!="source-mutated")return 3;
            if(OpenReviewedPhysicalSceneV2(argv[2],argv[3],error)||error.find("V2 dependency digest mismatch")==std::string::npos||
                OwnerWitness(*owner)!=first)return 3;
            std::cout<<"retained-stale-source-refused"<<std::endl;
            if(!std::getline(std::cin,command)||command.empty())return 3;
            const auto relocated=OpenReviewedPhysicalSceneV2(command.c_str(),argv[3],error);
            if(!relocated||relocated==owner||&relocated->Geometry()==&owner->Geometry()||
                OwnerWitness(*relocated)!=first||OwnerWitness(*owner)!=first)return 3;
            std::cout<<"relocated-distinct-owner-exact"<<std::endl;
        }
        return 0;
    }
    auto receipt=AuditNativeProjectV2(argv[2],argv[3],error);
    if(!receipt){std::cerr<<error<<'\n';return 1;}
    std::cout<<*receipt<<'\n';return 0;
}
