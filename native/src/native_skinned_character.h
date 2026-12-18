#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using CharacterMatrix = std::array<float, 16>; // glTF column-major matrices.

struct SkinJoint
{
    std::uint32_t node;
    CharacterMatrix inverse_bind;
};

struct SkinVertex
{
    std::array<float, 3> position;
    std::array<std::uint32_t, 4> joints;
    std::array<float, 4> weights;
    std::optional<std::array<float, 3>> normal;
    std::optional<std::array<float, 2>> uv0;
};

struct CharacterFaceField
{
    std::uint32_t image;
    std::uint32_t head;
    std::array<float,4> parameters; // threshold softness, mirror seam, shadow and light ramp coordinates
    float shadow_fill_luma = 0.F;
};

struct CharacterCameraCorrection
{
    std::uint32_t head;
    std::array<float,3> center; // positive-side center in the bind-space actor model
    std::array<float,3> radii;
    float negative_metres;
    float positive_metres;
};

struct CharacterMaterial
{
    std::string name;
    std::array<float, 4> base_color;
    std::optional<std::uint32_t> base_texture;
    std::uint32_t base_texcoord;
    float alpha_cutoff;
    enum class Alpha { Opaque, Mask, Blend } alpha;
    std::string semantic = "Generic";
    std::string region;
    float eye_catchlight = 0.0F;
    std::optional<std::uint32_t> hair_image;
    std::array<float,4> hair_band{}; // center, width, softness, strength
    std::optional<CharacterFaceField> face_field;
    float outline_width_scale = 1.0F;
    bool hair_cutout_mips = false;
    std::optional<CharacterCameraCorrection> camera_correction;
};

struct SkinnedPrimitive
{
    std::uint32_t node;
    std::uint32_t skin;
    std::optional<std::uint32_t> material;
    std::uint32_t vertex_stream;
    std::vector<std::uint32_t> indices;
};

struct CharacterImage
{
    std::string name;
    std::string media_type;
    std::vector<std::uint8_t> encoded;
};

struct CharacterTexture
{
    std::uint32_t image;
    int wrap_s;
    int wrap_t;
    int min_filter;
    int mag_filter;
};

struct SkinnedCharacter
{
    bool faces_negative_z{};
    std::vector<std::string> node_names;
    std::vector<std::optional<std::uint32_t>> node_parents;
    std::vector<CharacterMatrix> bind_local;
    std::vector<CharacterMatrix> bind_world;
    std::vector<std::vector<SkinJoint>> skins;
    std::vector<CharacterMaterial> materials;
    std::vector<CharacterImage> images;
    std::vector<CharacterTexture> textures;
    std::vector<std::vector<SkinVertex>> vertex_streams;
    std::vector<SkinnedPrimitive> primitives;
};

// First v1 importer slice: embedded GLB/VRM, indexed triangles, one four-weight palette.
// Preserves embedded PNG/JPEG (no external reads), but does not evaluate morphs or animations.
std::optional<SkinnedCharacter> LoadSkinnedCharacter(const char* path, std::string& error);
std::optional<SkinnedCharacter> LoadSkinnedCharacterBytes(std::string_view bytes, std::string& error);

// Compute a model/world-space position from a skin palette and current world-space
// node poses. Geometry downstream must not apply the mesh node transform again.
std::optional<std::array<float, 3>> SkinPosition(const SkinVertex& vertex,
    std::span<const SkinJoint> palette, std::span<const CharacterMatrix> pose_world);

// Align the asset's standard forward axis to an observed world direction.
float CharacterFacingYaw(bool faces_negative_z, float world_x, float world_z);
