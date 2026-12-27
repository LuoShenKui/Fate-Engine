#include "native_edit_session.h"
#include <json.hpp>
#include <iostream>
#include <fstream>
#include <algorithm>
#include <map>
using J=nlohmann::json;
std::string Bytes(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
std::map<std::string,float> Controls(const NativeEditSession& e,std::string& error){
 std::map<std::string,float> r;if(auto c=e.CharacterIdentityControls(error))for(auto& v:*c)r[v.target]=v.weight;return r;
}
bool Active(const NativeEditSession& e,const char* height,const char* action,std::string& error){
 auto hs=e.CharacterOriginalHeights(error);auto ms=e.CharacterOriginalMotions(error);
 return hs&&ms&&hs->size()==3&&ms->size()==2&&std::ranges::any_of(*hs,[&](auto& h){return h.active&&h.id==height;})
  &&std::ranges::any_of(*ms,[&](auto& m){return m.active&&m.id==action;});
}
int main(int argc,char**argv){
 if(argc!=2)return 1;std::string error;auto e=NativeEditSession::Open(argv[1],error);if(!e){std::cerr<<error;return 2;}
 if(!Active(*e,"standard","expressive",error)){std::cerr<<error;return 3;}
 const auto initial=Bytes(argv[1]);const auto controls=Controls(*e,error);
 if(controls.size()!=8||e->ConfigureOriginalMotion("invalid",error)||Bytes(argv[1])!=initial)return 4;
 auto refuse=e->ConfigureOriginalMotion("standard",error,[](const NativeProject&,std::string& e){e="Intentional renderer preflight refusal.";return false;});
 if(refuse||Bytes(argv[1])!=initial)return 5;
 auto select=[&](const char* height,const char* action,bool switch_height){
  auto next=switch_height?e->ConfigureOriginalHeight(height,error):e->ConfigureOriginalMotion(action,error);
  if(!next||!Active(*next,height,action,error)||Controls(*next,error)!=controls){std::cerr<<"select: "<<error<<"\n";return false;}
  auto cold=NativeEditSession::Open(argv[1],error);
  if(!cold||!Active(*cold,height,action,error)||Controls(*cold,error)!=controls)return false;
  e=std::move(next);std::cout<<height<<"/"<<action<<" cold opened\n";return true;
 };
 auto cook=[&](const char* height){
  auto p=e->CookOriginalCharacterAnimated(error);if(!p){std::cerr<<"cook: "<<error<<"\n";return false;}
  auto g=NativeEditSession::Open(p->string().c_str(),error);
  if(!g||!g->Project().character_binds_player||!g->Project().character_locomotion||!g->Project().character_facial_presentation){std::cerr<<error;return false;}
  auto doc=J::parse(Bytes(p->string().c_str()));
  const auto expected=std::string("fate-b25-expressive-")+height+".motion.json";
  if(doc.at("character").at("locomotion").at("move").at("path")!=expected){std::cerr<<doc.at("character").at("locomotion").at("move").dump();return false;}
  std::cout<<height<<" signed expressive native animated cook: "<<p->string()<<std::endl;
  return true;
 };
 if(!select("standard","standard",false)||!select("standard","expressive",false)||!cook("standard")||
    !select("short","expressive",true)||!cook("short")||!select("tall","expressive",true)||!cook("tall")||
    !select("tall","standard",false)||!select("standard","standard",true))return 6;
 std::cout<<"PASS exact three-height action-only native selection, independent animated cooking, atomic reject, cold reopen, original eight identity values.\n";
}
