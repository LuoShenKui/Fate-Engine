#include "native_project.h"
#include "native_project_files.h"

#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string_view>

std::string ReadNativeSourceFile(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    if (!stream)
    {
        throw std::runtime_error("cannot open " + file.string());
    }
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

namespace
{
using nlohmann::json;
using std::filesystem::path;

json ParseSource(const std::string& bytes, const path& file)
{
    try
    {
        return json::parse(bytes);
    }
    catch (const json::exception& ex)
    {
        throw std::runtime_error(file.string() + ": " + ex.what());
    }
}

std::string ReadSource(const path& file,NativeProjectFileAccess* gate)
{
    if (gate) gate->BeforeRead(file);
    auto bytes=ReadNativeSourceFile(file);
    if (gate) gate->AfterRead(file,bytes);
    return bytes;
}

json ReadJson(const path& file,NativeProjectFileAccess* gate)
{
    return ParseSource(ReadSource(file,gate),file);
}

path Resolve(const path& document, const std::string& reference)
{
    const auto relative = std::filesystem::u8path(reference);
    if (relative.empty() || relative.has_root_path())
    {
        throw std::runtime_error(document.string() + ": expected a relative path");
    }
    return (document.parent_path() / relative).lexically_normal();
}

std::array<float, 3> ParsePosition(const json& position)
{
    if (!position.is_array() || position.size() != 3)
    {
        throw std::runtime_error("expected three position coordinates in meters");
    }
    const auto result = position.get<std::array<float, 3>>();
    if (!std::ranges::all_of(result, [](float coordinate) { return std::isfinite(coordinate); }))
    {
        throw std::runtime_error("position coordinates must be finite");
    }
    return result;
}

std::string ReadVerified(const path& file, const json& claimed, std::size_t budget, const char* role, NativeProjectFileAccess* gate)
{
    const auto fail = [&](const char* reason) {
        return std::runtime_error(std::string(role) + " " + reason + ": " + file.string());
    };
    if (gate) gate->BeforeRead(file);
    std::ifstream stream(file,std::ios::binary);
    if (!stream) throw fail("could not be opened");
    std::array<char,8192> block{};
    std::string bytes;
    do
    {
        stream.read(block.data(),static_cast<std::streamsize>(block.size()));
        const auto got = static_cast<std::size_t>(stream.gcount());
        if (got > budget-bytes.size()) throw fail("over import budget");
        bytes.append(block.data(),got);
    } while (stream);
    if (stream.bad() || !stream.eof()) throw fail("read failed");
    if (claimed != picosha2::hash256_hex_string(bytes.begin(),bytes.end()))
        throw fail("checksum mismatch");
    if (gate) gate->AfterRead(file,bytes);
    return bytes;
}

void RequireVersionOne(const json& document, const char* label)
{
    if (document.at("version") != 1)
    {
        throw std::runtime_error(std::string(label) + ": unsupported version");
    }
}

ProjectBrick LoadBrick(const json& step, const json& locked_packages, const path& lockfile_path,NativeProjectFileAccess* gate)
{
    const auto selector = step.at("brick").get<std::string>();
    const json* selected = nullptr;
    path directory;
    for (const auto& entry : locked_packages)
    {
        const auto& source = entry.at("source");
        const auto uri = source.at("uri").get<std::string>();
        constexpr std::string_view file_scheme = "file://";
        if (source.at("type") != "dir" || !uri.starts_with(file_scheme))
        {
            if (entry.at("package") == selector)
            {
                throw std::runtime_error(selector + ": expected a local locked directory source");
            }
            continue;
        }
        const auto candidate = Resolve(lockfile_path, uri.substr(file_scheme.size()));
        if (entry.at("package") == selector || candidate.filename() == selector)
        {
            if (selected != nullptr)
            {
                throw std::runtime_error(selector + ": ambiguous locked Brick");
            }
            selected = &entry;
            directory = candidate;
        }
    }
    if (selected == nullptr)
    {
        throw std::runtime_error(selector + ": missing local directory entry in Brick lockfile");
    }
    const auto manifest_path = directory / "manifest.json";
    const auto brick_digest = selected->at("checksum").get<std::string>();
    if (!brick_digest.starts_with("sha256:"))
        throw std::runtime_error(manifest_path.string() + ": expected an SHA-256 Brick manifest checksum");
    const auto manifest = ParseSource(ReadVerified(manifest_path,brick_digest.substr(7),
        1024U*1024U,"Brick manifest",gate),manifest_path);
    const auto& compatibility = selected->at("compat");
    if (manifest.at("id") != selected->at("package") ||
        manifest.at("version") != selected->at("version") ||
        manifest.at("license") != selected->at("license") ||
        manifest.at("engine_compat") != compatibility.at("engine") ||
        manifest.at("contract_version") != compatibility.at("contract") ||
        compatibility.at("contract") != "0.1" || compatibility.at("engine") != ">=0.1.0")
    {
        throw std::runtime_error(manifest_path.string() + ": Brick identity or compatibility mismatch");
    }
    if (!manifest.at("dependencies").empty() ||
        (manifest.contains("asset_dependencies") && !manifest.at("asset_dependencies").empty()))
    {
        throw std::runtime_error(manifest_path.string() + ": transitive Brick dependencies are not supported by this loader");
    }

    ProjectBrick brick{manifest.at("id").get<std::string>(), manifest.at("version").get<std::string>(), std::nullopt};
    const auto& params = step.at("params");
    if (!params.is_object())
    {
        throw std::runtime_error(selector + ": Recipe params must be an object");
    }
    if (brick.id == "fate.door.basic")
    {
        if (!std::ranges::all_of(params.items(), [](const auto& item) { return item.key() == "locked"; }))
        {
            throw std::runtime_error(selector + ": only the locked parameter is supported");
        }
        const auto& fallback = manifest.at("params").at("locked").at("default");
        brick.locked = params.value("locked", fallback.get<bool>());
        if (step.contains("position_meters"))
        {
            brick.position = ParsePosition(step.at("position_meters"));
        }
    }
    else if (!params.empty())
    {
        throw std::runtime_error(selector + ": runtime parameters are not supported for this Brick");
    }
    return brick;
}
CharacterMotionClip ReadNativeMotion(const std::filesystem::path& project_path, const nlohmann::json& binding,
    const SkinnedCharacter& character,NativeProjectFileAccess* gate)
{
    const auto motion_path = Resolve(project_path, binding.at("path").get<std::string>());
    const auto motion = ParseSource(ReadVerified(motion_path,binding.at("sha256"),64U*1024U*1024U,
        "Character motion",gate),motion_path);
    RequireVersionOne(motion, "Character motion");
    CharacterMotionClip clip{};
    clip.duration_seconds = motion.at("duration_seconds").get<float>();
    const auto& tracks = motion.at("tracks");
    if (!std::isfinite(clip.duration_seconds) || clip.duration_seconds <= 0 ||
        clip.duration_seconds > 120.F || !tracks.is_array() || tracks.empty() ||
        tracks.size() > character.node_names.size())
        throw std::runtime_error("Invalid native character motion duration or track count.");
    const auto& names = character.node_names;
    for (const auto& item : tracks)
    {
        const auto name = item.at("node").get<std::string>();
        const auto it = std::ranges::find(names, name);
        if (name.empty() || it == names.end() || std::find(it+1,names.end(),name) != names.end())
            throw std::runtime_error("Character motion node must resolve uniquely: " + name);
        CharacterRotationTrack assembled{static_cast<std::uint32_t>(it-names.begin()), {}};
        const auto& keys = item.at("rotation_xyzw");
        if (!keys.is_array() || keys.empty() || keys.size() > 240)
            throw std::runtime_error("Character motion key count is out of bounds.");
        for (const auto& key : keys)
        {
            if (!key.is_array() || key.size() != 5 ||
                !std::ranges::all_of(key, [](const auto& value) { return value.is_number(); }))
                throw std::runtime_error("Character motion key must be [seconds,x,y,z,w].");
            assembled.keys.push_back({key.at(0).get<float>(),
                {key.at(1).get<float>(),key.at(2).get<float>(),key.at(3).get<float>(),key.at(4).get<float>()}});
        }
        clip.tracks.push_back(std::move(assembled));
    }
    return clip;
}

}

const NativeFidelityProfile* NativeProject::SelectedFidelity() const
{
    return active_fidelity && *active_fidelity < fidelity_profiles.size() ?
        &fidelity_profiles[*active_fidelity] : nullptr;
}

static std::optional<NativeProject> LoadNativeProjectImpl(const char* input,std::string& error,NativeProjectSource* source,
    NativeProjectFileAccess* gate)
{
    try
    {
        const auto project_path = std::filesystem::absolute(std::filesystem::u8path(input));
        const auto project_bytes = ReadSource(project_path,gate);
        const auto project = ParseSource(project_bytes, project_path);
        RequireVersionOne(project, "Fate Project");
        const auto recipe_path = Resolve(project_path, project.at("recipe").get<std::string>());
        const auto recipe_bytes = ReadSource(recipe_path,gate);
        const auto recipe = ParseSource(recipe_bytes, recipe_path);
        RequireVersionOne(recipe, "Recipe");
        const auto lockfile_path = Resolve(project_path, project.at("brick_lockfile").get<std::string>());
        const auto lockfile = ReadJson(lockfile_path,gate);
        RequireVersionOne(lockfile, "Brick lockfile");
        if (!recipe.at("steps").is_array() || !lockfile.at("packages").is_array())
        {
            throw std::runtime_error("expected Recipe steps and locked packages arrays");
        }

        NativeProject result;
        result.recipe_id = recipe.at("id").get<std::string>();
        result.recipe_sha256 = picosha2::hash256_hex_string(recipe_bytes.begin(),recipe_bytes.end());
        if (project.contains("anime_ramp_profile"))
        {
            const auto ramp=Resolve(project_path,project.at("anime_ramp_profile").get<std::string>());
            result.anime_ramp=gate ? ParseAnimeRampProfile(ReadSource(ramp,gate),ramp) : ReadAnimeRampProfile(ramp);
        }
        if (project.contains("fidelity"))
        {
            const auto& group = project.at("fidelity");
            const auto& presets = group.at("presets");
            const auto default_id = group.at("default").get<std::string>();
            if (!presets.is_array() || presets.empty() || presets.size() > 16)
                throw std::runtime_error("Expected one to sixteen fidelity presets.");
            for (const auto& ref : presets)
            {
                const auto file = Resolve(project_path,ref.at("path").get<std::string>());
                const auto preset = ParseSource(ReadVerified(file,ref.at("sha256"),1024U*1024U,
                    "Fidelity preset",gate),file);
                RequireVersionOne(preset,"Fidelity preset");
                const auto& flags = preset.at("features");
                const auto ramp_file = Resolve(file,preset.at("ramp").get<std::string>());
                auto ramp = ParseAnimeRampProfile(ReadVerified(ramp_file,preset.at("ramp_sha256"),
                    1024U*1024U,"Fidelity ramp",gate),ramp_file);
                NativeFidelityProfile profile{preset.at("id").get<std::string>(),
                    preset.at("label").get<std::string>(),std::move(ramp),ParsePosition(preset.at("key_light")),
                    flags.at("outline").get<bool>(),flags.at("eye").get<bool>(),
                    flags.at("hair").get<bool>(),flags.at("face").get<bool>(),{},
                    ref.at("sha256").get<std::string>(),preset.at("ramp_sha256").get<std::string>()};
                if (preset.contains("actor_key_light"))
                {
                    const auto direction=ParsePosition(preset.at("actor_key_light"));
                    const auto length=std::hypot(direction[0],direction[1],direction[2]);
                    if (!std::isfinite(length) || length<0.001F)
                        throw std::runtime_error("Native Fidelity actor key light must have a finite nonzero direction.");
                    profile.actor_key_light=direction;
                }
                if (preset.contains("viewport_samples"))
                {
                    const auto& samples = preset.at("viewport_samples");
                    if (!samples.is_number_integer() || (samples!=1 && samples!=4))
                        throw std::runtime_error("Native viewport samples must be 1 or 4.");
                    profile.viewport_samples = samples.get<unsigned>();
                }
                if (preset.contains("actor_outline"))
                {
                    const auto& outline = preset.at("actor_outline");
                    const auto width = [&](const char* role) {
                        const auto value = outline.at(role).get<float>();
                        if (!std::isfinite(value) || value < 0.F || value > 6.F)
                            throw std::runtime_error("Actor outline width must be 0 to 6 target pixels.");
                        return value;
                    };
                    profile.actor_outline = {width("shadow_pixels"),width("lit_pixels"),
                        ParsePosition(outline.at("linear_ink"))};
                    if (!std::ranges::all_of(profile.actor_outline.linear_ink,
                            [](float value){ return value >= 0.F && value <= 1.F; }))
                        throw std::runtime_error("Actor outline linear RGB must be in the unit range.");
                }
                const auto length = std::hypot(profile.key_light[0],profile.key_light[1],profile.key_light[2]);
                if (profile.id.empty() || profile.label.empty() || !std::isfinite(length) || length < 0.001F ||
                    std::ranges::find(result.fidelity_profiles,profile.id,&NativeFidelityProfile::id) != result.fidelity_profiles.end())
                    throw std::runtime_error("Ambiguous or invalid native fidelity preset.");
                if (profile.id == default_id) result.active_fidelity = result.fidelity_profiles.size();
                result.fidelity_profiles.push_back(std::move(profile));
            }
            if (!result.active_fidelity) throw std::runtime_error("Default fidelity preset is not declared.");
        }
        if (recipe.contains("player_spawn_meters"))
        {
            result.player_spawn = ParsePosition(recipe.at("player_spawn_meters"));
        }
        for (const auto& step : recipe.at("steps"))
        {
            result.bricks.push_back(LoadBrick(step, lockfile.at("packages"), lockfile_path,gate));
        }

        if (project.contains("character"))
        {
            const auto& placement = project.at("character");
            const auto manifest_path = Resolve(project_path, placement.at("asset_manifest").get<std::string>());
            const auto manifest = ReadJson(manifest_path,gate);
            const auto& compatibility = manifest.at("compatibility");
            const auto& runtime = manifest.at("runtime");
            if (runtime.at("format") != "glb" || manifest.at("license").at("id").get<std::string>().empty() ||
                compatibility.at("engine") != ">=0.1.0" || compatibility.at("fate_asset_protocol") != ">=0.1 <0.2" ||
                !manifest.at("dependencies").empty())
                throw std::runtime_error("Unsupported native character metadata or compatibility.");
            const auto source_path = Resolve(manifest_path, runtime.at("entry").get<std::string>());
            const auto source = ReadVerified(source_path,runtime.at("sha256"),128U*1024U*1024U,"Character GLB",gate);
            auto character = LoadSkinnedCharacterBytes(source,error);
            if (!character) return std::nullopt;
            result.character_runtime_sha256 = runtime.at("sha256").get<std::string>();
            if (placement.contains("material_profile"))
            {
                const auto& link = placement.at("material_profile");
                const auto profile_path = Resolve(project_path,link.at("path").get<std::string>());
                const auto profile = ParseSource(ReadVerified(profile_path,link.at("sha256"),8U*1024U*1024U,
                    "Character material profile",gate),profile_path);
                result.character_material_sha256 = link.at("sha256").get<std::string>();
                RequireVersionOne(profile,"Character material profile");
                const auto& slots = profile.at("materials");
                if (!slots.is_object() || slots.size() != character->materials.size())
                    throw std::runtime_error("Character material profile must explicitly cover the imported slots.");
                std::vector<std::string> seen;
                for (auto& material : character->materials)
                {
                    if (material.name.empty() || std::ranges::find(seen,material.name) != seen.end())
                        throw std::runtime_error("Character material slot names are missing or ambiguous.");
                    seen.push_back(material.name);
                    const auto& authored = slots.at(material.name);
                    material.semantic = authored.at("semantic").get<std::string>();
                    material.region = authored.value("region",std::string{});
                    material.eye_catchlight = authored.value("eye_catchlight",0.0F);
                    material.outline_width_scale = authored.value("outline_width_scale",1.0F);
                    material.hair_cutout_mips = authored.value("hair_cutout_mips",false);
                    if (material.hair_cutout_mips && (material.semantic != "Hair" ||
                            material.alpha != CharacterMaterial::Alpha::Mask || !material.base_texture ||
                            !(material.alpha_cutoff > 0 && material.alpha_cutoff < material.base_color[3])))
                        throw std::runtime_error("Hair cutout mips require a textured masked Hair slot with a valid cutoff: " + material.name);
                    if (!std::isfinite(material.outline_width_scale) || material.outline_width_scale < 0.F ||
                        material.outline_width_scale > 2.F)
                        throw std::runtime_error("Invalid outline scale on character material slot " + material.name);
                    constexpr std::array<std::string_view, 5> allowed{"Generic","Eye","Skin","Hair","Cloth"};
                    if (std::ranges::find(allowed,material.semantic) == allowed.end() ||
                        material.region.size() > 32 || !std::isfinite(material.eye_catchlight) ||
                        material.eye_catchlight < 0 || material.eye_catchlight > 1 ||
                        (material.eye_catchlight > 0 && (material.semantic != "Eye" ||
                            material.alpha != CharacterMaterial::Alpha::Blend || !material.base_texture)))
                        throw std::runtime_error("Unsupported authored character detail on slot " + material.name);
                    if (authored.contains("hair_band"))
                    {
                        const auto& hair = authored.at("hair_band");
                        const auto name = hair.at("image").get<std::string>();
                        const auto& images = character->images;
                        const auto image = std::ranges::find(images, name, &CharacterImage::name);
                        auto& band = material.hair_band;
                        band = {hair.at("center").get<float>(),hair.at("width").get<float>(),
                            hair.at("softness").get<float>(),hair.at("strength").get<float>()};
                        if (material.semantic != "Hair" || name.empty() || image == images.end() ||
                            std::find_if(image+1,images.end(),[&](const auto& v) { return v.name == name; }) != images.end() ||
                            !std::ranges::all_of(band,[](float v){ return std::isfinite(v) && v >= 0 && v <= 1; }) ||
                            band[1] <= 0 || band[2] > band[1])
                            throw std::runtime_error("Invalid authored hair band on slot " + material.name);
                        material.hair_image = static_cast<std::uint32_t>(image - images.begin());
                    }
                    if (authored.contains("face_field"))
                    {
                        const auto& input = authored.at("face_field");
                        const auto& names = character->node_names;
                        const auto head_name = input.at("head").get<std::string>();
                        const auto head = std::ranges::find(names,head_name);
                        CharacterFaceField field{};
                        field.shadow_fill_luma = input.value("shadow_fill_luma",0.F);
                        if (!std::isfinite(field.shadow_fill_luma) || field.shadow_fill_luma < 0.F ||
                            field.shadow_fill_luma > 0.85F)
                            throw std::runtime_error("Invalid face shadow fill luminance.");
                        field.parameters = {input.at("softness").get<float>(),input.at("seam").get<float>(),
                            input.at("shadow").get<float>(),input.at("light").get<float>()};
                        if (material.semantic != "Skin" || material.region != "Face" || head_name.empty() ||
                            head == names.end() || std::find(head+1,names.end(),head_name) != names.end() ||
                            !std::ranges::all_of(field.parameters,[](float v){return std::isfinite(v)&&v>=0&&v<=1;}) ||
                            field.parameters[1] <= 0 || field.parameters[2] >= field.parameters[3])
                            throw std::runtime_error("Invalid authored character face field.");
                        field.head = static_cast<std::uint32_t>(head - names.begin());
                        const auto png_path = Resolve(profile_path,input.at("png").get<std::string>());
                        const auto bytes = ReadVerified(png_path,input.at("sha256"),1024U*1024U,"Face field image",gate);
                        constexpr std::array<unsigned char,8> signature{137,80,78,71,13,10,26,10};
                        if (bytes.size() < signature.size() || !std::equal(signature.begin(),signature.end(),bytes.begin(),
                            [](unsigned char a, char b){return a==static_cast<unsigned char>(b);}))
                            throw std::runtime_error("Face field must be a linear PNG.");
                        field.image = static_cast<std::uint32_t>(character->images.size());
                        character->images.push_back({png_path.filename().string(),"image/png",{bytes.begin(),bytes.end()}});
                        material.face_field = field;
                    }
                    if (authored.contains("camera_correction"))
                    {
                        const auto& source=authored.at("camera_correction");
                        auto center=ParsePosition(source.at("center"));
                        auto radii=ParsePosition(source.at("radii"));
                        const float negative=source.at("negative_metres").get<float>();
                        const float positive=source.at("positive_metres").get<float>();
                        const auto displacement=[](float x){ return std::isfinite(x) && std::abs(x)<=0.008F; };
                        if (!material.face_field || material.alpha!=CharacterMaterial::Alpha::Opaque ||
                            !(center[0]>=0.03F && center[0]<=0.20F) || !displacement(negative) || !displacement(positive) ||
                            !std::ranges::all_of(radii,[](float v){return v>=0.025F && v<=0.10F;}))
                            throw std::runtime_error("Camera correction requires an opaque Face slot with a verified face field, bounded radii and at most 8 mm displacement.");
                        material.camera_correction=CharacterCameraCorrection{material.face_field->head,
                            center,radii,negative,positive};
                    }
                }
            }
            result.character = std::make_shared<SkinnedCharacter>(std::move(*character));
            result.character_position = ParsePosition(placement.at("position_meters"));
            const auto role = placement.value("binding", std::string("scene"));
            if (role != "scene" && role != "player")
                throw std::runtime_error("Character binding must be scene or player.");
            result.character_binds_player = role == "player";
            if (placement.contains("route_goal_meters"))
            {
                if (result.character_binds_player)
                    throw std::runtime_error("Authored navigation expects a scene-bound character, not player control.");
                result.character_route_goal = ParsePosition(placement.at("route_goal_meters"));
            }
            if (result.character_binds_player && !result.player_spawn)
                throw std::runtime_error("Player-bound character needs a Recipe player spawn.");
            if (placement.contains("motion"))
            {
                result.character_motion = std::make_shared<CharacterMotionClip>(
                    ReadNativeMotion(project_path, placement.at("motion"), *result.character,gate));
                result.character_motion_sha256 = placement.at("motion").at("sha256").get<std::string>();
            }
            if (placement.contains("locomotion"))
            {
                if ((!result.character_binds_player && !result.character_route_goal) || result.character_motion)
                    throw std::runtime_error("Locomotion needs a player or routed scene character, without a standalone motion.");
                const auto& modes = placement.at("locomotion");
                auto locomotion = std::make_shared<CharacterLocomotion>();
                locomotion->move_speed_mps = modes.at("move_speed_mps").get<float>();
                locomotion->blend_seconds = modes.at("blend_seconds").get<float>();
                if (!std::isfinite(locomotion->move_speed_mps) || locomotion->move_speed_mps < 0.1F ||
                    locomotion->move_speed_mps > 20.F || !std::isfinite(locomotion->blend_seconds) ||
                    locomotion->blend_seconds < 0.025F || locomotion->blend_seconds > 2.F)
                    throw std::runtime_error("Locomotion speed or blend duration is out of bounds.");
                const std::array labels{"idle","move","air"};
                for (std::size_t i = 0; i < labels.size(); ++i)
                    locomotion->clips[i] = ReadNativeMotion(project_path,modes.at(labels[i]),*result.character,gate);
                result.character_locomotion = std::move(locomotion);
            }
        }
        const auto asset_path = Resolve(project_path, project.at("asset_manifest").get<std::string>());
        const auto asset = ReadJson(asset_path,gate);
        result.asset_id = asset.at("asset").at("id").get<std::string>();
        const auto& runtime = asset.at("runtime");
        const auto& compatibility = asset.at("compatibility");
        if (runtime.at("format") != "glb" || asset.at("license").at("id").get<std::string>().empty() ||
            compatibility.at("engine") != ">=0.1.0" ||
            compatibility.at("fate_asset_protocol") != ">=0.1 <0.2" || !asset.at("dependencies").empty())
        {
            throw std::runtime_error(asset_path.string() + ": unsupported GLB asset metadata or compatibility");
        }
        const auto glb_path = Resolve(asset_path, runtime.at("entry").get<std::string>());
        // Keep a single immutable runtime snapshot: the bytes that pass the
        // asset digest gate must be the bytes cgltf decodes into room geometry.
        const auto glb_bytes = ReadSource(glb_path,gate);
        result.scene_runtime_sha256 = picosha2::hash256_hex_string(glb_bytes.begin(),glb_bytes.end());
        if (runtime.at("sha256") != result.scene_runtime_sha256)
        {
            throw std::runtime_error(glb_path.string() + ": GLB checksum mismatch; import a new verified asset revision");
        }
        auto geometry = LoadGlbGeometryBytes(glb_bytes,error);
        if (!geometry)
        {
            throw std::runtime_error(glb_path.string() + ": " + error);
        }
        result.geometry = std::move(*geometry);
        if (project.contains("door_use_feedback"))
        {
            const auto& style=project.at("door_use_feedback");
            RequireVersionOne(style,"Door use feedback");
            const auto open_color=ParsePosition(style.at("open_color"));
            const auto close_color=ParsePosition(style.at("close_color"));
            const auto unit=[](float channel) {return std::isfinite(channel) && channel>=0.F && channel<=1.F;};
            const auto seconds=style.at("seconds").get<float>();
            if (!std::ranges::all_of(open_color,unit) || !std::ranges::all_of(close_color,unit) ||
                !std::isfinite(seconds) || seconds<0.05F || seconds>2.F ||
                !std::ranges::any_of(result.bricks,[](const auto& brick){return brick.locked.has_value();}))
                throw std::runtime_error("Door use feedback requires an authored door, linear RGB in [0,1], and 0.05 to 2 seconds.");
            result.door_use_feedback=DoorUseFeedbackStyle{open_color,close_color,seconds};
        }
        if (source != nullptr)
        {
            *source = {project_path, project_bytes, recipe_path, recipe_bytes};
        }
        error.clear();
        return result;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return std::nullopt;
    }
}

std::optional<NativeProject> LoadNativeProject(const char* path,std::string& error,NativeProjectSource* source)
{
    return LoadNativeProjectImpl(path,error,source,nullptr);
}

std::optional<NativeProject> LoadNativeProjectWithFileAccess(const char* path,std::string& error,
    NativeProjectFileAccess& gate)
{
    return LoadNativeProjectImpl(path,error,nullptr,&gate);
}
