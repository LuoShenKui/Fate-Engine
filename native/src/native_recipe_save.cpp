#include "native_edit_session.h"
#include "native_project_files.h"

#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace
{
namespace fs = std::filesystem;

// Cooperating editor sessions serialize writes to this Recipe. Keep staging on
// the same filesystem and never remove a directory owned by another session.
class RecipeWriteSlot
{
public:
    explicit RecipeWriteSlot(const fs::path& recipe) : directory_(recipe)
    {
        directory_ += ".fate-write";
        pending_ = directory_ / "recipe.json";
        if (!fs::create_directory(directory_))
        {
            throw std::runtime_error("Recipe write slot is occupied");
        }
    }
    RecipeWriteSlot(const RecipeWriteSlot&) = delete;
    RecipeWriteSlot& operator=(const RecipeWriteSlot&) = delete;

    ~RecipeWriteSlot()
    {
        std::error_code ignored;
        fs::remove(pending_, ignored);
        fs::remove(directory_, ignored);
    }

    const fs::path& Pending() const { return pending_; }

private:
    fs::path directory_;
    fs::path pending_;
};
}

bool NativeEditSession::CaptureStepTemplates(std::string& error)
{
    try
    {
        const auto recipe = nlohmann::ordered_json::parse(source_->recipe_bytes);
        const auto& steps=recipe.at("steps");
        if (steps.size()!=project_.bricks.size()) throw std::runtime_error("Recipe step count changed during open");
        for (std::size_t i=0;i<steps.size();++i)
            step_templates_.push_back({steps.at(i).dump(),project_.bricks[i].position});
        persisted_templates_=step_templates_;
        return true;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return false;
    }
}

bool NativeEditSession::CanCopyStepTemplate(std::size_t step) const
{
    const auto item = nlohmann::ordered_json::parse(step_templates_.at(step).json, nullptr, false);
    // Do not silently copy a stable identity from later authoring schemas.
    return item.is_object() && !item.contains("id") && !item.contains("instance_id") && !item.contains("entity_id");
}

bool NativeEditSession::AddDoor(const std::array<float,3>& position)
{
    if (!source_ || step_templates_.size() != project_.bricks.size() || project_.bricks.size() >= 64 ||
        !std::ranges::all_of(position, [](float v) { return std::isfinite(v); })) return false;
    const auto found = std::ranges::find(project_.bricks, "fate.door.basic", &ProjectBrick::id);
    // The room contract already requires a primary door. Use its validated lockfile
    // binding, not its instance data, to create an independent unlocked door.
    if (found == project_.bricks.end()) return false;
    const auto source = nlohmann::ordered_json::parse(step_templates_[found-project_.bricks.begin()].json);
    const nlohmann::ordered_json step{
        {"brick",source.at("brick")},
        {"params",{{"locked",false}}},
        {"position_meters",position},
    };
    return AppendDoor(ProjectBrick{found->id,found->version,false,position},{step.dump(),position});
}

bool NativeEditSession::Save(std::string& error)
{
    try
    {
        if (!source_)
        {
            throw std::runtime_error("No Recipe source is attached to this edit session");
        }
        if (!IsDirty())
        {
            error.clear();
            return true;
        }

        auto recipe = nlohmann::ordered_json::parse(source_->recipe_bytes);
        auto& steps = recipe.at("steps");
        if (steps.size()!=persisted_positions_.size() || steps.size()!=persisted_templates_.size() ||
            step_templates_.size()!=project_.bricks.size())
            throw std::runtime_error("Recipe instance history is out of sync");
        // Serialize the retained source template by instance, never by its
        // former array index. A middle removal must not inherit its metadata.
        steps=nlohmann::ordered_json::array();
        std::vector<std::array<float,3>> saved_positions;
        saved_positions.reserve(project_.bricks.size());
        auto saved_templates=step_templates_;
        for (std::size_t step=0;step<project_.bricks.size();++step)
        {
            const auto& position=project_.bricks[step].position;
            const auto& authored=step_templates_[step];
            auto entry=nlohmann::ordered_json::parse(authored.json);
            if (authored.force_position || position!=authored.authored_position)
                entry["position_meters"]=position;
            steps.push_back(std::move(entry));
            saved_positions.push_back(position);
        }
        auto bytes=recipe.dump(2)+'\n';
        auto digest=picosha2::hash256_hex_string(bytes.begin(),bytes.end());

        // Resolve parent aliases for the writer slot but don't silently replace
        // a symlink at the Recipe entry itself.
        const auto destination = fs::canonical(source_->recipe_path.parent_path()) /
            source_->recipe_path.filename();
        RecipeWriteSlot slot(destination);
        const auto file_status = fs::symlink_status(destination);
        if (!fs::is_regular_file(file_status))
        {
            throw std::runtime_error("Recipe save target is not a regular file");
        }
        std::ofstream file(slot.Pending(), std::ios::binary | std::ios::trunc);
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        file.close();
        if (!file)
        {
            throw std::runtime_error("Could not write complete Recipe staging file");
        }
        fs::permissions(slot.Pending(), file_status.permissions());
        if (ReadNativeSourceFile(source_->project_path) != source_->project_bytes ||
            ReadNativeSourceFile(destination) != source_->recipe_bytes)
        {
            throw std::runtime_error("Project or Recipe changed on disk; reopen before saving");
        }
        // Never truncate the original. This is an atomic replacement on
        // supported local filesystems, not a power-loss durability guarantee.
        fs::rename(slot.Pending(), destination);

        source_->recipe_bytes.swap(bytes);
        persisted_positions_.swap(saved_positions);
        persisted_templates_.swap(saved_templates);
        project_.recipe_sha256.swap(digest);
        error.clear();
        return true;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return false;
    }
}
