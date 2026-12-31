#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <span>
#include <optional>
#include <vector>

class dtNavMesh;

class NavigationMesh
{
public:
    using Point = std::array<float, 3>;

    NavigationMesh() = default;
    ~NavigationMesh();
    NavigationMesh(const NavigationMesh&) = delete;
    NavigationMesh& operator=(const NavigationMesh&) = delete;

    // Coordinates are Y-up in meters. Triangles use counterclockwise winding.
    bool Bake(std::span<const float> vertices, std::span<const int> triangles);
    // Process-local immutable input identity for opt-in multi-route physics.
    // The successful bake generation also detects replacement of the same
    // mesh object while a world retains its route/mesh reference.
    static std::string GeometryDigest(std::span<const float> vertices,std::span<const int> triangles);
    const std::string& BakedGeometryDigest() const {return baked_geometry_digest_;}
    std::uint64_t BakeGeneration() const {return bake_generation_;}
    std::vector<Point> FindPath(const Point& start, const Point& goal) const;
    std::vector<Point> FindAuthoredRoute(const Point& start,const Point& goal) const;
    // Unlike route endpoints, an explicit placement projection must not
    // move X/Z to the nearest polygon or cross a nonwalkable gap.
    std::optional<float> WalkableHeightAtXZ(const Point& point,float vertical_extent) const;

private:
    dtNavMesh* mesh_ = nullptr;
    std::string baked_geometry_digest_;
    std::uint64_t bake_generation_{};
};

// Explicit authoring ground query: use the same Recast walkability contract
// and refine voxel height against the actual signed collision triangles.
// Preserves X/Z; refuses a surface beyond 0.75m of the supplied foot height.
std::optional<float> FindWalkableGroundHeight(std::span<const float> vertices,
    std::span<const int> triangles,const NavigationMesh::Point& foot);

bool VerifyNavigationDetour(std::span<const float> vertices = {}, std::span<const int> triangles = {});
