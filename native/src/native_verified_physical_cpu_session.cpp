#include "native_verified_physical_cpu_session.h"
#include "navigation_mesh.h"
#include <Jolt/Core/Factory.h>
#include <algorithm>
#include <cmath>
#include <cmath>
#include <stdexcept>

struct NativeVerifiedPhysicalCpuSession::Impl
{
    // Destroy reverse: Rust child/cloth before Jolt, Jolt before borrowed
    // route mesh, all owners before reviewed Project.
    const std::shared_ptr<const NativeVerifiedPhysicalScene> owner;
    const NativeLocalDraftPreviewSource::Ptr local;
    const NativeProject& project;
    NavigationMesh mesh;
    PhysicsWorld physics;
    NativeActorMotionRegistry motion;
    NativeActorSimulationRegistry simulations;
    NativeActorCpuFrameCoordinator coordinator;
    NativeActorCpuScheduler scheduler;
    Impl(std::shared_ptr<const NativeVerifiedPhysicalScene> source,NativeLocalDraftPreviewSource::Ptr draft,const NativeProject& project)
        :owner(std::move(source)),local(std::move(draft)),project(project),simulations(physics),coordinator(project,physics,motion,simulations),
         scheduler(project,physics,coordinator){}
};
NativeVerifiedPhysicalCpuSession::NativeVerifiedPhysicalCpuSession(std::unique_ptr<Impl> impl):impl_(std::move(impl)){}
NativeVerifiedPhysicalCpuSession::~NativeVerifiedPhysicalCpuSession()=default;
std::unique_ptr<NativeVerifiedPhysicalCpuSession> NativeVerifiedPhysicalCpuSession::Open(
    std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error)
{
    return OpenImpl(std::move(owner),false,false,error);
}
std::unique_ptr<NativeVerifiedPhysicalCpuSession> NativeVerifiedPhysicalCpuSession::OpenBoundedDoorless(
    std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error)
{
    return OpenImpl(std::move(owner),false,false,error,true);
}
std::unique_ptr<NativeVerifiedPhysicalCpuSession> NativeVerifiedPhysicalCpuSession::OpenBasicDoor(
    std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error)
{
    return OpenImpl(std::move(owner),true,false,error);
}
std::unique_ptr<NativeVerifiedPhysicalCpuSession> NativeVerifiedPhysicalCpuSession::OpenInteractiveBasicDoor(
    std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error)
{
    return OpenImpl(std::move(owner),true,true,error);
}
std::unique_ptr<NativeVerifiedPhysicalCpuSession> NativeVerifiedPhysicalCpuSession::OpenImpl(
    std::shared_ptr<const NativeVerifiedPhysicalScene> owner,bool basic_door,bool interactive,std::string& error,bool bounded,
    NativeLocalDraftPreviewSource::Ptr local)
{
    if(local){
        if(owner||!bounded||basic_door||interactive){error="Local draft CPU preview requires its exclusive doorless policy.";return {};}
        if(!local->Current(error))return {};
    }else if(!owner){error="Verified CPU session requires an actual reviewed physical scene owner.";return {};}
    using Profile=NativeVerifiedPhysicalScene::OwnerProfile;
    if(owner&&owner->Profile()!=(bounded?Profile::BoundedCpu:Profile::ReviewedTrio)){
        error="Verified physical CPU session owner profile mismatch.";return {};
    }
    const auto& project=local?*local->project_:*owner->project_;
    if(!project.character_binds_player||!project.player_spawn||(bounded?project.additional_actors.size()>3:project.additional_actors.size()!=2)||
        (!basic_door&&!project.bricks.empty())){
        error=bounded?"Verified bounded CPU session requires doorless player and zero to three routes.":"Verified CPU session requires the reviewed doorless player-plus-two-routes profile.";return {};
    }
    if(basic_door&&(project.bricks.empty()||project.bricks.size()>64U||
        !std::ranges::all_of(project.bricks,[](const auto& brick){
            return brick.id=="fate.door.basic"&&brick.version=="0.1.1"&&brick.locked.has_value()&&
                !brick.trigger_zone&&!brick.door_audio;
        }))){
        error="Verified basic Door CPU session requires only reviewed basic Door 0.1.1 Bricks.";return {};
    }
    if(interactive&&std::ranges::any_of(project.bricks,[](const auto& b){return b.door_instance_id.empty();})){
        error="Interactive verified Door requires signed named instances.";return {};
    }
    // Existing PhysicsWorld installs/deletes process-global Jolt factory.
    // Refuse before constructing any new world; no concurrency guarantee.
    if(JPH::Factory::sInstance){error="Another process-global Jolt owner is live.";return {};}
    try{
        auto q=std::make_unique<Impl>(std::move(owner),std::move(local),project);
        if(!q->mesh.Bake(project.geometry.CollisionPositions(),project.geometry.CollisionTriangles())||
            // Capacity is a reservation, not actor creation. Keep the
            // bounded policy on the multi-capsule collision route even for
            // zero/one peer; only actual signed rows are added below.
            !q->physics.ConfigureNavigatorCapacity(bounded?std::max(std::size_t(2),project.additional_actors.size()):project.additional_actors.size())||
            !q->physics.AddPlayer(project.geometry,*project.player_spawn)||
            !q->physics.ConfigurePlayerMoveSpeed(project.player_move_speed_mps)){
            error="Verified CPU session actual signed scene/player initialization failed.";return {};
        }
        for(const auto& actor:project.additional_actors){
            const auto& b=actor.binding;
            if(!b.character_route_goal||!q->physics.AddNavigator(actor.id,project.geometry,q->mesh,b.character_position,*b.character_route_goal)){
                error="Verified CPU session actual signed route initialization failed.";return {};
            }
        }
        if(!q->physics.StaticGeometryMatches(project.geometry)||
            !q->motion.InitializeForMultiActorCpu(&project)||!q->simulations.Initialize(&project,q->motion)){
            error="Verified CPU session actual static geometry/actor ownership mismatch.";return {};
        }
        if(interactive)for(const auto& door:project.bricks){
            const auto clear=q->physics.DoorPoseClearOfActors(PoseFromDoorHinge(door.position,false));
            if(!clear||!*clear){error="Interactive verified initial Door overlaps an actor or invalid collider.";return {};}
        }
        if(!q->coordinator.Initialize(error))return {};
        q->scheduler.verified_owner_=q->owner;
        q->scheduler.local_draft_owner_=q->local;
        q->scheduler.interactive_basic_door_=interactive;
        if(!q->scheduler.Initialize(error))return {};
        error.clear();
        return std::unique_ptr<NativeVerifiedPhysicalCpuSession>(new NativeVerifiedPhysicalCpuSession(std::move(q)));
    }catch(const std::exception& e){error=e.what();return {};}
}
NativeActorCpuScheduler::UpdateResult NativeVerifiedPhysicalCpuSession::Advance(
    double seconds,float x,float z,bool paused,std::string& error)
{
    if(Poisoned()){error="Verified CPU session poisoned; reopen a fresh session.";return {};}
    if(!std::isfinite(seconds)||seconds<0.||!std::isfinite(x)||!std::isfinite(z)||
        std::abs(x)>1.F||std::abs(z)>1.F||std::hypot(x,z)>1.F){
        error="Invalid verified CPU session delta or horizontal input.";return {};
    }
    if(!paused&&seconds>0.)impl_->physics.SetPlayerInput(x,z,false);
    auto result=impl_->scheduler.Advance(seconds,paused,false,error);
    if(result.ok)nearest_paused_=paused;
    return result;
}
bool NativeVerifiedPhysicalCpuSession::QueuePlayerDoor(std::shared_ptr<const NativeCpuScenePresentation> expected,
    std::uint64_t sequence,std::string_view id,NativeActorCpuScheduler::DoorIntent intent,std::string& error)
{return impl_->scheduler.QueuePlayerDoor(std::move(expected),sequence,id,intent,error);}
std::optional<NativeActorCpuScheduler::NearestDoorSelection> NativeVerifiedPhysicalCpuSession::NearestPlayerDoor(
    const std::shared_ptr<const NativeCpuScenePresentation>& expected) const
{return impl_->scheduler.NearestPlayerDoor(expected);}
std::optional<NativeActorCpuScheduler::NearestDoorSelection> NativeVerifiedPhysicalCpuSession::QueueNearestPlayerDoor(
    const std::shared_ptr<const NativeCpuScenePresentation>& expected,std::uint64_t sequence,
    NativeActorCpuScheduler::DoorIntent intent,std::string& error)
{
    if(nearest_paused_){error="Nearest Door request refused while paused.";return {};}
    const auto selected=NearestPlayerDoor(expected);
    if(!selected){error="Nearest Door requires current complete verified scene.";return {};}
    if(!impl_->scheduler.QueuePlayerDoor(expected,sequence,selected->id,intent,error))return {};
    return selected;
}
bool NativeVerifiedPhysicalCpuSession::BasicDoorCollidersMatch() const
{
    const auto scene=impl_->scheduler.LastCompleteScene();
    const auto table=scene?scene->world:impl_->scheduler.InitialWorldTable();
    return table&&!table->doors.empty()&&table->triggers.empty()&&
        impl_->physics.DoorCount()==table->doors.size()&&std::ranges::all_of(table->doors,[&](const auto& door){
            return impl_->physics.DoorPoseMatches({door.center,door.yaw},door.door_index);
        });
}
PlayerCamera NativeVerifiedPhysicalCpuSession::CreateReviewedCamera() const
{return PlayerCamera(impl_->project.follow_camera);}
std::optional<CameraPlacement> NativeVerifiedPhysicalCpuSession::PlaceReviewedCamera(const PlayerCamera& camera,
    const std::shared_ptr<const NativeCpuScenePresentation>& expected) const
{
    if(Poisoned()||!expected||expected!=LastCompleteScene()||impl_->physics.CompletedPresentationTick()!=expected->tick)return {};
    const auto placement=camera.Place(impl_->physics);
    const auto finite=[](const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;});};
    if(!placement.follow||placement.stereo||!finite(placement.eye)||!finite(placement.target))return {};
    return placement;
}
std::int64_t NativeVerifiedPhysicalCpuSession::LocalPreviewKernelPid() const
{
    const auto scene=impl_->scheduler.LastCompleteScene();
    return impl_->local&&scene&&scene->local_draft_owner==impl_->local
        ?impl_->scheduler.kernel_.LocalPreviewProcessId():0;
}

bool NativeVerifiedPhysicalCpuSession::Poisoned() const{return impl_->scheduler.Poisoned();}
double NativeVerifiedPhysicalCpuSession::FractionalTickDebt() const{return impl_->scheduler.FractionalTickDebt();}
std::shared_ptr<const NativeDoorTriggerWorldTable> NativeVerifiedPhysicalCpuSession::InitialWorldTable() const
{return impl_->scheduler.InitialWorldTable();}
std::shared_ptr<const NativeCpuScenePresentation> NativeVerifiedPhysicalCpuSession::LastCompleteScene() const
{return impl_->scheduler.LastCompleteScene();}
std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> NativeVerifiedPhysicalCpuSession::LastCompleteSnapshot() const
{return impl_->scheduler.LastCompleteSnapshot();}
