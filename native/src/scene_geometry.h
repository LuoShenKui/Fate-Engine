#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct StaticCollisionBox
{
    std::array<float,3> center{};
    std::array<float,3> half_extents{0.5F,0.5F,0.5F};
    bool operator==(const StaticCollisionBox&) const = default;
};

struct SceneGeometry
{
    // Flattened, Y-up world positions and triangle indices.
    std::vector<float> positions;
    std::vector<int> triangles;
    // Created only when a visual-only placement splits the render and
    // collision streams. Keep a compact vertex array so decorations cannot
    // affect navigation grid bounds.
    struct CollisionGeometry
    {
        std::vector<float> positions;
        std::vector<int> triangles;
        // Index boundaries for independent Jolt bodies. Recast still sees
        // the full triangle stream so routes can cross a body boundary.
        std::vector<std::size_t> partitions;
    };
    std::optional<CollisionGeometry> collision;
    std::span<const float> CollisionPositions() const
    { return collision ? std::span(collision->positions) : std::span(positions); }
    std::span<const int> CollisionTriangles() const
    { return collision ? std::span(collision->triangles) : std::span(triangles); }
    std::span<const std::size_t> CollisionPartitions() const
    { return collision ? std::span(collision->partitions) : std::span<const std::size_t>{}; }

    struct Background
    {
        std::size_t first_index{}, end_index{};
        std::size_t first_component{}, end_component{};
        bool ContainsTriangle(std::size_t i) const { return first_index <= i && i < end_index; }
        bool ContainsComponent(std::size_t i) const { return first_component <= i && i < end_component; }
    };
    // A single presentation-only mesh; never used by Jolt or authoring bounds.
    std::optional<Background> background;

    // Explicit per-instance suppression of scene-light casting only. Index
    // ranges are sorted, non-overlapping and triangle aligned. They retain
    // the normal color/receiving, hard-depth, picking and collision paths.
    struct NoSceneShadowRange
    {
        std::size_t first_index{}, end_index{};
        bool operator==(const NoSceneShadowRange&) const = default;
    };
    std::vector<NoSceneShadowRange> no_scene_shadow;

    // Render-only intervals in the flattened index array.
    struct ColorRange
    {
        std::size_t first_index{}, end_index{};
        std::array<float,3> linear_rgb{};
        float alpha=1.F;
        bool blended=false;
        bool operator==(const ColorRange&) const = default;
    };
    std::vector<ColorRange> color_ranges;
    enum class Wrap { Repeat, Clamp, Mirror };
    struct EmbeddedImage
    {
        std::vector<std::uint8_t> bytes;
    };
    struct TextureRange
    {
        ColorRange paint;
        std::shared_ptr<const EmbeddedImage> image;
        // One UV per flattened index corner, including repaired mirrored winding.
        std::shared_ptr<const std::vector<std::array<float,2>>> corners;
        Wrap u=Wrap::Repeat, v=Wrap::Repeat;
        bool nearest_min=false, nearest_mag=false;
        bool mipmaps=false, nearest_mip=false;
    };
    std::vector<TextureRange> texture_ranges;
};

std::optional<SceneGeometry> LoadGlbGeometry(const char* path, std::string& error);

std::optional<SceneGeometry> LoadGlbGeometryBytes(std::string_view bytes, std::string& error);


// Project an immutable static mesh instance into the shared collision/render
// triangle stream. Returns false without changing the destination on bad input.
// Y-up yaw in degrees about the asset origin; uniform scale before rotation.
std::optional<SceneGeometry> BuildStaticCollisionBoxGeometry(const StaticCollisionBox& box,
    const std::array<float,3>& translation,float yaw_degrees,float uniform_scale);
bool IsStaticLinearColorValid(const std::array<float,3>& linear_rgb);
bool IsStaticTransformValid(const std::array<float,3>& translation,float yaw_degrees,float uniform_scale);
bool AppendTransformedStaticGeometry(SceneGeometry& destination, const SceneGeometry& asset,
    const std::array<float,3>& translation,float yaw_degrees,float uniform_scale);
bool AppendTranslatedStaticGeometry(SceneGeometry& destination, const SceneGeometry& asset,
    const std::array<float,3>& translation);
