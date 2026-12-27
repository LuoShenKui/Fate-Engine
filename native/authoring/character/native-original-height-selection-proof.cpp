#include "native_edit_session.h"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <iterator>
#include <map>
std::string Bytes(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
std::map<std::string,float> Controls(const NativeEditSession& e,std::string& error){
 std::map<std::string,float> r;if(auto c=e.CharacterIdentityControls(error))for(auto& v:*c)r[v.target]=v.weight;return r;
}
bool Active(const NativeEditSession& e,std::string_view height,std::string_view family,std::string_view hair,std::string& error){
 auto hs=e.CharacterOriginalHeights(error);auto fs=e.CharacterOriginalBaseFamilies(error);auto hairset=e.CharacterHairModules(error);
 if(!hs||!fs||!hairset||hs->size()!=3||fs->size()!=4||hairset->size()!=3)return false;
 if(!std::ranges::any_of(*hs,[&](auto& h){return h.active&&h.id==height;})||
    !std::ranges::any_of(*fs,[&](auto& f){return f.active&&f.id==family;})||
    !std::ranges::any_of(*hairset,[&](auto& h){return h.active&&h.id==hair;}))return false;
 const auto& c=*e.Project().character;auto head=std::ranges::find(c.node_names,"Fate_Head");
 const auto expected=height=="short"?1.38F:height=="tall"?1.52F:1.445F;
 if(head==c.node_names.end()||std::abs(c.bind_world[head-c.node_names.begin()][13]-expected)>1e-5F)return false;
 using H=CharacterTexturePalette::Hue;
 auto eye=std::ranges::find(c.materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
 auto hm=std::ranges::find(c.materials,std::string("Fate_Hair_Base"),&CharacterMaterial::name);
 auto skin=std::ranges::find(c.materials,std::string("Fate_BaseBody_Neutral"),&CharacterMaterial::name);
 return eye!=c.materials.end()&&hm!=c.materials.end()&&skin!=c.materials.end()&&eye->texture_palette==CharacterTexturePalette{H::OriginalViolet,1.F}&&
  hm->texture_palette==CharacterTexturePalette{H::OriginalHairHoney,1.F}&&skin->texture_palette==CharacterTexturePalette{H::OriginalSkinBronze,1.F};
}
int main(int argc,char**argv){
 if(argc!=2)return 1;std::string error;auto e=NativeEditSession::Open(argv[1],error);if(!e){std::cerr<<error;return 2;}
 using H=CharacterTexturePalette::Hue;
 auto h=e->ConfigureOriginalHairPalette(CharacterTexturePalette{H::OriginalHairHoney,1.F},error);if(!h){std::cerr<<error;return 3;}
 auto s=h->ConfigureOriginalSkinPalette(CharacterTexturePalette{H::OriginalSkinBronze,1.F},error);if(!s){std::cerr<<error;return 4;}e=std::move(s);
 if(!Active(*e,"standard","classic","bob",error)){std::cerr<<"initial "<<error;return 5;}
 const auto initial=Bytes(argv[1]);const auto controls=Controls(*e,error);
 if(controls.size()!=8||e->ConfigureOriginalHeight("unlisted",error)||Bytes(argv[1])!=initial)return 6;
 auto select=[&](std::string_view mode,const char* height,const char* family,const char* hair){
  auto next=mode=="height"?e->ConfigureOriginalHeight(height,error):mode=="family"?e->ConfigureOriginalBaseFamily(family,error):e->ConfigureCharacterHairModule(hair,error);
  if(!next||!Active(*next,height,family,hair,error)||Controls(*next,error)!=controls){std::cerr<<mode<<" "<<height<<" "<<family<<" "<<hair<<" "<<error<<'\n';return false;}
  auto cold=NativeEditSession::Open(argv[1],error);
  if(!cold||!Active(*cold,height,family,hair,error)||Controls(*cold,error)!=controls||cold->Project().character_runtime_sha256!=next->Project().character_runtime_sha256)return false;
  e=std::move(next);std::cout<<height<<"/"<<family<<"/"<<hair<<" cold opened "<<e->Project().character_runtime_sha256<<std::endl;return true;
 };
 auto cook=[&](const char* height){
  auto p=e->CookOriginalCharacter(error);if(!p){std::cerr<<error;return false;}
  auto g=NativeEditSession::Open(p->string().c_str(),error);
  if(!g||!g->Project().character_binds_player||!g->Project().character_locomotion){std::cerr<<error;return false;}
  std::cout<<height<<" native exact signed physical-template cook: "<<p->string()<<std::endl;return true;
 };
 if(!select("height","short","classic","bob")||!select("family","short","short-narrow","bob")||
    !select("hair","short","short-narrow","pixie")||!cook("short")||
    !select("height","tall","short-narrow","pixie")||!select("family","tall","classic-narrow","pixie")||
    !select("hair","tall","classic-narrow","ponytail")||!cook("tall")||
    !select("height","standard","classic-narrow","ponytail")||!select("height","short","classic-narrow","ponytail"))return 7;
 std::cout<<"Native independent signed height, face, body and hair selections; short/tall rigs and respective physical projects cold opened."<<std::endl;return 0;
}
