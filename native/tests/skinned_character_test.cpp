#include "native_skinned_character.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace
{
constexpr CharacterMatrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};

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
    if (!KnownWeights() || CharacterFacingYaw(false,0.F,1.F) != 0.F ||
        std::cos(CharacterFacingYaw(true,0.F,1.F)) > -0.9999F ||
        std::abs(std::sin(CharacterFacingYaw(false,1.F,0.F)) - 1.F) > 0.0001F) return 1;
    if (argc == 1) return 0;
    if (argc > 3) return 1;
    return ExerciseAsset(argv[1], argc == 3) ? 0 : 2;
}
