#pragma once
#include "native_actor_physical_presentation.h"
#include "scene_geometry.h"

// Explicit bounded Door/Trigger world table from the actual Rust kernel.
// Recipe index is the stable in-epoch identity for legacy anonymous Doors;
// named Door IDs are preserved verbatim, never synthesized. No arbitrary
// Brick state, checkpoint, signed V2 admission or render acceptance.
struct NativeDoorTriggerWorldTable
{
    struct Door {
        std::size_t recipe_index{},door_index{};
        std::string id;
        std::array<float,3> hinge{},center{};
        float yaw{};
        bool enabled{},locked{},open{},has_collision{},has_trigger{};
        bool operator==(const Door&)const=default;
    };
    struct Trigger {
        std::size_t recipe_index{};
        std::string id,enter_door,leave_door;
        std::array<float,3> center{},half_extents{};
        bool enabled{},occupied{},has_bounds{};
        bool operator==(const Trigger&)const=default;
    };
    std::string recipe_id,recipe_sha256,scene_runtime_sha256;
    unsigned rust_version{};
    std::vector<Door> doors;
    std::vector<Trigger> triggers; // both ordered as actual Recipe
    bool operator==(const NativeDoorTriggerWorldTable&)const=default;
};

class NativeActorCpuScheduler;
class NativeVerifiedPhysicalScene;
// Explicit technical-composition epoch, NOT a signed Project closure.
// Only the scheduler can issue the token. Future production authority is separate.
class NativeTechnicalSceneOwner
{
public:
    ~NativeTechnicalSceneOwner()=default;
    std::shared_ptr<const SceneGeometry> geometry;
    std::shared_ptr<const NativeDoorTriggerWorldTable> initial_world;
private:
    friend class NativeActorCpuScheduler;
    NativeTechnicalSceneOwner()=default;
    NativeTechnicalSceneOwner(const NativeTechnicalSceneOwner&)=delete;
    NativeTechnicalSceneOwner& operator=(const NativeTechnicalSceneOwner&)=delete;
};
// Only actual scheduler can issue a combined publication. This connects the
// successful immutable actor epoch/tick to the full actual Door/Trigger table
// without adding physics/registry/Rust dependencies to render-facing data.
class NativeCpuScenePresentation
{
public:
    ~NativeCpuScenePresentation()=default;
    std::uint64_t tick{};
    std::shared_ptr<const NativeActorPhysicalPresentation> actors;
    std::shared_ptr<const NativeDoorTriggerWorldTable> world;
    std::shared_ptr<const NativeTechnicalSceneOwner> technical_owner; // null for existing CPU-only mode
    // Verified source identity is distinct from the per-session actors->owners
    // epoch. Future rendering must bind both, never promote the technical token.
    std::shared_ptr<const NativeVerifiedPhysicalScene> verified_owner;
    // Private scheduler-issued mode; even an initial closed interactive
    // frame is not admissible by the existing static reviewed renderer.
    bool interactive_basic_door{};
private:
    friend class NativeActorCpuScheduler;
    NativeCpuScenePresentation()=default;
    NativeCpuScenePresentation(const NativeCpuScenePresentation&)=delete;
    NativeCpuScenePresentation& operator=(const NativeCpuScenePresentation&)=delete;
};
