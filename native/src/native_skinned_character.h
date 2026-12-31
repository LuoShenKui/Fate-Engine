#pragma once

#include "native_vrm_spring.h"
#include "native_garment_contacts.h"
#include "native_garment_layers.h"
#include "native_authored_patch_data.h"
#include "native_jolt_fabric_material.h"
#include "character_ramp_guide.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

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
    float outline_vertex_alpha = 1.F;
    float shadow_bias = 0.F; // explicit signed artist threshold offset, never COLOR_0 alpha
};

struct CharacterFacePaintedShadow
{
    // Artist-authored shadow mask in the blue channel of the signed Face field.
    // Multiply after directional ramp/fill, independently of eye and hair details.
    float strength = 0.F;
    std::array<float,3> tint_linear{1.F,1.F,1.F};
    bool operator==(const CharacterFacePaintedShadow&) const = default;
};

struct CharacterFaceField
{
    std::uint32_t image;
    std::uint32_t head;
    std::array<float,4> parameters; // threshold softness, mirror seam, shadow and light ramp coordinates
    float shadow_fill_luma = 0.F;
    std::optional<CharacterFacePaintedShadow> painted_shadow;
    // Optional min U/V and max U/V in mesh UV0; the separate field occupies its whole texture.
    std::optional<std::array<float,4>> uv_rect;
};

struct CharacterCorrectionPitch
{
    float above_scale, below_scale; // 0 = disable, 1 = authored horizontal magnitude.
    bool operator==(const CharacterCorrectionPitch&) const = default;
};

struct CharacterCameraCorrection
{
    std::uint32_t head;
    std::array<float,3> center; // positive-side center in the bind-space actor model
    std::array<float,3> radii;
    float negative_metres;
    float positive_metres;
    std::optional<CharacterCorrectionPitch> pitch;
};

enum class FaceLayerRole { None, BangsOccluder, RevealLine };

// Independent signed surface-attached, unsigned-distance line-art mask.
struct CharacterSurfaceInk
{
    std::uint32_t image{}, resolution{};
    float max_distance_texels{}, half_width_texels{}, strength{};
    std::array<float,3> tint_linear_rgb{1.F,1.F,1.F};
};

// Optional signed appearance action, evaluated only on the bound iris RGB.
// Alpha, UVs, sampler, geometry and source image bytes are immutable.
struct CharacterIrisPalette
{
    enum class Hue { Teal, Violet, OriginalTeal, OriginalViolet, OriginalAmber, OriginalHairBlack, OriginalHairHoney, OriginalHairSilver, OriginalSkinWarm, OriginalSkinBronze };
    Hue hue=Hue::Teal;
    float weight=0.F;
    bool operator==(const CharacterIrisPalette&)const=default;
};

// Legacy type name retained for existing call sites; texture palette is now
// a general signed, actor-local color transform.
using CharacterTexturePalette=CharacterIrisPalette;

// Signed, actor-local alpha composite order; absent on legacy imports.
struct CharacterEyeOverlayStack
{
    std::string group;
    int rank{};
    bool operator==(const CharacterEyeOverlayStack&) const = default;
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
    bool use_outline_vertex_alpha = false;
    bool hair_cutout_mips = false;
    FaceLayerRole face_layer = FaceLayerRole::None;
    std::optional<CharacterCameraCorrection> camera_correction;
    // Authored hair highlight remains legacy directional at response=1.
    // Low response lets the actual artist UV mask drive a stable painted band.
    float hair_view_response=1.F;
    std::array<float,3> hair_highlight_tint{.21F,.33F,.53F};
    // Explicit signed override of imported RGB only; alpha is never edited.
    std::optional<std::array<float,3>> authored_base_rgb;
    bool hair_mask_mips=false; // opt-in linear painted-highlight mask filtering, not face SDF
    float vertex_shadow_bias_strength=0.F;
    std::optional<CharacterSurfaceInk> surface_ink;
    std::optional<CharacterTexturePalette> texture_palette;
    std::optional<CharacterRampNormalGuide> ramp_normal_guide;
    std::optional<CharacterEyeOverlayStack> eye_overlay_stack;
};

// The diffuse guide must not take ownership from the specialized face/eye
// pipeline. The loader also checks authored-but-not-yet-decoded fields and
// assignment to actual primitives.
inline bool CanUseCharacterRampNormalGuide(const CharacterMaterial& material)
{
    return material.semantic!="Eye" && material.region!="Face" && material.region!="Line" &&
        material.alpha!=CharacterMaterial::Alpha::Blend && !material.face_field && material.face_layer==FaceLayerRole::None;
}

