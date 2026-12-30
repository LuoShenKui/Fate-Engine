#include "peer_camera_clearance.h"
#include "physics_world.h"
#include "scene_geometry.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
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
#include <utility>
#include <cstdlib>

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
    return Advance(frame_seconds,nullptr);
}

bool PhysicsWorld::Advance(double frame_seconds,std::vector<std::array<float,3>>* player_tick_samples)
{
    return AdvanceImpl(frame_seconds,player_tick_samples,nullptr);
}

bool PhysicsWorld::AdvanceWithPlayerTickAction(double frame_seconds,const PlayerTickAction& action)
{
    if(!player_||!action)return false;
    return AdvanceImpl(frame_seconds,nullptr,&action);
}

bool PhysicsWorld::AdvanceImpl(double frame_seconds,std::vector<std::array<float,3>>* player_tick_samples,
    const PlayerTickAction* action)
{
    // Callbacks can synchronize a collider but cannot recursively advance the
    // global Jolt world or reuse scratch/job state from another fixed update.
    if(advancing_)return false;
    advancing_=true;
    struct ResetAdvance { bool& flag; ~ResetAdvance(){flag=false;} } reset{advancing_};
    if(player_tick_samples)player_tick_samples->clear();
    unsigned sample=0;
    // Limit catch-up after a pause to keep long stalls from monopolizing a frame.
    accumulator_ += std::min(frame_seconds, 4.0 * fixed_step);
    while (accumulator_ >= fixed_step)
    {
        if (player_)
        {
            if(!AdvancePlayer(static_cast<float>(fixed_step)))return false;
        }
        if (navigator_) AdvanceNavigator(static_cast<float>(fixed_step));
        const auto error = system_.Update(static_cast<float>(fixed_step), 1, &scratch_, &jobs_);
        if (error != JPH::EPhysicsUpdateError::None)
        {
            return false;
        }
        ++simulation_tick_;
        if (practice_target_) AdvancePracticeContact();
        if(player_tick_samples&&player_)player_tick_samples->push_back(PlayerFeet());
        accumulator_ -= fixed_step;
        if(action)
        {
            action_colliders_changed_=false;
            action_callback_active_=true;
            bool accepted=false;
            {
                ResetAdvance finish_callback{action_callback_active_};
                accepted=(*action)(PlayerFeet(),sample);
            }
            if(action_colliders_changed_)
            {
                // Jolt CharacterVirtual::ExtendedUpdate first cancels velocity
                // against its *previous* steep contacts, before refreshing
                // geometry. A static Door transform alone updates broadphase
                // and rays, but leaves a virtual capsule blocked for a tick.
                // Rebuild contacts once against the final action colliders,
                // after Jolt Update and callback, before another fixed tick.
                const auto refresh=[&](JPH::CharacterVirtual* actor) {
                    actor->RefreshContacts(system_.GetDefaultBroadPhaseLayerFilter(moving_layer),
                        system_.GetDefaultLayerFilter(moving_layer),{},{},scratch_);
                };
                if(player_)refresh(player_.GetPtr());
                if(navigator_)refresh(navigator_.GetPtr());
                action_colliders_changed_=false;
            }
            if(!accepted)return false;
        }
        ++sample;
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
        if(action_callback_active_)action_colliders_changed_=true;
        return true;
    }
    if(action_callback_active_)
    {
        JPH::RVec3 previous_position;JPH::Quat previous_rotation;
        bodies.GetPositionAndRotation(doors_[door],previous_position,previous_rotation);
        if(previous_position!=position||previous_rotation!=rotation)action_colliders_changed_=true;
    }
    bodies.SetPositionAndRotation(doors_[door], position, rotation, JPH::EActivation::DontActivate);
    return true;
}

