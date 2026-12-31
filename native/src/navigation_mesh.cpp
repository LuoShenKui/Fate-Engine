#include "navigation_mesh.h"
#include <picosha2.h>

#include <DetourAlloc.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
#include <Recast.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
constexpr float agent_height = 1.8F;
constexpr float agent_radius = 0.3F;
constexpr float agent_climb = 0.4F;
constexpr unsigned short walkable = 1;
}

NavigationMesh::~NavigationMesh()
{
    dtFreeNavMesh(mesh_);
}

std::string NavigationMesh::GeometryDigest(std::span<const float> vertices,std::span<const int> triangles)
{
    picosha2::hash256_one_by_one hash;
    const auto append=[&](auto values){
        const std::uint64_t count=values.size();
        const auto* size=reinterpret_cast<const unsigned char*>(&count);
        hash.process(size,size+sizeof(count));
        if(!values.empty()){
            const auto bytes=std::as_bytes(values);
            const auto* data=reinterpret_cast<const unsigned char*>(bytes.data());
            hash.process(data,data+bytes.size());
        }
    };
    append(vertices);append(triangles);
    hash.finish();return picosha2::get_hash_hex_string(hash);
}

bool NavigationMesh::Bake(std::span<const float> vertices, std::span<const int> triangles)
{
    // Recast uses integer cell indices and allocates the grid before it can
    // report an empty path. Keep arbitrary authored rooms within this single-tile budget.
    if (vertices.size()/3 > 1000000U || triangles.size()/3 > 2000000U ||
        !std::ranges::all_of(vertices,[](float coordinate) { return std::isfinite(coordinate) &&
            std::abs(coordinate) <= 100000.F; })) return false;
    const int vertex_count = static_cast<int>(vertices.size() / 3);
    const int triangle_count = static_cast<int>(triangles.size() / 3);
    if (vertex_count < 3 || triangle_count == 0 || vertices.size() % 3 != 0 || triangles.size() % 3 != 0 ||
        std::ranges::any_of(triangles, [vertex_count](int index) { return index < 0 || index >= vertex_count; }))
    {
        return false;
    }

    rcConfig config{};
    config.cs = 0.15F;
    config.ch = 0.1F;
    config.walkableSlopeAngle = 45.0F;
    config.walkableHeight = static_cast<int>(std::ceil(agent_height / config.ch));
    config.walkableClimb = static_cast<int>(std::floor(agent_climb / config.ch));
    config.walkableRadius = static_cast<int>(std::ceil(agent_radius / config.cs));
    config.maxSimplificationError = 1.3F;
    config.maxEdgeLen = 80;
    config.maxVertsPerPoly = DT_VERTS_PER_POLYGON;
    rcCalcBounds(vertices.data(), vertex_count, config.bmin, config.bmax);
    constexpr int max_axis_cells = 4096;
    constexpr int max_grid_cells = 4*1024*1024;
    if ((config.bmax[0]-config.bmin[0])/config.cs > max_axis_cells ||
        (config.bmax[2]-config.bmin[2])/config.cs > max_axis_cells ||
        (config.bmax[1]-config.bmin[1])/config.ch > RC_SPAN_MAX_HEIGHT) return false;
    rcCalcGridSize(config.bmin, config.bmax, config.cs, &config.width, &config.height);
    if (config.width <= 0 || config.height <= 0 || config.width > max_grid_cells/config.height) return false;

    rcContext context(false);
    rcHeightfield solid;
    std::vector<unsigned char> areas(triangle_count);
    if (!rcCreateHeightfield(&context, solid, config.width, config.height,
            config.bmin, config.bmax, config.cs, config.ch))
    {
        return false;
    }
    rcMarkWalkableTriangles(&context, config.walkableSlopeAngle, vertices.data(), vertex_count,
        triangles.data(), triangle_count, areas.data());
    if (!rcRasterizeTriangles(&context, vertices.data(), vertex_count, triangles.data(),
            areas.data(), triangle_count, solid, config.walkableClimb))
    {
        return false;
    }
    rcFilterLowHangingWalkableObstacles(&context, config.walkableClimb, solid);
    rcFilterLedgeSpans(&context, config.walkableHeight, config.walkableClimb, solid);
    rcFilterWalkableLowHeightSpans(&context, config.walkableHeight, solid);

    rcCompactHeightfield compact;
    rcContourSet contours;
    rcPolyMesh polygons;
    rcPolyMeshDetail detail;
    if (!rcBuildCompactHeightfield(&context, config.walkableHeight, config.walkableClimb, solid, compact) ||
        !rcErodeWalkableArea(&context, config.walkableRadius, compact) ||
        !rcBuildDistanceField(&context, compact) ||
        !rcBuildRegions(&context, compact, 0, 0, 0) ||
        !rcBuildContours(&context, compact, config.maxSimplificationError, config.maxEdgeLen, contours) ||
        !rcBuildPolyMesh(&context, contours, config.maxVertsPerPoly, polygons) ||
        polygons.npolys == 0 ||
        !rcBuildPolyMeshDetail(&context, polygons, compact, 0.9F, 0.1F, detail))
    {
        return false;
    }

    std::fill_n(polygons.flags, polygons.npolys, walkable);
    dtNavMeshCreateParams params{};
    params.verts = polygons.verts;
    params.vertCount = polygons.nverts;
    params.polys = polygons.polys;
    params.polyAreas = polygons.areas;
    params.polyFlags = polygons.flags;
    params.polyCount = polygons.npolys;
    params.nvp = polygons.nvp;
    params.detailMeshes = detail.meshes;
    params.detailVerts = detail.verts;
    params.detailVertsCount = detail.nverts;
    params.detailTris = detail.tris;
    params.detailTriCount = detail.ntris;
    params.walkableHeight = agent_height;
    params.walkableRadius = agent_radius;
    params.walkableClimb = agent_climb;
    std::copy_n(polygons.bmin, 3, params.bmin);
    std::copy_n(polygons.bmax, 3, params.bmax);
    params.cs = config.cs;
    params.ch = config.ch;
    params.buildBvTree = true;

    unsigned char* data = nullptr;
    int data_size = 0;
    if (!dtCreateNavMeshData(&params, &data, &data_size))
    {
        return false;
    }
    dtNavMesh* candidate = dtAllocNavMesh();
    if (candidate == nullptr || dtStatusFailed(candidate->init(data, data_size, DT_TILE_FREE_DATA)))
    {
        dtFree(data);
        dtFreeNavMesh(candidate);
        return false;
    }
    // Commit identity with the successfully built mesh. Failed re-bakes
    // preserve the prior generation and provenance.
    auto digest=GeometryDigest(vertices,triangles);
    dtFreeNavMesh(mesh_);
    mesh_ = candidate;
    baked_geometry_digest_=std::move(digest);
    ++bake_generation_;
    return true;
}

