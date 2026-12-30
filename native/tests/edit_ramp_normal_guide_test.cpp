#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <limits>

namespace fs=std::filesystem;
using Guide=NativeEditSession::RampNormalGuideSetting;
using Preflight=NativeEditSession::DescriptorPreflight;

int main(int argc,char** argv)
{
    if(argc!=2)return 1;
    const auto path=fs::path(argv[1]),dir=path.parent_path();
    const auto descriptor=[&]{return nlohmann::json::parse(ReadNativeSourceFile(path));};
    const auto profile_path=[&]{return dir/fs::path(descriptor().at("character").at("material_profile").at("path").get<std::string>());};
    const auto profile=[&]{return nlohmann::json::parse(ReadNativeSourceFile(profile_path()));};
    const auto revision_count=[&]{
        std::size_t n=0;for(const auto& e:fs::directory_iterator(dir))n+=e.path().filename().string().starts_with("ramp-normal-guide-");return n;
    };
    const auto start_desc=descriptor(),start_json=profile();
    const auto start_profile=profile_path();
    const auto start_bytes=ReadNativeSourceFile(start_profile),start_descriptor=ReadNativeSourceFile(path);
    const auto recipe=dir/"navigation.recipe.json";
    const auto recipe_bytes=ReadNativeSourceFile(recipe);
    const auto glb=ReadNativeSourceFile(dir/"actor.vrm");
    const auto untouched=[&]{return ReadNativeSourceFile(path)==start_descriptor&&ReadNativeSourceFile(start_profile)==start_bytes&&
        ReadNativeSourceFile(recipe)==recipe_bytes&&revision_count()==0;};
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    if(!edit||!edit->Project().character||!untouched()){std::cerr<<error<<'\n';return 2;}
    const auto& original=edit->Project();
    const std::string tops="F00_001_01_Tops_01_CLOTH",skirt="F00_001_01_Bottoms_01_CLOTH",face="F00_000_00_Face_00_SKIN",
        eye="F00_000_00_EyeWhite_00_EYE",line="F00_000_00_FaceBrow_00_FACE";
    const auto slots=edit->CharacterRampNormalGuideSlots(),nodes=edit->CharacterRampNormalGuideNodes();
    if(std::ranges::find(slots,tops)==slots.end()||std::ranges::find(slots,skirt)==slots.end()||
        std::ranges::find(slots,face)!=slots.end()||std::ranges::find(slots,eye)!=slots.end()||
        std::ranges::find(slots,line)!=slots.end()||std::ranges::count(nodes,"J_Bip_C_Chest")!=1||edit->CurrentCharacterRampNormalGuide(tops))return 3;
    unsigned prepared=0;
    const Preflight prepare=[&](const NativeProject& c,std::string& why){
        if(!c.character||c.character_runtime_sha256!=original.character_runtime_sha256||
            c.scene_runtime_sha256!=original.scene_runtime_sha256||c.character_motion_sha256!=original.character_motion_sha256)
        {why="unexpected source change";return false;}
        ++prepared;return true;
    };
    const Guide a{{.12F,-.44F,.85F},.65F,"J_Bip_C_Chest"};
    const Guide b{{0.F,1.F,0.F},.3F,{}};
    const auto refuse=[&](std::string_view slot,std::optional<Guide> setting,const Preflight& pf){
        const auto old=prepared;
        const auto next=edit->ConfigureCharacterRampNormalGuide(slot,setting,error,pf);
        return !next&&!error.empty()&&untouched()&&prepared==old;
    };
    auto bad=a;bad.direction={0,0,0};if(!refuse(tops,bad,prepare))return 4;
    bad=a;bad.direction[0]=1.1F;if(!refuse(tops,bad,prepare))return 5;
    bad=a;bad.strength=1.01F;if(!refuse(tops,bad,prepare))return 6;
    bad=a;bad.strength=std::numeric_limits<float>::quiet_NaN();if(!refuse(tops,bad,prepare))return 7;
    bad=a;bad.node="Missing rig node";if(!refuse(tops,bad,prepare))return 8;
    if(!refuse("missing",a,prepare)||!refuse(face,a,prepare)||!refuse(eye,a,prepare)||!refuse(line,a,prepare)||
        !refuse(tops,std::nullopt,prepare)||!refuse(tops,a,{}))return 9;
    bool rejection_called=false;
    const auto rejected=edit->ConfigureCharacterRampNormalGuide(tops,a,error,[&](const NativeProject& c,std::string& why){
        rejection_called=c.character&&std::ranges::any_of(c.character->materials,[&](const auto& m){return m.name==tops&&m.ramp_normal_guide.has_value();});
        why="guide viewport preflight refused";return false;
    });
    if(rejected||!rejection_called||error!="guide viewport preflight refused"||!untouched())return 10;
    const auto first=edit->ConfigureCharacterRampNormalGuide(tops,a,error,prepare);
    auto cold=NativeEditSession::Open(argv[1],error);
    if(!first||!cold||prepared!=1||revision_count()!=1||cold->CurrentCharacterRampNormalGuide(tops)!=a||cold->CurrentCharacterRampNormalGuide(skirt))return 11;
    const auto first_bytes=ReadNativeSourceFile(path);
    const auto first_profile=profile_path();
    const auto first_profile_bytes=ReadNativeSourceFile(first_profile);
    const auto first_hash=cold->Project().character_material_sha256;
    const auto first_json=profile();
    auto content=first_json;content.at("materials").at(tops).erase("ramp_normal_guide");
    auto desc=descriptor();desc.at("character").at("material_profile")=start_desc.at("character").at("material_profile");
    if(content!=start_json||desc!=start_desc||ReadNativeSourceFile(start_profile)!=start_bytes||
        ReadNativeSourceFile(recipe)!=recipe_bytes||ReadNativeSourceFile(dir/"actor.vrm")!=glb)return 12;
    // No-op and stale-source requests must not publish a second revision.
    if(cold->ConfigureCharacterRampNormalGuide(tops,a,error,prepare)||edit->ConfigureCharacterRampNormalGuide(skirt,b,error,prepare)||
        ReadNativeSourceFile(path)!=first_bytes||revision_count()!=1||prepared!=1)return 13;
    const auto both=cold->ConfigureCharacterRampNormalGuide(skirt,b,error,prepare);
    auto both_cold=NativeEditSession::Open(argv[1],error);
    if(!both||!both_cold||both_cold->CurrentCharacterRampNormalGuide(tops)!=a||both_cold->CurrentCharacterRampNormalGuide(skirt)!=b||revision_count()!=2)return 14;
    const auto drained=both_cold->ConfigureCharacterRampNormalGuide(skirt,std::nullopt,error,prepare);
    auto drained_cold=NativeEditSession::Open(argv[1],error);
    if(!drained||!drained_cold||drained_cold->Project().character_material_sha256!=first_hash||revision_count()!=2||
        drained_cold->CurrentCharacterRampNormalGuide(skirt)||drained_cold->CurrentCharacterRampNormalGuide(tops)!=a)return 15;
    auto tuned=a;tuned.strength=.25F;
    const auto strength=drained_cold->ConfigureCharacterRampNormalGuide(tops,tuned,error,prepare);
    auto strength_cold=NativeEditSession::Open(argv[1],error);
    if(!strength||!strength_cold||strength_cold->CurrentCharacterRampNormalGuide(tops)!=tuned||revision_count()!=3)return 16;
    auto expected=first_json;expected.at("materials").at(tops).at("ramp_normal_guide")["strength"]=tuned.strength;
    if(profile()!=expected)return 17;
    tuned.strength=0.F;
    const auto cleared=strength_cold->ConfigureCharacterRampNormalGuide(tops,tuned,error,prepare);
    const auto cleared_cold=NativeEditSession::Open(argv[1],error);
    if(!cleared||!cleared_cold||cleared_cold->CurrentCharacterRampNormalGuide(tops)||profile()!=start_json||
        revision_count()!=4||prepared!=5||ReadNativeSourceFile(start_profile)!=start_bytes||
        ReadNativeSourceFile(first_profile)!=first_profile_bytes||
        ReadNativeSourceFile(recipe)!=recipe_bytes||ReadNativeSourceFile(dir/"actor.vrm")!=glb)return 18;
    const auto baseline_hash=cleared_cold->Project().character_material_sha256;
    const auto replay=cleared_cold->ConfigureCharacterRampNormalGuide(tops,a,error,prepare);
    auto replay_cold=NativeEditSession::Open(argv[1],error);
    if(!replay||!replay_cold||replay_cold->Project().character_material_sha256!=first_hash)return 19;
    const auto reset=replay_cold->ConfigureCharacterRampNormalGuide(tops,std::nullopt,error,prepare);
    const auto reset_cold=NativeEditSession::Open(argv[1],error);
    if(!reset||!reset_cold||reset_cold->Project().character_material_sha256!=baseline_hash||revision_count()!=4||prepared!=7)return 20;
    std::cout<<"Ramp guide signed slot and rig-name authoring: invalid/protected/missing preflight, rejection rollback, stale/no-op rejection, two-slot compose, strength-only change, zero reset and exact cold replay verified.\n";
}
