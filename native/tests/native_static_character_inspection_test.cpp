#include "native_static_character_inspection.h"
#include "native_static_face_light_profile.h"
#include <json.hpp>
#include <picosha2.h>
#include <bit>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <algorithm>
using json=nlohmann::json;
using Asset=NativeStaticCharacterInspectionAsset;
namespace {
void Need(bool v,const char* why){if(!v)throw std::runtime_error(why);}
void U32(std::string& b,std::uint32_t x){for(unsigned i=0;i<4;++i)b.push_back(static_cast<char>((x>>(8*i))&255));}
void F32(std::string& b,float x){U32(b,std::bit_cast<std::uint32_t>(x));}
std::string Sha(const std::string& b){return picosha2::hash256_hex_string(b.begin(),b.end());}
const std::array<std::string,3> names{"SkinSource","LeftPigment","RightPigment"};
struct Fixture {
 json doc;std::string bin;
 std::string Bytes()const{
  auto j=doc;if(!j.contains("buffers"))j["buffers"]=json::array({json::object()});
  j["buffers"][0]["byteLength"]=bin.size();
  auto js=j.dump();while(js.size()%4)js+=' ';
  auto bd=bin;while(bd.size()%4)bd+='\0';
  std::string b;U32(b,0x46546c67);U32(b,2);U32(b,static_cast<std::uint32_t>(28+js.size()+bd.size()));
  U32(b,static_cast<std::uint32_t>(js.size()));U32(b,0x4e4f534a);b+=js;
  U32(b,static_cast<std::uint32_t>(bd.size()));U32(b,0x004e4942);b+=bd;return b;
 }
};
Fixture Make(){
 Fixture f;auto& j=f.doc;
 j={{"asset",{{"version","2.0"}}},{"scene",0},{"scenes",json::array({{{"nodes",{0,1,2}}}})}};
 for(auto key:{"bufferViews","accessors","images","textures","materials","nodes","meshes"})j[key]=json::array();
 auto view=[&](std::size_t start){auto id=j["bufferViews"].size();j["bufferViews"].push_back({{"buffer",0},{"byteOffset",start},{"byteLength",f.bin.size()-start}});while(f.bin.size()%4)f.bin+='\0';return id;};
 auto floats=[&](std::initializer_list<float> values,const char* type,std::size_t count){auto start=f.bin.size();for(float x:values)F32(f.bin,x);auto id=j["accessors"].size();j["accessors"].push_back({{"bufferView",view(start)},{"componentType",5126},{"count",count},{"type",type}});return id;};
 const auto p=floats({0,0,0,.1F,0,0,0,.1F,0},"VEC3",3);
 j["accessors"][p]["min"]={0,0,0};j["accessors"][p]["max"]={.1F,.1F,0};
 const auto n=floats({.6F,0,.8F,0,0,1,0,.6F,.8F},"VEC3",3);
 const auto uv=floats({0,0,1,0,0,1},"VEC2",3);
 const auto start=f.bin.size();for(auto x:{0U,1U,2U})U32(f.bin,x);
 const auto ix=j["accessors"].size();j["accessors"].push_back({{"bufferView",view(start)},{"componentType",5125},{"count",3},{"type","SCALAR"}});
 // Independently authored 1x1 RGB PNGs (not a model or private image).
 const std::array<std::vector<unsigned char>,3> png{{
  {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,120,182,101,41,0,4,195,2,64,123,137,216,232,0,0,0,0,73,69,78,68,174,66,96,130},
  {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,8,80,158,6,0,1,208,1,10,202,140,248,77,0,0,0,0,73,69,78,68,174,66,96,130},
  {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,16,233,9,5,0,1,173,0,246,73,239,155,193,0,0,0,0,73,69,78,68,174,66,96,130},
 }};
 for(unsigned i=0;i<3;++i){
  const auto at=f.bin.size();for(auto byte:png[i])f.bin.push_back(static_cast<char>(byte));
  j["images"].push_back({{"bufferView",view(at)},{"mimeType","image/png"}});
  j["textures"].push_back({{"source",i}});
  j["materials"].push_back({{"name",names[i]},{"pbrMetallicRoughness",{{"baseColorTexture",{{"index",i}}},{"metallicFactor",0.0},{"roughnessFactor",0.8}}}});
  j["meshes"].push_back({{"name","Mesh"+std::to_string(i)},{"primitives",json::array({{{"attributes",{{"POSITION",p},{"NORMAL",n},{"TEXCOORD_0",uv}}},{"indices",ix},{"material",i}}})}});
  j["nodes"].push_back({{"name","Node"+std::to_string(i)},{"mesh",i},{"translation",{float(i)*.15F,0.F,0.F}}});
 }
 j["nodes"][1]["scale"]={-2.F,3.F,1.F};return f;
}
Fixture Masked(Fixture f,std::initializer_list<float> weights,unsigned role=0,const char* attribute="_FATE_FACE_OWNERSHIP"){
 auto& j=f.doc;
 const auto start=f.bin.size();for(float x:weights)F32(f.bin,x);
 const auto view=j["bufferViews"].size();j["bufferViews"].push_back({{"buffer",0},{"byteOffset",start},{"byteLength",f.bin.size()-start}});
 const auto access=j["accessors"].size();j["accessors"].push_back({{"bufferView",view},{"componentType",5126},{"count",weights.size()},{"type","SCALAR"}});
 j["meshes"][role]["primitives"][0]["attributes"][attribute]=access;return f;
}
bool Near(float a,float b){return std::abs(a-b)<1e-6F;}
}
int main(){
 try{
  const auto fixture=Make();auto bytes=fixture.Bytes();std::string error;
  auto a=DecodeNativeStaticCharacterInspection(bytes,Sha(bytes),names,error);
  Need(bool(a),"actual static source GLB decode");
  Need(a->SourceSha256()==Sha(bytes)&&a->Surfaces().size()==3&&a->Materials().size()==3&&
       a->Images().size()==3&&a->Textures().size()==3,"exact content/three actual roles");
  for(unsigned i=0;i<3;++i){
   const auto& s=a->Surfaces()[i];
   Need(s.role==static_cast<Asset::Role>(i)&&s.node_name=="Node"+std::to_string(i)&&s.material_name==names[i]&&
        s.vertices.size()==3&&s.indices.size()==3&&s.material==i&&
        a->Materials()[i].semantic==(i?"Eye":"Skin")&&a->Materials()[i].base_texture==i&&
        a->Textures()[i].image==i&&s.vertices[1].uv0==std::array<float,2>{1,0},"actual independent source roles/UV");
  }
  const auto& m=a->Surfaces()[1];const auto& x=m.vertices[0];
  const float len=std::hypot(.3F,.8F);
  Need(m.mirrored&&m.indices==std::vector<std::uint32_t>{0,2,1}&&Near(x.position[0],.15F)&&
       Near(m.vertices[1].position[0],-.05F)&&Near(x.normal[0],-.3F/len)&&Near(x.normal[2],.8F/len)&&
       Near(a->Surfaces()[0].vertices[0].normal[0],.6F),"actual smooth normals inverse transpose and mirrored winding");
  Need(a->Images()[0].encoded!=a->Images()[1].encoded&&a->Images()[1].encoded!=a->Images()[2].encoded,"independent pigment bytes");
  Need(!LoadSkinnedCharacterBytes(bytes,error),"old actual skinned loader still refuses unrigged source");
  Need(!DecodeNativeStaticCharacterInspection(bytes,std::string(64,'0'),names,error),"wrong content SHA");
  Need(!DecodeNativeStaticCharacterInspection(bytes,Sha(bytes),{names[0],names[1],names[1]},error),"duplicate role");
  unsigned negatives=0;
  auto reject=[&](auto change){auto q=fixture;change(q.doc);auto b=q.Bytes();Need(!DecodeNativeStaticCharacterInspection(b,Sha(b),names,error),"unsupported static source must fail");++negatives;};
  reject([](json& j){j["materials"][1]["alphaMode"]="BLEND";});
  reject([](json& j){j["materials"][1]["alphaMode"]="MASK";});
  reject([](json& j){j["meshes"][0]["primitives"][0]["attributes"].erase("NORMAL");});
  reject([](json& j){j["meshes"][0]["primitives"][0]["attributes"].erase("TEXCOORD_0");});
  reject([](json& j){j["nodes"][1]["scale"]={0,1,1};});
  reject([](json& j){j["nodes"][1]["name"]="Node0";});
  reject([](json& j){j["materials"][1]["name"]=names[0];});
  reject([](json& j){j["materials"][1]["pbrMetallicRoughness"]["baseColorTexture"]["texCoord"]=1;});
  reject([](json& j){j["materials"][1]["pbrMetallicRoughness"]["metallicFactor"]=1;});
  reject([](json& j){j["textures"][1]["source"]=0;});
  reject([](json& j){j["extensionsUsed"]={"KHR_materials_unlit"};});
  reject([](json& j){j["nodes"][0]["extras"]={{"physics",true}};});
  reject([](json& j){j["asset"]["extras"]={{"reviewed",true}};});
  reject([](json& j){j["buffers"]=json::array({{{"extras",{{"unknown",true}}}}});});
  reject([](json& j){j["bufferViews"][0]["extensions"]={{"FATE_unknown",json::object()}};});
  reject([](json& j){j["bufferViews"][0]["extras"]={{"physics",true}};});
  reject([](json& j){j["accessors"][0]["extensions"]={{"FATE_unknown",json::object()}};});
  reject([](json& j){j["images"][0]["extras"]={{"unknown",true}};});
  reject([](json& j){j["textures"][1]["extensions"]={{"FATE_unknown",json::object()}};});
  reject([](json& j){j["samplers"]=json::array({{{"extras",{{"unknown",true}}}}});j["textures"][0]["sampler"]=0;});
  reject([](json& j){j["accessors"][0]["sparse"]={{"count",1},{"indices",{{"bufferView",3},{"componentType",5125}}},{"values",{{"bufferView",0}}}};});
  reject([](json& j){j["bufferViews"][0]["extensions"]={{"EXT_meshopt_compression",{{"buffer",0},{"byteOffset",0},{"byteLength",36},{"byteStride",12},{"count",3},{"mode","ATTRIBUTES"},{"filter","NONE"}}}};});
  reject([](json& j){j["scenes"][0]["nodes"]={0,1};});
  reject([](json& j){j["meshes"][0]["primitives"][0]["targets"]=json::array({{{"POSITION",0}}});});
  constexpr auto required=Asset::FaceOwnershipMode::Required;
  const auto mapped=Masked(fixture,{0.F,.5F,1.F});const auto mb=mapped.Bytes();
  auto owner=DecodeNativeStaticCharacterInspection(mb,Sha(mb),names,error,required);
  Need(owner&&owner->AuthoredFaceOwnership()&&!a->AuthoredFaceOwnership(),"explicit mapped and unmapped static source distinction");
  const auto& counts=*owner->AuthoredFaceOwnership();
  Need(counts.excluded==1&&counts.transition==1&&counts.core==1,"actual referenced ownership support");
  for(unsigned role=0;role<3;++role){
   const auto& before=a->Surfaces()[role];const auto& after=owner->Surfaces()[role];
   Need(before.indices==after.indices&&before.source_world==after.source_world&&before.vertices.size()==after.vertices.size(),"mask never changes source geometry/index/transform");
   for(unsigned i=0;i<before.vertices.size();++i){
    const auto& x=before.vertices[i];const auto& y=after.vertices[i];
    Need(x.position==y.position&&x.normal==y.normal&&x.uv0==y.uv0&&x.face_ownership==0.F&&
         y.face_ownership==(role?0.F:float(i)*.5F),"only actual skin ownership scalar changes");
   }
   Need(a->Images()[role].encoded==owner->Images()[role].encoded,"mask never changes source pigment");
  }
  unsigned mask_negatives=0;
  auto refuse=[&](const Fixture& q,Asset::FaceOwnershipMode mode=Asset::FaceOwnershipMode::Required){const auto b=q.Bytes();
      Need(!DecodeNativeStaticCharacterInspection(b,Sha(b),names,error,mode),"unsupported face ownership must refuse");++mask_negatives;};
  refuse(mapped,Asset::FaceOwnershipMode::Forbidden);refuse(fixture);
  refuse(Masked(fixture,{0.F,1.F}));
  refuse(Masked(fixture,{-.1F,.5F,1.F}));
  refuse(Masked(fixture,{0.F,.5F,1.1F}));
  refuse(Masked(fixture,{0.F,std::numeric_limits<float>::quiet_NaN(),1.F}));
  refuse(Masked(fixture,{0.F,0.F,1.F}));
  refuse(Masked(fixture,{0.F,.5F,.9F}));
  refuse(Masked(fixture,{.1F,.5F,1.F}));
  refuse(Masked(fixture,{0.F,.001F,1.F}));
  refuse(Masked(mapped,{0.F,.5F,1.F},1));
  refuse(Masked(fixture,{0.F,.5F,1.F},0,"_FATE_UNKNOWN"));
  auto bad=mapped;bad.doc["accessors"].back()["componentType"]=5125;refuse(bad);
  auto normalized=mapped;normalized.doc["accessors"].back()["normalized"]=true;refuse(normalized);
  using namespace fate::static_character_inspection;
  std::string mask_bytes="fate.static-inspection.geometry-mask.v1\n"+owner->SourceSha256();U32(mask_bytes,3);U32(mask_bytes,3);
  for(float value:{0.F,.5F,1.F})F32(mask_bytes,value);for(auto index:{0U,1U,2U})U32(mask_bytes,index);
  Need(GeometryMaskSha256(*owner)==Sha(mask_bytes),"independent exact indexed source mask identity");
  const json authored={{"schema","fate.static-inspection.face-light.v1"},{"asset_sha256",owner->SourceSha256()},
      {"geometry_mask_sha256",Sha(mask_bytes)},{"skin_material",names[0]},{"ramp_policy","existing_skin_ramp"},
      {"key_space","actor"},{"direction",{0,0,1}},{"tint_linear",{.75,.875,1.0}}};
  auto profile=ParseFaceLightProfile(authored.dump(),Sha(authored.dump()),*owner);
  Need(profile.profile_sha256==Sha(authored.dump())&&profile.geometry_mask_sha256==Sha(mask_bytes)&&profile.key.space==ActorKeySpace::Actor&&
      profile.key.direction==std::array<float,3>{0,0,1}&&profile.key.tint_linear==std::optional{std::array<float,3>{.75F,.875F,1.F}},"actual typed independent artist FaceKey");
  auto world=authored;world["key_space"]="world";world["tint_linear"]=nullptr;
  const auto plain=ParseFaceLightProfile(world.dump(),Sha(world.dump()),*owner);
  Need(plain.key.space==ActorKeySpace::World&&!plain.key.tint_linear,"explicit optional neutral world tint");
  unsigned profile_negatives=0;
  const auto denied=[&](const std::string& raw,std::string_view pin,const Asset& source){bool refused=false;try{(void)ParseFaceLightProfile(raw,pin,source);}catch(const std::exception&){refused=true;}Need(refused,"invalid exact face-light profile must refuse");++profile_negatives;};
  const auto mutate=[&](auto change){auto q=authored;change(q);const auto raw=q.dump();denied(raw,Sha(raw),*owner);};
  denied(authored.dump(),std::string(64,'0'),*owner);denied(authored.dump(),Sha(authored.dump()),*a);
  auto unmasked=authored;unmasked["asset_sha256"]=a->SourceSha256();denied(unmasked.dump(),Sha(unmasked.dump()),*a);
  mutate([](auto& j){j["asset_sha256"]=std::string(64,'0');});mutate([](auto& j){j["geometry_mask_sha256"]=std::string(64,'0');});
  mutate([](auto& j){j["skin_material"]="LeftPigment";});mutate([](auto& j){j["key_space"]="camera";});
  mutate([](auto& j){j["direction"]={0,0,0};});mutate([](auto& j){j["direction"]={1,1,1};});
  mutate([](auto& j){j["direction"]={0,0,"1"};});mutate([](auto& j){j["tint_linear"]={.5,1,2.1};});
  mutate([](auto& j){j["direction"]={0,1};});mutate([](auto& j){j["ramp_policy"]="invented_ramp";});
  mutate([](auto& j){j["reviewed"]=true;});mutate([](auto& j){j.erase("tint_linear");});
  const auto duplicate="{\"schema\":\"fate.static-inspection.face-light.v1\","+authored.dump().substr(1);denied(duplicate,Sha(duplicate),*owner);
  std::cout<<"StaticFaceLightProfile actual parser typed actor/world mask pin, negatives="<<profile_negatives<<"\n";
  std::cout<<"StaticCharacterInspection actual decode roles=3 normals=1 mirror=1 negative="<<negatives
      <<",face_ownership=1,face_negative="<<mask_negatives<<",no rig/Project/renderer\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