std::vector<NavigationMesh::Point> NavigationMesh::FindPath(const Point& start, const Point& goal) const
{
    dtNavMeshQuery query;
    const auto finite = [](float value) { return std::isfinite(value); };
    if (mesh_ == nullptr || !std::ranges::all_of(start,finite) || !std::ranges::all_of(goal,finite) ||
        dtStatusFailed(query.init(mesh_, 2048)))
    {
        return {};
    }

    dtQueryFilter filter;
    filter.setIncludeFlags(walkable);
    const Point extents{0.5F, 1.0F, 0.5F};
    Point nearest_start{}, nearest_goal{};
    dtPolyRef start_poly = 0;
    dtPolyRef goal_poly = 0;
    if (dtStatusFailed(query.findNearestPoly(start.data(), extents.data(), &filter, &start_poly, nearest_start.data())) ||
        dtStatusFailed(query.findNearestPoly(goal.data(), extents.data(), &filter, &goal_poly, nearest_goal.data())) ||
        start_poly == 0 || goal_poly == 0)
    {
        return {};
    }

    // A polygon can overlap the search box while its closest point lies outside it.
    for (std::size_t axis = 0; axis < extents.size(); ++axis)
    {
        if (std::abs(nearest_start[axis] - start[axis]) > extents[axis] ||
            std::abs(nearest_goal[axis] - goal[axis]) > extents[axis])
        {
            return {};
        }
    }

    constexpr int capacity = 128;
    std::array<dtPolyRef, capacity> corridor{};
    int polygon_count = 0;
    const auto path_status = query.findPath(
        start_poly, goal_poly, nearest_start.data(), nearest_goal.data(), &filter,
        corridor.data(), &polygon_count, capacity);
    if (dtStatusFailed(path_status) || dtStatusDetail(path_status,DT_BUFFER_TOO_SMALL) ||
        dtStatusDetail(path_status,DT_OUT_OF_NODES) || dtStatusDetail(path_status,DT_PARTIAL_RESULT) ||
        polygon_count == 0 || corridor[polygon_count - 1] != goal_poly)
    {
        return {};
    }
    std::array<float, capacity * 3> coordinates{};
    int point_count = 0;
    const auto straight_status = query.findStraightPath(nearest_start.data(), nearest_goal.data(),
        corridor.data(), polygon_count, coordinates.data(), nullptr, nullptr, &point_count, capacity);
    if (dtStatusFailed(straight_status) || dtStatusDetail(straight_status, DT_BUFFER_TOO_SMALL))
    {
        return {};
    }
    std::vector<Point> path(point_count);
    for (int i = 0; i < point_count; ++i)
    {
        std::copy_n(coordinates.data() + i * 3, 3, path[i].data());
    }
    return path;
}

std::vector<NavigationMesh::Point> NavigationMesh::FindAuthoredRoute(const Point& start,const Point& goal) const
{
    auto route = FindPath(start,goal);
    if (route.empty() || std::hypot(route.front()[0]-start[0],route.front()[2]-start[2]) > 0.23F ||
        std::hypot(route.back()[0]-goal[0],route.back()[2]-goal[2]) > 0.23F) return {};
    return route;
}

