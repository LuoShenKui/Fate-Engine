#include "native_edit_session.h"
#include "native_project_files.h"

#include <json.hpp>

#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace
{
namespace fs = std::filesystem;

void Require(bool result, const std::string& description)
{
    if (!result)
    {
        throw std::runtime_error(description);
    }
}

void Write(const fs::path& file, const std::string& bytes)
{
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    stream << bytes;
    stream.close();
    Require(static_cast<bool>(stream), "cannot write test fixture");
}

void Verify(const char* path)
{
    const auto directory = fs::u8path(path).parent_path();
    const auto recipe = directory / "navigation.recipe.json";
    const auto project_file = directory / "navigation.project.json";
    const auto lockfile = directory / "navigation.brick.lock.json";
    const auto initial_project = ReadNativeSourceFile(project_file);
    const auto initial_lock = ReadNativeSourceFile(lockfile);
    auto json = nlohmann::json::parse(ReadNativeSourceFile(recipe));
    json["consumer_metadata"] = {{"future_field", 42}, {"asset_uri", "./scene.glb"}};
    json["steps"][0]["authored_label"] = "first door";
    json["steps"].push_back(json["steps"][0]);
    json["steps"][1]["authored_label"] = "second door";
    json["steps"][1].erase("position_meters");
    Write(recipe, " " + json.dump(4) + "\n");
    const auto initial_bytes = ReadNativeSourceFile(recipe);

    std::string error;
    auto edit = NativeEditSession::Open(path, error);
    Require(edit.has_value(), "open: " + error);
    Require(!edit->IsDirty() && edit->Save(error) && ReadNativeSourceFile(recipe) == initial_bytes,
        "no-op save rewrote source");
    const auto original = edit->Project().bricks[0].position;
    const std::array<float, 3> moved{0.75f, 0.0f, 1.25f};
    Require(edit->SelectStep(0) && edit->MoveSelected(moved) && edit->IsDirty() &&
        edit->Undo() && !edit->IsDirty() && edit->Save(error) &&
        ReadNativeSourceFile(recipe) == initial_bytes && edit->Redo() && edit->IsDirty(),
        "pre-save undo did not restore the exact original bytes");

    auto slot = recipe;
    slot += ".fate-write";
    Require(fs::create_directory(slot), "could not occupy test writer slot");
    Require(!edit->Save(error) && edit->IsDirty() && ReadNativeSourceFile(recipe) == initial_bytes &&
        fs::is_directory(slot), "another writer's directory or source was touched");
    fs::remove(slot);

    const std::string changed_project = initial_project + " ";
    Write(project_file, changed_project);
    Require(!edit->Save(error) && edit->IsDirty() && !fs::exists(slot) &&
        ReadNativeSourceFile(recipe) == initial_bytes && ReadNativeSourceFile(project_file) == changed_project,
        "external Project change was overwritten or staging left behind");
    Write(project_file, initial_project);

    const auto external_recipe = initial_bytes + " ";
    Write(recipe, external_recipe);
    Require(!edit->Save(error) && edit->IsDirty() && !fs::exists(slot) &&
        ReadNativeSourceFile(recipe) == external_recipe, "external Recipe change was overwritten");
    Write(recipe, initial_bytes);

    auto other_editor = NativeEditSession::Open(path, error);
    Require(other_editor.has_value(), "second editor could not open");
    Require(edit->Save(error) && !edit->IsDirty() && !fs::exists(slot), "save failed: " + error);
    const auto new_bytes = ReadNativeSourceFile(recipe);
    json["steps"][0]["position_meters"] = moved;
    Require(nlohmann::json::parse(new_bytes) == json &&
        ReadNativeSourceFile(project_file) == initial_project && ReadNativeSourceFile(lockfile) == initial_lock,
        "save did not preserve unrelated values or project references");
    auto reopened = LoadNativeProject(path, error);
    Require(reopened && reopened->bricks.size() == 2 &&
        reopened->bricks[0].position == moved && reopened->bricks[1].position == std::array<float, 3>{},
        "runtime reload did not see the persisted transform");
    Require(other_editor->SelectStep(0) && other_editor->MoveSelected({2, 0, 3}) &&
        !other_editor->Save(error) && ReadNativeSourceFile(recipe) == new_bytes,
        "a stale editor was able to overwrite the saved transform");
    Require(edit->Undo() && edit->IsDirty() && edit->Save(error) && !edit->IsDirty(),
        "undo after save could not be committed");
    reopened = LoadNativeProject(path, error);
    Require(reopened && reopened->bricks[0].position == original,
        "runtime reload did not see the saved undo");

    const auto spawn_before = edit->Project().player_spawn;
    const auto recipe_before_spawn = ReadNativeSourceFile(recipe);
    const std::array<float,3> spawn{3.5F,0.F,1.F};
    Require(spawn_before != spawn &&
        !edit->SetPlayerSpawn({std::numeric_limits<float>::infinity(),0.F,0.F}) &&
        !edit->IsDirty(), "invalid spawn was accepted");
    Require(edit->SetPlayerSpawn(spawn) && edit->IsDirty() &&
        !edit->SetPlayerSpawn(spawn) && edit->CreatePlayProject().player_spawn == spawn &&
        ReadNativeSourceFile(recipe) == recipe_before_spawn,
        "spawn edit did not reach Play or changed disk before Save");
    Require(edit->Undo() && !edit->IsDirty() && edit->Project().player_spawn == spawn_before &&
        edit->Redo() && edit->Save(error) && !edit->IsDirty(),
        "player spawn undo, redo or Save failed: " + error);
    reopened = LoadNativeProject(path, error);
    auto expected = nlohmann::json::parse(recipe_before_spawn);
    expected["player_spawn_meters"] = spawn;
    Require(reopened && reopened->player_spawn == spawn &&
        nlohmann::json::parse(ReadNativeSourceFile(recipe)) == expected &&
        ReadNativeSourceFile(project_file) == initial_project, "saved spawn or unrelated project data changed");
    Require(edit->Undo() && edit->Save(error), "could not save the spawn undo: " + error);
    reopened = LoadNativeProject(path,error);
    auto undone_recipe = nlohmann::json::parse(ReadNativeSourceFile(recipe));
    auto original_recipe = nlohmann::json::parse(recipe_before_spawn);
    // Spawn coordinates are stored in runtime float precision; compare by
    // reopening, while requiring every unrelated authored field to match.
    undone_recipe.erase("player_spawn_meters");
    original_recipe.erase("player_spawn_meters");
    Require(reopened && reopened->player_spawn == spawn_before &&
        undone_recipe == original_recipe, "saved spawn undo failed");

    // Follow lens is an optional Recipe transaction, not player state or a
    // transient preview. It must preserve every other authored value.
    const auto camera_before=ReadNativeSourceFile(recipe);
    const auto camera_json=nlohmann::json::parse(camera_before);
    FollowCameraSettings camera{90.F,11.F,2.4F,1.75F};
    camera.body_framing=FollowCameraSettings::BodyFraming{.90F,.12F};
    camera.avoid_peer_obstruction=true;
    Require(!edit->Project().follow_camera && !edit->SetFollowCamera(FollowCameraSettings{181.F,11.F,3.6F}) &&
        !edit->SetFollowCamera(FollowCameraSettings{0.F,8.F,3.6F}) &&
        !edit->SetFollowCamera(FollowCameraSettings{0.F,11.F,8.F}) &&
        !edit->SetFollowCamera(FollowCameraSettings{0.F,11.F,std::numeric_limits<float>::quiet_NaN()}) &&
        !edit->SetFollowCamera(FollowCameraSettings{0.F,11.F,3.6F,.1F}) &&
        !edit->SetFollowCamera(FollowCameraSettings{0.F,11.F,3.6F,std::numeric_limits<float>::quiet_NaN()}) &&
        !edit->IsDirty(),"invalid lens accepted");
    Require(edit->SetFollowCamera(camera) && edit->IsDirty() && edit->CreatePlayProject().follow_camera==camera &&
        ReadNativeSourceFile(recipe)==camera_before,"camera not in Play or early disk change");
    Require(edit->Undo() && !edit->IsDirty() && edit->Save(error) && ReadNativeSourceFile(recipe)==camera_before &&
        edit->Redo() && edit->Save(error) && !edit->IsDirty(),"camera transaction failed: "+error);
    reopened=LoadNativeProject(path,error);
    Require(reopened && reopened->follow_camera==camera,"runtime did not load camera");
    auto camera_saved=nlohmann::json::parse(ReadNativeSourceFile(recipe));
    Require(camera_saved.at("follow_camera").at("face_focus_height_meters")==1.75F,"face focus height not saved");
    Require(camera_saved.at("follow_camera").at("body_framing").at("focus_height_meters")==.90F &&
        camera_saved.at("follow_camera").at("body_framing").at("lead_meters")==.12F,
        "body framing not saved");
    Require(camera_saved.at("follow_camera").at("avoid_peer_obstruction")==true,"peer avoidance not saved");
    camera_saved.erase("follow_camera");
    Require(camera_saved==camera_json,"camera save changed unrelated data");
    auto cold=NativeEditSession::Open(path,error);
    Require(cold && cold->Project().follow_camera==camera && cold->SetFollowCamera(std::nullopt) &&
        cold->Save(error) && !nlohmann::json::parse(ReadNativeSourceFile(recipe)).contains("follow_camera"),
        "cold reload / reset camera failed");
    for (const auto& invalid : std::vector<nlohmann::json>{
        nullptr,{{"yaw_degrees",90},{"pitch_degrees",11}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters","3.6"}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",0}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"face_focus_height_meters",5}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"face_focus_height_meters","1.75"}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"body_framing",nullptr}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"body_framing",{{"focus_height_meters",.9}}}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"body_framing",{{"focus_height_meters",.9},{"lead_meters",-1}}}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"body_framing",{{"focus_height_meters",3},{"lead_meters",0}}}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"body_framing",{{"focus_height_meters",.9},{"lead_meters","0"}}}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",.95},{"body_framing",{{"focus_height_meters",.9},{"lead_meters",0}}}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"avoid_peer_obstruction",1}},
        {{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6},{"unknown",0}}})
    {
        auto wrong=camera_json; wrong["follow_camera"]=invalid;
        Write(recipe,wrong.dump(2)+"\n");
        Require(!LoadNativeProject(path,error),"malformed follow_camera decoded");
    }
    auto no_spawn=camera_json;
    no_spawn.erase("player_spawn_meters");
    no_spawn["follow_camera"]={{"yaw_degrees",90},{"pitch_degrees",11},{"boom_meters",3.6}};
    Write(recipe,no_spawn.dump(2)+"\n");
    Require(!LoadNativeProject(path,error),"camera without player spawn accepted");

    Write(recipe,camera_json.dump(2)+"\n");
    edit=NativeEditSession::Open(path,error);
    const auto heading_before=ReadNativeSourceFile(recipe);
    Require(edit && !edit->Project().player_spawn_facing_degrees &&
        !edit->SetPlayerSpawnFacing(181.F) && !edit->SetPlayerSpawnFacing(-181.F) &&
        !edit->SetPlayerSpawnFacing(std::numeric_limits<float>::quiet_NaN()) && !edit->IsDirty(),
        "invalid spawn facing accepted");
    Require(edit->SetPlayerSpawnFacing(90.F) && edit->IsDirty() &&
        edit->CreatePlayProject().player_spawn_facing_degrees==90.F &&
        ReadNativeSourceFile(recipe)==heading_before && edit->Undo() && !edit->IsDirty() &&
        edit->Redo() && edit->Save(error),"heading transaction failed");
    auto facing_json=nlohmann::json::parse(ReadNativeSourceFile(recipe));
    facing_json.erase("player_spawn_facing_degrees");
    Require(facing_json==camera_json,"heading save changed unrelated fields");
    cold=NativeEditSession::Open(path,error);
    Require(cold && cold->Project().player_spawn_facing_degrees==90.F &&
        cold->SetPlayerSpawnFacing(-180.F) && cold->Save(error),"negative bound rejected");
    reopened=LoadNativeProject(path,error);
    Require(reopened && reopened->player_spawn_facing_degrees==-180.F &&
        cold->SetPlayerSpawnFacing(180.F) && cold->Save(error),"positive bound rejected");
    reopened=LoadNativeProject(path,error);
    Require(reopened && reopened->player_spawn_facing_degrees==180.F &&
        cold->SetPlayerSpawnFacing(std::nullopt) && cold->Save(error) &&
        !nlohmann::json::parse(ReadNativeSourceFile(recipe)).contains("player_spawn_facing_degrees"),
        "reset did not remove heading field");
    for (const auto& invalid : std::vector<nlohmann::json>{nullptr,"90",true,180.000001,-180.000001})
    {
        auto wrong=camera_json; wrong["player_spawn_facing_degrees"]=invalid;
        Write(recipe,wrong.dump(2)+"\n");
        Require(!LoadNativeProject(path,error),"malformed heading accepted");
    }
    no_spawn=camera_json;
    no_spawn.erase("player_spawn_meters");
    no_spawn["player_spawn_facing_degrees"]=90;
    Write(recipe,no_spawn.dump(2)+"\n");
    Require(!LoadNativeProject(path,error),"heading without spawn accepted");
    Write(recipe,original_recipe.dump(2) + "\n");
    edit = NativeEditSession::Open(path,error);
    Require(edit && !edit->Project().player_spawn && edit->SetPlayerSpawn(spawn) && edit->Save(error) &&
        edit->Undo() && edit->Save(error) &&
        !nlohmann::json::parse(ReadNativeSourceFile(recipe)).contains("player_spawn_meters"),
        "undoing the first spawn did not remove the optional Recipe field");
}
}

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    try
    {
        Verify(argv[1]);
        return 0;
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
