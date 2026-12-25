#include "native_skinned_character.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numbers>
#include <iterator>
#include <limits>
#include <numbers>

namespace
{
constexpr CharacterMatrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};

bool CameraWeights()
{
    CharacterCameraMorph binding{0,0,45.F,10.F,35.F,30.F,.8F};
    const auto ray=[](float yaw,float pitch) {
        constexpr float radians=std::numbers::pi_v<float>/180.F;
        return std::array{std::sin(yaw*radians)*std::cos(pitch*radians),
            std::sin(pitch*radians),std::cos(yaw*radians)*std::cos(pitch*radians)};
    };
    const auto at=[&](float yaw,float pitch){return CameraMorphWeight(binding,ray(yaw,pitch));};
    const auto close=[](float a,float b){return std::abs(a-b)<0.00001F;};
    if (!close(at(45,10),.8F) || !close(at(62.5F,10),.4F) ||
        !close(at(45,25),.4F) || !close(at(62.5F,25),.2F) ||
        at(-45,10)!=0.F || at(85,10)!=0.F || at(45,-25)!=0.F ||
        CameraMorphWeight(binding,{0,0,0})!=0.F ||
        CameraMorphWeight(binding,{0,1,0})!=0.F ||
        CameraMorphWeight(binding,{0,0,std::numeric_limits<float>::quiet_NaN()})!=0.F)
        return false;
    auto far=ray(45,10), near=far;
    for (std::size_t i=0;i<far.size();++i) { far[i]*=1e30F; near[i]*=1e-30F; }
    if (!close(CameraMorphWeight(binding,far),.8F) || !close(CameraMorphWeight(binding,near),.8F)) return false;
    // Both observed right-ear views must receive the same full corrective:
    // idle yaw/pitch 44.65/10.99 and moving 53.36/25.96.
    binding={0,0,49.F,18.5F,24.F,35.F,1.F,7.F,9.F};
    if (!close(at(44.65F,10.99F),1.F) || !close(at(53.36F,25.96F),1.F) ||
        !close(at(64.5F,18.5F),.5F) || !close(at(49.F,40.5F),.5F) ||
        at(74.F,18.5F)!=0.F || at(49.F,54.5F)!=0.F ||
        at(-49.F,18.5F)!=0.F) return false;
    auto invalid=binding;invalid.yaw_core_degrees=24.F;
    if (CameraMorphWeight(invalid,ray(49,18.5F))!=0.F) return false;
    invalid=binding;invalid.pitch_core_degrees=std::numeric_limits<float>::quiet_NaN();
    if (CameraMorphWeight(invalid,ray(49,18.5F))!=0.F) return false;
    binding={0,0,45.F,10.F,35.F,30.F,.8F};
    binding.yaw_degrees=180.F;
    if (!close(at(179,10),at(-179,10)) || !close(at(-180,10),.8F)) return false;
    binding.pitch_degrees=80.F;
    if (!(at(180,80)>at(180,85) && at(180,85)>at(180,89)) ||
        at(180,89.99F)>0.00001F || at(180,90)!=0.F) return false;
    binding.pitch_degrees=-80.F;
    return close(at(180,-80),.8F) && at(180,-90)==0.F && at(180,-89.99F)<0.00001F;
}

bool KnownWeights()
{
    auto left = identity, right = identity, inverse = identity;
    left[12] = 1.0F;
    right[12] = 5.0F;
    inverse[12] = -1.0F;
    const std::array poses{left, right};
    const std::array palette{SkinJoint{0,inverse}, SkinJoint{1,identity}};
    SkinVertex vertex{{-2, 6, -4},{0,1,0,0},{0.75F,0.25F,0,0},{},{}};
    const auto p = SkinPosition(vertex, palette, poses);
    if (!p || *p != std::array{-0.75F, 6.0F, -4.0F}) return false;
    vertex.joints[1] = 2;
    return !SkinPosition(vertex, palette, poses);
}

