#include "native_skinned_character.h"
#include "native_static_character_inspection.h"
#include <picosha2.h>
#include <cgltf.h>
#include <json.hpp>
#include <set>
#include <stdexcept>
#include <tuple>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <filesystem>
#include <map>
#include <memory>
#include <numeric>
#include <numbers>
#include <limits>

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
    using Key = std::array<std::size_t, 8>;
    std::map<Key, std::uint32_t> ids;
};
// Keep targets primitive-local: two primitives may share their base positions
// and still have completely different author-authored blendshape deltas.
struct MorphStreams
{
    std::map<std::size_t,std::uint32_t> ids;
    std::size_t remaining_vectors = 8'000'000; // <= 96 MB decoded VEC3 payload per asset.
    std::size_t remaining_targets = 16'384;
    std::size_t remaining_name_bytes = 1U << 20;
};

bool ReadMorphStream(const cgltf_data& data, const cgltf_accessor& accessor, std::size_t vertices,
    SkinnedCharacter& model, MorphStreams& streams, std::optional<std::uint32_t>& destination)
{
    if (destination || accessor.count != vertices || accessor.type != cgltf_type_vec3 ||
        accessor.component_type != cgltf_component_type_r_32f || accessor.normalized ||
        (!accessor.buffer_view && !accessor.is_sparse)) return false;
    const auto [entry, inserted] = streams.ids.try_emplace(static_cast<std::size_t>(&accessor - data.accessors),
        static_cast<std::uint32_t>(model.morph_delta_streams.size()));
    destination = entry->second;
    if (!inserted) return true;
    if (vertices > streams.remaining_vectors) return false;
    streams.remaining_vectors -= vertices;
    auto& result = model.morph_delta_streams.emplace_back(vertices);
    auto base = accessor;
    base.is_sparse = false;
    if (base.buffer_view)
    {
        for (std::size_t i = 0; i < vertices; ++i)
            if (!cgltf_accessor_read_float(&base, i, result[i].data(), result[i].size()) || !Finite(result[i]))
                return false;
    }
    if (!accessor.is_sparse) return true;
    const auto& sparse = accessor.sparse;
    if (!sparse.count || sparse.count > vertices) return false;
    cgltf_accessor indices{}, values = base;
    indices.type = cgltf_type_scalar;
    indices.component_type = sparse.indices_component_type;
    indices.buffer_view = sparse.indices_buffer_view;
    indices.offset = sparse.indices_byte_offset;
    indices.stride = cgltf_component_size(indices.component_type);
    indices.count = sparse.count;
    // glTF sparse values are tightly packed even with an interleaved base.
    values.buffer_view = sparse.values_buffer_view;
    values.offset = sparse.values_byte_offset;
    values.stride = 3 * sizeof(float);
    values.count = sparse.count;
    std::size_t prior = 0;
    for (std::size_t i = 0; i < sparse.count; ++i)
    {
        const auto vertex = cgltf_accessor_read_index(&indices, i);
        if (vertex >= vertices || (i && vertex <= prior) ||
            !cgltf_accessor_read_float(&values, i, result[vertex].data(), result[vertex].size()) ||
            !Finite(result[vertex])) return false;
        prior = vertex;
    }
    return true;
}

bool AppendMorphTargets(const cgltf_data& data, const cgltf_node& node, const cgltf_primitive& source,
    std::size_t vertices, SkinnedCharacter& model, MorphStreams& streams, SkinnedPrimitive& result)
{
    if (source.targets_count > 256 || source.targets_count > streams.remaining_targets) return false;
    streams.remaining_targets -= source.targets_count;
    result.morph_targets.reserve(source.targets_count);
    for (std::size_t i = 0; i < source.targets_count; ++i)
    {
        auto& target = result.morph_targets.emplace_back();
        target.default_weight = node.weights ? node.weights[i] : node.mesh->weights ? node.mesh->weights[i] : 0.F;
        if (!std::isfinite(target.default_weight)) return false;
        if (node.mesh->target_names)
        {
            const auto* name = node.mesh->target_names[i];
            if (name && std::string_view(name).size() > 1024) return false;
            target.name = DecodeGltfText(name);
            if (target.name.size() > streams.remaining_name_bytes) return false;
            streams.remaining_name_bytes -= target.name.size();
        }
        const auto& authored = source.targets[i];
        if (!authored.attributes_count) return false;
        for (std::size_t j = 0; j < authored.attributes_count; ++j)
        {
            const auto& attribute = authored.attributes[j];
            if (!attribute.data || attribute.index != 0) return false;
            auto* dest = attribute.type == cgltf_attribute_type_position ? &target.position :
                attribute.type == cgltf_attribute_type_normal ? &target.normal :
                attribute.type == cgltf_attribute_type_tangent ? &target.tangent : nullptr;
            if (!dest || !ReadMorphStream(data, *attribute.data, vertices, model, streams, *dest))
                return false;
        }
    }
    return true;
}

