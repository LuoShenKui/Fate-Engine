#include "physics_world.h"
#include "scene_geometry.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>

namespace
{
constexpr JPH::ObjectLayer static_layer = 0;
constexpr JPH::ObjectLayer moving_layer = 1;

}

PhysicsWorld::JoltRegistration::JoltRegistration()
{
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory;
    JPH::RegisterTypes();
}

PhysicsWorld::JoltRegistration::~JoltRegistration()
{
    JPH::UnregisterTypes();
    delete JPH::Factory::sInstance;
    JPH::Factory::sInstance = nullptr;
}

PhysicsWorld::PhysicsWorld()
{
    broad_phase_layers_.MapObjectToBroadPhaseLayer(static_layer, JPH::BroadPhaseLayer(0));
    broad_phase_layers_.MapObjectToBroadPhaseLayer(moving_layer, JPH::BroadPhaseLayer(1));
    collision_layers_.EnableCollision(static_layer, moving_layer);
    collision_layers_.EnableCollision(moving_layer, moving_layer);
    broad_phase_filter_.emplace(broad_phase_layers_, 2, collision_layers_, 2);
    system_.Init(1024, 0, 1024, 1024, broad_phase_layers_, *broad_phase_filter_, collision_layers_);
}

bool PhysicsWorld::Advance(double frame_seconds)
{
    // Limit catch-up after a pause to keep long stalls from monopolizing a frame.
    accumulator_ += std::min(frame_seconds, 4.0 * fixed_step);
    while (accumulator_ >= fixed_step)
    {
        if (player_)
        {
            AdvancePlayer(static_cast<float>(fixed_step));
        }
        if (navigator_) AdvanceNavigator(static_cast<float>(fixed_step));
        const auto error = system_.Update(static_cast<float>(fixed_step), 1, &scratch_, &jobs_);
        if (error != JPH::EPhysicsUpdateError::None)
        {
            return false;
        }
        accumulator_ -= fixed_step;
    }
    return true;
}

void PhysicsWorld::AddCollisionProbe()
{
    auto& bodies = system_.GetBodyInterface();
    const JPH::BodyCreationSettings floor(
        new JPH::BoxShape(JPH::Vec3(4.0F, 0.5F, 4.0F)),
        JPH::RVec3(0, -0.5, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Static, static_layer);
    bodies.CreateAndAddBody(floor, JPH::EActivation::DontActivate);

    const JPH::BodyCreationSettings sphere(
        new JPH::SphereShape(0.5F),
        JPH::RVec3(0, 3, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic, moving_layer);
    probe_sphere_ = bodies.CreateAndAddBody(sphere, JPH::EActivation::Activate);
}

bool PhysicsWorld::ProbeReachedFloor() const
{
    if (probe_sphere_.IsInvalid())
    {
        return false;
    }
    const auto height = system_.GetBodyInterface().GetPosition(probe_sphere_).GetY();
    return height >= 0.45F && height <= 0.55F;
}

bool PhysicsWorld::SetDoorPose(const DoorPose& pose, std::size_t door)
{
    auto& bodies = system_.GetBodyInterface();
    const JPH::RVec3 position(pose.center[0], pose.center[1], pose.center[2]);
    const auto rotation = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), pose.yaw);
    if (door > doors_.size()) return false;
    if (door == doors_.size())
    {
        const JPH::BodyCreationSettings settings(
            new JPH::BoxShape(JPH::Vec3(door_half_size[0], door_half_size[1], door_half_size[2])),
            position, rotation, JPH::EMotionType::Static, static_layer);
        const auto instance = bodies.CreateAndAddBody(settings, JPH::EActivation::DontActivate);
        if (instance.IsInvalid()) return false;
        doors_.push_back(instance);
        return true;
    }
    bodies.SetPositionAndRotation(doors_[door], position, rotation, JPH::EActivation::DontActivate);
    return true;
}

bool PhysicsWorld::DoorBlocksPassage(const std::array<float, 3>& hinge, std::size_t door) const
{
    const JPH::RRayCast ray(JPH::RVec3(hinge[0] + door_half_size[0], hinge[1] + door_half_size[1], hinge[2] + 1),
        JPH::Vec3(0, 0, -2));
    JPH::RayCastResult hit;
    return door < doors_.size() && system_.GetNarrowPhaseQuery().CastRay(ray, hit) && hit.mBodyID == doors_[door];
}

