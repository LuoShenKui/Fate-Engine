#include "native_skinned_character.h"
#include <cgltf.h>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <filesystem>
#include <map>
#include <memory>
#include <numeric>
#include <numbers>

namespace
{
constexpr CharacterMatrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
constexpr std::size_t max_nodes = 65536, max_primitives = 4096, max_vertices = 4000000, max_indices = 12000000;

std::string DecodeGltfText(const char* value)
{
    std::string decoded = value ? value : "";
    if (!decoded.empty()) decoded.resize(cgltf_decode_string(decoded.data()));
    return decoded;
}

bool Finite(const auto& values)
{
    return std::ranges::all_of(values, [](float value) { return std::isfinite(value); });
}

std::array<float, 3> TransformPoint(const CharacterMatrix& m, const std::array<float, 3>& p)
{
    return {m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12],
        m[1]*p[0]+m[5]*p[1]+m[9]*p[2]+m[13],
        m[2]*p[0]+m[6]*p[1]+m[10]*p[2]+m[14]};
}

struct VertexStreams
{
    // Pointer identity is used only for the lifetime of the cgltf document.
    using Key = std::array<std::size_t, 6>;
    std::map<Key, std::uint32_t> ids;
};
bool AppendPrimitive(const cgltf_data& data, const cgltf_node& node, const cgltf_primitive& source,
    SkinnedCharacter& model, VertexStreams& streams, std::size_t& remaining_vertices, std::size_t& remaining_indices,
    SkinnedPrimitive& result)
{
    const auto* pos = cgltf_find_accessor(&source, cgltf_attribute_type_position, 0);
    const auto* normal = cgltf_find_accessor(&source, cgltf_attribute_type_normal, 0);
    const auto* uv = cgltf_find_accessor(&source, cgltf_attribute_type_texcoord, 0);
    const auto* joints = cgltf_find_accessor(&source, cgltf_attribute_type_joints, 0);
    const auto* weights = cgltf_find_accessor(&source, cgltf_attribute_type_weights, 0);
    if (source.type != cgltf_primitive_type_triangles || !source.indices || !pos || !joints || !weights ||
        cgltf_find_accessor(&source, cgltf_attribute_type_joints, 1) ||
        cgltf_find_accessor(&source, cgltf_attribute_type_weights, 1) ||
        pos->type != cgltf_type_vec3 || pos->component_type != cgltf_component_type_r_32f ||
        joints->type != cgltf_type_vec4 || weights->type != cgltf_type_vec4 ||
        joints->normalized ||
        (joints->component_type != cgltf_component_type_r_8u && joints->component_type != cgltf_component_type_r_16u) ||
        (weights->component_type != cgltf_component_type_r_32f &&
            (!weights->normalized || (weights->component_type != cgltf_component_type_r_8u &&
                weights->component_type != cgltf_component_type_r_16u))) ||
        (normal && (normal->count != pos->count || normal->type != cgltf_type_vec3)) ||
        (uv && (uv->count != pos->count || uv->type != cgltf_type_vec2)) ||
        !pos->count || pos->count != joints->count || pos->count != weights->count ||
        !source.indices->count ||
        source.indices->count % 3 || source.indices->count > remaining_indices ||
        source.indices->is_sparse || !source.indices->buffer_view ||
        source.indices->type != cgltf_type_scalar ||
        (source.indices->component_type != cgltf_component_type_r_8u &&
            source.indices->component_type != cgltf_component_type_r_16u &&
            source.indices->component_type != cgltf_component_type_r_32u)) return false;

    result.node = static_cast<std::uint32_t>(&node - data.nodes);
    result.skin = static_cast<std::uint32_t>(node.skin - data.skins);
    if (source.material)
        result.material = static_cast<std::uint32_t>(source.material - data.materials);
    const auto palette_size = model.skins[result.skin].size();
    const VertexStreams::Key key{static_cast<std::size_t>(pos - data.accessors),
        static_cast<std::size_t>(joints - data.accessors), static_cast<std::size_t>(weights - data.accessors), result.skin,
        normal ? static_cast<std::size_t>(normal - data.accessors) : SIZE_MAX,
        uv ? static_cast<std::size_t>(uv - data.accessors) : SIZE_MAX};
    const auto [stream, inserted] = streams.ids.try_emplace(key, static_cast<std::uint32_t>(model.vertex_streams.size()));
    result.vertex_stream = stream->second;
    if (inserted)
    {
        if (pos->count > remaining_vertices) return false;
        auto& vertices = model.vertex_streams.emplace_back(pos->count);
        for (std::size_t i = 0; i < pos->count; ++i)
        {
            auto& v = vertices[i];
            std::array<cgltf_uint, 4> j{};
            if (!cgltf_accessor_read_float(pos, i, v.position.data(), 3) || !Finite(v.position) ||
                !cgltf_accessor_read_uint(joints, i, j.data(), 4) ||
                !cgltf_accessor_read_float(weights, i, v.weights.data(), 4) || !Finite(v.weights)) return false;
            if (normal && (!cgltf_accessor_read_float(normal, i, v.normal.emplace().data(), 3) || !Finite(*v.normal)))
                return false;
            if (uv && (!cgltf_accessor_read_float(uv, i, v.uv0.emplace().data(), 2) || !Finite(*v.uv0)))
                return false;
            const auto total = std::accumulate(v.weights.begin(), v.weights.end(), 0.0F);
            if (!std::isfinite(total) || total <= 0.0F || std::abs(total - 1.0F) > 0.02F) return false;
            for (std::size_t k = 0; k < 4; ++k)
            {
                if (j[k] >= palette_size || v.weights[k] < 0) return false;
                v.joints[k] = j[k];
                v.weights[k] /= total;
            }
        }
        remaining_vertices -= pos->count;
    }
    result.indices.reserve(source.indices->count);
    for (std::size_t i = 0; i < source.indices->count; ++i)
    {
        const auto index = cgltf_accessor_read_index(source.indices, i);
        if (index >= pos->count) return false;
        result.indices.push_back(static_cast<std::uint32_t>(index));
    }
    remaining_indices -= source.indices->count;
    return true;
}
}

