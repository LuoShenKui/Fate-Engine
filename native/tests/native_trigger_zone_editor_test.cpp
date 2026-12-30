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
