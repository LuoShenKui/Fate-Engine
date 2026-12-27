#include "native_edit_session.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
namespace fs=std::filesystem;
std::string read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
std::set<fs::path> names(const fs::path& p){std::set<fs::path> n;for(const auto& e:fs::directory_iterator(p))n.insert(e.path().filename());return n;}
auto values(const NativeEditSession& e,std::string& er){
 std::map<std::string,float> m;auto c=e.CharacterIdentityControls(er);if(c)for(const auto& x:*c)m.emplace(x.target,x.weight);return m;
}
int main(int argc,char** argv){
 if(argc<2||argc>3)return 1;std::string er;auto edit=NativeEditSession::Open(argv[1],er);
 if(!edit){std::cerr<<er<<'\n';return 2;}fs::path project=argv[1];auto before=read(project);auto list=names(project.parent_path());auto weights=values(*edit,er);
 if((weights.size()!=6&&weights.size()!=8)||std::ranges::count_if(weights,[](const auto& x){return x.second>0;})<6){std::cerr<<"Expected authored identity control values\n";return 3;}
 auto opts=edit->CharacterHairModules(er);if(!opts||opts->size()!=3||!opts->at(0).active){std::cerr<<er<<" catalog fail\n";return 4;}
 auto rejected=edit->ConfigureCharacterHairModule("missing",er);if(rejected||read(project)!=before||names(project.parent_path())!=list)return 5;
 rejected=edit->ConfigureCharacterHairModule("pixie",er,[](const NativeProject&,std::string& e){e="intentional renderer rejection";return false;});
 if(rejected||read(project)!=before||names(project.parent_path())!=list){std::cerr<<"preflight rejection wrote a project or profile\n";return 6;}
 if(argc==3){if(!er.starts_with("Hair module changes non-hair")){std::cerr<<"Unexpected negative "<<er<<'\n';return 7;}std::cout<<"Signed non-hair material drift rejected atomically: "<<er<<'\n';return 0;}
 if(er!="intentional renderer rejection"){std::cerr<<"Unexpected preflight reason "<<er<<'\n';return 8;}
 const auto scene=edit->Project().scene_runtime_sha256,recipe=edit->Project().recipe_sha256;
 for(auto id:{"pixie","ponytail","bob"}){
  auto next=edit->ConfigureCharacterHairModule(id,er);if(!next){std::cerr<<id<<": "<<er<<'\n';return 9;}
  auto cold=NativeEditSession::Open(argv[1],er);if(!cold||values(*next,er)!=weights||values(*cold,er)!=weights||
     cold->Project().scene_runtime_sha256!=scene||cold->Project().recipe_sha256!=recipe||
     next->Project().character_runtime_sha256!=cold->Project().character_runtime_sha256||
     next->Project().character_identity_sha256!=cold->Project().character_identity_sha256)return 10;
  auto opts=cold->CharacterHairModules(er);
  if(!opts||std::ranges::count_if(*opts,[&](const auto& o){return o.active&&o.id==id;})!=1)return 11;
  std::cout<<id<<": identity weights and scene/Recipe exact, signed asset "<<cold->Project().character_runtime_sha256<<", identity "<<cold->Project().character_identity_sha256<<'\n';
  edit=std::move(cold);
 }
 return 0;
}
