#include "native_local_draft_cpu_preview.h"
#include "native_verified_physical_cpu_session.h"
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace {
void Need(bool ok,std::string_view reason){if(!ok)throw std::runtime_error(std::string(reason));}
template<class T> std::string HashRows(const std::vector<T>& rows)
{
    // Local in-process diagnostic fingerprint of actual float matrix/point
    // values, not a portable signed representation or rendering receipt.
    const auto* raw=reinterpret_cast<const unsigned char*>(rows.data());
    return picosha2::hash256_hex_string(raw,raw+rows.size()*sizeof(T));
}
}
NativeLocalDraftCpuPreview::NativeLocalDraftCpuPreview(NativeLocalDraftPreviewSource::Ptr source,
    std::unique_ptr<NativeVerifiedPhysicalCpuSession> session):source_(std::move(source)),session_(std::move(session)){}
NativeLocalDraftCpuPreview::~NativeLocalDraftCpuPreview()=default;
std::int64_t NativeLocalDraftCpuPreview::KernelPidForHost() const
{return last_&&session_?session_->LocalPreviewKernelPid():0;}

std::shared_ptr<const NativeCpuScenePresentation> NativeLocalDraftCpuPreview::RetainedSceneForViewport()const
{return session_->LastCompleteScene();}
std::unique_ptr<NativeLocalDraftCpuPreview> NativeLocalDraftCpuPreview::Open(NativeLocalDraftPreviewSource::Ptr source,std::string& error)
{
    if(!source){error="Explicit validated local draft preview source required.";return {};}
    auto session=NativeVerifiedPhysicalCpuSession::OpenImpl({},false,false,error,true,source);
    if(!session)return {};
    return std::unique_ptr<NativeLocalDraftCpuPreview>(new NativeLocalDraftCpuPreview(std::move(source),std::move(session)));
}
bool NativeLocalDraftCpuPreview::Poisoned()const{return failed_||session_->Poisoned();}
NativeLocalDraftCpuPreview::Update NativeLocalDraftCpuPreview::Advance(double seconds,float x,float z,bool paused,std::string& error)
{
    Update out;if(Poisoned()){error="Local draft preview poisoned; reopen fresh.";return out;}
    try{
        auto actual=session_->Advance(seconds,x,z,paused,error);
        // The native scheduler may report previously completed real ticks on
        // a later failure. Publish only a validated complete value frame.
        for(const auto& tick:actual.completed){
            const auto& scene=tick.scene;
            Need(scene&&scene->tick==tick.tick&&scene->local_draft_owner==source_&&!scene->verified_owner&&!scene->technical_owner&&
                !scene->interactive_basic_door&&!scene->player_door&&!tick.player_door&&tick.actions.empty()&&tick.edges.empty()&&
                scene->world&&scene->world->doors.empty()&&scene->world->triggers.empty()&&scene->actors&&scene->actors->owners&&
                scene->actors->tick==tick.tick&&scene->actors->actors.size()==source_->ActorCount()&&scene->actors->owners->actors.size()==source_->ActorCount(),
                "Actual local complete scene identity mismatch.");
            // Each combined frame exposes support-corrected origin; actual
            // feet/grounded/arrival come from same immutable inputs snapshot.
            // Scheduler currently exposes only the last inputs via accessor;
            // never pair earlier completed batched ticks with later inputs.
            const auto inputs=tick.snapshot;
            Need(inputs&&inputs->physical==scene->actors&&inputs->inputs.Size()==source_->ActorCount(),
                 "Actual local complete fixed input snapshot mismatch.");
            Frame f;f.tick=tick.tick;f.candidate_sha256=source_->CandidateSha256();f.source_=source_;
            f.epoch_=scene->actors->owners;
            Need(!last_||(f.tick==last_->tick+1&&f.SameEpoch(*last_)),"Actual local draft epoch changed or tick skipped.");
            for(std::size_t i=0;i<scene->actors->actors.size();++i){
                const auto& row=scene->actors->actors[i];const auto& identity=scene->actors->owners->actors[i];
                const auto* input=inputs->inputs.Find(row.receipt.id);
                Need(input&&identity.id==row.receipt.id&&identity.asset&&identity.locomotion&&
                     row.pose.size()==identity.asset->bind_world.size()&&row.raw_cloth&&row.raw_cloth->size()==identity.garment_vertex_count&&
                     row.cloth_driver_pose&&row.cloth_driver_pose->size()==row.pose.size()&&row.face&&
                     row.live_cloth_steps==f.tick*2&&row.cloth_steps_at_exposure==row.exposure_tick*2&&row.exposure_tick<=f.tick&&row.exposure_tick>0,
                     "Actual local actor/pose/cloth ownership mismatch.");
                const auto& s=row.live_cloth_step;
                Actor a;a.id=identity.id;a.runtime_sha256=identity.runtime_sha256;a.material_sha256=identity.material_sha256;
                a.feet=input->feet;a.origin=row.receipt.origin;a.speed=row.receipt.speed;a.yaw=row.receipt.yaw;a.grounded=input->motion.grounded;
                a.arrived=input->arrived;a.published=row.receipt.published;a.support_changed=row.receipt.support_changed;a.exposure_tick=row.exposure_tick;
                a.cloth_steps=row.live_cloth_steps;a.cloth_steps_at_exposure=row.cloth_steps_at_exposure;
                a.pose_nodes=row.pose.size();a.cloth_vertices=row.raw_cloth->size();a.pose_fingerprint=HashRows(row.pose);a.cloth_driver_fingerprint=HashRows(*row.cloth_driver_pose);a.raw_cloth_fingerprint=HashRows(*row.raw_cloth);
                a.pin_error=s.pin_error;a.max_displacement=s.max_displacement;a.max_edge_strain=s.max_edge_strain;
                a.min_capsule_clearance=s.min_capsule_clearance;a.mapped_strain=row.live_mapped_strain;
                f.actors.push_back(std::move(a));
            }
            out.completed.push_back(f);last_=std::move(f);
        }
        out.ok=actual.ok;return out;
    }catch(const std::exception& e){failed_=true;error=e.what();return out;}
}