namespace
{
std::optional<SkinnedCharacter> DecodeCharacter(const cgltf_options& options, cgltf_data* raw, std::string& error)
{
    const auto reject = [&](const char* reason) -> std::optional<SkinnedCharacter> {
        error = reason;
        return std::nullopt;
    };
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
    if (data->file_type != cgltf_file_type_glb || data->buffers_count != 1 || data->buffers[0].uri ||
        !data->nodes_count || data->nodes_count > max_nodes || !data->skins_count ||
        data->skins_count > max_primitives || data->materials_count > max_primitives ||
        cgltf_load_buffers(&options, raw, nullptr) != cgltf_result_success ||
        cgltf_validate(raw) != cgltf_result_success) return reject("Unsupported embedded GLB or invalid glTF references.");
    SkinnedCharacter model;
    // VRM 0.x (extension "VRM") faces -Z, unlike VRM 1.0 and the glTF default.
    for (std::size_t i = 0; i < data->data_extensions_count; ++i)
        if (const auto* name = data->data_extensions[i].name; name && std::string_view(name) == "VRM")
            model.faces_negative_z = true;
    model.node_names.reserve(data->nodes_count);
    model.node_parents.resize(data->nodes_count);
    model.bind_local.resize(data->nodes_count);
    model.bind_world.resize(data->nodes_count);
    for (std::size_t i = 0; i < data->nodes_count; ++i)
    {
        const auto& node = data->nodes[i];
        model.node_names.push_back(DecodeGltfText(node.name));
        if (node.parent) model.node_parents[i] = static_cast<std::uint32_t>(node.parent - data->nodes);
        cgltf_node_transform_local(&node, model.bind_local[i].data());
        cgltf_node_transform_world(&node, model.bind_world[i].data());
        if (!Finite(model.bind_local[i]) || !Finite(model.bind_world[i])) return reject("Invalid bind transform.");
    }
    model.skins.resize(data->skins_count);
    std::size_t remaining_joints = max_nodes;
    for (std::size_t i = 0; i < data->skins_count; ++i)
    {
        const auto& s = data->skins[i];
        const auto* inverse = s.inverse_bind_matrices;
        if (!s.joints_count || s.joints_count > remaining_joints ||
            (inverse && (inverse->count != s.joints_count || inverse->type != cgltf_type_mat4 ||
                inverse->component_type != cgltf_component_type_r_32f))) return reject("Invalid skin palette.");
        remaining_joints -= s.joints_count;
        for (std::size_t j = 0; j < s.joints_count; ++j)
        {
            SkinJoint joint{static_cast<std::uint32_t>(s.joints[j] - data->nodes), identity};
            if (joint.node >= data->nodes_count ||
                (inverse && (!cgltf_accessor_read_float(inverse, j, joint.inverse_bind.data(), 16) ||
                    !Finite(joint.inverse_bind)))) return reject("Invalid joint or inverse bind transform.");
            model.skins[i].push_back(joint);
        }
    }
    if (data->images_count > 1024 || data->textures_count > 1024)
        return reject("Character texture count exceeds the import budget.");
    std::size_t byte_budget = 128U * 1024U * 1024U;
    for (std::size_t i = 0; i < data->images_count; ++i)
    {
        const auto& source = data->images[i];
        const auto mime = DecodeGltfText(source.mime_type);
        if (source.uri || !source.buffer_view || (mime != "image/png" && mime != "image/jpeg") ||
            !source.buffer_view->size || source.buffer_view->size > byte_budget)
        {
            error = "Expected an embedded PNG or JPEG character image at " + std::to_string(i) +
                ": mime=" + mime + " uri=" + (source.uri ? source.uri : "<absent>") +
                " bytes=" + std::to_string(source.buffer_view ? source.buffer_view->size : 0) + ".";
            return std::nullopt;
        }
        const auto* bytes = cgltf_buffer_view_data(source.buffer_view);
        if (!bytes) return reject("Missing embedded character image bytes.");
        const auto size = source.buffer_view->size;
        constexpr std::array<std::uint8_t, 8> png{137,80,78,71,13,10,26,10};
        if ((mime == "image/png" && (size < png.size() || !std::equal(png.begin(), png.end(), bytes))) ||
            (mime == "image/jpeg" && (size < 3 || bytes[0] != 0xff || bytes[1] != 0xd8 || bytes[2] != 0xff)))
            return reject("Embedded image signature does not match its media type.");
        model.images.push_back({DecodeGltfText(source.name), mime, {bytes, bytes + size}});
        byte_budget -= size;
    }
    for (std::size_t i = 0; i < data->textures_count; ++i)
    {
        const auto& t = data->textures[i];
        if (!t.image || t.has_basisu || t.has_webp) return reject("Unsupported character texture reference.");
        model.textures.push_back({static_cast<std::uint32_t>(t.image - data->images),
            t.sampler ? t.sampler->wrap_s : cgltf_wrap_mode_repeat,
            t.sampler ? t.sampler->wrap_t : cgltf_wrap_mode_repeat,
            t.sampler ? t.sampler->min_filter : cgltf_filter_type_undefined,
            t.sampler ? t.sampler->mag_filter : cgltf_filter_type_undefined});
    }
    for (std::size_t i = 0; i < data->materials_count; ++i)
    {
        const auto& m = data->materials[i];
        const auto& color = m.pbr_metallic_roughness.base_color_factor;
        CharacterMaterial result{DecodeGltfText(m.name), {color[0],color[1],color[2],color[3]}, {}, 0, m.alpha_cutoff,
            m.alpha_mode == cgltf_alpha_mode_mask ? CharacterMaterial::Alpha::Mask :
            m.alpha_mode == cgltf_alpha_mode_blend ? CharacterMaterial::Alpha::Blend : CharacterMaterial::Alpha::Opaque, "Generic", "", 0.0F, {}, {}, {}};
        const auto& binding = m.pbr_metallic_roughness.base_color_texture;
        if (const auto* texture = binding.texture)
        {
            if (binding.texcoord != 0 || binding.has_transform)
                return reject("Character base texture requires unsupported UV transform or set.");
            result.base_texture = static_cast<std::uint32_t>(texture - data->textures);
            result.base_texcoord = static_cast<std::uint32_t>(binding.texcoord);
        }
        if (!Finite(result.base_color) || !std::isfinite(result.alpha_cutoff)) return reject("Invalid material factor.");
        model.materials.push_back(std::move(result));
    }
    VertexStreams streams;
    std::size_t remaining_vertices = max_vertices, remaining_indices = max_indices;
    for (std::size_t n = 0; n < data->nodes_count; ++n)
    {
        const auto& node = data->nodes[n];
        if (!node.mesh || !node.skin) continue;
        for (std::size_t p = 0; p < node.mesh->primitives_count; ++p)
        {
            SkinnedPrimitive primitive{};
            if (model.primitives.size() >= max_primitives ||
                !AppendPrimitive(*data, node, node.mesh->primitives[p], model, streams, remaining_vertices, remaining_indices, primitive))
            {
                error = "Unsupported or invalid skinned primitive " + std::to_string(p) +
                    " at node " + std::to_string(n) + ".";
                return std::nullopt;
            }
            model.primitives.push_back(std::move(primitive));
        }
    }
    if (model.primitives.empty()) return reject("No skinned mesh.");
    error.clear();
    return model;
}

}
std::optional<SkinnedCharacter> LoadSkinnedCharacter(const char* path, std::string& error)
{
    const auto reject = [&](const char* reason) -> std::optional<SkinnedCharacter> {
        error = reason;
        return std::nullopt;
    };
    std::error_code io_error;
    if (!path) return reject("Character file missing.");
    const std::string source(path);
    const std::filesystem::path filesystem_path(std::u8string(source.begin(), source.end()));
    if (std::filesystem::file_size(filesystem_path, io_error) > 128U * 1024U * 1024U || io_error)
        return reject("Character file missing or over the 128 MiB import budget.");
    cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (!path || cgltf_parse_file(&options, path, &raw) != cgltf_result_success)
        return reject("Cannot parse embedded GLB character.");
    return DecodeCharacter(options,raw,error);
}