std::optional<float> NavigationMesh::WalkableHeightAtXZ(const Point& point,float vertical_extent) const
{
    dtNavMeshQuery query;
    if(!mesh_||!std::ranges::all_of(point,[](float v){return std::isfinite(v);})||
        !std::isfinite(vertical_extent)||vertical_extent<=0.F||vertical_extent>1.F||
        dtStatusFailed(query.init(mesh_,2048)))return std::nullopt;
    dtQueryFilter filter;
    filter.setIncludeFlags(walkable);
    const Point extents{.01F,vertical_extent,.01F};
    Point nearest{};
    dtPolyRef poly=0;
    bool over=false;
    if(dtStatusFailed(query.findNearestPoly(point.data(),extents.data(),&filter,&poly,nearest.data(),&over))||
        !poly||!over)return std::nullopt;
    float height=0;
    if(dtStatusFailed(query.getPolyHeight(poly,point.data(),&height))||
        !std::isfinite(height)||std::abs(height-point[1])>vertical_extent)return std::nullopt;
    return height;
}

std::optional<float> FindWalkableGroundHeight(std::span<const float> vertices,
    std::span<const int> triangles,const NavigationMesh::Point& foot)
{
    constexpr double maximum_snap=.75; // authoring safety bound, not a controller step
    constexpr double voxel_tolerance=.16; // refine the existing 0.1m Recast height cell
    NavigationMesh mesh;
    if(!std::ranges::all_of(foot,[](float v){return std::isfinite(v);})||
        !mesh.Bake(vertices,triangles))return std::nullopt;
    const auto nav=mesh.WalkableHeightAtXZ(foot,static_cast<float>(maximum_snap+voxel_tolerance));
    if(!nav)return std::nullopt;
    double best_error=voxel_tolerance;
    std::optional<double> best;
    bool ambiguous=false;
    // Recast selects the walkable layer; only collision triangles with the
    // same upward slope policy can provide the precise unquantized elevation.
    for(std::size_t t=0;t<triangles.size();t+=3)
    {
        const auto* a=vertices.data()+3*triangles[t];
        const auto* b=vertices.data()+3*triangles[t+1];
        const auto* c=vertices.data()+3*triangles[t+2];
        const double bx=double(b[0])-a[0],by=double(b[1])-a[1],bz=double(b[2])-a[2];
        const double cx=double(c[0])-a[0],cy=double(c[1])-a[1],cz=double(c[2])-a[2];
        const double nx=by*cz-bz*cy,ny=bz*cx-bx*cz,nz=bx*cy-by*cx;
        if(ny<=1.e-12||ny*ny<nx*nx+nz*nz)continue; // up-facing ≤45°
        const double px=double(foot[0])-a[0],pz=double(foot[2])-a[2];
        const double determinant=-ny;
        const double u=(px*cz-pz*cx)/determinant,v=(bx*pz-bz*px)/determinant;
        if(u < -1.e-6||v < -1.e-6||u+v > 1.+1.e-6)continue;
        const double y=double(a[1])+u*by+v*cy;
        const double error=std::abs(y-*nav);
        if(!std::isfinite(y)||std::abs(y-foot[1])>maximum_snap||error>voxel_tolerance)continue;
        // Coplanar adjacent triangles at shared edges are not ambiguous;
        // competing real layers equally close to the nav cell are rejected.
        if(best&&std::abs(error-best_error)<=1.e-4&&std::abs(y-*best)>.002)ambiguous=true;
        if(!best||error<best_error-1.e-4){best=y;best_error=error;ambiguous=false;}
    }
    if(!best||ambiguous)return std::nullopt;
    return static_cast<float>(*best);
}

bool VerifyNavigationDetour(std::span<const float> vertices, std::span<const int> triangles)
{
    std::vector<float> generated_vertices;
    std::vector<int> generated_triangles;
    if (vertices.empty() && triangles.empty())
    {
        for (int z = 0; z < 3; ++z)
        {
            for (int x = 0; x < 3; ++x)
            {
                if (x == 1 && z == 1)
                {
                    continue;
                }
                const int first = static_cast<int>(generated_vertices.size() / 3);
                const float left = x * 3.0F;
                const float top = z * 3.0F;
                generated_vertices.insert(generated_vertices.end(), {left, 0, top, left, 0, top + 3,
                    left + 3, 0, top + 3, left + 3, 0, top});
                generated_triangles.insert(generated_triangles.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
            }
        }
        vertices = generated_vertices;
        triangles = generated_triangles;
    }

    NavigationMesh mesh;
    const NavigationMesh::Point start{1.5F, 0, 4.5F};
    const NavigationMesh::Point goal{7.5F, 0, 4.5F};
    if (!mesh.Bake(vertices, triangles))
    {
        return false;
    }
    const auto path = mesh.FindPath(start, goal);
    return path.size() > 2 &&
        std::abs(path.back()[0] - goal[0]) < 0.1F && std::abs(path.back()[2] - goal[2]) < 0.1F &&
        std::ranges::any_of(path, [](const auto& point) { return point[2] < 3.0F || point[2] > 6.0F; }) &&
        mesh.FindPath(start, {4.5F, 0, 4.5F}).empty();
}
