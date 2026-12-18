#include "scene_geometry.h"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <span>

namespace
{
bool AppendPrimitive(const cgltf_primitive& primitive, const std::array<float, 16>& matrix, SceneGeometry& result)
{
    const auto* positions = cgltf_find_accessor(&primitive, cgltf_attribute_type_position, 0);
    const auto* indices = primitive.indices;
    if (primitive.type != cgltf_primitive_type_triangles || primitive.has_draco_mesh_compression || primitive.targets_count != 0 ||
        positions == nullptr || positions->type != cgltf_type_vec3 ||
        (indices != nullptr && indices->is_sparse))
    {
        return false;
    }

    const auto base_vertex = result.positions.size() / 3;
    const auto index_count = indices == nullptr ? positions->count : indices->count;
    if (positions->count > static_cast<std::size_t>(std::numeric_limits<int>::max()) - base_vertex ||
        index_count == 0 || index_count % 3 != 0)
    {
        return false;
    }

    std::vector<float> local_positions(positions->count * 3);
    if (cgltf_accessor_unpack_floats(positions, local_positions.data(), local_positions.size()) != local_positions.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < local_positions.size(); i += 3)
    {
        const auto x = local_positions[i];
        const auto y = local_positions[i + 1];
        const auto z = local_positions[i + 2];
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            const float coordinate = matrix[axis] * x + matrix[axis + 4] * y + matrix[axis + 8] * z + matrix[axis + 12];
            if (!std::isfinite(coordinate))
            {
                return false;
            }
            result.positions.push_back(coordinate);
        }
    }

    const auto determinant = matrix[0] * (matrix[5] * matrix[10] - matrix[9] * matrix[6])
        - matrix[4] * (matrix[1] * matrix[10] - matrix[9] * matrix[2])
        + matrix[8] * (matrix[1] * matrix[6] - matrix[5] * matrix[2]);
    for (std::size_t i = 0; i < index_count; i += 3)
    {
        std::array<int, 3> triangle{};
        for (std::size_t corner = 0; corner < 3; ++corner)
        {
            const auto index = indices == nullptr ? i + corner : cgltf_accessor_read_index(indices, i + corner);
            if (index >= positions->count)
            {
                return false;
            }
            triangle[corner] = static_cast<int>(base_vertex + index);
        }
        // A mirrored instance must preserve the face orientation of its source mesh.
        if (determinant < 0)
        {
            std::swap(triangle[1], triangle[2]);
        }
        result.triangles.insert(result.triangles.end(), triangle.begin(), triangle.end());
    }
    return true;
}

bool AppendNode(const cgltf_node& node, SceneGeometry& geometry)
{
    if (node.mesh != nullptr)
    {
        if (node.skin != nullptr || node.has_mesh_gpu_instancing)
        {
            return false;
        }
        std::array<float, 16> matrix{};
        cgltf_node_transform_world(&node, matrix.data());
        const std::span primitives(node.mesh->primitives, node.mesh->primitives_count);
        if (std::ranges::any_of(primitives, [&](const auto& primitive) { return !AppendPrimitive(primitive, matrix, geometry); }))
        {
            return false;
        }
    }
    const std::span children(node.children, node.children_count);
    return std::ranges::all_of(children, [&](const auto* child) { return AppendNode(*child, geometry); });
}
}

namespace
{
std::optional<SceneGeometry> DecodeGlb(const cgltf_options& options, cgltf_data* parsed, std::string& error)
{
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, cgltf_free);
    if (data->file_type != cgltf_file_type_glb || data->extensions_required_count != 0 ||
        data->buffers_count != 1 || data->buffers[0].uri != nullptr)
    {
        error = "expected self-contained GLB with no required extensions";
        return std::nullopt;
    }
    if (cgltf_load_buffers(&options, data.get(), nullptr) != cgltf_result_success ||
        cgltf_validate(data.get()) != cgltf_result_success || data->scenes_count == 0)
    {
        error = "invalid GLB scene or buffer data";
        return std::nullopt;
    }

    const auto& scene = data->scene == nullptr ? data->scenes[0] : *data->scene;
    SceneGeometry geometry;
    for (std::size_t i = 0; i < scene.nodes_count; ++i)
    {
        if (!AppendNode(*scene.nodes[i], geometry))
        {
            error = "unsupported or invalid static triangle geometry";
            return std::nullopt;
        }
    }
    if (geometry.triangles.empty())
    {
        error = "scene contains no triangles";
        return std::nullopt;
    }
    error.clear();
    return geometry;
}
}

std::optional<SceneGeometry> LoadGlbGeometry(const char* path, std::string& error)
{
    cgltf_options options{};
    cgltf_data* parsed = nullptr;
    if (cgltf_parse_file(&options,path,&parsed) != cgltf_result_success)
    {
        error = "cannot read GLB";
        return std::nullopt;
    }
    return DecodeGlb(options,parsed,error);
}

std::optional<SceneGeometry> LoadGlbGeometryBytes(std::string_view bytes, std::string& error)
{
    cgltf_options options{};
    cgltf_data* parsed = nullptr;
    if (cgltf_parse(&options,bytes.data(),bytes.size(),&parsed) != cgltf_result_success)
    {
        error = "cannot decode verified GLB bytes";
        return std::nullopt;
    }
    return DecodeGlb(options,parsed,error);
}
