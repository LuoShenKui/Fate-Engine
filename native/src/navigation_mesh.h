#pragma once

#include <array>
#include <span>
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
    std::vector<Point> FindPath(const Point& start, const Point& goal) const;
    std::vector<Point> FindAuthoredRoute(const Point& start,const Point& goal) const;

private:
    dtNavMesh* mesh_ = nullptr;
};

bool VerifyNavigationDetour(std::span<const float> vertices = {}, std::span<const int> triangles = {});
