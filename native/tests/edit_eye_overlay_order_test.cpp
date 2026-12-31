#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using Json=nlohmann::json;
int main(int argc,char** argv)try
{
    if(argc!=2&&argc!=3)return 1;
    unsigned checks=0;
    const auto check=[&](bool ok,const char* why){if(!ok)throw std::runtime_error(why);++checks;};
    const fs::path path=argv[1],dir=path.parent_path();
    const auto doc=[&]{return Json::parse(ReadNativeSourceFile(path));};
    const auto profile_path=[&]{return dir/doc().at("character").at("material_profile").at("path").get<std::string>();};
    const auto revision_count=[&]{std::size_t n=0;for(const auto& e:fs::directory_iterator(dir))n+=e.path().filename().string().starts_with("eye-overlay-order-");return n;};
    const auto old_doc=doc();const auto old_profile=profile_path();
    const auto old_bytes=ReadNativeSourceFile(old_profile);const auto old_json=Json::parse(old_bytes);
    const auto initial=ReadNativeSourceFile(path);
    const auto glb=ReadNativeSourceFile(dir/"overlay-fixture.glb"),recipe=ReadNativeSourceFile(dir/"navigation.recipe.json");
    const auto unchanged=[&]{return ReadNativeSourceFile(path)==initial&&ReadNativeSourceFile(old_profile)==old_bytes&&
        ReadNativeSourceFile(dir/"overlay-fixture.glb")==glb&&ReadNativeSourceFile(dir/"navigation.recipe.json")==recipe&&revision_count()==0;};
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    check(edit&&unchanged(),"open unchanged");
    const auto rows=edit->CharacterEyeOverlayRows();
    check(rows.size()==5&&std::ranges::count_if(rows,[](const auto& r){return r.owner.has_value();})==3,"actual slot eligibility");
    const auto original=edit->CurrentCharacterEyeOverlayDraft();
    check(original.ranked.empty(),"v1 initial");
    auto draft=original;
    draft.ranked={{"Overlay.Red",{"Eye.L",0}},{"Overlay.Green",{"Eye.L",1}}};
    check(edit->ValidateCharacterEyeOverlayDraft(draft,error)&&unchanged(),"read-only draft valid");
    unsigned prepared=0;
    const NativeEditSession::DescriptorPreflight preflight=[&](const NativeProject& candidate,std::string& why){
        if(!candidate.character||candidate.character_runtime_sha256!=original.asset_sha256||
            candidate.scene_runtime_sha256!=edit->Project().scene_runtime_sha256){why="unexpected dependency change";return false;}
        ++prepared;return true;
    };
    if(argc==3&&std::string_view(argv[2])=="--positive-first")
    {
        auto positive=edit->ConfigureCharacterEyeOverlayDraft(draft,error,preflight);
        check(positive.has_value()&&prepared==1&&revision_count()==1,"positive sealed publication before drift negatives");
        auto reopened=NativeEditSession::Open(argv[1],error);
        check(reopened&&reopened->CurrentCharacterEyeOverlayDraft().ranked==draft.ranked&&
            reopened->ValidateCharacterEyeOverlayDraft(reopened->CurrentCharacterEyeOverlayDraft(),error)&&
            ReadNativeSourceFile(old_profile)==old_bytes&&ReadNativeSourceFile(dir/"overlay-fixture.glb")==glb,
            "positive cold reopen seal and original bytes");
        std::cout<<"Actual localized fixture positive seal, renderer preflight callback and cold reopen PASS.\n";
        return 0;
    }
    if(argc==3)
    {
        check(std::string_view(argv[2])=="--legacy-note","known migration negative");
        check(!edit->ConfigureCharacterEyeOverlayDraft(draft,error,preflight)&&!error.empty()&&prepared==0&&unchanged(),
            "legacy unknown field must not be silently dropped or migrated");
        std::cout<<"Actual legacy metadata migration refusal PASS, original profile unchanged.\n";return 0;
    }
    const auto reject=[&](auto change,const char* why){
        auto bad=draft;change(bad);
        check(!edit->ConfigureCharacterEyeOverlayDraft(bad,error,preflight)&&!error.empty()&&prepared==0&&unchanged(),why);
    };
    reject([](auto& d){d.profile_sha256="wrong";},"stale profile");
    reject([](auto& d){d.asset_sha256="wrong";},"stale asset");
    reject([](auto& d){d.ranked.pop_back();},"singleton");
    reject([](auto& d){d.ranked[1].second.rank=0;},"duplicate rank");
    reject([](auto& d){d.ranked[1].second.rank=16;},"rank range");
    reject([](auto& d){d.ranked[1].second.group=" bad";},"bad group");
    reject([](auto& d){d.ranked[1].first="Overlay.Base";},"opaque ineligible");
    reject([](auto& d){d.ranked[1].first="missing";},"unknown slot");
    reject([](auto& d){d.ranked[1].first=d.ranked[0].first;},"duplicate slot");
    check(!edit->ConfigureCharacterEyeOverlayDraft(draft,error,{})&&unchanged(),"preflight required");
    check(!edit->ConfigureCharacterEyeOverlayDraft(original,error,preflight)&&unchanged(),"v1 no-op");
    bool attempted=false;
    check(!edit->ConfigureCharacterEyeOverlayDraft(draft,error,[&](const NativeProject&,std::string& why){
        attempted=true;why="simulated viewport refusal";return false;})&&attempted&&error=="simulated viewport refusal"&&unchanged(),"rollback on callback refusal");
    // Deterministic callback-induced dependency drift occurs after candidate
    // loader validation but before final descriptor publication.
    const auto write=[&](const fs::path& file,std::string_view bytes){
        std::ofstream out(file,std::ios::binary|std::ios::trunc);
        out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));out.close();
        if(!out)throw std::runtime_error("fixture drift write failed");
    };
    fs::path tampered;
    auto rejected=edit->ConfigureCharacterEyeOverlayDraft(draft,error,[&](const NativeProject&,std::string&){
        for(const auto& e:fs::directory_iterator(dir))
            if(e.path().filename().string().starts_with("eye-overlay-order-")&&fs::is_regular_file(e.path()))
                tampered=e.path();
        if(tampered.empty())throw std::runtime_error("fixture candidate not staged");
        write(tampered,"externally changed candidate");return true;
    });
    check(!rejected&&!error.empty()&&ReadNativeSourceFile(path)==initial&&
        ReadNativeSourceFile(old_profile)==old_bytes&&revision_count()==1&&
        ReadNativeSourceFile(tampered)=="externally changed candidate","generated profile drift rejected; unrelated changed file not deleted");
    fs::remove(tampered); // controlled isolated test fixture, not production rollback
    check(unchanged(),"fixture restored after deliberate drift");
    rejected=edit->ConfigureCharacterEyeOverlayDraft(draft,error,[&](const NativeProject&,std::string&){
        write(dir/"overlay-fixture.glb",glb+"drift");return true;
    });
    check(!rejected&&!error.empty()&&ReadNativeSourceFile(path)==initial&&
        ReadNativeSourceFile(old_profile)==old_bytes&&revision_count()==0&&
        ReadNativeSourceFile(dir/"overlay-fixture.glb")==glb+"drift","payload drift rejected; no source overwrite");
    write(dir/"overlay-fixture.glb",glb);
    check(unchanged(),"exact fixture payload restored after deliberate drift");
    const auto first=edit->ConfigureCharacterEyeOverlayDraft(draft,error,preflight);
    auto cold=NativeEditSession::Open(argv[1],error);
    check(first&&cold&&prepared==1&&revision_count()==1,"v2 revision and cold reopen");
    const auto first_profile=profile_path();const auto first_bytes=ReadNativeSourceFile(first_profile),first_descriptor=ReadNativeSourceFile(path);
    auto contents=Json::parse(first_bytes);
    check(contents.at("version")==2&&contents.at("asset_sha256")==original.asset_sha256,"exact v2 asset");
    auto expected=old_json;
    expected["version"]=2;expected["asset_sha256"]=original.asset_sha256;
    expected["materials"]["Overlay.Red"]["eye_overlay_stack"]={{"group","Eye.L"},{"rank",0}};
    expected["materials"]["Overlay.Green"]["eye_overlay_stack"]={{"group","Eye.L"},{"rank",1}};
    auto descriptor=doc();descriptor["character"]["material_profile"]=old_doc["character"]["material_profile"];
    check(contents==expected&&descriptor==old_doc&&ReadNativeSourceFile(old_profile)==old_bytes,"only intended profile fields and descriptor link");
    auto changed=cold->CurrentCharacterEyeOverlayDraft();
    check(changed.ranked==draft.ranked,"cold exact ranks");
    check(!cold->ConfigureCharacterEyeOverlayDraft(changed,error,preflight)&&
        !edit->ConfigureCharacterEyeOverlayDraft(draft,error,preflight)&&prepared==1&&ReadNativeSourceFile(path)==first_descriptor&&revision_count()==1,"no-op and stale open rejection");
    std::swap(changed.ranked[0].second.rank,changed.ranked[1].second.rank);
    check(cold->ConfigureCharacterEyeOverlayDraft(changed,error,preflight).has_value(),"atomically swap ranks");
    cold=NativeEditSession::Open(argv[1],error);
    check(cold&&cold->CurrentCharacterEyeOverlayDraft().ranked==changed.ranked&&revision_count()==2,"cold swapped ranks");
    auto ordinary=cold->CurrentCharacterEyeOverlayDraft();ordinary.ranked.clear();
    check(cold->ConfigureCharacterEyeOverlayDraft(ordinary,error,preflight).has_value(),"explicit clear to v1");
    cold=NativeEditSession::Open(argv[1],error);
    check(cold&&cold->CurrentCharacterEyeOverlayDraft().ranked.empty()&&Json::parse(ReadNativeSourceFile(profile_path()))==old_json,"cold ordinary semantics");
    auto cleared_descriptor=doc();cleared_descriptor["character"]["material_profile"]=old_doc["character"]["material_profile"];
    check(cold&&ReadNativeSourceFile(old_profile)==old_bytes&&ReadNativeSourceFile(first_profile)==first_bytes&&
        ReadNativeSourceFile(dir/"overlay-fixture.glb")==glb&&ReadNativeSourceFile(dir/"navigation.recipe.json")==recipe&&cleared_descriptor==old_doc,
        "original immutable profiles and dependencies retained after clear");
    std::cout<<"Editor eye overlay transaction "<<checks<<" checks PASS (CPU callback, no SDL or GPU claim).\n";
    return 0;
}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