std::optional<SkinnedCharacter> LoadSkinnedCharacterBytes(std::string_view bytes, std::string& error)
{
    if (bytes.empty() || bytes.size() > 128U * 1024U * 1024U)
    {
        error = "Character file missing or over the 128 MiB import budget.";
        return std::nullopt;
    }
    cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse(&options,bytes.data(),bytes.size(),&raw) != cgltf_result_success)
    {
        error = "Cannot parse verified embedded GLB character.";
        return std::nullopt;
    }
    return DecodeCharacter(options,raw,error);
}

std::optional<std::array<float, 3>> SkinPosition(const SkinVertex& vertex,
    std::span<const SkinJoint> palette, std::span<const CharacterMatrix> pose_world)
{
    std::array<float, 3> p{};
    for (std::size_t i = 0; i < vertex.joints.size(); ++i)
    {
        if (vertex.joints[i] >= palette.size()) return std::nullopt;
        const auto& joint = palette[vertex.joints[i]];
        if (joint.node >= pose_world.size()) return std::nullopt;
        const auto via_joint = TransformPoint(pose_world[joint.node], TransformPoint(joint.inverse_bind, vertex.position));
        for (std::size_t channel = 0; channel < p.size(); ++channel)
            p[channel] += via_joint[channel] * vertex.weights[i];
    }
    return Finite(p) ? std::optional(p) : std::nullopt;
}

float CharacterFacingYaw(bool faces_negative_z, float world_x, float world_z)
{
    return std::atan2(world_x,world_z) + (faces_negative_z ? std::numbers::pi_v<float> : 0.0F);
}
