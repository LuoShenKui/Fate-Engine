#include "native_edit_session.h"
#include "editor_saved_project_fork.h"
#include "native_project_files.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace fs=std::filesystem;
namespace {
void Need(bool ok,const std::string& message){if(!ok)throw std::runtime_error(message);}
std::optional<NativeEditSession> Open(const fs::path& p,std::string& error){
    const auto word=p.u8string();return NativeEditSession::Open(reinterpret_cast<const char*>(word.c_str()),error);
}
void Write(const fs::path& p,std::string_view bytes){
    std::ofstream f(p,std::ios::binary|std::ios::trunc);f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));f.close();
    Need(bool(f),"Writing isolated test fixture failed.");
}
bool Exists(const fs::path& p){return fs::exists(fs::symlink_status(p));}
}
int main(int argc,char** argv)
{
    try{
        Need(argc==4||argc==5,"Expected local test Project, fresh sibling fork and mode.");
        const fs::path source=fs::absolute(fs::u8path(argv[1])),dest=fs::absolute(fs::u8path(argv[2]));
        const std::string mode=argv[3];std::string error;
        auto edit=Open(source,error);Need(bool(edit),"Original native editor open: "+error);
        if(mode=="refuse"){
            Need(argc==5,"Expected exact refusal reason.");
            Need(!edit->ForkSavedProjectRevision(dest,error)&&error.find(argv[4])!=std::string::npos,
                 "Invalid bound revision was not specifically refused: "+error);
            Need(!Exists(dest)&&!Exists(fs::path(dest).concat(".fate-fork-pending")),"Invalid fork published an output.");
            return 0;
        }
        Need(mode=="fork"&&argc==4,"Unexpected fixture command.");
        const auto& old=edit->Project();
        Need(old.character&&old.bricks.size()==1&&old.static_instances.size()==1&&old.fidelity_profiles.size()==3&&
             old.SelectedFidelity()&&!old.empty_scene,"Real actor, static prop, Door and full Fidelity catalog required.");
        const auto old_door=old.bricks.front().position;
        const auto old_prop=old.static_instances.front().position;
        const auto old_spawn=old.player_spawn;
        const auto source_descriptor=ReadNativeSourceFile(source);
        const auto recipe=source.parent_path()/"navigation.recipe.json";
        const auto source_recipe=ReadNativeSourceFile(recipe);
        const auto failure=[&](const fs::path& p,std::string_view reason){
            error.clear();Need(!edit->ForkSavedProjectRevision(p,error)&&error.find(reason)!=std::string::npos,
                "Expected specific fork refusal: "+error);
        };
        failure(source.parent_path()/"nested","sibling");
        Need(!Exists(source.parent_path()/"nested"),"Nested destination appeared.");
        const auto occupied=dest.parent_path()/"occupied";fs::create_directory(occupied);Write(occupied/"sentinel","keep");
        failure(occupied,"destination already exists");Need(ReadNativeSourceFile(occupied/"sentinel")=="keep","Occupied target changed.");
        const auto empty=dest.parent_path()/"occupied-empty";fs::create_directory(empty);
        failure(empty,"destination already exists");Need(fs::is_empty(empty),"Occupied empty directory changed.");
        const auto pending=fs::path(dest).concat(".fate-fork-pending");fs::create_directory(pending);Write(pending/"sentinel","keep");
        failure(dest,"staging directory occupied");Need(ReadNativeSourceFile(pending/"sentinel")=="keep"&&!Exists(dest),"Foreign staging or final changed.");
        fs::remove(pending/"sentinel");fs::remove(pending);
        Need(edit->SetSceneWind(std::array{.5F,0.F,0.F})&&edit->IsDirty(),"Real pending local Recipe edit missing.");
        failure(dest,"Reopen a saved local Project");
        Need(edit->Undo(&error)&&!edit->IsDirty(),"Original dirty edit did not undo.");
        const auto manifest=source.parent_path()/"actor/actor.asset.json";
        const auto original_manifest=ReadNativeSourceFile(manifest);
        // Whitespace changes a consumed manifest without changing any of its
        // valid signed runtime links or the Project/Recipe on disk.
        Write(manifest,original_manifest+"\n ");
        auto still_valid=Open(source,error);Need(bool(still_valid),"Changed fixture must remain valid native Project.");
        failure(dest,"Opened dependency closure changed");
        Write(manifest,original_manifest);
        Need(!Exists(dest)&&!Exists(pending),"Refused fork left an output.");

        // Actual create-only editor action, same typed source as File modal.
        Need(!PrepareSavedProjectFork(*edit,dest,false,false,error)&&error.find("Acknowledge")!=std::string::npos&&
             !Exists(dest)&&!Exists(pending),"Unacknowledged editor fork did not refuse.");
        Need(!PrepareSavedProjectFork(*edit,dest,true,true,error)&&error.find("active editor operation")!=std::string::npos&&
             !Exists(dest)&&!Exists(pending),"Busy editor fork did not refuse.");
        Need(edit->PreviewSceneWind({.5F,0.F,0.F})&&!edit->IsDirty(),"Actual transient wind preview missing.");
        Need(!PrepareSavedProjectFork(*edit,dest,true,false,error)&&error.find("presentation previews")!=std::string::npos&&
             edit->SceneWindPreview().has_value()&&!Exists(dest)&&!Exists(pending),
             "Editor fork discarded or copied an active preview.");
        edit->ResetSceneWindPreview();
        Need(edit->PreviewFidelity(1)&&!edit->IsDirty()&&
             !PrepareSavedProjectFork(*edit,dest,true,false,error)&&error.find("presentation previews")!=std::string::npos&&
             !Exists(dest)&&!Exists(pending),"Editor fork silently copied a transient Fidelity preview.");
        Need(edit->PreviewFidelity(0),"Restore fixture's exact saved Fidelity selection.");
        Need(edit->SetSceneWind(std::array{.3F,0.F,0.F})&&edit->IsDirty()&&
             !PrepareSavedProjectFork(*edit,dest,true,false,error)&&error.find("Save and reopen")!=std::string::npos&&
             !Exists(dest)&&!Exists(pending)&&edit->Undo(&error)&&!edit->IsDirty(),"Editor fork dirty guard changed the source.");
        // Return the independent typed destination but leave the original
        // edit object in place, as the GUI does: no assignment or automatic Open.
        auto fork=PrepareSavedProjectFork(*edit,dest,true,false,error);
        Need(bool(fork),"Actual saved bound revision fork: "+error);
        Need(fork->ProjectFolder()==dest&&fork->ProjectFile()==dest/source.filename()&& !fork->IsDirty()&&
             fork->Project().character_runtime_sha256==old.character_runtime_sha256&&
             fork->Project().scene_runtime_sha256==old.scene_runtime_sha256&&
             fork->Project().static_instances==old.static_instances&&fork->Project().bricks.size()==old.bricks.size()&&
             fork->Project().bricks.front().position==old_door&&fork->Project().bricks.front().locked==old.bricks.front().locked&&
             fork->Project().player_spawn==old_spawn&&fork->Project().SelectedFidelity()->id==old.SelectedFidelity()->id&&
             ReadNativeSourceFile(fork->ProjectFile())==source_descriptor&&
             ReadNativeSourceFile(dest/"navigation.recipe.json")==source_recipe&&!Exists(pending),
             "Cold opened fork differs from the bound original.");
        Need(!fork->SelectedStep()&&!fork->Undo(&error),"Fork inherited the old session's edit history.");
        Need(fork->SelectStep(0)&&fork->MoveSelected({4.25F,0.F,2.4F})&&
             fork->MoveStaticInstance(old.static_instances.front().id,{22.F,0.F,0.F},error)&&
             fork->SetSceneWind(std::array{1.F,0.F,-.5F})&&fork->Save(error),"Independent fork edit/save failed: "+error);
        const auto final=Open(fork->ProjectFile(),error);
        Need(final&&final->Project().bricks.front().position!=old_door&&
             final->Project().static_instances.front().position!=old_prop&&final->Project().scene_wind_acceleration==
             std::optional<std::array<float,3>>{std::array{1.F,0.F,-.5F}},"Fork cold reopen lost independent changes.");
        Need(edit->Project().bricks.front().position==old_door&&edit->Project().static_instances.front().position==old_prop&&
             !edit->IsDirty()&&ReadNativeSourceFile(source)==source_descriptor&&ReadNativeSourceFile(recipe)==source_recipe,
             "Original source/editor was changed by independent fork.");
        std::cout<<"Actual saved bound Project fork, exact independent editor cold reopen, independent Door/prop/wind edit/save/reopen; source unchanged.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