std::optional<PhysicsWorld::GroundSurface> PhysicsWorld::ReadGroundSurfaceAt(const std::array<float,3>& p) const
{
    if(!std::ranges::all_of(p,[](float v){return std::isfinite(v);}))return {};
    // Ray starts slightly above the actual visual point so shallow
    // penetration is measurable, not hidden by starting inside the floor.
    const JPH::RRayCast ray(JPH::RVec3(p[0],p[1]+.12F,p[2]),JPH::Vec3(0,-.62F,0));
    JPH::RayCastResult hit;
    if(!system_.GetNarrowPhaseQuery().CastRay(ray,hit))return {};
    const JPH::BodyLockRead lock(system_.GetBodyLockInterface(),hit.mBodyID);
    if(!lock.Succeeded()||!lock.GetBody().IsStatic())return {};
    const auto point=ray.GetPointOnRay(hit.mFraction);
    const auto normal=lock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2,point);
    if(!std::isfinite(point.GetY())||!std::isfinite(normal.GetX())||
        !std::isfinite(normal.GetY())||!std::isfinite(normal.GetZ())||normal.GetY()<.7F)return {};
    return GroundSurface{static_cast<float>(point.GetY()),{normal.GetX(),normal.GetY(),normal.GetZ()}};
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
    const auto indices=geometry.CollisionTriangles();
    const auto positions=geometry.CollisionPositions();
    const auto vertex = [&](int index)
    {
        const auto offset = static_cast<std::size_t>(index) * 3;
        return JPH::Vec3(positions[offset], positions[offset + 1], positions[offset + 2]);
    };
    std::vector<JPH::ShapeRefC> shapes;
    const auto make_shape=[&](std::size_t begin,std::size_t end) {
        if (end<begin || end>indices.size() || end%3!=0) return false;
        if (end==begin) return true;
        JPH::TriangleList triangles;
        triangles.reserve((end-begin)/3);
        for (std::size_t i=begin;i<end;i+=3)
            triangles.emplace_back(vertex(indices[i]),vertex(indices[i+1]),vertex(indices[i+2]));
        const JPH::MeshShapeSettings mesh(triangles);
        auto shape=mesh.Create();
        if (!shape.IsValid()) return false;
        shapes.emplace_back(shape.Get());
        return true;
    };
    std::size_t begin=0;
    for (const auto end : geometry.CollisionPartitions())
    {
        if (!make_shape(begin,end)) return false;
        begin=end;
    }
    if (!make_shape(begin,indices.size()) || shapes.empty()) return false;

    auto& bodies=system_.GetBodyInterface();
    std::vector<JPH::BodyID> created;
    for (const auto& shape : shapes)
    {
        const JPH::BodyCreationSettings floor(shape.GetPtr(),JPH::RVec3::sZero(),JPH::Quat::sIdentity(),
            JPH::EMotionType::Static,static_layer);
        const auto body=bodies.CreateAndAddBody(floor,JPH::EActivation::DontActivate);
        if (body.IsInvalid())
        {
            for (const auto id : created)
            {
                bodies.RemoveBody(id);
                bodies.DestroyBody(id);
            }
            return false;
        }
        created.push_back(body);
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

void PhysicsWorld::BindCharacterPair()
{
    // CharacterVirtual has no simulation body and does not automatically
    // see other CharacterVirtual objects. Only register the pair when
    // both are present: all original one-character paths remain exact.
    character_pair_.mCharacters.clear();
    if(player_&&navigator_)
    {
        character_pair_.Add(player_);character_pair_.Add(navigator_);
        player_->SetCharacterVsCharacterCollision(&character_pair_);
        navigator_->SetCharacterVsCharacterCollision(&character_pair_);
        player_->SetListener(&character_pair_contact_);navigator_->SetListener(&character_pair_contact_);
    }
    else
    {
        if(player_){player_->SetCharacterVsCharacterCollision(nullptr);player_->SetListener(nullptr);}
        if(navigator_){navigator_->SetCharacterVsCharacterCollision(nullptr);navigator_->SetListener(nullptr);}
    }
}
bool PhysicsWorld::AddPlayer(const SceneGeometry& geometry, const std::array<float,3>& spawn)
{
    if (!LoadStaticRoom(geometry)) return false;
    player_spawn_ = JPH::RVec3(spawn[0],spawn[1]+player_half_height,spawn[2]);
    player_ = MakeCapsule(player_spawn_);
    BindCharacterPair();
    return true;
}

bool PhysicsWorld::AddNavigator(std::string_view actor_id,const SceneGeometry& geometry,const NavigationMesh& mesh,
    const std::array<float,3>& start,const std::array<float,3>& goal,bool avoid_stationary_player)
{
    // Same bounded portable key syntax as Project actor descriptors, including
    // the reserved primary key for a routed primary scene character.
    if(navigator_||actor_id.empty()||actor_id.size()>64||!std::ranges::all_of(actor_id,[](unsigned char c){
        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';
    }))return false;
    std::string owner(actor_id);
    if (!navigator_route_.Plan(mesh,start,goal) || !LoadStaticRoom(geometry)) return false;
    navigator_mesh_=&mesh;navigator_avoids_stationary_player_=avoid_stationary_player;
    const auto point = navigator_route_.Start();
    navigator_ = MakeCapsule(JPH::RVec3(point[0],point[1]+player_half_height,point[2]));
    // Recast's voxelized route surface can sit several centimeters above
    // the actual mesh. A routed walker should not start with an unintended
    // airborne animation simply because those two surfaces differ.
    const JPH::RRayCast floor_ray(JPH::RVec3(point[0],point[1]+.12F,point[2]),JPH::Vec3(0.F,-.38F,0.F));
    JPH::RayCastResult hit;
    if(system_.GetNarrowPhaseQuery().CastRay(floor_ray,hit))
    {
        const auto floor=floor_ray.GetPointOnRay(hit.mFraction);
        const JPH::BodyLockRead lock(system_.GetBodyLockInterface(),hit.mBodyID);
        if(lock.Succeeded() && lock.GetBody().IsStatic() &&
           lock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2,floor).GetY()>=.7F &&
           std::abs(floor.GetY()-point[1])<=.25F)
        {
            navigator_->SetPosition(JPH::RVec3(point[0],floor.GetY()+player_half_height,point[2]));
        }
    }
    BindCharacterPair();
    navigator_->RefreshContacts(system_.GetDefaultBroadPhaseLayerFilter(moving_layer),
        system_.GetDefaultLayerFilter(moving_layer),{},{},scratch_);
    navigator_motion_={0.F,0.F,navigator_->GetGroundState()==JPH::CharacterVirtual::EGroundState::OnGround};
    navigator_actor_id_=std::move(owner);
    return true;
}

