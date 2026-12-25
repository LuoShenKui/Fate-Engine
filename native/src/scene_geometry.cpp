#include "scene_geometry.h"
#include "static_texture_mips.h"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <span>
#include <string_view>
#include <unordered_map>

namespace
{
struct StaticImageCache
{
    std::unordered_map<const cgltf_image*,std::shared_ptr<const SceneGeometry::EmbeddedImage>> images;
    std::size_t remaining=128U*1024U*1024U;
};
SceneGeometry::Wrap DecodeWrap(cgltf_wrap_mode mode)
{
    return mode==cgltf_wrap_mode_clamp_to_edge ? SceneGeometry::Wrap::Clamp :
        mode==cgltf_wrap_mode_mirrored_repeat ? SceneGeometry::Wrap::Mirror : SceneGeometry::Wrap::Repeat;
}
bool AppendPaint(const cgltf_primitive& primitive, std::size_t first_index, std::size_t base_vertex,
    std::size_t vertex_count, SceneGeometry& result, StaticImageCache& cache)
{
    const auto* material=primitive.material;
    if (!material || !material->has_pbr_metallic_roughness || material->alpha_mode==cgltf_alpha_mode_mask)
        return true;
    const auto& pbr=material->pbr_metallic_roughness;
    const auto& factor=pbr.base_color_factor;
    SceneGeometry::ColorRange paint{first_index,result.triangles.size(),{factor[0],factor[1],factor[2]}};
    paint.blended=material->alpha_mode==cgltf_alpha_mode_blend;
    if (paint.blended)
    {
        paint.alpha=factor[3];
        if (!std::isfinite(paint.alpha) || paint.alpha<0.F || paint.alpha>1.F) return false;
    }
    const auto& view=pbr.base_color_texture;
    if (!view.texture)
    {
        if (!IsStaticLinearColorValid(paint.linear_rgb)) return false;
        result.color_ranges.push_back(paint);
        return true;
    }
    const auto fallback=[&]() {
        if (!paint.blended) return true; // Preserve legacy opaque fallback.
        if (!IsStaticLinearColorValid(paint.linear_rgb)) return false;
        result.color_ranges.push_back(paint);
        return true;
    };
    if (view.texcoord!=0 || view.has_transform) return fallback();
    const auto* texture=view.texture;
    const auto* image=texture->image;
    if (!image || image->uri || !image->buffer_view || !image->mime_type) return fallback();
    const std::string_view mime=image->mime_type;
    if (mime!="image/png" && mime!="image/jpeg") return fallback();
    if (!IsStaticLinearColorValid(paint.linear_rgb)) return false;
    const auto* uv=cgltf_find_accessor(&primitive,cgltf_attribute_type_texcoord,0);
    if (!uv || uv->count!=vertex_count || uv->type!=cgltf_type_vec2 ||
        uv->count>1'000'000 || result.triangles.size()>3'000'000) return false;
    auto coordinates=std::make_shared<std::vector<std::array<float,2>>>();
    coordinates->reserve(result.triangles.size()-first_index);
    for (std::size_t i=first_index;i<result.triangles.size();++i)
    {
        std::array<float,2> point{};
        if (!cgltf_accessor_read_float(uv,static_cast<std::size_t>(result.triangles[i])-base_vertex,point.data(),2) ||
            !std::ranges::all_of(point,[](float x){return std::isfinite(x) && std::abs(x)<=1'000'000.F;})) return false;
        coordinates->push_back(point);
    }
    if (!cache.images.contains(image))
    {
        const auto size=image->buffer_view->size;
        const auto* bytes=cgltf_buffer_view_data(image->buffer_view);
        constexpr std::array<std::uint8_t,8> png{137,80,78,71,13,10,26,10};
        if (!bytes || size>cache.remaining || (mime=="image/png" &&
            (size<png.size() || !std::equal(png.begin(),png.end(),bytes))) ||
            (mime=="image/jpeg" && (size<3 || bytes[0]!=255 || bytes[1]!=216 || bytes[2]!=255))) return false;
        auto data=std::make_shared<const SceneGeometry::EmbeddedImage>(
            SceneGeometry::EmbeddedImage{{bytes,bytes+size}});
        cache.images.emplace(image,std::move(data));
        cache.remaining-=size;
    }
    const auto* sampler=texture->sampler;
    const auto filter=DecodeStaticMinFilter(sampler ? static_cast<unsigned>(sampler->min_filter) : 0u);
    if (!filter) return false;
    const bool mag_point=sampler && sampler->mag_filter==cgltf_filter_type_nearest;
    if (sampler && sampler->mag_filter!=0 && sampler->mag_filter!=cgltf_filter_type_nearest &&
        sampler->mag_filter!=cgltf_filter_type_linear) return false;
    result.texture_ranges.push_back({paint,cache.images.at(image),std::move(coordinates),
        sampler ? DecodeWrap(sampler->wrap_s) : SceneGeometry::Wrap::Repeat,
        sampler ? DecodeWrap(sampler->wrap_t) : SceneGeometry::Wrap::Repeat,
        filter->nearest,mag_point,filter->mipmaps,filter->nearest_mip});
    return true;
}
bool AppendPrimitive(const cgltf_primitive& primitive, const std::array<float, 16>& matrix,
    SceneGeometry& result, StaticImageCache& cache)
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
    const auto first_index=result.triangles.size();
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
    return AppendPaint(primitive,first_index,base_vertex,positions->count,result,cache);
}

