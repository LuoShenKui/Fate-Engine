#include "native_edit_session.h"
#include "native_project_files.h"

#include <json.hpp>

#include <fstream>
#include <iostream>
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