std::optional<PhysicsWorld::NavigatorSnapshot> PhysicsWorld::ReadNavigator(std::string_view actor_id) const
{
    if(!navigator_||navigator_actor_id_!=actor_id)return std::nullopt;
    return NavigatorSnapshot{NavigatorFeet(),navigator_motion_,navigator_route_.Arrived(),navigator_detours_};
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
    if(navigator_detour_cooldown_)--navigator_detour_cooldown_;
    const bool blocked=navigator_avoids_stationary_player_&&player_&&navigator_mesh_&&!navigator_route_.Arrived()&&
        player_input_.LengthSq()<.001F&&std::hypot(player_motion_.world_x,player_motion_.world_z)<.05F&&
        navigator_->HasCollidedWith(player_.GetPtr())&&std::hypot(navigator_motion_.world_x,navigator_motion_.world_z)<.10F;
    navigator_blocked_ticks_=blocked?std::min(navigator_blocked_ticks_+1,600U):0U;
    if(navigator_blocked_ticks_>=45&&!navigator_detour_cooldown_)
    {
        std::vector<NavigationFollower::ObstacleRect> obstacles;
        const auto feet=NavigatorFeet();
        for(const auto id:doors_) {
            const JPH::BodyLockRead lock(system_.GetBodyLockInterface(),id);
            if(!lock.Succeeded())continue;
            const auto bounds=lock.GetBody().GetWorldSpaceBounds();
            if(bounds.mMax.GetY()<feet[1]||bounds.mMin.GetY()>feet[1]+2.F*player_half_height)continue;
            constexpr float padding=player_radius+.05F;
            const NavigationFollower::ObstacleRect r{bounds.mMin.GetX()-padding,bounds.mMax.GetX()+padding,
                bounds.mMin.GetZ()-padding,bounds.mMax.GetZ()+padding};
            const float dx=std::max({r.min_x-feet[0],feet[0]-r.max_x,0.F});
            const float dz=std::max({r.min_z-feet[2],feet[2]-r.max_z,0.F});
            if(std::hypot(dx,dz)<3.F)obstacles.push_back(r);
        }
        // Keep the bounded search predictable; too many nearby doors mean
        // waiting for passage, not silently ignoring collision geometry.
        if(obstacles.size()<=4&&navigator_route_.DetourAround(*navigator_mesh_,feet,PlayerFeet(),obstacles))
        {
            ++navigator_detours_;navigator_blocked_ticks_=0;
            if(std::getenv("FATE_NATIVE_NAV_AVOID_TRACE"))
            {
                std::cout<<"NavDetour,"<<simulation_tick_<<",player";
                for(auto v:PlayerFeet())std::cout<<','<<v;
                for(const auto& point:navigator_route_.Waypoints())
                {
                    std::cout<<",point";for(auto v:point)std::cout<<','<<v;
                }
                std::cout<<std::endl;
            }
        }
        // Bounded retry: navigating around a blocked narrow passage is not
        // possible, so remain physically blocked until the situation changes.
        navigator_detour_cooldown_=60;
    }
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
    if(std::getenv("FATE_NATIVE_NAV_AVOID_TRACE")&&player_&&simulation_tick_%30==0)
    {
        std::cout<<"NavAvoidTrace,"<<simulation_tick_<<",npc";
        for(auto v:NavigatorFeet())std::cout<<','<<v;
        std::cout<<",player";for(auto v:PlayerFeet())std::cout<<','<<v;
        std::cout<<",desire,"<<desired[0]<<','<<desired[2]<<",actual,"<<navigator_motion_.world_x<<','<<navigator_motion_.world_z
            <<",blocked,"<<navigator_blocked_ticks_<<",contact,"<<navigator_->HasCollidedWith(player_.GetPtr())<<std::endl;
    }
}

