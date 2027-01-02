#include "native_static_face_witness_binding.h"
#include <json.hpp>
#include <picosha2.h>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>
namespace {
using namespace fate::static_character_inspection;
using J=nlohmann::json;
void Need(bool v,const char* why){if(!v)throw std::runtime_error(why);}
std::string Sha(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
struct Fixture {
    std::string source=Sha("synthetic source"),eval=Sha("synthetic full evaluated source"),selection=Sha("synthetic explicit selection"),digest;
    std::array<std::string,3> pigments{Sha("skin"),Sha("eye L"),Sha("eye R")};
    std::array<std::array<float,3>,5> positions{{{0,0,0},{0,1,0},{1,0,0},{0,0,0},{-1,0,0}}};
    std::array<std::array<float,3>,5> normals{{{0,0,1},{0,0,1},{0,0,1},{0,0,1},{0,0,1}}};
    std::array<std::array<float,2>,5> uv{{{0,1},{0,0},{1,1},{.5F,1},{1,0}}};
    std::array<std::uint32_t,6> skin_indices{0,1,2,3,4,1}; // actual source mirror winding baked once
    std::array<std::uint32_t,3> eye_indices{0,1,2};
    std::array<std::array<float,3>,3> eye_positions{{{0,0,0},{1,0,0},{0,1,0}}},eye_normals{{{0,0,1},{0,0,1},{0,0,1}}};
    std::array<std::array<float,2>,3> eye_uv{{{0,1},{1,1},{0,0}}};
    std::array<float,5> scalars{.5F,1.F,0.F,.5F,.25F};
    std::array<FaceWitnessScalar,4> table{{{0,.5F},{1,0.F},{2,1.F},{3,.25F}}};
    std::array<std::uint32_t,2> selected{3,7};
    std::array<std::array<std::uint32_t,3>,2> selected_corners{{{0,1,2},{0,2,3}}};
    J witness;
    Fixture(){
        const auto row=[](unsigned v,std::array<float,3> p,std::array<float,2> u){return J{{"vertex",v},{"position",p},{"normal",{0,-1,0}},{"uv",u}};};
        const auto c0=row(0,{0,0,0},{0,0}),c1=row(1,{1,0,0},{1,0}),c2=row(2,{0,0,1},{0,1}),split=row(0,{0,0,0},{.5F,0}),c3=row(3,{-1,0,0},{1,1});
        const auto tri=[](unsigned i,const J& a,const J& b,const J& c){return J{{"triangle",i},{"corners",J::array({a,b,c})}};};
        const auto role=[&](unsigned i,std::string_view name,std::string_view node,std::string_view material,bool mirror,unsigned count,J triangles){return J{{"role",std::string(name)},{"node",std::string(node)},{"material",std::string(material)},{"image_sha256",pigments[i]},{"mirrored",mirror},{"source_triangle_count",count},{"triangles",std::move(triangles)}};};
        witness={{"schema","fate.static-inspection.measured-triangles.v1"},{"source_sha256",source},{"mask_sha256",selection},{"evaluated_l2_sha256",eval},
            {"surfaces",J::array({role(0,"Skin","skin-node","skin-mat",true,10,J::array({tri(3,c0,c1,c2),tri(7,split,c2,c3)})),
                role(1,"LeftEye","eye-L","left-mat",false,1,J::array({tri(0,c0,c1,c2)})),role(2,"RightEye","eye-R","right-mat",false,1,J::array({tri(0,c0,c1,c2)}))})}};
    }
    FaceWitnessBinding Bind(std::string_view raw){digest=Sha(raw);return {digest,source,eval,selection,selected,selected_corners,{{
        {"Skin","skin-node","skin-mat",pigments[0],true,10,positions,normals,uv,skin_indices,scalars},
        {"LeftEye","eye-L","left-mat",pigments[1],false,1,eye_positions,eye_normals,eye_uv,eye_indices,{}},
        {"RightEye","eye-R","right-mat",pigments[2],false,1,eye_positions,eye_normals,eye_uv,eye_indices,{}}
    }},table};}
};
}
int main(){try{
    Fixture f;auto raw=f.witness.dump();auto b=f.Bind(raw);std::istringstream input(raw);FaceWitnessProof proof{};std::string error;
    Need(VerifyFaceWitnessBinding(input,raw.size(),b,proof,error),"actual synthetic oriented source corner/scalar witness");
    Need(proof.oriented_corners==std::array<std::size_t,3>{6,3,3}&&proof.unique_indexed_vertices==std::array<std::size_t,3>{5,3,3}&&proof.selected_source_vertices==4&&proof.same_source_split_vertices==1,"actual all three roles and split scalar provenance");
    unsigned negatives=0;
    const auto refuse=[&](Fixture& q,const std::string& bytes,auto change){auto x=q.Bind(bytes);change(x);std::istringstream in(bytes);FaceWitnessProof p{};std::string why;Need(!VerifyFaceWitnessBinding(in,bytes.size(),x,p,why)&&!why.empty()&&p.oriented_corners[0]==0,"invalid witness must fail closed, no partial proof");++negatives;};
    const auto noop=[](auto&){};
    const auto mutate=[&](auto change){Fixture q;change(q.witness);refuse(q,q.witness.dump(),noop);};
    mutate([](auto& j){j["schema"]="other";});mutate([](auto& j){j["source_sha256"]=Sha("other");});
    mutate([](auto& j){j["mask_sha256"]=Sha("other");});mutate([](auto& j){j["evaluated_l2_sha256"]=Sha("other");});
    mutate([](auto& j){j["surfaces"][0]["mirrored"]=false;});mutate([](auto& j){j["surfaces"][1]["material"]="foreign";});
    mutate([](auto& j){j["surfaces"][0]["image_sha256"]=Sha("foreign");});mutate([](auto& j){j["surfaces"][1]["source_triangle_count"]=2;});
    mutate([](auto& j){j["surfaces"][0]["triangles"][0]["triangle"]=4;});mutate([](auto& j){j["surfaces"][0]["triangles"][0]["corners"][0]["uv"]={.25F,0};});
    mutate([](auto& j){j["surfaces"][0]["triangles"][0]["corners"][0]["normal"]={0,0,1};});mutate([](auto& j){j["surfaces"][0]["triangles"][0]["corners"][0]["position"]={0,0,.1F};});
    mutate([](auto& j){j["surfaces"][0]["triangles"][1]["corners"][0]["vertex"]=2;});mutate([](auto& j){j["surfaces"][0]["triangles"][1]["corners"][0].erase("normal");});
    mutate([](auto& j){j["surfaces"][0]["triangles"][1]["corners"][0]["unknown"]=true;});mutate([](auto& j){j["surfaces"][0]["triangles"].erase(1);});
    mutate([](auto& j){j["surfaces"].erase(2);});mutate([](auto& j){j["surfaces"][0]["triangles"][0]["corners"][1]["vertex"]=0;});
    {Fixture q;auto s=q.witness.dump();const auto i=s.find("\"vertex\":0");Need(i!=std::string::npos,"fixture duplicate key locator");s.insert(i,"\"vertex\":0,");refuse(q,s,noop);}
    {Fixture q;q.uv[3]=q.uv[0];q.witness["surfaces"][0]["triangles"][1]["corners"][0]["uv"]={0,0};refuse(q,q.witness.dump(),noop);} // duplicate physical index for identical source seam identity
    {Fixture q;q.skin_indices[3]=0;q.witness["surfaces"][0]["triangles"][1]["corners"][0]["vertex"]=4;q.witness["surfaces"][0]["triangles"][1]["corners"][0]["uv"]={0,0};refuse(q,q.witness.dump(),noop);} // one actual index cannot alias two source IDs
    {Fixture q;q.skin_indices={0,2,1,3,1,4};refuse(q,q.witness.dump(),noop);} // wrong raw orientation despite mirror flag
    {Fixture q;q.positions[0]=q.positions[3]={129.F,0,0};q.witness["surfaces"][0]["triangles"][0]["corners"][0]["position"]={129,0,0};q.witness["surfaces"][0]["triangles"][1]["corners"][0]["position"]={129,0,0};refuse(q,q.witness.dump(),noop);} // repinned raw and witness exceed exact writer bound
    {Fixture q;q.uv[0]={0,129.F};q.witness["surfaces"][0]["triangles"][0]["corners"][0]["uv"]={0,-128};refuse(q,q.witness.dump(),noop);} // source UV allowed but actual flipped UV exceeds bound
    {Fixture q;std::swap(q.positions[0],q.positions[1]);std::swap(q.normals[0],q.normals[1]);std::swap(q.uv[0],q.uv[1]);std::swap(q.scalars[0],q.scalars[1]);for(auto& i:q.skin_indices){if(i==0)i=1;else if(i==1)i=0;}refuse(q,q.witness.dump(),noop);} // oriented geometry unchanged, global raw index order noncanonical
    {Fixture q;q.witness["surfaces"][0]["node"]=std::string(2049,'x');refuse(q,q.witness.dump(),noop);} // lexical bound before JSON string allocation
    {Fixture q;q.selected_corners[1]={0,3,2};refuse(q,q.witness.dump(),noop);} // actual full evaluated source row order must agree pre-mirror
    {Fixture q;q.scalars[3]=.75F;refuse(q,q.witness.dump(),noop);} // UV split differs from same source scalar
    {Fixture q;q.table[3].source_vertex=4;refuse(q,q.witness.dump(),noop);} // missing source ID and unused row
    {Fixture q;q.scalars[4]=.5F;q.table[3].value=.5F; // equal actual scalar still must not alias distinct source seam
        q.witness["surfaces"][0]["triangles"][1]["corners"][2]["vertex"]=0;refuse(q,q.witness.dump(),noop);}
    {Fixture q;auto s=q.witness.dump();refuse(q,s,[](auto& v){v.witness_sha256="0000000000000000000000000000000000000000000000000000000000000000";});}
    {Fixture q;auto s=q.witness.dump();refuse(q,s+"{}",noop);}
    {Fixture q;auto s=q.witness.dump();auto x=q.Bind(s);std::istringstream in(s+" ");FaceWitnessProof p{};Need(!VerifyFaceWitnessBinding(in,s.size(),x,p,error),"extra actual bytes beyond bound refused");++negatives;}
    {Fixture q;auto s=q.witness.dump();auto x=q.Bind(s);std::istringstream in(s.substr(0,s.size()-1));FaceWitnessProof p{};Need(!VerifyFaceWitnessBinding(in,s.size(),x,p,error),"truncated actual bytes refused");++negatives;}
    std::cout<<"FaceWitnessBinding synthetic actual checker expected positive corners6/3/3, split=1, negatives="<<negatives<<", no DCC or companion authority\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
