#include "native_edit_session.h"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <json.hpp>
#include <algorithm>
namespace fs=std::filesystem;
std::optional<CharacterIrisPalette> Palette(const NativeProject& p)
{
 if(!p.character)return {};
 const auto m=std::ranges::find(p.character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
 return m==p.character->materials.end()?std::nullopt:m->texture_palette;
}
int main(int argc,char** argv)
{
 if(argc!=2)return 1;std::string e;auto session=NativeEditSession::Open(argv[1],e);
 if(!session){std::cerr<<e;return 2;}
 const auto source_asset=session->Project().character_runtime_sha256;
 const auto identity=session->Project().character_identity_sha256;
 const auto material=session->Project().character_material_sha256;
 using Hue=CharacterIrisPalette::Hue;
 if(session->ConfigureOriginalIrisPalette(CharacterIrisPalette{Hue::Teal,1.F},e)||
    session->ConfigureOriginalIrisPalette(CharacterIrisPalette{Hue::OriginalTeal,1.1F},e))return 3;
 for(auto hue:{Hue::OriginalTeal,Hue::OriginalViolet,Hue::OriginalAmber}){
    auto requested=CharacterIrisPalette{hue,1.F};
    auto next=session->ConfigureOriginalIrisPalette(requested,e);
    if(!next||Palette(next->Project())!=requested||next->Project().character_runtime_sha256!=source_asset||
       next->Project().character_identity_sha256!=identity||next->Project().character_material_sha256!=material){std::cerr<<e;return 4;}
    auto cold=NativeEditSession::Open(argv[1],e);
    if(!cold||Palette(cold->Project())!=requested)return 5;
    session=std::move(next);
 }
 auto hair=session->ConfigureCharacterHairModule("pixie",e);
 if(!hair||Palette(hair->Project())!=CharacterIrisPalette{Hue::OriginalAmber,1.F}||
    hair->Project().character_runtime_sha256==source_asset){std::cerr<<e;return 6;}
 auto result=hair->CookOriginalCharacter(e);
 if(!result){std::cerr<<e;return 7;}
 auto cooked=NativeEditSession::Open(result->string().c_str(),e);
 if(!cooked||Palette(cooked->Project())!=CharacterIrisPalette{Hue::OriginalAmber,1.F}||!cooked->Project().character_binds_player)return 8;
 auto clear=hair->ConfigureOriginalIrisPalette(std::nullopt,e);
 if(!clear||Palette(clear->Project()))return 9;
 auto cold=NativeEditSession::Open(argv[1],e);if(!cold||Palette(cold->Project()))return 10;
 // Two actor-local palettes from one exact GLB, no cross-actor contamination.
 auto doc=nlohmann::ordered_json::parse(std::ifstream(argv[1]));auto peer=doc["character"];
 doc.erase("editor_character_cook_template");doc.erase("editor_hair_modules");
 doc["character"]["original_iris_palette"]={{"hue","teal"},{"weight",1}};
 peer["position_meters"]={3.65,0.,0.};peer["original_iris_palette"]={{"hue","violet"},{"weight",1}};
 doc["additional_actors"]=nlohmann::ordered_json::array({{{"id","peer"},{"character",peer}}});
 auto dual=fs::path(argv[1]).parent_path()/"iris-dual.project.json";std::ofstream f(dual);f<<doc.dump(2)<<'\n';f.close();
 auto two=LoadNativeProject(dual.string().c_str(),e);if(!two||two->additional_actors.size()!=1||Palette(*two)!=CharacterIrisPalette{Hue::OriginalTeal,1.F}){std::cerr<<e;return 11;}
 const auto& b=*two->additional_actors[0].binding.character;
 auto m=std::ranges::find(b.materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
 if(m==b.materials.end()||m->texture_palette!=CharacterIrisPalette{Hue::OriginalViolet,1.F}||
    two->character_runtime_sha256!=two->additional_actors[0].binding.character_runtime_sha256)return 12;
 std::cout<<"Original iris palette: teal/violet/amber saved cold; same geometry; hair change and physical cook retain color; two actors isolated; reset and invalid guards passed.\n"<<result->string()<<"\n";
 return 0;
}