bool ExerciseMorphAsset(const char* filename, bool expect_rejection)
{
    std::string error;
    const std::string path(filename);
    std::ifstream input(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
    if (!input) return false;
    const std::string bytes(std::istreambuf_iterator<char>{input}, {});
    const auto asset = LoadSkinnedCharacterBytes(bytes, error);
    if (expect_rejection) return !asset && !error.empty();
    if (!asset) { std::cerr << error << '\n'; return false; }
    if (asset->primitives.size() != 4 || asset->vertex_streams.size() != 1 ||
        asset->morph_delta_streams.size() != 3) return false;
    const auto& primitives = asset->primitives;
    for (std::size_t i = 0; i < primitives.size(); ++i)
    {
        if (primitives[i].morph_targets.size() != 1) return false;
        const auto& target = primitives[i].morph_targets.front();
        if (target.name != "Cheek 45" || target.default_weight != (i < 2 ? .25F : .75F) ||
            !target.position || !target.normal || target.tangent) return false;
    }
    const auto& a = primitives[0].morph_targets.front();
    const auto& b = primitives[1].morph_targets.front();
    const auto& c = primitives[2].morph_targets.front();
    const auto& d = primitives[3].morph_targets.front();
    if (a.position == b.position || a.normal != b.normal || a.position != c.position ||
        b.position != d.position) return false;
    using Delta = std::array<float,3>;
    const auto& base = asset->vertex_streams[primitives[0].vertex_stream][0];
    const auto zero = BlendCharacterVertex(*asset, primitives[0], 0, std::array{0.F});
    const auto active = BlendCharacterVertex(*asset, primitives[0], 0, std::array{.5F});
    const auto alternate = BlendCharacterVertex(*asset, primitives[1], 0, std::array{.5F});
    if (!zero || !active || !alternate || zero->position != base.position || zero->normal != base.normal ||
        active->position != Delta{.4375F,0,0} || active->normal != Delta{.4375F,0,1} ||
        active->joints != base.joints || active->weights != base.weights ||
        alternate->position != base.position || alternate->normal != active->normal ||
        BlendCharacterVertex(*asset, primitives[0], 0, {}) ||
        BlendCharacterVertex(*asset, primitives[0], 3, std::array{.5F}) ||
        BlendCharacterVertex(*asset, primitives[0], 0, std::array{std::numeric_limits<float>::infinity()}))
        return false;
    auto rotated = asset->bind_world;
    // Rotate the root joint 90 degrees around Z: +X bind-space delta becomes +Y.
    rotated[1] = CharacterMatrix{0,1,0,0, -1,0,0,0, 0,0,1,0, 0,0,0,1};
    const auto skinned = SkinPosition(*active, asset->skins[primitives[0].skin], rotated);
    if (!skinned || *skinned != Delta{0,.4375F,0}) return false;
    return asset->morph_delta_streams[*a.position] == std::vector<Delta>{{.875F,0,0},{.25F,0,0},{0,.75F,0}} &&
        asset->morph_delta_streams[*b.position] == std::vector<Delta>{{0,0,0},{0,0,.5F},{0,0,0}} &&
        asset->morph_delta_streams[*a.normal] == std::vector<Delta>{{.875F,0,0},{0,0,0},{0,.75F,0}};
}

bool ExerciseExpressions(const char* filename,std::string_view mode)
{
    std::string error;
    auto asset=LoadSkinnedCharacter(filename,error);
    if (!asset) { std::cerr << error << '\n'; return false; }
    if (mode=="--no-expressions") return asset->expressions.empty();
    if (mode=="--vrm-expressions")
    {
        for (const auto& expression:asset->expressions)
        {
            std::size_t changed=0,affected=0;
            for (const auto& primitive:asset->primitives)
            {
                const auto weights=CharacterExpressionWeights(*asset,primitive,
                    std::array{CharacterExpressionAmount{expression.id,1.F}});
                if (!weights) return false;
                if (std::ranges::all_of(*weights,[](float w){return w==0.F;})) continue;
                ++affected;
                const auto& base=asset->vertex_streams[primitive.vertex_stream];
                for (auto idx:primitive.indices)
                {
                    const auto vertex=BlendCharacterVertex(*asset,primitive,idx,*weights);
                    if (!vertex) return false;
                    changed+=vertex->position!=base[idx].position;
                }
            }
            std::cout << "Expression " << expression.id << " binds=" << expression.binds.size()
                << " primitives=" << affected << " changed indices=" << changed << '\n';
            if ((expression.id=="joy" || expression.id=="blink") && !changed) return false;
        }
        return std::ranges::find(asset->expressions,"joy",&CharacterExpression::id)!=asset->expressions.end() &&
            std::ranges::find(asset->expressions,"blink",&CharacterExpression::id)!=asset->expressions.end();
    }
    if (asset->expressions.size()!=3 || asset->primitives.size()!=4) return false;
    for (const auto& primitive:asset->primitives)
    {
        const auto calculate=[&](std::initializer_list<CharacterExpressionAmount> values) {
            return CharacterExpressionWeights(*asset,primitive,{values.begin(),values.size()});
        };
        const auto zero=calculate({});
        const auto joy=calculate({{"joy",.5F}});
        const auto blink_lo=calculate({{"blink",.49F}});
        const auto blink_hi=calculate({{"blink",.5F}});
        const auto both=calculate({{"joy",1.F},{"blink",1.F}});
        const auto custom=calculate({{"custom:Accent",1.F}});
        if (!zero || !joy || !blink_lo || !blink_hi || !both || !custom ||
            *zero!=std::vector{0.F} || *joy!=std::vector{.25F} || *blink_lo!=std::vector{0.F} ||
            *blink_hi!=std::vector{.75F} || *both!=std::vector{1.F} || *custom!=std::vector{.25F} ||
            calculate({{"joy",-.1F}}) || calculate({{"joy",std::numeric_limits<float>::quiet_NaN()}}) ||
            calculate({{"joy",1.F},{"joy",0.F}}) || calculate({{"missing",0.F}})) return false;
    }
    // The same numerical local target on an unrelated mesh is untouched.
    auto unrelated=asset->primitives.front();
    unrelated.mesh=123;
    const auto weights=CharacterExpressionWeights(*asset,unrelated,std::array{CharacterExpressionAmount{"joy",1.F}});
    return weights && *weights==std::vector{0.F};
}

bool ExpressionPreservation()
{
    SkinnedCharacter asset;
    asset.vertex_streams.resize(1);
    asset.vertex_streams[0].resize(3);
    for (auto& vertex:asset.vertex_streams.front()) vertex.normal=std::array{0.F,0.F,1.F};
    // Vertex 0 = mouth, vertex 1 = eyelid, vertex 2 = untouched.
    using D=std::array<float,3>;
    asset.morph_delta_streams={
        {D{.02F,0,0},D{0,.01F,0},D{}},
        {D{},D{0,-.02F,0},D{}},
        {D{.02F,0,0},D{},D{}},
        {D{},D{},D{}},
    };
    SkinnedPrimitive p{};
    p.vertex_stream=0;p.skin=0;p.mesh=0;p.indices={0,1,2};
    p.morph_targets={{"smile",0.F,0,3,{}},{"blink",0.F,1,3,{}},{"mouth",0.F,2,3,{}}};
    asset.primitives={p,p}; // shared material streams must be validated once
    asset.expressions={{"smile",false,{{0,0,1.F}}},{"blink",false,{{0,1,1.F}}},
                       {"mouth",false,{{0,2,1.F}}}};
    const auto valid=[&]{return ValidateCharacterExpressionPreservation(asset,"smile","blink","mouth");};
    if (!valid() || ValidateCharacterExpressionPreservation(asset,"smile","blink","unknown") ||
        ValidateCharacterExpressionPreservation(asset,"smile","blink","smile")) return false;
    // Mouth remains the exact base contribution at open, intermediate,
    // and fully closed states; eyelid uses just its authored blink at 1.
    for (const float blink:{0.F,.5F,1.F})
    {
        const auto weights=CharacterExpressionWeights(asset,p,std::array{
            CharacterExpressionAmount{"smile",.5F*(1.F-blink)},
            CharacterExpressionAmount{"blink",blink},
            CharacterExpressionAmount{"mouth",.5F*blink}});
        if (!weights) return false;
        auto mouth=BlendCharacterVertex(asset,p,0,*weights);
        auto eye=BlendCharacterVertex(asset,p,1,*weights);
        if (!mouth || !eye || mouth->position!=D{.01F,0,0} ||
            std::abs(eye->position[1]-(.01F*.5F*(1.F-blink)-.02F*blink))>1e-7F)
            return false;
    }
    asset.morph_delta_streams[2][1]={0,.01F,0}; // authored but overlaps blink
    if (valid()) return false;
    asset.morph_delta_streams[2][1]={};
    asset.morph_delta_streams[2][0][0]=.03F; // not base subset
    if (valid()) return false;
    asset.morph_delta_streams[2][0][0]=.02F;
    asset.expressions[2].binary=true;
    if (valid()) return false;
    asset.expressions[2].binary=false;
    asset.expressions[2].binds[0].target=0; // alias of base
    if (valid()) return false;
    asset.expressions[2].binds[0].target=2;
    // Normal overlap cannot sneak through position-only checking, even
    // if all original normals are still well formed.
    asset.morph_delta_streams.push_back({D{.01F,0,0},D{},D{}});
    for (auto& primitive:asset.primitives) primitive.morph_targets[1].normal=4;
    if (valid()) return false;
    for (auto& primitive:asset.primitives) primitive.morph_targets[1].normal=3;
    if (!valid()) return false;
    asset.morph_delta_streams[2][0]={}; // empty preserve is not a usable expression
    return !valid();
}

bool ExerciseAsset(const char* filename, bool canonical_shino)
{
    std::string error;
    const auto asset = LoadSkinnedCharacter(filename, error);
    if (!asset) { std::cerr << error << '\n'; return false; }
    if (canonical_shino && (!asset->faces_negative_z || asset->primitives.size() != 67 || asset->skins.size() != 3 ||
        asset->materials.size() != 17 || asset->images.size() != 30 || asset->skins[0].size() != 148 ||
        asset->skins[1].size() != 148 || asset->skins[2].size() != 148)) return false;

    auto moved = asset->bind_world;
    const auto& first = asset->primitives.front();
    const auto& sample = asset->vertex_streams[first.vertex_stream].front();
    auto joint = std::max_element(sample.weights.begin(), sample.weights.end()) - sample.weights.begin();
    const auto moved_node = asset->skins[first.skin][sample.joints[joint]].node;
    moved[moved_node][12] += 0.25F;
    std::size_t vertices = 0, indices = 0, textured = 0, affected = 0;
    std::vector<bool> tested_streams(asset->vertex_streams.size());
    for (const auto& primitive : asset->primitives)
    {
        indices += primitive.indices.size();
        if (primitive.material && asset->materials[*primitive.material].base_texture)
        {
            const auto ref = *asset->materials[*primitive.material].base_texture;
            if (ref >= asset->textures.size() || asset->textures[ref].image >= asset->images.size() ||
                asset->images[asset->textures[ref].image].encoded.empty()) return false;
            ++textured;
        }
        if (tested_streams[primitive.vertex_stream]) continue;
        tested_streams[primitive.vertex_stream] = true;
        for (const auto& v : asset->vertex_streams[primitive.vertex_stream])
        {
            if (canonical_shino && (!v.normal || !v.uv0)) return false;
            const auto rest = SkinPosition(v, asset->skins[primitive.skin], asset->bind_world);
            const auto pose = SkinPosition(v, asset->skins[primitive.skin], moved);
            float influence = 0.0F;
            for (std::size_t k = 0; k < v.weights.size(); ++k)
                if (asset->skins[primitive.skin][v.joints[k]].node == moved_node) influence += v.weights[k];
            if (influence > 0) ++affected;
            if (!rest || !pose || std::abs((*pose)[0] - (*rest)[0] - 0.25F * influence) > 0.0001F ||
                std::abs((*pose)[1] - (*rest)[1]) > 0.0001F ||
                std::abs((*pose)[2] - (*rest)[2]) > 0.0001F) return false;
            ++vertices;
        }
    }
    std::cout << asset->primitives.size() << " primitives, " << vertices << " weighted vertices, "
        << asset->vertex_streams.size() << " shared vertex streams, " << indices << " indices, " << textured << " textured primitives with " << asset->images.size() << " embedded images; moving one joint affected " << affected << "/" << vertices
        << " vertices exactly as weighted\n";
    return vertices && indices && affected && (!canonical_shino || (textured && affected < vertices));
}
}

