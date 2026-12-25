#pragma once
#include "native_garment_contacts.h"
#include <memory>
#include <span>
#include <vector>

// Uses the existing MIT Jolt soft-body solver. A private collision world
// contains only authored kinematic body proxies; cloth cannot push gameplay
// bodies. Input/output and the render seam mapping are in the same coordinates.
// The caller must already own the process's Jolt type registration.
class NativeJoltGarment
{
public:
    using Vec=fate::npr::ContactVec3;
    using Axis=fate::npr::GarmentContactAxis;
    struct Settings {
        float pin_height=1.045F;
        float thigh_radius=.065F;
        float stretch_compliance=1e-7F;
        float shear_compliance=1e-7F;
        float bend_compliance=1e-4F;
        float friction=.18F;
        float damping=.18F;
        unsigned iterations=12;
        unsigned adaptive_iterations=0; // optional one replay at same time step when strain is high
        float max_skin_distance=.12F;
        float vertex_radius=.003F;
        bool collide_capsules=true; // optional approximate proxy; exact mesh may replace it
        float backstop_distance=0.F; // zero disables the authored outward silhouette guide
    };
    struct Topology {std::size_t source_vertices{},particles{},pinned{},faces{},degenerate{},edges{},bends{},attachments{};};
    struct StepResult {float pin_error{},max_displacement{},max_edge_strain{},min_capsule_clearance{},worst_edge_rest{},worst_edge_error{},reference_edge_strain{}; unsigned worst_a{},worst_b{},worst_pins{},retries{},iterations_used{};};
    NativeJoltGarment();
    ~NativeJoltGarment();
    NativeJoltGarment(const NativeJoltGarment&)=delete;
    NativeJoltGarment& operator=(const NativeJoltGarment&)=delete;
    bool Initialize(std::span<const Vec> rest,std::span<const std::uint32_t> triangles,
                    std::span<const Axis> bind_thighs,const Settings& settings,
                    std::span<const std::uint32_t> authored_pin_vertices={},
                    std::span<const float> authored_excursion_fraction={});
    bool Reset(std::span<const Vec> animated);
    bool SetBodyCollisionTriangles(std::span<const Vec> triangles);
    std::optional<StepResult> Step(std::span<const Vec> animated,std::span<const Axis> thighs,float dt,Vec inertial_acceleration={0.F,0.F,0.F});
    bool WritePositions(std::span<Vec> positions) const; // only changes garment vertices
    Topology MeshTopology() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
