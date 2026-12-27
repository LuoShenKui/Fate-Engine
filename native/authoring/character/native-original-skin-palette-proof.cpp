#include "native_edit_session.h"
#include <algorithm>
#include <iostream>
#include <filesystem>
std::optional<CharacterTexturePalette> Skin(const NativeProject& p)
{
 if(!p.character)return {};
 auto m=std::ranges::find(p.character->materials,std::string("Fate_BaseBody_Neutral"),&CharacterMaterial::name);
 return m==p.character->materials.end()?std::nullopt:m->texture_palette;
}
int main(int argc,char** argv)
{
 if(argc!=2)return 1;std::string error;auto session=NativeEditSession::Open(argv[1],error);
 if(!session){std::cerr<<error;return 2;}
 const auto asset=session->Project().character_runtime_sha256,identity=session->Project().character_identity_sha256,material=session->Project().character_material_sha256;
 using Hue=CharacterTexturePalette::Hue;
 if(session->ConfigureOriginalSkinPalette(CharacterTexturePalette{Hue::OriginalTeal,1.F},error)||
    session->ConfigureOriginalSkinPalette(CharacterTexturePalette{Hue::OriginalSkinBronze,1.1F},error))return 3;
 for(auto hue:{Hue::OriginalSkinWarm,Hue::OriginalSkinBronze}){
    CharacterTexturePalette requested{hue,1.F};auto next=session->ConfigureOriginalSkinPalette(requested,error);
    if(!next||Skin(next->Project())!=requested||next->Project().character_runtime_sha256!=asset||
       next->Project().character_identity_sha256!=identity||next->Project().character_material_sha256!=material){std::cerr<<error;return 4;}
    auto cold=NativeEditSession::Open(argv[1],error);if(!cold||Skin(cold->Project())!=requested)return 5;
    session=std::move(next);
 }
 auto hair=session->ConfigureCharacterHairModule("pixie",error);
 if(!hair||Skin(hair->Project())!=CharacterTexturePalette{Hue::OriginalSkinBronze,1.F}){std::cerr<<error;return 6;}
 auto family=hair->ConfigureOriginalBaseFamily("short",error);
 if(!family||Skin(family->Project())!=CharacterTexturePalette{Hue::OriginalSkinBronze,1.F}){std::cerr<<error;return 7;}
 auto output=family->CookOriginalCharacter(error);
 if(!output){std::cerr<<error;return 8;}
 auto game=NativeEditSession::Open(output->string().c_str(),error);
 if(!game||Skin(game->Project())!=CharacterTexturePalette{Hue::OriginalSkinBronze,1.F}||!game->Project().character_binds_player)return 9;
 const auto& mat=game->Project().character->materials;auto eye=std::ranges::find(mat,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
 auto hairmat=std::ranges::find(mat,std::string("Fate_Hair_Base"),&CharacterMaterial::name);
 if(eye==mat.end()||eye->texture_palette!=CharacterTexturePalette{Hue::OriginalViolet,1.F}||
    hairmat==mat.end()||hairmat->texture_palette!=CharacterTexturePalette{Hue::OriginalHairHoney,1.F})return 10;
 auto clear=family->ConfigureOriginalSkinPalette(std::nullopt,error);if(!clear||Skin(clear->Project()))return 11;
 auto cold=NativeEditSession::Open(argv[1],error);if(!cold||Skin(cold->Project()))return 12;
 std::cout<<"Original skin tone save/cold/invalid/reset; hair and base-family switches; physical cook retained bronze, violet iris and honey hair.\n"<<output->string()<<"\n";
 return 0;
}