bool PhysicsWorld::LoadStaticRoom(const SceneGeometry& geometry)
{
    if (static_room_loaded_) return true;
    JPH::TriangleList triangles;
    triangles.reserve(geometry.triangles.size() / 3);
    const auto vertex = [&](int index)
    {
        const auto offset = static_cast<std::size_t>(index) * 3;
        return JPH::Vec3(geometry.positions[offset], geometry.positions[offset + 1], geometry.positions[offset + 2]);
    };
    for (std::size_t i = 0; i < geometry.triangles.size(); i += 3)
    {
        triangles.emplace_back(vertex(geometry.triangles[i]), vertex(geometry.triangles[i + 1]),
            vertex(geometry.triangles[i + 2]));
    }
    const JPH::MeshShapeSettings mesh(triangles);
    auto shape = mesh.Create();
    if (!shape.IsValid())
    {
        return false;
    }
    const JPH::BodyCreationSettings floor(shape.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(),
        JPH::EMotionType::Static, static_layer);
    if (system_.GetBodyInterface().CreateAndAddBody(floor, JPH::EActivation::DontActivate).IsInvalid())
    {
        return false;
    }

    static_room_loaded_ = true;
    return true;
}

JPH::Ref<JPH::CharacterVirtual> PhysicsWorld::MakeCapsule(const JPH::RVec3& position)
{
    JPH::CharacterVirtualSettings settings;
    settings.mShape = new JPH::CapsuleShape(player_half_height - player_radius, player_radius);
    settings.mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), player_half_height - player_radius);
    settings.mEnhancedInternalEdgeRemoval = true;
    return new JPH::CharacterVirtual(&settings,position,JPH::Quat::sIdentity(),0,&system_);
}

bool PhysicsWorld::AddPlayer(const SceneGeometry& geometry, const std::array<float,3>& spawn)
{
    if (!LoadStaticRoom(geometry)) return false;
    player_spawn_ = JPH::RVec3(spawn[0],spawn[1]+player_half_height,spawn[2]);
    player_ = MakeCapsule(player_spawn_);
    return true;
}

bool PhysicsWorld::AddNavigator(const SceneGeometry& geometry,const NavigationMesh& mesh,
    const std::array<float,3>& start,const std::array<float,3>& goal)
{
    if (navigator_ || !navigator_route_.Plan(mesh,start,goal) || !LoadStaticRoom(geometry)) return false;
    const auto point = navigator_route_.Start();
    navigator_ = MakeCapsule(JPH::RVec3(point[0],point[1]+player_half_height,point[2]));
    return true;
}

std::array<float,3> PhysicsWorld::NavigatorFeet() const
{
    const auto p = navigator_->GetPosition();
    return {static_cast<float>(p.GetX()),static_cast<float>(p.GetY())-player_half_height,
        static_cast<float>(p.GetZ())};
}

void PhysicsWorld::AdvanceNavigator(float seconds)
{
    const auto previous = navigator_->GetPosition();
    const auto desired = navigator_route_.DesiredVelocity(NavigatorFeet(),seconds,1.8F);
    const auto grounded = navigator_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround;
    const float vertical = navigator_->GetLinearVelocity().GetY();
    navigator_->SetLinearVelocity(JPH::Vec3(desired[0],
        (grounded && vertical <= 0.1F ? 0.F : vertical) + system_.GetGravity().GetY()*seconds,desired[2]));
    navigator_->ExtendedUpdate(seconds,system_.GetGravity(),{},
        system_.GetDefaultBroadPhaseLayerFilter(moving_layer),system_.GetDefaultLayerFilter(moving_layer),{},{},scratch_);
    const auto displacement = navigator_->GetPosition()-previous;
    navigator_motion_ = {static_cast<float>(displacement.GetX())/seconds,
        static_cast<float>(displacement.GetZ())/seconds,
        navigator_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround};
}

void PhysicsWorld::SetPlayerInput(float x, float z, bool jump)
{
    const JPH::Vec3 direction(x, 0, z);
    player_input_ = direction.LengthSq() > 1.0F ? direction.Normalized() : direction;
    player_jump_ = player_jump_ || jump;
}