// Geometry/UV eligibility for a selected slot is checked by the Project
// loader. This predicate keeps its material rules and the editor choices aligned.
inline bool CanUseCharacterFaceLayerRole(const CharacterMaterial& material,FaceLayerRole role)
{
    if (role==FaceLayerRole::None) return true;
    if (!material.base_texture || material.base_texcoord!=0U) return false;
    if (role==FaceLayerRole::BangsOccluder)
        return material.semantic=="Hair" && material.alpha==CharacterMaterial::Alpha::Mask &&
            material.alpha_cutoff>0.F && material.alpha_cutoff<material.base_color[3];
    return role==FaceLayerRole::RevealLine && material.base_color[3]>0.F &&
        material.alpha==CharacterMaterial::Alpha::Blend &&
        (material.semantic=="Eye" || (material.semantic=="Generic" && material.region=="Line"));
}

struct CharacterMorphTarget
{
    std::string name; // Empty if the author did not provide a name.
    float default_weight{};
    // Each index references a shared, decoded float VEC3 delta stream.
    std::optional<std::uint32_t> position, normal, tangent;
};

struct CharacterCameraMorph
{
    std::uint32_t head, target;
    float yaw_degrees, pitch_degrees, yaw_radius_degrees, pitch_radius_degrees, peak_weight;
    float yaw_core_degrees{}, pitch_core_degrees{}; // Optional full-weight plateau; outer extents remain fade boundaries.
};

inline constexpr std::size_t MaxCameraMorphsPerMaterial = 4;

// VRM 0.x expressions address mesh-local authored morph indices, not
// material names, node names or generated target names.
struct CharacterExpressionBind
{
    std::uint32_t mesh, target;
    float weight; // normalized [0,1]
};
struct CharacterExpression
{
    std::string id;
    bool binary{};
    std::vector<CharacterExpressionBind> binds;
};
struct CharacterExpressionAmount
{
    std::string_view id;
    float weight;
};