bool PhysicsWorld::ConfigurePlayerMoveSpeed(float meters_per_second)
{
    if (!player_ || !(meters_per_second>=.1F && meters_per_second<=20.F)) return false;
    player_move_speed_mps_=meters_per_second;
    return true;
}

bool PhysicsWorld::ConfigurePlayerTurnDrive(NativePlayerTurnDriveProfile profile,float initial_world_yaw)
{
    if(!player_)return false;
    NativePlayerTurnDrive drive;
    if(!drive.Configure(profile,initial_world_yaw))return false;
    player_turn_drive_=drive;
    return true;
}

void PhysicsWorld::SetPlayerInput(float x, float z, bool jump)
{
    const JPH::Vec3 direction(x, 0, z);
    player_input_ = direction.LengthSq() > 1.0F ? direction.Normalized() : direction;
    player_jump_ = player_jump_ || jump;
}

bool PhysicsWorld::AdvancePlayer(float seconds)
{
    const auto previous = player_->GetPosition();
    const auto velocity = player_->GetLinearVelocity();
    const bool grounded = player_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround;
    float y = velocity.GetY();
    if (grounded && y <= 0.1F)
    {
        y = player_jump_ ? 4.5F : 0.0F;
    }
    const auto sprint=player_sprint_.Step(grounded && !player_jump_ && y<=.1F,player_input_.LengthSq()>.01F);
    const bool jump_requested=player_jump_;
    player_jump_ = false;
    player_sprint_applied_ = sprint.speed_mps > 0.F;
    if (sprint.began) ++player_sprint_sequence_;
    float horizontal_speed=sprint.speed_mps>0.F ? sprint.speed_mps : player_move_speed_mps_;
    if(player_turn_drive_)
    {
        if(!player_turn_drive_->Step(player_input_.GetX(),player_input_.GetZ(),seconds,grounded,
            player_sprint_applied_||jump_requested))return false;
        horizontal_speed*=player_turn_drive_->Sample().drive_scale;
    }
    player_->SetLinearVelocity(player_input_ * horizontal_speed
        + JPH::Vec3(0, y + system_.GetGravity().GetY() * seconds, 0));
    player_->ExtendedUpdate(seconds, system_.GetGravity(), {},
        system_.GetDefaultBroadPhaseLayerFilter(moving_layer), system_.GetDefaultLayerFilter(moving_layer),
        {}, {}, scratch_);
    if (player_->GetPosition().GetY() < player_spawn_.GetY() - 6.0F)
    {
        player_->SetPosition(player_spawn_);
        player_->SetLinearVelocity(JPH::Vec3::sZero());
        player_sprint_.Reset();
        player_sprint_applied_ = false;
        player_motion_ = {};
        if(player_turn_drive_)player_turn_drive_->ResetSpawn();
        ResetPracticeContact();
    }
    else
    {
        const auto displacement = player_->GetPosition() - previous;
        player_motion_ = {static_cast<float>(displacement.GetX()) / seconds,
            static_cast<float>(displacement.GetZ()) / seconds,
            player_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround};
    }
    return true;
}