bool AppendPrimitive(const cgltf_data& data, const cgltf_node& node, const cgltf_primitive& source,
    SkinnedCharacter& model, VertexStreams& streams, std::size_t& remaining_vertices, std::size_t& remaining_indices,
    SkinnedPrimitive& result)
{
    const auto* pos = cgltf_find_accessor(&source, cgltf_attribute_type_position, 0);
    const auto* normal = cgltf_find_accessor(&source, cgltf_attribute_type_normal, 0);
    const auto* uv = cgltf_find_accessor(&source, cgltf_attribute_type_texcoord, 0);
    const auto* color = cgltf_find_accessor(&source, cgltf_attribute_type_color, 0);
    const cgltf_accessor* shadow_bias=nullptr;
    for (std::size_t i=0;i<source.attributes_count;++i)
    {
        const auto& attr=source.attributes[i];
        if (!attr.name || std::string_view(attr.name)!="_FATE_SHADOW_BIAS") continue;
        if (shadow_bias || attr.type!=cgltf_attribute_type_custom || !attr.data) return false;
        shadow_bias=attr.data;
    }
    // Dense scalar float only; fail closed on ambiguous or unsupported encoding.
    if (shadow_bias && (!pos || shadow_bias->count!=pos->count ||
        shadow_bias->type!=cgltf_type_scalar || shadow_bias->component_type!=cgltf_component_type_r_32f ||
        shadow_bias->normalized || shadow_bias->is_sparse || !shadow_bias->buffer_view)) return false;
    result.has_shadow_bias=shadow_bias!=nullptr;
    // RGB-only vertex colors have implicit alpha = 1 in glTF.
    if (color && color->type == cgltf_type_vec3) color = nullptr;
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
        (color && (color->type != cgltf_type_vec4 || color->count != pos->count ||
            (color->component_type == cgltf_component_type_r_32f ? color->normalized :
                (!color->normalized || (color->component_type != cgltf_component_type_r_8u &&
                    color->component_type != cgltf_component_type_r_16u))))) ||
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
        uv ? static_cast<std::size_t>(uv - data.accessors) : SIZE_MAX,
        color ? static_cast<std::size_t>(color - data.accessors) : SIZE_MAX,
        shadow_bias ? static_cast<std::size_t>(shadow_bias - data.accessors) : SIZE_MAX};
    const auto [stream, inserted] = streams.ids.try_emplace(key, static_cast<std::uint32_t>(model.vertex_streams.size()));
    result.vertex_stream = stream->second;
    if (inserted)
    {
        if (pos->count > remaining_vertices) return false;
        cgltf_accessor base_color{}, sparse_indices{}, sparse_values{};
        std::size_t next_sparse = SIZE_MAX, sparse_cursor = 0;
        if (color)
        {
            base_color = *color;
            base_color.is_sparse = false;
            if (color->is_sparse && color->sparse.count)
            {
                const auto& sparse = color->sparse;
                if (sparse.count > color->count) return false;
                // Sparse indices and values are packed even when the base
                // accessor is interleaved. Read them as separate streams.
                sparse_indices.type = cgltf_type_scalar;
                sparse_indices.component_type = sparse.indices_component_type;
                sparse_indices.buffer_view = sparse.indices_buffer_view;
                sparse_indices.offset = sparse.indices_byte_offset;
                sparse_indices.stride = cgltf_component_size(sparse_indices.component_type);
                sparse_indices.count = sparse.count;
                sparse_values = base_color;
                sparse_values.buffer_view = sparse.values_buffer_view;
                sparse_values.offset = sparse.values_byte_offset;
                sparse_values.stride = 4 * cgltf_component_size(color->component_type);
                sparse_values.count = sparse.count;
                next_sparse = cgltf_accessor_read_index(&sparse_indices, 0);
                if (next_sparse >= color->count) return false;
            }
        }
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
            if (color)
            {
                std::array<float, 4> value{};
                const bool sparse = i == next_sparse;
                if (!cgltf_accessor_read_float(sparse ? &sparse_values : &base_color,
                    sparse ? sparse_cursor : i, value.data(), value.size())) return false;
                v.outline_vertex_alpha = value[3];
                if (sparse && ++sparse_cursor < sparse_indices.count)
                {
                    next_sparse = cgltf_accessor_read_index(&sparse_indices, sparse_cursor);
                    if (next_sparse <= i || next_sparse >= color->count) return false;
                }
                if (!std::isfinite(v.outline_vertex_alpha) || v.outline_vertex_alpha < 0.F ||
                    v.outline_vertex_alpha > 1.F) return false;
            }
            if (shadow_bias && (!cgltf_accessor_read_float(shadow_bias,i,&v.shadow_bias,1) ||
                !std::isfinite(v.shadow_bias) || v.shadow_bias < -1.F || v.shadow_bias > 1.F)) return false;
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
// Optional metadata is all-or-nothing for safety. Malformed or unsupported
// binds cannot accidentally index a different mesh. Geometry-only expressions
// are exposed; authored material animation is deliberately not approximated.
std::optional<std::vector<CharacterExpression>> DecodeVrmExpressions(std::string_view extension,
    const cgltf_data& data,const SkinnedCharacter& model)
{
    using Json=nlohmann::json;
    try
    {
        const auto json=Json::parse(extension,[](int depth,Json::parse_event_t,const Json&) {
            if (depth>32) throw std::runtime_error("Expression metadata nested too deeply.");
            return true;
        });
        if (!json.contains("blendShapeMaster")) return std::nullopt;
        const auto& groups=json.at("blendShapeMaster").at("blendShapeGroups");
        if (!groups.is_array() || groups.size()>128) return std::nullopt;
        const auto index=[](const Json& v,std::size_t upper)->std::uint32_t {
            if (!v.is_number_integer() || (v.is_number_unsigned() && v.get<std::uint64_t>()>=upper))
                throw std::runtime_error("Invalid expression index.");
            const auto value=v.get<std::int64_t>();
            if (value<0 || static_cast<std::uint64_t>(value)>=upper)
                throw std::runtime_error("Invalid expression index.");
            return static_cast<std::uint32_t>(value);
        };
        std::set<std::string> ids;
        std::vector<CharacterExpression> result;
        std::size_t remaining=1024;
        for (const auto& g:groups)
        {
            const auto preset=g.at("presetName").get<std::string>();
            const auto name=g.at("name").get<std::string>();
            if (name.empty() || name.size()>128 || preset.empty() || preset.size()>32) return std::nullopt;
            const bool custom=preset=="unknown";
            const auto id=custom ? "custom:"+name : preset;
            if (!ids.insert(id).second) return std::nullopt;
            const auto& values=g.at("binds");
            if (!values.is_array() || values.size()>remaining || values.size()>128) return std::nullopt;
            remaining-=values.size();
            const bool binary=g.contains("isBinary") ? g.at("isBinary").get<bool>() : false;
            CharacterExpression expression{id,binary,{}};
            std::set<std::pair<std::uint32_t,std::uint32_t>> seen;
            bool supported=true;
            if (g.contains("materialValues"))
            {
                const auto& materials=g.at("materialValues");
                if (!materials.is_array()) return std::nullopt;
                supported=materials.empty();
            }
            for (const auto& b:values)
            {
                const auto mesh=index(b.at("mesh"),data.meshes_count);
                const auto& source=data.meshes[mesh];
                if (!source.primitives_count) return std::nullopt;
                const auto target=index(b.at("index"),source.primitives[0].targets_count);
                if (!seen.emplace(mesh,target).second || !b.at("weight").is_number()) return std::nullopt;
                const auto weight=b.at("weight").get<double>();
                if (!std::isfinite(weight) || weight<0 || weight>100) return std::nullopt;
                for (std::size_t p=0;p<source.primitives_count;++p)
                    if (target>=source.primitives[p].targets_count) return std::nullopt;
                // A non-skinned mesh is not represented by this character importer.
                bool represented=false;
                for (const auto& p:model.primitives)
                    if (p.mesh==mesh)
                    {
                        if (target>=p.morph_targets.size()) return std::nullopt;
                        represented=true;
                    }
                if (!represented) supported=false;
                expression.binds.push_back({mesh,target,static_cast<float>(weight/100.)});
            }
            if (supported && !expression.binds.empty()) result.push_back(std::move(expression));
        }
        return result;
    }
    catch (const Json::exception&) { return std::nullopt; }
    catch (const std::runtime_error&) { return std::nullopt; }
}

// Version 3 is the independently authored DCC path. Bind explicit semantic
// target names to nodes, not to the legacy eyelid mesh numbering. First slice:
// continuous position-only blink/smile on non-shared, rigid-head triangles.
// A triangle cannot be touched by both groups; this proves arbitrary combined
// weights using each group's exact one-variable orientation minimum.
std::optional<std::vector<CharacterExpression>> DecodeFateAuthoredExpressions(const nlohmann::json& j,
    const SkinnedCharacter& model)
{
    using J=nlohmann::json;
    if(!j.is_object()||j.size()!=2||!j.at("expressions").is_object())return std::nullopt;
    const auto& groups=j.at("expressions");
    if(groups.empty()||groups.size()>2)return std::nullopt;
    using V=std::array<double,3>;
    const auto sub=[](V a,V b){return V{a[0]-b[0],a[1]-b[1],a[2]-b[2]};};
    const auto cross=[](V a,V b){return V{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
    const auto dot=[](V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    const auto head=std::ranges::find(model.node_names,"Fate_Head");
    if(head==model.node_names.end()||std::ranges::count(model.node_names,"Fate_Head")!=1)return std::nullopt;
    const auto head_index=static_cast<std::size_t>(head-model.node_names.begin());
    std::set<std::pair<std::uint32_t,std::uint32_t>> bound;
    std::set<std::pair<std::uint32_t,std::size_t>> affected_triangles;
    std::set<std::uint32_t> streams;
    std::size_t vertices=0,triangles=0,binds=0;
    std::vector<CharacterExpression> result;
    for(const auto& [id,list]:groups.items())
    {
        const std::string_view target_name=id=="blink"?"FATE_EXP_Blink":id=="smile"?"FATE_EXP_Smile":"";
        if(target_name.empty()||!list.is_array()||list.empty()||list.size()>64)return std::nullopt;
        CharacterExpression expr{id,false,{}};
        bool group_visible=false;
        for(const auto& entry:list)
        {
            if(++binds>128||!entry.is_object()||entry.size()!=2||
                !entry.at("node").is_string()||!entry.at("target").is_string()||entry.at("target")!=target_name)
                return std::nullopt;
            const auto name=entry.at("node").get<std::string>();
            if(name.empty()||name.size()>128||name=="Fate_BaseBody_v01"||name=="Fate_Original_Pleated_Skirt"||
                std::ranges::count(model.node_names,name)!=1)return std::nullopt;
            const auto node=std::ranges::find(model.node_names,name)-model.node_names.begin();
            const SkinnedPrimitive* p=nullptr;
            for(const auto& q:model.primitives)if(q.node==node){if(p)return std::nullopt;p=&q;}
            if(!p||!p->material||*p->material>=model.materials.size()||p->skin>=model.skins.size()||
                p->vertex_stream>=model.vertex_streams.size()||
                std::ranges::count(model.primitives,p->mesh,&SkinnedPrimitive::mesh)!=1||
                std::ranges::count(model.primitives,p->vertex_stream,&SkinnedPrimitive::vertex_stream)!=1)
                return std::nullopt;
            const auto t=std::ranges::find(p->morph_targets,target_name,&CharacterMorphTarget::name);
            if(t==p->morph_targets.end()||std::ranges::count(p->morph_targets,target_name,&CharacterMorphTarget::name)!=1||
                t->default_weight!=0.F||!t->position||t->normal||t->tangent||
                *t->position>=model.morph_delta_streams.size())return std::nullopt;
            const auto ti=static_cast<std::uint32_t>(t-p->morph_targets.begin());
            if(!bound.emplace(p->mesh,ti).second)return std::nullopt;
            const auto& v=model.vertex_streams[p->vertex_stream];
            const auto& d=model.morph_delta_streams[*t->position];
            const auto& skin=model.skins[p->skin];
            if(v.empty()||v.size()!=d.size()||p->indices.empty()||p->indices.size()%3)return std::nullopt;
            if(streams.insert(p->vertex_stream).second){
                if(v.size()>65536-vertices||p->indices.size()/3>200000-triangles)return std::nullopt;
                vertices+=v.size();triangles+=p->indices.size()/3;
            }
            std::vector<bool> moved(v.size()),covered(v.size());
            bool visible=false;
            for(std::size_t k=0;k<v.size();++k){
                if(!Finite(d[k]))return std::nullopt;
                const V dv{d[k][0],d[k][1],d[k][2]};
                if(dot(dv,dv)>.025*.025)return std::nullopt;
                moved[k]=dot(dv,dv)>0.;
                visible|=moved[k];
            }
            if(!visible)return std::nullopt;
            group_visible=true;
            const auto area=[&](std::size_t i,double w){
                const auto at=[&](std::uint32_t k){
                    return V{v[k].position[0]+w*d[k][0],v[k].position[1]+w*d[k][1],v[k].position[2]+w*d[k][2]};
                };
                const auto a=at(p->indices[i]),b=at(p->indices[i+1]),c=at(p->indices[i+2]);
                return cross(sub(b,a),sub(c,a));
            };
            for(std::size_t i=0;i<p->indices.size();i+=3){
                const std::array ids{p->indices[i],p->indices[i+1],p->indices[i+2]};
                if(std::ranges::any_of(ids,[&](auto k){return k>=v.size();}))return std::nullopt;
                if(!std::ranges::any_of(ids,[&](auto k){return moved[k];}))continue;
                if(!affected_triangles.emplace(p->vertex_stream,i).second)return std::nullopt;
                for(auto k:ids){
                    covered[k]=true;
                    for(unsigned n=0;n<4;++n)
                        if(v[k].weights[n]>0.F&&(v[k].joints[n]>=skin.size()||skin[v[k].joints[n]].node!=head_index))
                            return std::nullopt;
                }
                const auto zero=area(i,0.);
                const double denominator=dot(zero,zero);
                if(!std::isfinite(denominator)||denominator<=1e-22)return std::nullopt;
                const double h=dot(area(i,.5),zero)/denominator,end=dot(area(i,1.),zero)/denominator;
                const double q=2.*(1.+end-2.*h),l=end-1.-q;
                const double stationary=q>0.?std::clamp(-l/(2.*q),0.,1.):0.;
                if(!std::isfinite(h)||!std::isfinite(end)||std::min({1.,end,1.+l*stationary+q*stationary*stationary})<=.05)
                    return std::nullopt;
            }
            for(std::size_t k=0;k<v.size();++k)if(moved[k]&&!covered[k])return std::nullopt;
            expr.binds.push_back({p->mesh,ti,1.F});
        }
        if(!group_visible)return std::nullopt;
        result.push_back(std::move(expr));
    }
    // Reserved expression channels must have exactly one explicit owner.
    for(const auto& p:model.primitives)
        for(std::size_t t=0;t<p.morph_targets.size();++t)
            if(p.morph_targets[t].name.starts_with("FATE_EXP_")&&!bound.contains({p.mesh,static_cast<std::uint32_t>(t)}))
                return std::nullopt;
    return result;
}

// Fate-authored expression metadata is independent of VRM. Version two
// admits only original cooked eyelid covers and ink; the head and iris
// surfaces are static and are not members of the expression. Dynamic expressions must not alias authoring identities.
std::optional<std::vector<CharacterExpression>> DecodeFateExpressions(std::string_view extension,
    const SkinnedCharacter& model)
{
    using Json=nlohmann::json;
    try
    {
        const auto j=Json::parse(extension,[](int depth,Json::parse_event_t,const Json&) {
            if(depth>12) throw std::runtime_error("Fate expression nesting exceeds limit.");
            return true;
        });
        if(!j.is_object()||j.size()!=2||!j.at("version").is_number_integer())return std::nullopt;
        if(j.at("version")==3)return DecodeFateAuthoredExpressions(j,model);
        if(j.at("version")!=2)return std::nullopt;
        const auto& list=j.at("blink");
        if(!list.is_array()||list.size()!=8) return std::nullopt;
        const std::set<std::string> required{"Fate_EyelidSkin_Upper_L","Fate_EyelidSkin_Lower_L","Fate_EyelidSkin_Upper_R","Fate_EyelidSkin_Lower_R",
            "Fate_UpperLid_L","Fate_LowerLid_L","Fate_UpperLid_R","Fate_LowerLid_R"};
        std::optional<std::uint32_t> head_material,head_skin;
        std::set<std::string> fixed;
        for(const auto& p:model.primitives){
            if(p.node>=model.node_names.size())return std::nullopt;
            const auto& name=model.node_names[p.node];
            if(name=="Fate_Head_Base_v01"||name=="Fate_Eye_Surface_L"||name=="Fate_Eye_Surface_R"){
                if(!fixed.insert(name).second||!p.morph_targets.empty())return std::nullopt;
                if(name=="Fate_Head_Base_v01"){head_material=p.material;head_skin=p.skin;}
            }
        }
        if(fixed.size()!=3||!head_material||!head_skin)return std::nullopt;
        std::set<std::string> names;
        std::set<std::uint32_t> meshes,streams;
        CharacterExpression expression{"blink",false,{}};
        using Vec=std::array<double,3>;
        const auto sub=[](Vec a,Vec b){return Vec{a[0]-b[0],a[1]-b[1],a[2]-b[2]};};
        const auto cross=[](Vec a,Vec b){return Vec{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
        const auto dot=[](Vec a,Vec b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        for(const auto& entry:list)
        {
            if(!entry.is_number_unsigned()||entry.get<std::uint64_t>()>std::numeric_limits<std::uint32_t>::max())return std::nullopt;
            const auto mesh=entry.get<std::uint32_t>();
            if(!meshes.insert(mesh).second)return std::nullopt;
            const SkinnedPrimitive* p=nullptr;
            for(const auto& candidate:model.primitives)if(candidate.mesh==mesh){if(p)return std::nullopt;p=&candidate;}
            if(!p||p->node>=model.node_names.size()||p->vertex_stream>=model.vertex_streams.size()||
                !streams.insert(p->vertex_stream).second||p->morph_targets.size()!=1||p->indices.empty()||
                p->indices.size()%3)return std::nullopt;
            if(!names.insert(model.node_names[p->node]).second)return std::nullopt;
            const bool skin_cover=model.node_names[p->node].starts_with("Fate_EyelidSkin_");
            if(p->skin!=*head_skin||!p->material||*p->material>=model.materials.size())return std::nullopt;
            if(skin_cover?(*p->material!=*head_material):(model.materials[*p->material].name!="Fate_Eyelid_Ink"))return std::nullopt;
            const auto& target=p->morph_targets.front();
            const auto& vertices=model.vertex_streams[p->vertex_stream];
            if(target.name!="FATE_EXP_Blink"||target.default_weight!=0.F||!target.position||target.normal||target.tangent||
                *target.position>=model.morph_delta_streams.size()||vertices.size()>12000||p->indices.size()>40000)
                return std::nullopt;
            const auto& delta=model.morph_delta_streams[*target.position];
            if(delta.size()!=vertices.size())return std::nullopt;
            for(const auto& d:delta)
                if(!Finite(d)||std::abs(d[0])>.025F||std::abs(d[1])>.025F||std::abs(d[2])>.025F)return std::nullopt;
            const auto area=[&](std::size_t index,double w){
                const auto position=[&](std::uint32_t k){
                    Vec r{};const auto& v=vertices[k].position;
                    for(unsigned c=0;c<3;++c)r[c]=double(v[c])+w*double(delta[k][c]);
                    return r;
                };
                const auto a=position(p->indices[index]),b=position(p->indices[index+1]),c=position(p->indices[index+2]);
                return cross(sub(b,a),sub(c,a));
            };
            for(const auto index:p->indices)if(index>=vertices.size())return std::nullopt;
            for(std::size_t i=0;i<p->indices.size();i+=3)
            {
                const auto zero=area(i,0.);const double denominator=dot(zero,zero);
                if(denominator<=1e-22)return std::nullopt;
                const double h=dot(area(i,.5),zero)/denominator, end=dot(area(i,1.),zero)/denominator;
                const double q=2.*(1.+end-2.*h),l=end-1.-q;
                const double stationary=q>0.?std::clamp(-l/(2.*q),0.,1.):0.;
                if(std::min({1.,end,1.+l*stationary+q*stationary*stationary})<=.05)return std::nullopt;
            }
            expression.binds.push_back({mesh,0,1.F});
        }
        if(names!=required)return std::nullopt;
        for(const auto& p:model.primitives)if(!meshes.contains(p.mesh))
            for(const auto& t:p.morph_targets)if(t.name.starts_with("FATE_EXP_"))return std::nullopt;
        return std::vector<CharacterExpression>{std::move(expression)};
    }
    catch(const Json::exception&){return std::nullopt;}
    catch(const std::runtime_error&){return std::nullopt;}
}

bool DecodeCharacterMaterialResources(const cgltf_data* data,std::vector<CharacterImage>& images,
    std::vector<CharacterTexture>& textures,std::vector<CharacterMaterial>& materials,std::string& error)
{
    const auto reject=[&](const char* reason){error=reason;return false;};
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
            return false;
        }
        const auto* bytes = cgltf_buffer_view_data(source.buffer_view);
        if (!bytes) return reject("Missing embedded character image bytes.");
        const auto size = source.buffer_view->size;
        constexpr std::array<std::uint8_t, 8> png{137,80,78,71,13,10,26,10};
        if ((mime == "image/png" && (size < png.size() || !std::equal(png.begin(), png.end(), bytes))) ||
            (mime == "image/jpeg" && (size < 3 || bytes[0] != 0xff || bytes[1] != 0xd8 || bytes[2] != 0xff)))
            return reject("Embedded image signature does not match its media type.");
        images.push_back({DecodeGltfText(source.name), mime, {bytes, bytes + size}});
        byte_budget -= size;
    }
    for (std::size_t i = 0; i < data->textures_count; ++i)
    {
        const auto& t = data->textures[i];
        if (!t.image || t.has_basisu || t.has_webp) return reject("Unsupported character texture reference.");
        textures.push_back({static_cast<std::uint32_t>(t.image - data->images),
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
        materials.push_back(std::move(result));
    }
    return true;
}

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
    std::string_view vrm_extension, fate_extension;
    // VRM 0.x (extension "VRM") faces -Z, unlike VRM 1.0 and the glTF default.
    for (std::size_t i = 0; i < data->data_extensions_count; ++i)
        if (const auto* name = data->data_extensions[i].name; name && std::string_view(name) == "VRM")
        {
            model.faces_negative_z = true;
            if (const auto* extension=data->data_extensions[i].data)
            {
                constexpr std::size_t limit=512U*1024U;
                std::size_t length=0;
                while (length<=limit && extension[length]!='\0') ++length;
                if (length<=limit)
                {
                    vrm_extension={extension,length};
                    model.authored_vrm0_springs=DecodeNativeVrmSpring(vrm_extension,data->nodes_count);
                }
            }
        }
    for (std::size_t i=0;i<data->data_extensions_count;++i)
        if(const auto* name=data->data_extensions[i].name; name&&std::string_view(name)=="FATE_npr_expression")
        {
            const auto* metadata=data->data_extensions[i].data;
            if(!metadata||!fate_extension.empty())return reject("Invalid duplicate Fate expression extension.");
            constexpr std::size_t limit=64U*1024U;std::size_t n=0;
            while(n<=limit&&metadata[n]!='\0')++n;
            if(!n||n>limit)return reject("Fate expression extension exceeds budget.");
            fate_extension={metadata,n};
        }
    if(!fate_extension.empty()&&model.faces_negative_z)return reject("Fate and VRM expression metadata may not alias.");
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
    if(!DecodeCharacterMaterialResources(data.get(),model.images,model.textures,model.materials,error))return std::nullopt;
    VertexStreams streams;
    MorphStreams morphs;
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
            if (!AppendMorphTargets(*data, node, node.mesh->primitives[p],
                model.vertex_streams[primitive.vertex_stream].size(), model, morphs, primitive))
            {
                error = "Unsupported, invalid or over-budget morph targets at primitive " + std::to_string(p) +
                    " and node " + std::to_string(n) + ".";
                return std::nullopt;
            }
            primitive.mesh=static_cast<std::uint32_t>(node.mesh-data->meshes);
            model.primitives.push_back(std::move(primitive));
        }
    }
    if (model.primitives.empty()) return reject("No skinned mesh.");
    if (!vrm_extension.empty())
        if (auto expressions=DecodeVrmExpressions(vrm_extension,*data,model))
            model.expressions=std::move(*expressions);
    if(!fate_extension.empty())
    {
        auto expressions=DecodeFateExpressions(fate_extension,model);
        if(!expressions)return reject("Invalid original Fate expression layout.");
        model.expressions=std::move(*expressions);
    }
    else
    {
        for(const auto& p:model.primitives)for(const auto& t:p.morph_targets)
            if(t.name.starts_with("FATE_EXP_"))return reject("Fate expression target requires explicit metadata.");
    }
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

float CameraMorphWeight(const CharacterCameraMorph& binding, const std::array<float,3>& direction)
{
    if (!Finite(direction) || !std::isfinite(binding.yaw_degrees) || !std::isfinite(binding.pitch_degrees) ||
        std::abs(binding.yaw_degrees)>180.F || std::abs(binding.pitch_degrees)>90.F ||
        !(binding.yaw_radius_degrees>=1.F && binding.yaw_radius_degrees<=90.F) ||
        !(binding.pitch_radius_degrees>=1.F && binding.pitch_radius_degrees<=90.F) ||
        !(binding.peak_weight>0.F && binding.peak_weight<=1.F) ||
        !(binding.yaw_core_degrees>=0.F && binding.yaw_core_degrees<=binding.yaw_radius_degrees-1.F) ||
        !(binding.pitch_core_degrees>=0.F && binding.pitch_core_degrees<=binding.pitch_radius_degrees-1.F)) return 0.F;
    constexpr float degrees = 180.F / std::numbers::pi_v<float>;
    // Scale before measuring angles so a finite distant or close camera is
    // equivalent to a unit ray and cannot overflow the horizontal length.
    const float scale = std::max({std::abs(direction[0]),std::abs(direction[1]),std::abs(direction[2])});
    if (scale==0.F) return 0.F;
    const float x=direction[0]/scale, y=direction[1]/scale, z=direction[2]/scale;
    const float horizontal=std::hypot(x,z);
    if (horizontal==0.F) return 0.F;
    const float yaw=std::atan2(x,z)*degrees;
    const float pitch=std::atan2(y,horizontal)*degrees;
    const float yaw_distance=std::abs(std::remainder(yaw-binding.yaw_degrees,360.F));
    const auto smooth=[](float t){ return t*t*(3.F-2.F*t); };
    const auto support=[&](float distance,float radius,float core) {
        // Preserve the legacy path bit-for-bit when no full-weight core is authored.
        if (core==0.F) return smooth(std::clamp(1.F-distance/radius,0.F,1.F));
        if (distance<=core) return 1.F;
        return smooth(std::clamp(1.F-(distance-core)/(radius-core),0.F,1.F));
    };
    // The azimuth of a vertical ray is undefined. Fade its contribution at
    // the poles so a tiny sideways movement cannot swap authored face shapes.
    const float pole=smooth(std::clamp((90.F-std::abs(pitch))/10.F,0.F,1.F));
    return binding.peak_weight * support(yaw_distance,binding.yaw_radius_degrees,binding.yaw_core_degrees) *
        support(std::abs(pitch-binding.pitch_degrees),binding.pitch_radius_degrees,binding.pitch_core_degrees) * pole;
}


std::optional<std::vector<float>> CharacterExpressionWeights(const SkinnedCharacter& asset,
    const SkinnedPrimitive& primitive,std::span<const CharacterExpressionAmount> mix)
{
    // Keep runtime work bounded independently of optional import metadata.
    if (mix.size()>8) return std::nullopt;
    std::vector<float> weights(primitive.morph_targets.size());
    std::set<std::string_view> used;
    for (const auto& sample:mix)
    {
        if (sample.id.empty() || !used.insert(sample.id).second ||
            !std::isfinite(sample.weight) || sample.weight<0.F || sample.weight>1.F) return std::nullopt;
        const auto expression=std::ranges::find(asset.expressions,sample.id,&CharacterExpression::id);
        if (expression==asset.expressions.end()) return std::nullopt;
        const float amount=expression->binary ? (sample.weight>=.5F ? 1.F : 0.F) : sample.weight;
        for (const auto& b:expression->binds)
            if (b.mesh==primitive.mesh)
            {
                if (b.target>=weights.size() || !std::isfinite(b.weight) || b.weight<0.F || b.weight>1.F)
                    return std::nullopt;
                weights[b.target]=std::min(1.F,weights[b.target]+b.weight*amount);
            }
    }
    return weights;
}

bool ValidateCharacterExpressionPreservation(const SkinnedCharacter& asset,
    std::string_view base,std::string_view blink,std::string_view preserve)
{
    if (base==blink || base==preserve || blink==preserve) return false;
    const auto find=[&](std::string_view id) {return std::ranges::find(asset.expressions,id,&CharacterExpression::id);};
    const auto b=find(base), e=find(blink), p=find(preserve);
    // A continuous base and preserve group are necessary for the exact
    // crossfade identity. A binary blink itself remains supported.
    if (b==asset.expressions.end() || e==asset.expressions.end() || p==asset.expressions.end() ||
        b->binary || p->binary) return false;
    using Term=std::tuple<std::optional<std::uint32_t>,std::optional<std::uint32_t>,float>;
    using Terms=std::vector<Term>;
    using Key=std::tuple<std::uint32_t,std::uint32_t,Terms,Terms,Terms>;
    std::set<Key> seen;
    constexpr std::size_t max_vertices=65'536, max_terms=12;
    std::size_t vertices=0;
    bool visible_preserve=false, visible_blink=false;
    for (const auto& primitive:asset.primitives)
    {
        const auto bw=CharacterExpressionWeights(asset,primitive,std::array{CharacterExpressionAmount{base,1.F}});
        const auto ew=CharacterExpressionWeights(asset,primitive,std::array{CharacterExpressionAmount{blink,1.F}});
        const auto pw=CharacterExpressionWeights(asset,primitive,std::array{CharacterExpressionAmount{preserve,1.F}});
        if (!bw || !ew || !pw || primitive.vertex_stream>=asset.vertex_streams.size()) return false;
        const auto count=asset.vertex_streams[primitive.vertex_stream].size();
        Terms bt,et,pt;
        std::size_t active=0;
        for (std::size_t t=0;t<primitive.morph_targets.size();++t)
        {
            const auto& m=primitive.morph_targets[t];
            if ((*bw)[t]!=0.F || (*ew)[t]!=0.F || (*pw)[t]!=0.F) ++active;
            // Preserve uses an independent authored target, not an alias
            // of either expression that could be saturated by the mixer.
            if ((*pw)[t]!=0.F && ((*bw)[t]!=0.F || (*ew)[t]!=0.F)) return false;
            if ((*bw)[t]!=0.F) bt.emplace_back(m.position,m.normal,(*bw)[t]);
            if ((*ew)[t]!=0.F) et.emplace_back(m.position,m.normal,(*ew)[t]);
            if ((*pw)[t]!=0.F) pt.emplace_back(m.position,m.normal,(*pw)[t]);
        }
        if (!active) continue;
        // The preservation path accepts a single base/preserve term on
        // each affected primitive, avoiding a cancellation-based subset
        // that would not remain an identity at fractional weights.
        if (active>max_terms || pt.size()>1 || (!pt.empty() && bt.size()!=1)) return false;
        // Match runtime stream sharing; count unique deformations, not
        // material splits with the same underlying authored delta data.
        auto [it, inserted]=seen.emplace(primitive.vertex_stream,primitive.skin,
            std::move(bt),std::move(et),std::move(pt));
        if (!inserted) continue;
        if (count>max_vertices-vertices) return false;
        vertices+=count;
        const auto& [stream,skin,base_terms,blink_terms,preserve_terms]=*it;
        struct Delta {std::array<float,6> value{}; bool support{};};
        const auto evaluate=[&](const Terms& terms,std::size_t v)->std::optional<Delta> {
            Delta out;
            for (const auto& [position,normal,weight]:terms)
            {
                const auto accumulate=[&](std::optional<std::uint32_t> ref,std::size_t off) {
                    if (!ref) return true;
                    if (*ref>=asset.morph_delta_streams.size()) return false;
                    const auto& data=asset.morph_delta_streams[*ref];
                    if (data.size()!=count || !Finite(data[v]) ||
                        (off==3 && !asset.vertex_streams[stream][v].normal)) return false;
                    for (std::size_t c=0;c<3;++c)
                    {
                        // Any authored support counts, even if two blink
                        // targets could cancel in the full-weight sum.
                        out.support|=data[v][c]!=0.F;
                        out.value[off+c]+=weight*data[v][c];
                    }
                    return Finite(out.value);
                };
                if (!accumulate(position,0) || !accumulate(normal,3)) return std::nullopt;
            }
            return out;
        };
        for (std::size_t v=0;v<count;++v)
        {
            const auto a=evaluate(base_terms,v), z=evaluate(blink_terms,v), keep=evaluate(preserve_terms,v);
            if (!a || !z || !keep) return false;
            visible_blink|=std::ranges::any_of(z->value,[](float x){return x!=0.F;});
            if (!keep->support) continue;
            // Full-vector equality is deliberate: accept an actual authored
            // subset, not an arbitrary new shape or individually cancelled
            // overlap, including normals. The target is continuous.
            if (z->support || keep->value!=a->value ||
                std::ranges::all_of(keep->value,[](float x){return x==0.F;})) return false;
            visible_preserve=true;
        }
    }
    return visible_preserve && visible_blink;
}

std::optional<SkinVertex> BlendCharacterVertex(const SkinnedCharacter& asset,
    const SkinnedPrimitive& primitive, std::size_t index, std::span<const float> weights)
{
    if (primitive.vertex_stream >= asset.vertex_streams.size() ||
        weights.size() != primitive.morph_targets.size()) return std::nullopt;
    const auto& base = asset.vertex_streams[primitive.vertex_stream];
    if (index >= base.size()) return std::nullopt;
    auto result = base[index];
    const auto accumulate = [&](std::optional<std::uint32_t> stream, std::array<float,3>& value, float weight) {
        if (!stream) return true;
        if (*stream >= asset.morph_delta_streams.size()) return false;
        const auto& deltas = asset.morph_delta_streams[*stream];
        if (deltas.size() != base.size()) return false;
        for (std::size_t c = 0; c < value.size(); ++c) value[c] += weight * deltas[index][c];
        return Finite(value);
    };
    for (std::size_t j = 0; j < weights.size(); ++j)
    {
        const auto weight = weights[j];
        if (!std::isfinite(weight)) return std::nullopt;
        if (weight == 0.0F) continue;
        const auto& target = primitive.morph_targets[j];
        if (!accumulate(target.position, result.position, weight) ||
            (target.normal && (!result.normal || !accumulate(target.normal, *result.normal, weight))))
            return std::nullopt;
    }
    return result;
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
    // The rendered bx::mtxSRT yaw maps model +Z to (-sin(yaw),0,cos(yaw)).
    // Invert that projection; atan2(+X,Z) instead mirrors the heading for
    // every move with a lateral component (including both diagonals).
    return std::atan2(-world_x,world_z) + (faces_negative_z ? std::numbers::pi_v<float> : 0.0F);
}


float CharacterSpawnFacingYaw(bool faces_negative_z, std::optional<float> world_degrees)
{
    if (!world_degrees) return CharacterFacingYaw(faces_negative_z,0.F,1.F);
    const float angle=*world_degrees*(std::numbers::pi_v<float>/180.F);
    return CharacterFacingYaw(faces_negative_z,std::sin(angle),std::cos(angle));
}

// Separate static inspection entry. The shared importer above remains strict
// skinned-only; this never manufactures a skin, pose, or Project binding.
NativeStaticCharacterInspectionAsset::Ptr DecodeNativeStaticCharacterInspection(
    std::string_view bytes,std::string_view expected,const std::array<std::string,3>& names,std::string& error,
    NativeStaticCharacterInspectionAsset::FaceOwnershipMode mode)
{
    using Asset=NativeStaticCharacterInspectionAsset;
    const auto fail=[&](const char* why)->Asset::Ptr{error=why;return {};};
    error.clear();
    if(mode!=Asset::FaceOwnershipMode::Forbidden&&mode!=Asset::FaceOwnershipMode::Required)
        return fail("Static inspection invalid explicit face ownership mode.");
    if(bytes.empty()||bytes.size()>128U*1024U*1024U||expected.size()!=64||
        picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=expected)
        return fail("Static inspection exact embedded GLB content required.");
    if(std::ranges::any_of(names,[](const auto& n){return n.empty()||n.size()>256;})||
        names[0]==names[1]||names[0]==names[2]||names[1]==names[2])
        return fail("Static inspection requires three unique explicit material names.");
    cgltf_options options{};cgltf_data* raw=nullptr;
    if(cgltf_parse(&options,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)
        return fail("Static inspection GLB parse failed.");
    const std::unique_ptr<cgltf_data,decltype(&cgltf_free)> data(raw,cgltf_free);
    if(data->file_type!=cgltf_file_type_glb||data->buffers_count!=1||data->buffers[0].uri||
        !data->nodes_count||data->nodes_count>64||data->meshes_count!=3||data->materials_count!=3||data->images_count!=3||data->textures_count!=3||
        data->skins_count||data->animations_count||data->cameras_count||data->lights_count||
        data->extensions_used_count||data->extensions_required_count||data->data_extensions_count||
        data->scenes_count!=1||!data->scene||data->scene!=data->scenes||!data->scene->nodes_count||
        data->extras.data||data->scene->extras.data||
        cgltf_load_buffers(&options,raw,nullptr)!=cgltf_result_success||cgltf_validate(raw)!=cgltf_result_success)
        return fail("Static inspection unsupported scene, rig, animation, camera, extension or invalid GLB.");
    // Static-only fail closed even for undeclared resource-level metadata.
    // Do not change the old skinned importer or shared image parser.
    const auto clean=[](const auto& row){return !row.extensions_count&&!row.extras.data;};
    if(!clean(data->asset)||!clean(*data->scene)||!clean(data->buffers[0]))
        return fail("Static inspection unsupported asset/scene/buffer metadata.");
    for(std::size_t i=0;i<data->buffer_views_count;++i){
        const auto& row=data->buffer_views[i];
        if(!clean(row)||row.has_meshopt_compression||row.data)
            return fail("Static inspection unsupported compressed or annotated buffer view.");
    }
    for(std::size_t i=0;i<data->accessors_count;++i)
        if(!clean(data->accessors[i])||data->accessors[i].is_sparse)
            return fail("Static inspection unsupported sparse or annotated accessor.");
    for(std::size_t i=0;i<data->images_count;++i)
        if(!clean(data->images[i]))return fail("Static inspection unsupported image metadata.");
    for(std::size_t i=0;i<data->textures_count;++i)
        if(!clean(data->textures[i])||data->textures[i].has_basisu||data->textures[i].has_webp)
            return fail("Static inspection unsupported texture metadata.");
    for(std::size_t i=0;i<data->samplers_count;++i)
        if(!clean(data->samplers[i]))return fail("Static inspection unsupported sampler metadata.");
    auto out=std::unique_ptr<Asset>(new Asset);
    out->sha_=expected;
    if(!DecodeCharacterMaterialResources(data.get(),out->images_,out->textures_,out->materials_,error))return {};
    std::array<bool,3> seen{},seen_images{};
    std::set<std::string> mesh_nodes;
    std::size_t remaining_vertices=500000,remaining_indices=1500000;
    const auto dense_float=[](const cgltf_accessor* a,cgltf_type type,std::size_t count){
        return a&&a->type==type&&a->count==count&&a->component_type==cgltf_component_type_r_32f&&
            !a->normalized&&!a->is_sparse&&a->buffer_view;
    };
    for(std::size_t i=0;i<data->nodes_count;++i){
        const auto& node=data->nodes[i];
        const cgltf_node* root=&node;
        unsigned steps=0;
        while(root->parent&&steps++<64)root=root->parent;
        if(root->parent||std::find(data->scene->nodes,data->scene->nodes+data->scene->nodes_count,root)==data->scene->nodes+data->scene->nodes_count||
            node.skin||node.camera||node.light||node.weights_count||node.has_mesh_gpu_instancing||node.extensions_count||node.extras.data)
            return fail("Static inspection invalid or unsupported scene node.");
        if(!node.mesh)continue;
        const auto node_name=DecodeGltfText(node.name),mesh_name=DecodeGltfText(node.mesh->name);
        if(node_name.empty()||mesh_name.empty()||node_name.size()>256||mesh_name.size()>256||
            !mesh_nodes.insert(node_name).second||node.mesh->primitives_count!=1||node.mesh->weights_count||node.mesh->extensions_count||node.mesh->extras.data)
            return fail("Static inspection requires distinct named mesh nodes, one primitive each.");
        const auto& p=node.mesh->primitives[0];
        if(!p.material||p.type!=cgltf_primitive_type_triangles||p.targets_count||p.has_draco_mesh_compression||
            p.mappings_count||p.extensions_count||p.extras.data)
            return fail("Static inspection requires unmodified indexed triangles.");
        const auto id=std::size_t(p.material-data->materials);
        auto& material=out->materials_[id];
        const auto role=std::ranges::find(names,material.name);
        if(role==names.end())return fail("Static inspection unexpected material name.");
        const auto slot=std::size_t(role-names.begin());
        const bool wants_face=slot==0&&mode==Asset::FaceOwnershipMode::Required;
        if(p.attributes_count!=(wants_face?4U:3U))
            return fail("Static inspection face ownership requires explicit skin-only custom attribute; old mode refuses it.");
        const cgltf_accessor* face=nullptr;
        for(std::size_t j=0;j<p.attributes_count;++j){
            const auto& a=p.attributes[j];
            if(a.type!=cgltf_attribute_type_custom)continue;
            if(!wants_face||face||!a.name||std::string_view(a.name)!="_FATE_FACE_OWNERSHIP"||!a.data)
                return fail("Static inspection invalid custom face ownership attribute.");
            face=a.data;
        }
        if(wants_face!=bool(face))return fail("Static inspection missing actual skin face ownership.");
        const auto& m=*p.material;const auto& pbr=m.pbr_metallic_roughness;
        if(seen[slot]||!m.has_pbr_metallic_roughness||m.alpha_mode!=cgltf_alpha_mode_opaque||
            material.base_color[3]!=1.F||!material.base_texture||m.extensions_count||m.extras.data||m.unlit||
            m.normal_texture.texture||m.occlusion_texture.texture||m.emissive_texture.texture||
            std::ranges::any_of(m.emissive_factor,[](float v){return v!=0.F;})||
            pbr.metallic_roughness_texture.texture||pbr.metallic_factor!=0.F||
            !std::isfinite(pbr.roughness_factor)||pbr.roughness_factor<0.F||pbr.roughness_factor>1.F||
            std::ranges::any_of(material.base_color,[](float v){return v<0.F||v>1.F;}))
            return fail("Static inspection only distinct opaque base-color textured diffuse roles supported.");
        const auto& texture=out->textures_.at(*material.base_texture);
        if(texture.image>=seen_images.size()||seen_images[texture.image])
            return fail("Static inspection requires distinct actual embedded pigment images.");
        const auto wrap_ok=[](int v){return v==cgltf_wrap_mode_repeat||v==cgltf_wrap_mode_clamp_to_edge||v==cgltf_wrap_mode_mirrored_repeat;};
        if(!wrap_ok(texture.wrap_s)||!wrap_ok(texture.wrap_t)||
            (texture.mag_filter!=cgltf_filter_type_undefined&&texture.mag_filter!=cgltf_filter_type_nearest&&texture.mag_filter!=cgltf_filter_type_linear)||
            (texture.min_filter!=cgltf_filter_type_undefined&&texture.min_filter!=cgltf_filter_type_nearest&&texture.min_filter!=cgltf_filter_type_linear&&
             texture.min_filter!=cgltf_filter_type_nearest_mipmap_nearest&&texture.min_filter!=cgltf_filter_type_linear_mipmap_nearest&&
             texture.min_filter!=cgltf_filter_type_nearest_mipmap_linear&&texture.min_filter!=cgltf_filter_type_linear_mipmap_linear))
            return fail("Static inspection unsupported texture sampler.");
        seen_images[texture.image]=true;
        seen[slot]=true;material.semantic=slot?"Eye":"Skin";material.region=slot?"":"Face";
        const auto* pos=cgltf_find_accessor(&p,cgltf_attribute_type_position,0);
        const auto* normal=cgltf_find_accessor(&p,cgltf_attribute_type_normal,0);
        const auto* uv=cgltf_find_accessor(&p,cgltf_attribute_type_texcoord,0);
        const auto count=pos?pos->count:0;
        const auto* indices=p.indices;
        if(!count||count>remaining_vertices||!dense_float(pos,cgltf_type_vec3,count)||
            !dense_float(normal,cgltf_type_vec3,count)||!dense_float(uv,cgltf_type_vec2,count)||
            (face&&!dense_float(face,cgltf_type_scalar,count))||
            !indices||!indices->count||indices->count%3||indices->count>remaining_indices||indices->normalized||indices->is_sparse||
            !indices->buffer_view||indices->type!=cgltf_type_scalar||
            (indices->component_type!=cgltf_component_type_r_8u&&indices->component_type!=cgltf_component_type_r_16u&&indices->component_type!=cgltf_component_type_r_32u))
            return fail("Static inspection invalid dense vertex/normal/UV/index stream.");
        remaining_vertices-=count;remaining_indices-=indices->count;
        Asset::Surface surface{};surface.role=static_cast<Asset::Role>(slot);
        surface.node_name=node_name;surface.mesh_name=mesh_name;surface.material_name=material.name;
        surface.material=static_cast<std::uint32_t>(id);
        auto& w=surface.source_world;cgltf_node_transform_world(&node,w.data());
        if(!Finite(w)||w[3]!=0.F||w[7]!=0.F||w[11]!=0.F||w[15]!=1.F||
            std::ranges::any_of(w,[](float v){return std::abs(v)>128.F;}))
            return fail("Static inspection invalid affine transform.");
        const std::array<double,3> c0{w[0],w[1],w[2]},c1{w[4],w[5],w[6]},c2{w[8],w[9],w[10]};
        const auto cross=[](const auto& a,const auto& b){return std::array<double,3>{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};};
        const auto dot=[](const auto& a,const auto& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        const auto n0=cross(c1,c2),n1=cross(c2,c0),n2=cross(c0,c1);
        const auto det=dot(c0,n0);
        if(!std::isfinite(det)||std::abs(det)<1e-12)return fail("Static inspection singular normal transform.");
        surface.mirrored=det<0.;
        surface.vertices.resize(count);
        for(std::size_t v=0;v<count;++v){
            auto& outv=surface.vertices[v];std::array<float,3> local,local_normal;
            if(!cgltf_accessor_read_float(pos,v,local.data(),3)||!cgltf_accessor_read_float(normal,v,local_normal.data(),3)||
                !cgltf_accessor_read_float(uv,v,outv.uv0.data(),2)||!Finite(local)||!Finite(local_normal)||!Finite(outv.uv0))
                return fail("Static inspection nonfinite source vertex.");
            if(face&&(!cgltf_accessor_read_float(face,v,&outv.face_ownership,1)||
                !std::isfinite(outv.face_ownership)||outv.face_ownership<0.F||outv.face_ownership>1.F))
                return fail("Static inspection face ownership scalar must be finite [0,1].");
            const auto source_len=std::hypot(local_normal[0],local_normal[1],local_normal[2]);
            if(std::abs(source_len-1.F)>.002F)return fail("Static inspection missing/nonunit authored normal.");
            outv.position=TransformPoint(w,local);
            std::array<double,3> transformed{};
            for(unsigned k=0;k<3;++k)transformed[k]=(n0[k]*local_normal[0]+n1[k]*local_normal[1]+n2[k]*local_normal[2])/det;
            const double length=std::hypot(transformed[0],transformed[1],transformed[2]);
            if(!std::isfinite(length)||length<1e-12||!Finite(outv.position)||
                std::ranges::any_of(outv.position,[](float x){return std::abs(x)>128.F;})||
                std::ranges::any_of(outv.uv0,[](float x){return std::abs(x)>128.F;}))
                return fail("Static inspection invalid transformed position/normal/UV.");
            for(unsigned k=0;k<3;++k)outv.normal[k]=static_cast<float>(transformed[k]/length);
        }
        surface.indices.reserve(indices->count);
        for(std::size_t j=0;j<indices->count;j+=3){
            const auto a=cgltf_accessor_read_index(indices,j),b=cgltf_accessor_read_index(indices,j+1),c=cgltf_accessor_read_index(indices,j+2);
            if(a>=count||b>=count||c>=count||a==b||b==c||c==a)return fail("Static inspection invalid triangle.");
            const auto& u=surface.vertices[a].position;const auto& v=surface.vertices[b].position;const auto& z=surface.vertices[c].position;
            const std::array<double,3> ab{v[0]-u[0],v[1]-u[1],v[2]-u[2]},ac{z[0]-u[0],z[1]-u[1],z[2]-u[2]};
            const auto area=cross(ab,ac);
            if(dot(area,area)<=1e-24)return fail("Static inspection degenerate indexed triangle.");
            surface.indices.insert(surface.indices.end(),{static_cast<std::uint32_t>(a),
                static_cast<std::uint32_t>(surface.mirrored?c:b),static_cast<std::uint32_t>(surface.mirrored?b:c)});
        }
        if(face){
            // Count only vertices actually referenced by triangles. Unused
            // accessor rows cannot manufacture excluded/core/transition proof.
            // This is scalar integrity, not an anatomical region judgement.
            std::vector<bool> referenced(surface.vertices.size());
            for(const auto i:surface.indices)referenced[i]=true;
            Asset::FaceOwnershipCounts measured{};bool interior=false;
            for(std::size_t i=0;i<referenced.size();++i)if(referenced[i]){
                const float w=surface.vertices[i].face_ownership;
                if(w==0.F)++measured.excluded;else if(w==1.F)++measured.core;else ++measured.transition;
                interior|=w>=.05F&&w<=.95F;
            }
            if(!measured.excluded||!measured.core||!measured.transition||!interior)
                return fail("Static inspection requires referenced zero/core/transition ownership support.");
            out->face_ownership_=measured;
        }
        out->surfaces_.push_back(std::move(surface));
    }
    if(out->surfaces_.size()!=3||!std::ranges::all_of(seen,[](bool x){return x;})||
        bool(out->face_ownership_)!=(mode==Asset::FaceOwnershipMode::Required))
        return fail("Static inspection all three actual roles required.");
    std::ranges::sort(out->surfaces_,[](const auto& a,const auto& b){return a.role<b.role;});
    return out;
}
