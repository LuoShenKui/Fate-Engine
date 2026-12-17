#include "native_edit_session.h"

#include <json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace
{
bool SidecarMetadataPreserved(const std::filesystem::path& project)
{
    std::ifstream recipe_file(project.parent_path()/"navigation.recipe.json");
    const auto recipe = nlohmann::json::parse(recipe_file,nullptr,false);
    if (!recipe.is_object() || !recipe.contains("steps") || recipe.at("steps").size() != 2) return false;
    const auto& steps = recipe.at("steps");
    return steps.at(0).at("authoring_note") == steps.at(1).at("authoring_note") &&
        steps.at(1).at("authoring_note").at("keep") == true && steps.at(0).at("params") == steps.at(1).at("params");
}
}

int main(int argc,char** argv)
{
    if (argc != 2) return 1;
    std::string error;
    auto edit = NativeEditSession::Open(argv[1],error);
    if (!edit)
    {
        std::cerr << "Failed to open the staged Recipe: " << error << '\n';
        return 2;
    }
    if (!edit->SelectStep(0) || edit->Project().bricks.size() != 1)
    {
        std::cerr << "Expected exactly one selectable original door in the staged Recipe\n";
        return 2;
    }
    const auto original = edit->Project().bricks[0].position;
    auto position = original;
    position[0] += 1.6F;
    const auto check_disk = [&](std::size_t count) {
        const auto reopened = NativeEditSession::Open(argv[1],error);
        return reopened && reopened->Project().bricks.size() == count &&
            reopened->Project().bricks[0].position == original &&
            (count == 1 || reopened->Project().bricks[1].position == position);
    };
    if (!edit->DuplicateSelectedDoor(position) || edit->SelectedStep() != 1 || !edit->IsDirty() ||
        edit->CreatePlayProject().bricks.size() != 2 || !check_disk(1) ||
        !edit->Save(error) || edit->IsDirty() || !check_disk(2) || !SidecarMetadataPreserved(argv[1])) return 3;
    if (!edit->Undo() || edit->SelectedStep() != 0 || !edit->IsDirty() || !check_disk(2) ||
        !edit->Save(error) || edit->IsDirty() || !check_disk(1)) return 4;
    if (!edit->Redo() || edit->SelectedStep() != 1 || !edit->IsDirty() ||
        !edit->Save(error) || !check_disk(2) || !SidecarMetadataPreserved(argv[1])) return 5;
    std::cout << "Duplication kept the original step and metadata; append, save/reopen, undo and redo passed.\n";
    return 0;
}
