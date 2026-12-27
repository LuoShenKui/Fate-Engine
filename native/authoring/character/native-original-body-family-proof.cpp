#include "native_edit_session.h"
#include <algorithm>
#include <iostream>
#include <map>
#include <fstream>
#include <iterator>
std::string Bytes(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
std::map<std::string,float> Controls(const NativeEditSession& e,std::string& error)
{
 std::map<std::string,float> out;
 if(auto x=e.CharacterIdentityControls(error))for(const auto& v:*x)out[v.target]=v.weight;
 return out;
}
bool Active(const NativeEditSession& edit,const char* family,const char* hair,std::string& error)
{
 auto f=edit.CharacterOriginalBaseFamilies(error);auto h=edit.CharacterHairModules(error);
 if(!f||!h||f->size()!=4||h->size()!=3)return false;
 auto fs=std::ranges::find_if(*f,[](const auto& x){return x.active;});auto hs=std::ranges::find_if(*h,[](const auto& x){return x.active;});
 if(fs==f->end()||hs==h->end()||fs->id!=family||hs->id!=hair)return false;
 const auto& mat=edit.Project().character->materials;auto eye=std::ranges::find(mat,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
 const auto hairmat=std::ranges::find(mat,std::string("Fate_Hair_Base"),&CharacterMaterial::name);
 const auto skin=std::ranges::find(mat,std::string("Fate_BaseBody_Neutral"),&CharacterMaterial::name);
 using Hue=CharacterTexturePalette::Hue;
 return eye!=mat.end()&&eye->texture_palette==CharacterIrisPalette{Hue::OriginalViolet,1.F}
     && hairmat!=mat.end()&&hairmat->texture_palette==CharacterTexturePalette{Hue::OriginalHairHoney,1.F}
     && skin!=mat.end()&&skin->texture_palette==CharacterTexturePalette{Hue::OriginalSkinBronze,1.F};
}
int main(int argc,char** argv)
{
 if(argc!=2&&argc!=3)return 1;std::string error;auto edit=NativeEditSession::Open(argv[1],error);
 if(!edit){std::cerr<<error;return 2;}
 using Hue=CharacterTexturePalette::Hue;
 auto h=edit->ConfigureOriginalHairPalette(CharacterTexturePalette{Hue::OriginalHairHoney,1.F},error);
 if(!h){std::cerr<<error;return 2;}
 auto s=h->ConfigureOriginalSkinPalette(CharacterTexturePalette{Hue::OriginalSkinBronze,1.F},error);
 if(!s||!Active(*s,"classic","bob",error)){std::cerr<<error;return 2;}edit=std::move(s);
 const auto original=Bytes(argv[1]);const auto controls=Controls(*edit,error);
 if(controls.size()!=8||edit->ConfigureOriginalBaseFamily("unlisted",error)||Bytes(argv[1])!=original)return 3;
 if(argc==3&&std::string(argv[2])=="reject"){
  if(edit->ConfigureOriginalBaseFamily("classic-narrow",error)||Bytes(argv[1])!=original){std::cerr<<"Protected body change accepted\n";return 11;}
  std::cout<<"Invalid signed alternate base rejected without changing Project: "<<error<<"\n";return 0;
 }
 const auto switch_to=[&](const char* family,const char* hair,bool base){
  const auto before=edit->Project().character_runtime_sha256;
  auto next=base?edit->ConfigureOriginalBaseFamily(family,error):edit->ConfigureCharacterHairModule(hair,error);
  if(!next||next->Project().character_runtime_sha256==before||!Active(*next,family,hair,error)||Controls(*next,error)!=controls){std::cerr<<error;return false;}
  auto cold=NativeEditSession::Open(argv[1],error);
  if(!cold||!Active(*cold,family,hair,error)||Controls(*cold,error)!=controls||
     cold->Project().character_runtime_sha256!=next->Project().character_runtime_sha256)return false;
  edit=std::move(next);std::cout<<family<<' '<<hair<<' '<<edit->Project().character_runtime_sha256<<'\n';return true;
 };
 if(!switch_to("classic-narrow","bob",true)||!switch_to("classic-narrow","pixie",false)||
    !switch_to("classic","pixie",true)||!switch_to("classic","ponytail",false)||
    !switch_to("classic-narrow","ponytail",true)||!switch_to("short-narrow","ponytail",true)||
    !switch_to("short","ponytail",true)||!switch_to("short","pixie",false)||
    !switch_to("short-narrow","pixie",true)||!switch_to("short-narrow","bob",false)||
    !switch_to("short","bob",true)||!switch_to("short-narrow","bob",true))return 4;
 auto cooked=edit->CookOriginalCharacter(error);if(!cooked){std::cerr<<error;return 5;}
 auto game=NativeEditSession::Open(cooked->string().c_str(),error);
 if(!game||!game->Project().character_binds_player||!game->Project().character_locomotion)return 6;
 const auto& mat=game->Project().character->materials;const auto eye=std::ranges::find(mat,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
 if(eye==mat.end()||eye->texture_palette!=CharacterIrisPalette{CharacterIrisPalette::Hue::OriginalViolet,1.F})return 7;
 std::cout<<"All twelve original face/silhouette/hair members tested, exact saved shape controls, violet iris, honey hair and bronze skin retained; native separate playable project "<<cooked->string()<<"\n";return 0;
}
