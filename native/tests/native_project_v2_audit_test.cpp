#include "native_project_v2_audit.h"
#include "native_project.h"
#include "native_project_files.h"
#include "native_verified_physical_scene.h"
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
    if(mode!="audit"&&mode!="physical-owner"&&mode!="physical-owner-retained")return 2;
    const auto refused=[&]{return error.find("Fate Project: unsupported version")!=std::string::npos;};
    if(LoadNativeProject(argv[2],error)||!refused()||
       LoadNativeProjectForEdit(argv[2],error,source)||!refused()){
        std::cerr<<"Ordinary runtime/editor did not refuse v2: "<<error<<'\n';return 3;}
    Observer gate;
    if(LoadNativeProjectWithFileAccess(argv[2],error,gate)||!refused()||gate.reads!=1){
        std::cerr<<"Ordinary bundle did not refuse v2: "<<error<<'\n';return 3;}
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