int main(int argc, char** argv)
{
    if (!CameraWeights()) { std::cerr << "Camera morph angular envelope failed\n"; return 5; }
    if (!KnownWeights()) return 1;
    if (!ExpressionPreservation()) {std::cerr << "Expression preservation validation failed\n"; return 9;}
    for (const bool negative_z : {false,true})
        for (const auto& [x,z] : std::array<std::array<float,2>,8>{
            {{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1}}})
        {
            const auto yaw=CharacterFacingYaw(negative_z,x,z);
            const auto sign=negative_z ? -1.F : 1.F;
            const auto norm=std::hypot(x,z);
            if (std::abs(-sign*std::sin(yaw)-x/norm)>0.0001F ||
                std::abs(sign*std::cos(yaw)-z/norm)>0.0001F)
            {
                std::cerr << "Rendered forward is not aligned with movement: " << x << ',' << z << '\n';
                return 1;
            }
        }
    for (bool negative_z : {false,true})
    {
        if (CharacterSpawnFacingYaw(negative_z,std::nullopt)!=CharacterFacingYaw(negative_z,0.F,1.F))
            return 6;
        for (float degrees : {-180.F,-135.F,-90.F,-45.F,0.F,45.F,90.F,135.F,180.F})
        {
            const auto yaw=CharacterSpawnFacingYaw(negative_z,degrees);
            const auto rad=degrees*std::numbers::pi_v<float>/180.F;
            const auto sign=negative_z ? -1.F : 1.F;
            if (std::abs(-sign*std::sin(yaw)-std::sin(rad))>1e-5F ||
                std::abs(sign*std::cos(yaw)-std::cos(rad))>1e-5F || std::abs(yaw)>8.F)
                return 7;
        }
    }
    std::cout << "Both model forward conventions face all eight movement headings.\n";
    if (argc == 1) return 0;
    if (argc > 3) return 1;
    if (argc == 3 && (std::string_view(argv[2]) == "--expression" ||
        std::string_view(argv[2]) == "--no-expressions" || std::string_view(argv[2]) == "--vrm-expressions"))
        return ExerciseExpressions(argv[1],argv[2]) ? 0 : 8;
    if (argc == 3 && std::string_view(argv[2]) == "--morph")
        return ExerciseMorphAsset(argv[1], false) ? 0 : 3;
    if (argc == 3 && std::string_view(argv[2]) == "--reject-morph")
        return ExerciseMorphAsset(argv[1], true) ? 0 : 4;
    if (argc == 3 && std::string_view(argv[2]) != "--pinned-shino") return 1;
    return ExerciseAsset(argv[1], argc == 3) ? 0 : 2;
}
