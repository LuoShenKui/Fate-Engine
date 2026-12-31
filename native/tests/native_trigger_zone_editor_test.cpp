#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <limits>

namespace
{
namespace fs=std::filesystem;
using nlohmann::json;
void Require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void Write(const fs::path& path,const std::string& bytes)
{std::ofstream f(path,std::ios::binary|std::ios::trunc);f<<bytes;f.close();Require(bool(f),"fixture write");}
}

int main(int argc,char** argv)
{
    try
    {
        if(argc==3&&std::string_view(argv[2])=="--audio")
        {
            std::string error;auto edit=NativeEditSession::Open(argv[1],error);
            const fs::path project=argv[1],dir=project.parent_path(),recipe=dir/"navigation.recipe.json",lock=dir/"navigation.brick.lock.json";
            const auto old_project=ReadNativeSourceFile(project),old_recipe=ReadNativeSourceFile(recipe),old_lock=ReadNativeSourceFile(lock);
            const auto manifest=dir/"door-click.asset.json",wav=dir/"door-click.wav";
            const auto manifest_bytes=ReadNativeSourceFile(manifest),wav_bytes=ReadNativeSourceFile(wav);
            const auto intact=[&]{return ReadNativeSourceFile(project)==old_project&&ReadNativeSourceFile(lock)==old_lock&&
                ReadNativeSourceFile(manifest)==manifest_bytes&&ReadNativeSourceFile(wav)==wav_bytes;};
            Require(edit&&edit->Project().bricks.size()==1&&edit->SelectStep(0),"legacy anonymous door");
            Require(!edit->SetSelectedDoorAudio("door-click.asset.json",error)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==old_recipe&&intact(),"anonymous bind no write");
            Require(edit->SetSelectedDoorInstanceId("primary_door",error)&&edit->Save(error),"save stable identity");
            const auto baseline=ReadNativeSourceFile(recipe);
            auto legacy=json::parse(baseline);legacy["steps"][0]["slot_bindings"]={{"legacy.other","uninterpreted"}};
            Write(recipe,legacy.dump());
            const auto legacy_bytes=ReadNativeSourceFile(recipe);
            auto legacy_open=NativeEditSession::Open(argv[1],error);
            Require(legacy_open&&legacy_open->SelectStep(0)&&!legacy_open->SetSelectedDoorAudio("door-click.asset.json",error)&&
                !legacy_open->IsDirty()&&ReadNativeSourceFile(recipe)==legacy_bytes&&intact(),"other legacy slot preserved, bind rejected");
            Write(recipe,baseline);
            for(const auto& invalid:std::array<std::string,6>{"","../door-click.asset.json","./door-click.asset.json","missing.asset.json","door-click.wav","/door-click.asset.json"})
                Require(!edit->SetSelectedDoorAudio(invalid,error)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==baseline&&intact(),"invalid bind no-write");
            Require(edit->SetSelectedDoorAudio("door-click.asset.json",error)&&edit->IsDirty()&&ReadNativeSourceFile(recipe)==baseline&&intact(),"audio draft only");
            const auto bound=edit->SelectedDoorAudioBinding();
            Require(bound&&bound->manifest=="door-click.asset.json"&&bound->sha256.size()==64&&
                edit->Project().bricks[0].door_audio&&edit->CreatePlayProject().bricks[0].door_audio,"exact bound/Play snapshot");
            Require(!edit->SetSelectedDoorAudio("door-click.asset.json",error)&&edit->SelectedDoorAudioBinding()==bound,"unchanged binding rejected");
            Require(edit->Undo()&&!edit->IsDirty()&&!edit->SelectedDoorAudioBinding()&&!edit->Project().bricks[0].door_audio&&
                edit->Redo()&&edit->SelectedDoorAudioBinding()==bound,"exact undo/redo");
            Write(manifest,manifest_bytes+" ");
            Require(!edit->Save(error)&&edit->IsDirty()&&ReadNativeSourceFile(recipe)==baseline,"drifted manifest no write");
            Write(manifest,manifest_bytes);
            Write(wav,wav_bytes+" ");
            Require(!edit->Save(error)&&edit->IsDirty()&&ReadNativeSourceFile(recipe)==baseline,"drifted WAV no write");
            Write(wav,wav_bytes);
            for(const auto& item:std::array{manifest,wav})
            {
                const auto before=ReadNativeSourceFile(item);auto changed=before;changed.back()^=1;
                bool injected=false;
                Require(!edit->Save(error,[&]{injected=true;Write(item,changed);})&&injected&&edit->IsDirty()&&
                    ReadNativeSourceFile(recipe)==baseline&&ReadNativeSourceFile(item)==changed,
                    "same-size consumed audio drift before rename must refuse unchanged Recipe");
                Write(item,before);
            }
            Require(edit->Save(error)&&!edit->IsDirty()&&intact(),"save admitted binding");
            auto expected=json::parse(baseline);
            expected["steps"][0]["slot_bindings"]["audio.open_close"]={{"version",1},{"asset_manifest",bound->manifest},{"sha256",bound->sha256}};
            Require(json::parse(ReadNativeSourceFile(recipe))==expected,"only audio slot changed");
            auto cold=NativeEditSession::Open(argv[1],error);
            Require(cold&&cold->SelectStep(0)&&cold->SelectedDoorAudioBinding()==bound&&cold->Project().bricks[0].door_audio,"cold exact bound");
            const auto saved=ReadNativeSourceFile(recipe);
            Require(cold->SetSelectedDoorAudio(std::nullopt,error)&&cold->IsDirty()&&!cold->SelectedDoorAudioBinding()&&
                !cold->Project().bricks[0].door_audio&&ReadNativeSourceFile(recipe)==saved,"clear draft");
            Require(cold->Undo()&&!cold->IsDirty()&&cold->SelectedDoorAudioBinding()==bound&&cold->Redo()&&!cold->SelectedDoorAudioBinding(),"clear history");
            Require(cold->Save(error)&&json::parse(ReadNativeSourceFile(recipe))==json::parse(baseline)&&intact(),"clear preserves legacy");
            auto cleared=NativeEditSession::Open(argv[1],error);
            Require(cleared&&cleared->SelectStep(0)&&!cleared->SelectedDoorAudioBinding()&&!cleared->Project().bricks[0].door_audio,"cold fallback");
            std::cout<<"Door audio bind/clear exact signed validation, no-write negatives, undo/redo, stale manifest/WAV refusal, cold fallback PASS\n";
            return 0;
        }
        if(argc==3&&std::string_view(argv[2])=="--actions")
        {
            std::string error;auto edit=NativeEditSession::Open(argv[1],error);
            Require(edit&&edit->Project().bricks.size()==2&&edit->Project().bricks[0].door_instance_id.empty()&&
                edit->Project().bricks[1].door_instance_id.empty(),"opening does not assign anonymous IDs");
            auto installed=edit->InstallTriggerZoneBrick(error);Require(bool(installed),"install TriggerZone");
            edit=std::move(installed);
            const fs::path recipe=fs::path(argv[1]).parent_path()/"navigation.recipe.json";
            const auto anonymous=ReadNativeSourceFile(recipe);
            Require(edit->SelectStep(1),"select anonymous side Door");
            for(const auto& bad:std::array<std::string,4>{"","Bad_ID","bad id",std::string(65,'x')})
                Require(!edit->SetSelectedDoorInstanceId(bad,error)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==anonymous,"invalid ID no write");
            Require(edit->SetSelectedDoorInstanceId("temporary_door",error)&&edit->IsDirty()&&ReadNativeSourceFile(recipe)==anonymous,"ID draft only");
            Require(edit->Undo()&&!edit->IsDirty()&&edit->Project().bricks[1].door_instance_id.empty(),"undo to anonymous");
            Require(edit->Redo()&&edit->Project().bricks[1].door_instance_id=="temporary_door","redo identity");
            Require(edit->SetSelectedDoorInstanceId("side_door",error),"unreferenced rename");
            Require(edit->SelectStep(0)&&!edit->SetSelectedDoorInstanceId("side_door",error)&&edit->Project().bricks[0].door_instance_id.empty(),"duplicate Door ID");
            Require(edit->Save(error)&&!edit->IsDirty(),"save explicit Door ID");
            const auto prior=ReadNativeSourceFile(recipe);
            auto expected=json::parse(anonymous);expected["steps"][1]["instance_id"]="side_door";
            Require(json::parse(prior)==expected,"only explicit Door ID changed");
            auto id_cold=NativeEditSession::Open(argv[1],error);
            Require(id_cold&&id_cold->Project().bricks[0].door_instance_id.empty()&&
                id_cold->Project().bricks[1].door_instance_id=="side_door","cold explicit identity; primary remains anonymous");
            NativeTriggerZone zone{"zone_ui",{.5F,1.F,.45F},true};
            const std::array<float,3> center{5.25F,.5F,1.35F};
            Require(edit->AddTriggerZone(zone,center,error)&&edit->Save(error),"save unbound zone");
            const auto unbound=ReadNativeSourceFile(recipe);
            Require(edit->SelectStep(1)&&!edit->SetSelectedDoorInstanceId("zone_ui",error)&&!edit->IsDirty()&&
                ReadNativeSourceFile(recipe)==unbound&&edit->SelectStep(2),"duplicate trigger ID rejected");
            zone.enter_door="missing";
            Require(!edit->ConfigureSelectedTriggerZone(zone,center,error)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==unbound,"missing target no write");
            zone.enter_door="side_door";zone.leave_door="side_door";
            Require(edit->ConfigureSelectedTriggerZone(zone,center,error)&&edit->IsDirty()&&ReadNativeSourceFile(recipe)==unbound,"link-only draft");
            Require(edit->Undo()&&!edit->IsDirty()&&edit->Project().bricks[2].trigger_zone->enter_door.empty(),"link-only undo");
            Require(edit->Redo()&&edit->IsDirty()&&edit->Project().bricks[2].trigger_zone->leave_door=="side_door","link-only redo");
            Require(edit->Save(error)&&!edit->IsDirty(),"atomic link save");
            const auto saved=ReadNativeSourceFile(recipe);
            Require(edit->SelectStep(1)&&!edit->SetSelectedDoorInstanceId("break_reference",error)&&
                !edit->IsDirty()&&ReadNativeSourceFile(recipe)==saved,"referenced Door rename rejected without writes");
            auto valid=json::parse(saved);
            Require(valid.at("steps").at(0)==json::parse(prior).at("steps").at(0)&&
                valid.at("steps").at(1)==json::parse(prior).at("steps").at(1),"door templates unchanged");
            Require(valid.at("params").at("event_links").size()==2,"existing Recipe event_links serialization");
            auto cold=NativeEditSession::Open(argv[1],error);
            Require(cold&&cold->Project().bricks[2].trigger_zone->enter_door=="side_door"&&
                cold->Project().bricks[2].trigger_zone->leave_door=="side_door","cold bindings");
            for(int bad=0;bad<5;++bad)
            {
                auto fixture=valid;
                auto& links=fixture["params"]["event_links"];
                if(bad==0)links.push_back(links.at(0));
                if(bad==1)links[0]["action"]="Unlock";
                if(bad==2)links[0]["to"]="missing";
                if(bad==3)links[0]["from"]="side_door";
                if(bad==4)fixture["steps"][0]["instance_id"]="side_door";
                Write(recipe,fixture.dump());
                Require(!NativeEditSession::Open(argv[1],error),"invalid action graph accepted");
            }
            Write(recipe,saved);
            Require(bool(NativeEditSession::Open(argv[1],error)),"restored valid graph");
            std::cout<<"Explicit Door ID draft/rename/Undo/Redo with no-write duplicate and referenced rejection, stable Door binding, link-only Apply/Undo/Redo, signed Save and cold reopen, five invalid graph rejections PASS\n";
            return 0;
        }
        Require(argc==2,"project required");
        std::string error;
        auto edit=NativeEditSession::Open(argv[1],error);
        Require(edit&&edit->Project().bricks.size()==1,"legacy door-only Project opens");
        const fs::path project=argv[1],recipe=project.parent_path()/"navigation.recipe.json",lock=project.parent_path()/"navigation.brick.lock.json";
        const auto old_project=ReadNativeSourceFile(project),old_recipe=ReadNativeSourceFile(recipe),old_lock=ReadNativeSourceFile(lock);
        const auto unchanged=[&]{return ReadNativeSourceFile(project)==old_project&&ReadNativeSourceFile(recipe)==old_recipe&&ReadNativeSourceFile(lock)==old_lock;};
        const auto directory_count=[&]{return std::distance(fs::directory_iterator(project.parent_path()),fs::directory_iterator{});};
        const auto original_count=directory_count();
        NativeTriggerZone a{"zone_a",{.4F,1.F,.35F},true},b{"zone_b",{.5F,.8F,.45F},false};
        const std::array<float,3> center{5.25F,.5F,.95F};
        Require(!edit->AddTriggerZone(a,center,error)&&!edit->IsDirty()&&unchanged(),"unlocked package accepted");
        Require(edit->SelectStep(0)&&edit->MoveSelected({4.F,0.F,2.4F}),"dirty door draft");
        Require(!edit->InstallTriggerZoneBrick(error)&&unchanged()&&edit->IsDirty()&&edit->Undo(),"dirty install accepted");
        auto occupied=lock;occupied+=".fate-write";Require(fs::create_directory(occupied),"lock fixture");
        Require(!edit->InstallTriggerZoneBrick(error)&&unchanged()&&fs::exists(occupied),"occupied slot altered");
        fs::remove(occupied);
        Write(lock,"{\"version\":1,\"packages\":[{}]}");
        Require(!edit->InstallTriggerZoneBrick(error)&&ReadNativeSourceFile(project)==old_project&&ReadNativeSourceFile(recipe)==old_recipe,"malformed lock accepted");
        Write(lock,old_lock);
        Require(directory_count()==original_count&&unchanged(),"rejected install left files");
        // Reject viewport/preflight; only owned staging files may be cleaned.
        Require(!edit->InstallTriggerZoneBrick(error,[](const NativeProject&,std::string& e){e="reject preflight";return false;})&&
            directory_count()==original_count&&unchanged(),"failed package preflight leaked");
        auto installed=edit->InstallTriggerZoneBrick(error);
        Require(installed&&ReadNativeSourceFile(lock)==old_lock&&ReadNativeSourceFile(recipe)==old_recipe&&
            ReadNativeSourceFile(project)!=old_project&&!installed->IsDirty(),"package install");
        edit=std::move(installed);
        const auto revised_project=ReadNativeSourceFile(project);
        Require(!edit->InstallTriggerZoneBrick(error)&&ReadNativeSourceFile(project)==revised_project,"duplicate package install");
        Require(edit->AddTriggerZone(a,center,error)&&edit->IsDirty()&&edit->Project().bricks.size()==2&&
            ReadNativeSourceFile(recipe)==old_recipe,"add draft");
        Require(!edit->AddTriggerZone(a,center,error)&&edit->Project().bricks.size()==2,"duplicate ID accepted");
        auto bad=a;bad.instance_id="bad";bad.half_extents[0]=0.F;
        Require(!edit->AddTriggerZone(bad,center,error)&&ReadNativeSourceFile(recipe)==old_recipe,"invalid bounds accepted");
        Require(edit->Undo()&&!edit->IsDirty()&&edit->Project().bricks.size()==1&&edit->Redo()&&edit->Project().bricks.size()==2,"add history");
        a.instance_id="renamed_zone";a.half_extents={.6F,.7F,.8F};a.enabled=false;
        auto moved=center;moved[2]+=.2F;
        Require(edit->ConfigureSelectedTriggerZone(a,moved,error)&&edit->Project().bricks[1].position==moved&&
            !edit->Project().bricks[1].trigger_zone->enabled,"configure draft");
        Require(edit->Undo()&&edit->Project().bricks[1].trigger_zone->instance_id=="zone_a"&&edit->Redo(),"configure history");
        Require(edit->AddTriggerZone(b,center,error)&&edit->SelectStep(1),"second zone");
        bad=b;Require(!edit->ConfigureSelectedTriggerZone(bad,center,error),"duplicate rename accepted");
        Require(edit->RemoveSelectedTriggerZone(error)&&edit->Project().bricks.size()==2&&
            edit->Project().bricks[1].trigger_zone->instance_id=="zone_b"&&edit->Undo()&&edit->Redo()&&edit->Undo(),"remove middle history");
        // Tampered selected manifest must reject Save even after valid draft Apply.
        const auto desc=json::parse(revised_project);
        const auto revised_lock=project.parent_path()/desc.at("brick_lockfile").get<std::string>();
        const auto new_lock=json::parse(ReadNativeSourceFile(revised_lock));
        const auto uri=new_lock.at("packages").back().at("source").at("uri").get<std::string>();
        const auto manifest=revised_lock.parent_path()/uri.substr(7)/"manifest.json";
        const auto manifest_bytes=ReadNativeSourceFile(manifest);
        Write(manifest,manifest_bytes+" ");
        Require(!edit->Save(error)&&ReadNativeSourceFile(recipe)==old_recipe&&edit->IsDirty(),"tampered manifest saved");
        Write(manifest,manifest_bytes);
        Require(edit->Save(error)&&!edit->IsDirty(),"save validated trigger edits");
        const auto cold=NativeEditSession::Open(argv[1],error);
        Require(cold&&cold->Project().bricks.size()==3&&cold->Project().bricks[1].position==moved&&
            cold->Project().bricks[1].trigger_zone->instance_id==a.instance_id&&
            cold->Project().bricks[1].trigger_zone->half_extents==a.half_extents&&
            !cold->Project().bricks[1].trigger_zone->enabled&&cold->Project().bricks[2].trigger_zone->instance_id==b.instance_id,
            "cold configured trigger layout");
        Require(json::parse(ReadNativeSourceFile(recipe)).at("steps").at(0)==json::parse(old_recipe).at("steps").at(0)&&ReadNativeSourceFile(lock)==old_lock,
            "legacy door or original lock changed");
        std::cout<<"TriggerZone clean immutable installation, negative no-write, staged add/configure/remove undo/redo, tampered manifest atomic save refusal, cold reopen PASS\n";
        return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
