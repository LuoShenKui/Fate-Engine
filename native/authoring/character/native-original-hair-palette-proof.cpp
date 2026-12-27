#include "native_edit_session.h"
#include <algorithm>
#include <iostream>
#include <map>
#include <filesystem>
#include <json.hpp>
#include <fstream>
std::optional<CharacterTexturePalette> Hair(const NativeProject& p)
{
 if(!p.character)return {};
 const auto& m=p.character->materials;auto a=std::ranges::find(m,std::string("Fate_Hair_Base"),&CharacterMaterial::name),b=std::ranges::find(m,std::string("Fate_Hair_Cap_Painted"),&CharacterMaterial::name);
 if(a==m.end()||b==m.end()||a->texture_palette!=b->texture_palette)return std::nullopt;
 return a->texture_palette;
}
int main(int argc,char** argv)
{
 if(argc!=2)return 1;std::string error;auto session=NativeEditSession::Open(argv[1],error);
 if(!session){std::cerr<<error;return 2;}
 const auto asset=session->Project().character_runtime_sha256,identity=session->Project().character_identity_sha256,material=session->Project().character_material_sha256;
 using Hue=CharacterTexturePalette::Hue;
 if(session->ConfigureOriginalHairPalette(CharacterTexturePalette{Hue::OriginalTeal,1.F},error)||
    session->ConfigureOriginalHairPalette(CharacterTexturePalette{Hue::OriginalHairBlack,1.1F},error))return 3;
 for(auto hue:{Hue::OriginalHairBlack,Hue::OriginalHairHoney,Hue::OriginalHairSilver}){
    CharacterTexturePalette requested{hue,1.F};auto next=session->ConfigureOriginalHairPalette(requested,error);
    if(!next||Hair(next->Project())!=requested||next->Project().character_runtime_sha256!=asset||
       next->Project().character_identity_sha256!=identity||next->Project().character_material_sha256!=material){std::cerr<<error;return 4;}
    auto cold=NativeEditSession::Open(argv[1],error);if(!cold||Hair(cold->Project())!=requested)return 5;
    session=std::move(next);
 }
 auto hair=session->ConfigureCharacterHairModule("pixie",error);
 if(!hair||Hair(hair->Project())!=CharacterTexturePalette{Hue::OriginalHairSilver,1.F}){std::cerr<<error;return 6;}
 auto family=hair->ConfigureOriginalBaseFamily("short",error);
 if(!family||Hair(family->Project())!=CharacterTexturePalette{Hue::OriginalHairSilver,1.F}){std::cerr<<error;return 7;}
 auto output=family->CookOriginalCharacter(error);
 if(!output){std::cerr<<error;return 8;}
 auto game=NativeEditSession::Open(output->string().c_str(),error);
 if(!game||Hair(game->Project())!=CharacterTexturePalette{Hue::OriginalHairSilver,1.F}||!game->Project().character_binds_player)return 9;
 auto eye=std::ranges::find(game->Project().character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
 if(eye==game->Project().character->materials.end()||eye->texture_palette!=CharacterTexturePalette{Hue::OriginalViolet,1.F})return 10;
 auto clear=family->ConfigureOriginalHairPalette(std::nullopt,error);if(!clear||Hair(clear->Project()))return 11;
 auto cold=NativeEditSession::Open(argv[1],error);if(!cold||Hair(cold->Project()))return 12;
 std::cout<<"All original hair colors saved and cold reopened; asset/geometry/material digests unchanged, hair and base family switches preserved pigment, cooked player preserved both iris and hair pigmentation, reset and negatives passed.\n"<<output->string()<<"\n";
 return 0;
}