bool AppendNode(const cgltf_node& node, SceneGeometry& geometry, StaticImageCache& cache)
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
        if (std::ranges::any_of(primitives, [&](const auto& primitive) { return !AppendPrimitive(primitive, matrix, geometry, cache); }))
        {
            return false;
        }
    }
    const std::span children(node.children, node.children_count);
    return std::ranges::all_of(children, [&](const auto* child) { return AppendNode(*child, geometry, cache); });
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
    StaticImageCache cache;
    for (std::size_t i = 0; i < scene.nodes_count; ++i)
    {
        if (!AppendNode(*scene.nodes[i], geometry, cache))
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


bool IsStaticLinearColorValid(const std::array<float,3>& linear_rgb)
{
    return std::ranges::all_of(linear_rgb,[](float value) {
        return std::isfinite(value) && value>=0.F && value<=1.F;
    });
}

bool IsStaticTransformValid(const std::array<float,3>& translation,float yaw_degrees,float uniform_scale)
{
    return std::ranges::all_of(translation,[](float x){return std::isfinite(x);}) &&
        std::isfinite(yaw_degrees) && yaw_degrees>=-180.F && yaw_degrees<=180.F &&
        std::isfinite(uniform_scale) && uniform_scale>=0.01F && uniform_scale<=100.F;
}

bool AppendTranslatedStaticGeometry(SceneGeometry& destination, const SceneGeometry& asset,
    const std::array<float,3>& translation)
{
    return AppendTransformedStaticGeometry(destination,asset,translation,0.F,1.F);
}

bool AppendTransformedStaticGeometry(SceneGeometry& destination, const SceneGeometry& asset,
    const std::array<float,3>& translation,float yaw_degrees,float uniform_scale)
{
    if (!IsStaticTransformValid(translation,yaw_degrees,uniform_scale) || &destination==&asset || destination.positions.size()%3!=0 || destination.triangles.size()%3!=0 ||
        asset.positions.empty() || asset.positions.size()%3!=0 ||
        asset.triangles.empty() || asset.triangles.size()%3!=0)
        return false;
    const auto base=destination.positions.size()/3;
    const auto vertices=asset.positions.size()/3;
    constexpr auto max_index=static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (base>max_index || vertices>max_index-base ||
        asset.positions.size()>destination.positions.max_size()-destination.positions.size() ||
        asset.triangles.size()>destination.triangles.max_size()-destination.triangles.size())
        return false;
    if (std::ranges::any_of(asset.triangles,[vertices](int index) {
        return index<0 || static_cast<std::size_t>(index)>=vertices;
    }))
        return false;
    const auto turn=static_cast<double>(yaw_degrees)*std::numbers::pi/180.0;
    const auto cosine=std::cos(turn),sine=std::sin(turn);
    const auto transform=[&](std::size_t i) -> std::array<double,3> {
        const double x=asset.positions[i], y=asset.positions[i+1], z=asset.positions[i+2];
        return {(x*cosine+z*sine)*uniform_scale+translation[0],
            y*uniform_scale+translation[1],(-x*sine+z*cosine)*uniform_scale+translation[2]};
    };
    for (std::size_t i=0; i<asset.positions.size(); i+=3)
        if (!std::ranges::all_of(transform(i),[](double x) {
                return std::isfinite(x) && std::abs(x)<=std::numeric_limits<float>::max(); }))
            return false;
    destination.positions.reserve(destination.positions.size()+asset.positions.size());
    destination.triangles.reserve(destination.triangles.size()+asset.triangles.size());
    for (std::size_t i=0; i<asset.positions.size(); i+=3)
        for (const auto component:transform(i))
            destination.positions.push_back(static_cast<float>(component));
    for (const auto index : asset.triangles)
        destination.triangles.push_back(static_cast<int>(base)+index);
    return true;
}

std::optional<SceneGeometry> BuildStaticCollisionBoxGeometry(const StaticCollisionBox& box,
    const std::array<float,3>& translation,float yaw_degrees,float uniform_scale)
{
    if (!IsStaticTransformValid(translation,yaw_degrees,uniform_scale)) return std::nullopt;
    for (std::size_t axis=0;axis<3;++axis)
    {
        const auto extent=box.half_extents[axis];
        if (!std::isfinite(box.center[axis]) || std::abs(box.center[axis])>10'000.F ||
            !std::isfinite(extent) || extent<0.01F || extent>2'048.F || extent*uniform_scale<0.01F)
            return std::nullopt;
    }
    SceneGeometry local;
    // Bits 0/1/2 select the positive X/Y/Z edge. Faces are outward CCW,
    // including an upward-facing lid for Recast's slope test.
    for (unsigned corner=0;corner<8;++corner)
        for (unsigned axis=0;axis<3;++axis)
            local.positions.push_back(box.center[axis]+((corner&(1U<<axis)) ? 1.F : -1.F)*box.half_extents[axis]);
    local.triangles={0,4,2, 2,4,6, 1,3,5, 3,7,5,
        0,1,4, 1,5,4, 2,6,3, 3,6,7,
        0,2,1, 1,2,3, 4,5,6, 5,7,6};
    SceneGeometry world;
    if (!AppendTransformedStaticGeometry(world,local,translation,yaw_degrees,uniform_scale) ||
        std::ranges::any_of(world.positions,[](float position) { return std::abs(position)>100'000.F; }))
        return std::nullopt;
    return world;
}
