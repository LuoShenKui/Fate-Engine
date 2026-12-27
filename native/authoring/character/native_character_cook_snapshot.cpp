#include "native_project.h"
#include <json.hpp>
#include <fstream>
#include <iostream>
int main(int argc,char** argv){
 if(argc!=3)return 1;std::string e;auto p=LoadNativeProject(argv[1],e);
 if(!p||!p->character){std::cerr<<e<<'\n';return 2;}
 const auto& a=*p->character;using J=nlohmann::ordered_json;
 J out{{"asset_sha256",p->character_runtime_sha256},{"identity_sha256",p->character_identity_sha256},{"material_sha256",p->character_material_sha256},{"scene_sha256",p->scene_runtime_sha256},{"primitives",J::array()}};
 for(const auto& x:a.primitives){
  if(!x.material||x.node>=a.node_names.size())return 3;
  J j{{"mesh",x.mesh},{"node",a.node_names[x.node]},{"material",a.materials[*x.material].name},{"skin",x.skin},{"indices",x.indices},{"positions",J::array()},{"normals",J::array()},{"uv",J::array()},{"joints",J::array()},{"weights",J::array()}};
  for(const auto& v:a.vertex_streams.at(x.vertex_stream)){
   j["positions"].push_back(v.position);j["normals"].push_back(v.normal?J(*v.normal):J(nullptr));j["uv"].push_back(v.uv0?J(*v.uv0):J(nullptr));j["joints"].push_back(v.joints);j["weights"].push_back(v.weights);
  }
  out["primitives"].push_back(std::move(j));
 }
 std::ofstream f(argv[2]);f<<out.dump();return f?0:4;
}
