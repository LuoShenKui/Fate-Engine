#include "native_environment_revision_fixture_guard.h"
#include <cmath>
#include <fstream>
#include <limits>
#include <vector>

using namespace fate::test::environment_revision;
namespace {
void WriteExact(const fs::path& path,const std::string& expected,const std::string& next){
    Need(BoundedRead(path,max_file)==expected,"Only replace exact generated fixture manifest.");
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    Need(bool(out.write(next.data(),next.size())),"Generated manifest write failed.");
    out.close();
    Need(bool(out)&&BoundedRead(path,max_file)==next,"Generated manifest bytes differ.");
}
}
int main(int argc,char** argv){
 try{
    Need(argc==3||argc==4,"Exact generated project and inventory digest required.");
    const bool capacity=argc==4&&std::string_view(argv[3])=="--capacity";
    const bool collapse=argc==4&&std::string_view(argv[3])=="--collapse";
    const bool edge=argc==4&&std::string_view(argv[3])=="--edge-collapse";
    Need(argc==3||capacity||collapse||edge,"Unsupported group fixture mode.");
    const auto f=VerifyFixture(argv[1],argv[2]);
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    Need(bool(edit),error);
    const auto before=edit->Project().static_instances;
    const auto geometry=edit->Project().geometry.positions;
    const auto triangles=edit->Project().geometry.triangles;
    const auto collision=std::vector<float>(edit->Project().geometry.CollisionPositions().begin(),edit->Project().geometry.CollisionPositions().end());
    const auto ci=std::vector<int>(edit->Project().geometry.CollisionTriangles().begin(),edit->Project().geometry.CollisionTriangles().end());
    const auto revision=edit->GeometryRevision();
    const std::vector<std::string> selected{"visual","prop"}; // Reverse Recipe order intentionally.
    constexpr std::array<float,3> delta{2.F,.5F,-3.F};
    const auto unchanged=[&](){
        return edit->Project().static_instances==before&&edit->Project().geometry.positions==geometry&&
          edit->Project().geometry.triangles==triangles&&
          std::ranges::equal(edit->Project().geometry.CollisionPositions(),collision)&&
          std::ranges::equal(edit->Project().geometry.CollisionTriangles(),ci)&&
          edit->GeometryRevision()==revision&&!edit->IsDirty()&&
          ReadNativeSourceFile(f.project)==f.descriptor&&ReadNativeSourceFile(f.recipe)==f.recipe_before;
    };
    if(capacity){
        Need(before.size()==63&&!edit->DuplicateStaticPropGroup(selected,delta,revision,error)&&
             error.find("64")!=std::string::npos&&unchanged(),"Actual capacity refusal is atomic.");
        return 0;
    }
    if(collapse||edge){
        Need(before.size()==4&&!edit->DuplicateStaticPropGroup(selected,{900.F,0.F,0.F},revision,error)&&
             error.find(collapse?"relative placement":"edge collapsed")!=std::string::npos&&unchanged(),
             "Actual bounded near-coincident placement or tiny indexed edge collapse refused atomically.");
        std::cout<<(collapse?"Actual group origin collapse refused.":"Actual group copied indexed edge collapse refused.")<<'\n';
        return 0;
    }
    Need(before.size()==4&&before[0].id=="prop"&&before[1].id=="visual"&&before[0].runtime_sha256!=before[1].runtime_sha256&&
         before[0].mesh_collision&&!before[1].mesh_collision&&unchanged(),"Actual distinct local fixture roles.");
    const auto reject=[&](std::vector<std::string> ids,std::array<float,3> move,std::size_t rev){
        return !edit->DuplicateStaticPropGroup(ids,move,rev,error)&&!error.empty()&&unchanged();
    };
    Need(reject({"prop"},delta,revision)&&reject({"prop","prop"},delta,revision)&&
         reject({"prop","missing"},delta,revision)&&reject({"prop","box"},delta,revision)&&
         reject({"prop","partition"},delta,revision)&&reject(selected,{},revision)&&
         reject(selected,{std::numeric_limits<float>::infinity(),0,0},revision)&&
         reject(selected,{std::numeric_limits<float>::max(),0,0},revision)&&
         reject(selected,{1001.F,0,0},revision)&&reject(selected,{1.e20F,0,0},revision)&&
         reject(selected,{980.F,0,0},revision)&&
         reject(selected,{std::numeric_limits<float>::denorm_min(),0,0},revision)&&
         reject(selected,delta,revision+1),"Actual invalid second member, translation and stale selection negatives.");
    const auto manifest=f.root/"candidate/navigation.asset.json";
    const auto original=BoundedRead(manifest,max_file);
    WriteExact(manifest,original,original+" ");
    const bool refused=reject(selected,delta,revision);
    WriteExact(manifest,original+" ",original);
    Need(refused,"Hash-consistent stale candidate metadata refused before any group insertion.");
    const auto ids=edit->DuplicateStaticPropGroup(selected,delta,revision,error);
    Need(ids&&*ids==std::vector<std::string>{"static-1","static-2"},error);
    auto expect=before;
    for(unsigned i=0;i<2;++i){
        auto added=before[i];added.id=ids->at(i);
        for(unsigned axis=0;axis<3;++axis)added.position[axis]+=delta[axis];
        expect.push_back(std::move(added));
    }
    const auto& g=edit->Project().geometry;
    const auto after=g.positions;
    const auto ai=g.triangles;
    const auto ac=std::vector<float>(g.CollisionPositions().begin(),g.CollisionPositions().end());
    const auto aci=std::vector<int>(g.CollisionTriangles().begin(),g.CollisionTriangles().end());
    Need(edit->Project().static_instances==expect&&edit->GeometryRevision()==revision+1&&edit->IsDirty()&&
         ReadNativeSourceFile(f.recipe)==f.recipe_before&&ReadNativeSourceFile(f.project)==f.descriptor&&
         after.size()==geometry.size()+192&&ai.size()==triangles.size()+96&&
         ac.size()==collision.size()+96&&aci.size()==ci.size()+48&&
         std::equal(geometry.begin(),geometry.end(),after.begin())&&std::equal(triangles.begin(),triangles.end(),ai.begin())&&
         std::equal(collision.begin(),collision.end(),ac.begin())&&std::equal(ci.begin(),ci.end(),aci.begin()),
         "Actual composed render+mesh collision added exactly once; visual-only copy adds no collision.");
    // Each of the two actual 32-vertex ring source positions is translated
    // by the explicit group offset, not reauthored geometry.
    constexpr unsigned stride=96;
    for(unsigned member=0;member<2;++member){
        const auto source=96+member*stride; // Base ring first, then four existing props.
        const auto dest=geometry.size()+member*stride;
        for(unsigned component=0;component<stride;++component)
            Need(std::abs(after[dest+component]-(geometry[source+component]+delta[component%3]))<1.e-5F,
                 "Actual copied vertex rows retain original yaw/scale/relative offset.");
    }
    const auto applied=[&](){
        return edit->Project().static_instances==expect&&edit->Project().geometry.positions==after&&
            edit->Project().geometry.triangles==ai&&std::ranges::equal(edit->Project().geometry.CollisionPositions(),ac)&&
            std::ranges::equal(edit->Project().geometry.CollisionTriangles(),aci);
    };
    WriteExact(manifest,original,original+" ");
    const bool stale_refused=!edit->Undo(&error)&&applied()&&edit->GeometryRevision()==revision+1&&
         !edit->Save(error)&&applied()&&ReadNativeSourceFile(f.recipe)==f.recipe_before;
    WriteExact(manifest,original+" ",original);
    Need(stale_refused,"Group history and Save refuse stale manifest; no partial mutation.");
    Need(edit->Undo(&error)&&edit->GeometryRevision()==revision+2&&edit->Project().static_instances==before&&
         edit->Project().geometry.positions==geometry&&edit->Project().geometry.triangles==triangles&&!edit->IsDirty()&&
         !edit->Undo(&error),"Actual one Undo removes both copies and restores geometry.");
    Need(edit->Redo(&error)&&edit->GeometryRevision()==revision+3&&applied()&&edit->IsDirty()&&!edit->Redo(&error),
         "Actual one Redo restores both deterministic IDs and exact geometry.");
    Need(edit->Save(error)&&!edit->IsDirty()&&ReadNativeSourceFile(f.project)==f.descriptor,error);
    const auto cold=NativeEditSession::Open(argv[1],error);
    Need(cold&&cold->Project().static_instances==expect&&cold->Project().geometry.positions==after&&
         cold->Project().geometry.triangles==ai&&std::ranges::equal(cold->Project().geometry.CollisionTriangles(),aci)&&
         std::ranges::equal(cold->Project().geometry.CollisionPositions(),ac),"Actual independent cold saved group.");
    Need(edit->Undo(&error)&&edit->IsDirty()&&edit->Project().static_instances==before&&
         edit->Redo(&error)&&!edit->IsDirty()&&applied(),"Actual group history retained through Save.");
    std::cout<<"Actual static prop group: two distinct assets, exact copy, one Undo/Redo, stale/invalid/capacity guards and cold Save.\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