bool PhysicsWorld::ConfigurePracticeTarget(const NativePracticeTarget& target)
{
    if (!player_ || !target.id || !std::ranges::all_of(target.center,[](float x) { return std::isfinite(x); }))
        return false;
    practice_target_=target;
    ResetPracticeContact();
    return true;
}

void PhysicsWorld::RequestPracticeContact()
{
    if (practice_target_) practice_requested_=true;
}

std::optional<NativePracticeImpact> PhysicsWorld::TakePracticeImpact()
{
    return std::exchange(practice_impact_,std::nullopt);
}

void PhysicsWorld::ResetPracticeContact()
{
    practice_contact_.Reset();
    practice_requested_=false;
    practice_impact_.reset();
    practice_heading_={0.F,1.F};
}

void PhysicsWorld::AdvancePracticeContact()
{
    if (std::hypot(player_motion_.world_x,player_motion_.world_z)>.08F)
        practice_heading_={player_motion_.world_x,player_motion_.world_z};
    if (!std::exchange(practice_requested_,false)) return;
    auto origin=PlayerFeet();
    origin[1]+=1.0F;
    const auto event=practice_contact_.TryPress(simulation_tick_,origin,practice_heading_,*practice_target_,
        [&](const auto& from,const auto& to) {
            const JPH::RRayCast ray(JPH::RVec3(from[0],from[1],from[2]),
                JPH::Vec3(to[0]-from[0],to[1]-from[1],to[2]-from[2]));
            JPH::RayCastResult hit;
            return system_.GetNarrowPhaseQuery().CastRay(ray,hit) && hit.mFraction<1.F;
        });
    if (event && !practice_impact_) practice_impact_=event;
}

float PhysicsWorld::CameraBoomFraction(const std::array<float, 3>& focus, const std::array<float, 3>& boom) const
{
    const JPH::RRayCast ray(JPH::RVec3(focus[0], focus[1], focus[2]), JPH::Vec3(boom[0], boom[1], boom[2]));
    JPH::RayCastResult hit;
    return system_.GetNarrowPhaseQuery().CastRay(ray, hit) ? hit.mFraction : 1.0F;
}

float PhysicsWorld::CameraPeerFraction(const std::array<float,3>& focus,const std::array<float,3>& boom) const
{
    return player_&&navigator_ ? PeerCameraFraction(focus,boom,NavigatorFeet()) : 1.F;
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
    player_sprint_.Reset();
    player_sprint_applied_ = false;
    ResetPracticeContact();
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
    if (!mesh.Bake(geometry.CollisionPositions(),geometry.CollisionTriangles()) ||
        !physics.AddNavigator("primary",geometry,mesh,{1.5F,0.F,0.9F},{7.5F,0.F,0.9F}) ||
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
