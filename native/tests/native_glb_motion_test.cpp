#include "native_glb_motion.h"
#include <json.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    const std::filesystem::path directory = argv[1];
    const auto read = [&](const std::filesystem::path& name)
    {
        std::ifstream stream(directory / name, std::ios::binary);
        if (!stream) throw std::runtime_error("Missing fixture.");
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    const CharacterMatrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    SkinnedCharacter rig{};
    rig.node_names = {"Other", "Root", "Arm"}; // Source Arm=1, target Arm=2.
    rig.node_parents = {1, std::nullopt, 1};
    rig.bind_local.assign(3, identity);
    std::string error;
    const auto bytes = read("two-clips.glb");
    const auto idle = ReadSameRigGlbMotion(bytes, 0, rig, error);
    const auto run = ReadSameRigGlbMotion(bytes, 1, rig, error);
    const auto valid = [](const auto& clip, float duration, float angle)
    {
        if (!clip || clip->duration_seconds != duration || clip->tracks.size() != 1) return false;
        const auto& [node, keys] = clip->tracks.front();
        return node == 2 && keys.size() == 3 && keys[0].time_seconds == 0.F &&
            keys[1].time_seconds == duration*.25F && keys[2].time_seconds == duration &&
            keys[0].local_rotation_xyzw == std::array<float,4>{0,0,0,1} &&
            keys[2].local_rotation_xyzw == std::array<float,4>{0,0,0,1} &&
            std::abs(keys[1].local_rotation_xyzw[2]-std::sin(angle/2)) < 1e-6F &&
            std::abs(keys[1].local_rotation_xyzw[3]-std::cos(angle/2)) < 1e-6F;
    };
    if (!valid(idle, 1.25F, .21F) || !valid(run, .75F, .76F))
    {
        std::cerr << "Unexpected clip, node mapping or rotation keys: " << error << '\n';
        return 2;
    }
    for (const auto name : {"duplicate-track", "ambiguous-bone", "wrong-parent", "different-rest",
        "step-interpolation", "unsupported-translation", "out-of-bounds-keys",
        "repeated-time", "overlong-duration", "nonfinite-quaternion", "nonunit-quaternion"})
    {
        if (ReadSameRigGlbMotion(read(std::string(name)+".glb"), 0, rig, error) || error.empty())
        {
            std::cerr << "Failed to reject " << name << '\n';
            return 3;
        }
    }
    if (ReadSameRigGlbMotion(bytes, 2, rig, error) || error.empty() ||
        ReadSameRigGlbMotion(std::string_view(bytes).substr(0, bytes.size()-4), 0, rig, error) ||
        error.empty()) return 4;
    namespace fs = std::filesystem;
    const fs::path source = directory/"two-clips.glb";
    const fs::path project = directory/"project";
    fs::remove_all(project);
    fs::create_directory(project);
    fs::copy_file(source, directory/"temporary-input.glb", fs::copy_options::overwrite_existing);
    const auto input = directory/"temporary-input.glb";
    const auto staged_idle = StageSameRigMotionAsset(project, input, 0, rig, error);
    const auto staged_run = StageSameRigMotionAsset(project, input, 1, rig, error);
    if (!staged_idle || !staged_run || *staged_idle == *staged_run || staged_idle->has_parent_path() ||
        staged_run->has_parent_path()) { std::cerr << error; return 6; }
    if (StageSameRigMotionAsset(project, input, 0, rig, error) != staged_idle || !error.empty()) return 7;
    const auto inspected = NativeGlbMotionSource::Open(input,error);
    if (!inspected || inspected->ClipNames() != std::vector<std::string>{"Idle","Run"}) return 11;
    // The file that was shown to the user may be replaced or removed before they confirm.
    fs::copy_file(directory/"wrong-parent.glb", input, fs::copy_options::overwrite_existing);
    if (inspected->Stage(project, 1, rig, error) != staged_run ||
        StageSameRigMotionAsset(project, input, 1, rig, error) || error.empty()) return 12;
    fs::remove(input);
    if (inspected->Stage(project, 0, rig, error) != staged_idle || !error.empty() ||
        inspected->Stage(project, 2, rig, error) || error.empty()) return 13;
    std::cout << "Explicit clip catalog stages the reviewed bytes after source replacement and removal.\n";
    const auto idle_json = nlohmann::json::parse(read("project"/ *staged_idle));
    const auto run_json = nlohmann::json::parse(read("project"/ *staged_run));
    const auto matches_json = [](const auto& json, const auto& clip)
    {
        if (json.at("version") != 1 || json.at("duration_seconds") != clip->duration_seconds ||
            json.at("tracks").size() != 1 || json.at("tracks")[0].at("node") != "Arm") return false;
        const auto& keys = json.at("tracks")[0].at("rotation_xyzw");
        const auto& original = clip->tracks.front().keys;
        if (keys.size() != original.size()) return false;
        for (std::size_t i = 0; i < original.size(); ++i)
        {
            const auto& q = original[i].local_rotation_xyzw;
            if (keys[i] != nlohmann::json::array({original[i].time_seconds,q[0],q[1],q[2],q[3]})) return false;
        }
        return true;
    };
    if (!matches_json(idle_json, idle) || !matches_json(run_json, run)) return 8;
    if (StageSameRigMotionAsset(project, directory/"wrong-parent.glb", 0, rig, error) || error.empty() ||
        StageSameRigMotionAsset(project, source, 2, rig, error) || error.empty() ||
        StageSameRigMotionAsset(project, project, 0, rig, error) || error.empty() ||
        std::distance(fs::directory_iterator(project), fs::directory_iterator{}) != 2) return 9;

    std::ofstream(project/ *staged_idle, std::ios::trunc) << "unrelated bytes";
    if (StageSameRigMotionAsset(project, source, 0, rig, error) || error.empty() ||
        read("project"/ *staged_idle) != "unrelated bytes") return 10;
    std::cout << "Two motions staged, round-tripped after source removal and reused deterministically; "
        "invalid input and occupied output do not write.\n";

    rig.node_names[0] = "Arm";
    if (ReadSameRigGlbMotion(bytes, 0, rig, error) || error.empty()) return 5;
    std::cout << "Two explicit clips mapped by bone name; fourteen rejection cases pass.\n";
}