struct SkinnedPrimitive
{
    std::uint32_t node;
    std::uint32_t skin;
    std::optional<std::uint32_t> material;
    std::uint32_t vertex_stream;
    std::vector<std::uint32_t> indices;
    std::vector<CharacterMorphTarget> morph_targets;
    std::vector<CharacterCameraMorph> camera_morphs;
    std::uint32_t mesh{}; // imported glTF mesh identity (for authored expressions)
    bool has_shadow_bias=false;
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

struct CharacterClothCage
{
    struct Pin {std::uint32_t cage_vertex;std::vector<std::pair<std::uint32_t,double>> sources;
        bool operator==(const Pin&)const=default;};
    std::vector<std::array<float,3>> vertices;
    std::vector<std::uint32_t> triangles;
    std::vector<Pin> pins;
    std::vector<float> excursion_fraction; // optional painted 0..1, otherwise pin-geodesic envelope
    std::optional<std::array<std::uint32_t,2>> periodic_grid; // rings, sectors for an authored skirt cage
    struct Mapping {
        std::vector<fate::npr::AuthoredClothPatch> patches;
        std::vector<fate::npr::AuthoredClothCoordinate> coordinates;
        bool operator==(const Mapping&)const=default;
    };
    std::optional<Mapping> authored_mapping; // explicit DCC source correspondence for arbitrary triangle/quad cages
    float max_binding_distance_metres{};
    bool operator==(const CharacterClothCage&)const=default;
};
struct CharacterGarmentContact
{
    std::uint32_t stream, pelvis, mask_image;
    std::uint32_t material_slot{}; // signed Cloth material owning this garment
    std::uint32_t body_slot{}; // signed masked Skin collision source
    std::uint8_t mask_cutoff;
    std::array<std::array<std::uint32_t,2>,2> thighs;
    std::vector<std::uint32_t> body_indices, garment_indices;
    fate::npr::GarmentContactSettings settings;
    float hem_max_drop_metres=0.F; // Optional ordinary-run art correction.
    bool jolt_cloth=false; // opt-in signed cloth simulation; legacy unchanged
    bool jolt_follow_presented_pose=false; // signed player support/art collision pose; old path unchanged
    float jolt_vertex_radius_metres=.006F; // signed physical collision envelope; default preserves legacy
    float jolt_max_skin_distance_metres=.22F; // optional signed fabric excursion; old profile exact default
    JoltFabricMaterial jolt_fabric_material{}; // optional signed physical parameter set
    std::vector<std::uint32_t> jolt_waist_follow_nodes; // opt-in authored waist skin guide; empty retains rigid pelvis
    std::optional<CharacterClothCage> jolt_authored_cage; // signed arbitrary triangle cage and source-bound pin list
    struct UnderLayer {
        std::uint32_t outer_slot{},mask_image{};
        std::uint8_t mask_cutoff{};
        std::vector<std::uint32_t> outer_indices;
        fate::npr::UnderGarmentLayerSettings settings;
    };
    std::optional<UnderLayer> under_layer;
};

// Signed identity recipe, validated against the exact imported GLB. v1 has
// only a narrower face family; widening needs a separate hair/face fit proof.
struct CharacterFaceWidthRecipe
{
    std::uint32_t mesh{}, head{};
    std::array<std::uint32_t,2> eye_sets{}, eyes{};
    bool eye_almond=false; // signed opt-in, positive round v1 rejected by posed topology audit
    bool operator==(const CharacterFaceWidthRecipe&) const = default;
};
struct CharacterAppearanceSlot
{
    std::uint32_t material{};
    std::array<float,3> chestnut{},silver{};
    std::optional<std::array<float,3>> chestnut_highlight,silver_highlight;
    bool brow=false;
    bool operator==(const CharacterAppearanceSlot&)const=default;
};
struct CharacterAppearanceRecipe
{
    std::uint32_t mesh{},iris_material{},iris_image{};
    std::vector<CharacterAppearanceSlot> hair_and_brow;
    bool operator==(const CharacterAppearanceRecipe&)const=default;
};
struct SkinnedCharacter
{
    bool faces_negative_z{};
    std::optional<NativeVrmSpring> authored_vrm0_springs;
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
    std::vector<CharacterExpression> expressions;
    std::vector<CharacterGarmentContact> garment_contacts;
    std::vector<std::vector<std::array<float, 3>>> morph_delta_streams;
    std::optional<CharacterFaceWidthRecipe> face_width_identity;
    std::optional<CharacterAppearanceRecipe> appearance_identity;
};

// First v1 importer slice: embedded GLB/VRM, indexed triangles, one four-weight palette.
// Preserves embedded PNG/JPEG and optional morph streams; neither animation nor
// default morph weights are automatically applied by the renderer.
std::optional<SkinnedCharacter> LoadSkinnedCharacter(const char* path, std::string& error);
std::optional<SkinnedCharacter> LoadSkinnedCharacterBytes(std::string_view bytes, std::string& error);

// Resolve a bounded authored expression mix for a single material primitive.
// Missing expressions reject explicit activation; no active groups = all zeros.
// Unlike an expression, the camera correctives are evaluated separately.
std::optional<std::vector<float>> CharacterExpressionWeights(const SkinnedCharacter& asset,
    const SkinnedPrimitive& primitive, std::span<const CharacterExpressionAmount> mix);

// Verify an authored continuous expression's optional blink-independent
// subset in bind space. The preserve group must be an exact subset of
// the base displacement, with no overlap with any active blink delta.
bool ValidateCharacterExpressionPreservation(const SkinnedCharacter& asset,
    std::string_view base, std::string_view blink, std::string_view preserve);

// Direction is the camera ray in posed head right/up/forward coordinates.
float CameraMorphWeight(const CharacterCameraMorph& binding, const std::array<float,3>& direction);

// Evaluate an explicit primitive-ordered blend in bind space, before skinning.
// Neutral weights preserve the original position and normal byte-for-byte.
std::optional<SkinVertex> BlendCharacterVertex(const SkinnedCharacter& asset,
    const SkinnedPrimitive& primitive, std::size_t index, std::span<const float> weights);

// Compute a model/world-space position from a skin palette and current world-space
// node poses. Geometry downstream must not apply the mesh node transform again.
std::optional<std::array<float, 3>> SkinPosition(const SkinVertex& vertex,
    std::span<const SkinJoint> palette, std::span<const CharacterMatrix> pose_world);

// Align the asset's standard forward axis to an observed world direction.
float CharacterFacingYaw(bool faces_negative_z, float world_x, float world_z);
// Author-facing world bearing, not a model-local yaw. Omitted preserves +Z.
float CharacterSpawnFacingYaw(bool faces_negative_z, std::optional<float> world_degrees);