void PhysicsWorld::AdvancePlayer(float seconds)
{
    const auto previous = player_->GetPosition();
    const auto velocity = player_->GetLinearVelocity();
    const bool grounded = player_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround;
    float y = velocity.GetY();
    if (grounded && y <= 0.1F)
    {
        y = player_jump_ ? 4.5F : 0.0F;
    }
    player_jump_ = false;
    player_->SetLinearVelocity(player_input_ * 2.2F + JPH::Vec3(0, y + system_.GetGravity().GetY() * seconds, 0));
    player_->ExtendedUpdate(seconds, system_.GetGravity(), {},
        system_.GetDefaultBroadPhaseLayerFilter(moving_layer), system_.GetDefaultLayerFilter(moving_layer),
        {}, {}, scratch_);
    if (player_->GetPosition().GetY() < player_spawn_.GetY() - 6.0F)
    {
        player_->SetPosition(player_spawn_);
        player_->SetLinearVelocity(JPH::Vec3::sZero());
        player_motion_ = {};
    }
    else
    {
        const auto displacement = player_->GetPosition() - previous;
        player_motion_ = {static_cast<float>(displacement.GetX()) / seconds,
            static_cast<float>(displacement.GetZ()) / seconds,
            player_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround};
    }
}

float PhysicsWorld::CameraBoomFraction(const std::array<float, 3>& focus, const std::array<float, 3>& boom) const
{
    const JPH::RRayCast ray(JPH::RVec3(focus[0], focus[1], focus[2]), JPH::Vec3(boom[0], boom[1], boom[2]));
    JPH::RayCastResult hit;
    return system_.GetNarrowPhaseQuery().CastRay(ray, hit) ? hit.mFraction : 1.0F;
}

std::array<float, 3> PhysicsWorld::PlayerFeet() const
{
    const auto position = player_->GetPosition();
    return {static_cast<float>(position.GetX()), static_cast<float>(position.GetY()) - player_half_height,
        static_cast<float>(position.GetZ())};
}


PlayerCheckpoint PhysicsWorld::CapturePlayerCheckpoint(float facing) const
{
    const auto velocity = player_->GetLinearVelocity();
    return {PlayerFeet(),{velocity.GetX(),velocity.GetY(),velocity.GetZ()},facing};
}

void PhysicsWorld::ApplyPlayerCheckpoint(const PlayerCheckpoint& state)
{
    // Only called with a validated record and a live capsule, after syncing the
    // restored doors. Ground/contact state belongs to the new physics world.
    player_->SetPosition(JPH::RVec3(state.feet[0],state.feet[1]+player_half_height,state.feet[2]));
    player_->SetLinearVelocity(JPH::Vec3(state.velocity[0],state.velocity[1],state.velocity[2]));
    player_input_ = JPH::Vec3::sZero();
    player_jump_ = false;
    player_->RefreshContacts(system_.GetDefaultBroadPhaseLayerFilter(moving_layer),
        system_.GetDefaultLayerFilter(moving_layer), {}, {}, scratch_);
    player_motion_ = {state.velocity[0],state.velocity[2],
        player_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround};
}

bool VerifyNavigatorDoorCollision(const SceneGeometry& geometry)
{
    NavigationMesh mesh;
    PhysicsWorld physics;
    constexpr auto crosswise = std::numbers::pi_v<float>/2.F;
    if (!mesh.Bake(geometry.positions,geometry.triangles) ||
        !physics.AddNavigator(geometry,mesh,{1.5F,0.F,0.9F},{7.5F,0.F,0.9F}) ||
        !physics.SetDoorPose({{4.5F,1.F,0.9F},crosswise})) return false;
    float step_max = 0.F;
    auto past = physics.NavigatorFeet();
    const auto advance = [&](unsigned steps)
    {
        for (unsigned i = 0; i < steps; ++i)
        {
            if (!physics.Advance(PhysicsWorld::fixed_step)) return false;
            const auto feet = physics.NavigatorFeet();
            step_max = std::max(step_max,std::hypot(feet[0]-past[0],feet[2]-past[2]));
            past = feet;
        }
        return true;
    };
    if (!advance(220)) return false;
    const auto stopped = physics.NavigatorFeet()[0];
    // Keep the same door body and rotate it clear of the route as an engine
    // obstacle change. Steering never changes the capsule's world position directly.
    if (stopped < 3.8F || stopped > 4.3F || physics.NavigatorArrived() ||
        !physics.SetDoorPose({{4.5F,1.F,1.9F},0.F}) || !advance(180)) return false;
    const auto end = physics.NavigatorFeet();
    if (!physics.NavigatorArrived() || std::hypot(end[0]-7.5F,end[2]-0.9F) > 0.2F ||
        step_max > 0.05F) return false;
    std::cout << "Scene navigator stopped at x=" << stopped << " against Jolt door; after clearing the same body: "
        << end[0] << '/' << end[2] << ", largest step " << step_max << " m.\n";
    return true;
}
