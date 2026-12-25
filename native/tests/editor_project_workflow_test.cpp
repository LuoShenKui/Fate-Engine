#include "editor_export.h"
#include "native_project_files.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace fs=std::filesystem;

int main(int argc,char** argv)
{
    try
    {
        if (argc!=6) throw std::runtime_error("Expected Project, environment GLB, actor VRM, motion directory and output");
        const auto project=fs::u8path(argv[1]), glb=fs::u8path(argv[2]), actor=fs::u8path(argv[3]);
        const auto motions=fs::u8path(argv[4]), output=fs::u8path(argv[5]);
        const auto recipe=project/"scene.recipe.json";
        std::string error;
        const auto require=[&](bool ok,const char* step) {
            if (!ok) throw std::runtime_error(std::string(step)+": "+error);
        };
        auto edit=NativeEditSession::CreateEmpty(project,error);
        require(bool(edit) && edit->Project().empty_scene && edit->Project().fidelity_profiles.size()==3,"New Project");
        const NativeEditSession::AssetImportMetadata scene_asset{
            "Navigation Ring","Fate Engine","fate-official","MIT",true,true,true,true};
        const NativeEditSession::AssetImportMetadata avatar{
            "Sendagaya Shino","VRoid Project (pixiv Inc.)",
            "https://vroid.pixiv.help/hc/en-us/articles/360013482714-Sendagaya-Shino","CC0-1.0",true,true,true,false};
        auto next=edit->ImportFirstEnvironment(glb,scene_asset,error);
        require(bool(next),"Import environment");
        edit=std::move(next);
        require(edit->PreviewFidelity(1) && edit->SaveFidelityDefault(error),"Persist starter Fidelity selection");
        const std::array spawn{4.75F,.05F,.45F}, prop{6.F,.15F,0.F};
        require(edit->SetPlayerSpawn(spawn) && edit->Save(error),"Author player spawn");
        next=edit->ImportFirstCharacter(actor,avatar,spawn,error);
        require(bool(next),"Import actor");
        edit=std::move(next);
        next=edit->AssignCharacterToPlayer(error);
        require(bool(next),"Assign actor to the authored player");
        edit=std::move(next);

        const std::array<fs::path,3> clips{"motions/idle.motion.json","motions/move.motion.json","motions/air.motion.json"};
        fs::create_directory(project/"motions");
        for (const auto& clip : clips) fs::copy_file(motions/clip.filename(),project/clip);
        next=edit->ConfigurePlayerLocomotion(clips,4.4F,.1F,error);
        require(bool(next),"Configure authored locomotion");
        edit=std::move(next);

        const auto before=ReadNativeSourceFile(recipe);
        const std::array wind{1.F,0.F,-.5F},calm{0.F,0.F,0.F};
        require(!edit->Project().scene_wind_acceleration&&!edit->IsDirty(),"Omitted wind is calm");
        require(!edit->PreviewSceneWind({4.F,0.F,4.F})&&
            !edit->SetSceneWind(std::array{4.F,0.F,4.F})&&!edit->IsDirty(),"Reject excessive wind");
        require(edit->PreviewSceneWind(wind)&&!edit->IsDirty()&&!edit->CreatePlayProject().scene_wind_acceleration,
            "Draft wind alone does not mutate Recipe or Play");
        require(edit->SetSceneWind(edit->SceneWindPreview())&&edit->IsDirty()&&
            edit->CreatePlayProject().scene_wind_acceleration==wind&&ReadNativeSourceFile(recipe)==before,
            "Applied scene wind only affects the Play snapshot until Save");
        require(edit->Undo(&error)&&!edit->Project().scene_wind_acceleration&&
            edit->Redo(&error)&&edit->Project().scene_wind_acceleration==wind&&edit->Save(error),"Undo/redo and save wind");
        const auto wind_project=(project/"fate.project.json").u8string();
        auto windy=NativeEditSession::Open(reinterpret_cast<const char*>(wind_project.c_str()),error);
        require(windy&&windy->Project().scene_wind_acceleration==wind&&
            windy->SetSceneWind(calm)&&windy->Save(error),"Cold reopen and explicit calm");
        auto explicit_calm=NativeEditSession::Open(reinterpret_cast<const char*>(wind_project.c_str()),error);
        require(explicit_calm&&explicit_calm->Project().scene_wind_acceleration==calm&&
            explicit_calm->SetSceneWind(std::nullopt)&&explicit_calm->Save(error)&&ReadNativeSourceFile(recipe)==before,
            "Clear wind restores the exact original Recipe");
        edit=NativeEditSession::Open(reinterpret_cast<const char*>(wind_project.c_str()),error);
        require(edit&&!edit->Project().scene_wind_acceleration,"Reopen cleared wind");
        const auto base=edit->Project().geometry;
        require(edit->ImportStaticProp(glb,scene_asset,prop,error),"Import and place static prop");
        const auto id=edit->Project().static_instances.at(0).id;
        const auto solid=edit->Project().geometry;
        const auto same_collision=[](const SceneGeometry& a,const SceneGeometry& b) {
            return std::ranges::equal(a.CollisionPositions(),b.CollisionPositions()) &&
                std::ranges::equal(a.CollisionTriangles(),b.CollisionTriangles());
        };
        require(edit->Project().static_instances.at(0).mesh_collision &&
            !same_collision(base,solid),"Legacy/default static prop participates in collision");
        require(edit->SetStaticInstanceMeshCollision(id,false,error),"Mark prop visual only");
        const auto& visual=edit->Project().geometry;
        require(same_collision(base,visual) && visual.positions==solid.positions &&
            visual.triangles==solid.triangles && edit->Project().static_triangle_starts.at(0)==base.triangles.size(),
            "Disable collision without changing the rendered mesh or picking offsets");
        require(!edit->SetStaticInstanceMeshCollision(id,false,error) && error.empty(),
            "Unchanged mode must not add undo history");
        require(edit->Undo(&error) && same_collision(solid,edit->Project().geometry) &&
            edit->Redo(&error) && same_collision(base,edit->Project().geometry),"Undo/Redo changes physical mesh");
        const auto second=edit->DuplicateStaticInstance(id,error);
        require(second && !edit->Project().static_instances.back().mesh_collision &&
            edit->SetStaticInstanceMeshCollision(*second,true,error),"Duplicate inherits mode; independently enable second prop");
        const auto mixed=edit->Project().geometry;
        require(mixed.CollisionTriangles().size()==solid.triangles.size() &&
            mixed.CollisionPositions().size()==solid.positions.size() &&
            mixed.triangles.size()>solid.triangles.size(),"Second colliding prop survives visual-only predecessor");
        require(edit->RemoveStaticInstance(*second,error),"Restore single decorative prop");
        const std::array tint{.8F,.15F,.2F}, light{0.F,.6F,-.8F};
        require(edit->SetStaticInstanceBaseColor(id,tint,error) && edit->PreviewSceneKeyLight(light) &&
            edit->ApplySceneKeyLightPreview(),"Edit prop color and scene light");
        EditorExport job;
        require(!job.Start(*edit,project,output,error) && !fs::exists(output),"Reject dirty export");
        const auto play=edit->CreatePlayProject();
        require(play.character_locomotion && play.character_binds_player &&
            !play.static_instances.at(0).mesh_collision && same_collision(base,play.geometry) &&
            play.static_instances.at(0).base_color_linear==tint && play.scene_key_light_overrides.contains("bishoujo") &&
            ReadNativeSourceFile(recipe)==before,"Build composed Play snapshot without writing edit data");
        require(edit->Undo(&error) && !edit->Project().scene_key_light_overrides.contains("bishoujo") &&
            play.scene_key_light_overrides.contains("bishoujo") && edit->Redo(&error),"Undo without mutating the Play snapshot");
        require(edit->Save(error),"Save composed Recipe");
        const auto path=(project/"fate.project.json").u8string();
        edit.reset();
        auto reopened=NativeEditSession::Open(reinterpret_cast<const char*>(path.c_str()),error);
        require(reopened && reopened->Project().SelectedFidelity() && reopened->Project().SelectedFidelity()->id=="bishoujo" &&
            reopened->Project().fidelity_profiles.size()==3 && reopened->Project().player_spawn==spawn &&
            reopened->Project().character_locomotion && reopened->Project().character_binds_player &&
            reopened->Project().static_instances==play.static_instances &&
            same_collision(base,reopened->Project().geometry) &&
            reopened->Project().scene_key_light_overrides==play.scene_key_light_overrides &&
            reopened->Project().actor_key_light_overrides.empty(),"Reopen the whole saved Project");
        require(job.Start(*reopened,project,output,error),"Start real editor exporter");
        const auto deadline=SDL_GetTicks()+45000;
        while (job.Running() && SDL_GetTicks()<deadline)
        {
            SDL_Delay(5);
            job.Poll(error);
        }
        require(!job.Running() && error=="Verified standalone bundle exported.","Complete editor exporter");
        std::cout << "Editor services composed a new Project with real avatar, locomotion, prop, starter style and independent scene light.\n";
        return 0;
    }
    catch(const std::exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
