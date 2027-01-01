#include "native_bounded_actor_draft.h"
#include "native_local_draft_cpu_preview.h"
#include "native_verified_physical_cpu_session.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
namespace {
void Need(bool ok,std::string why){if(!ok)throw std::runtime_error(why);}
using Preview=NativeLocalDraftCpuPreview;
float Travel(const std::array<float,3>& a,const std::array<float,3>& b){return std::hypot(a[0]-b[0],a[2]-b[2]);}
}
int main(int argc,char** argv){
    try{
        Need(argc==3||(argc==4&&std::string_view(argv[3])=="--stale"),"candidate and actor count required");
        const auto path=std::filesystem::absolute(std::filesystem::u8path(argv[1]));
        const auto count=std::stoul(argv[2]);Need(count>=1&&count<=4,"actual bounded count");
        std::string error;
        auto draft=NativeBoundedActorDraftSession::Open(path,error);Need(bool(draft),error);
        Need(!draft->PrepareLocalPreview(std::string(64,'0'),error)&&error.find("current local draft fingerprint")!=std::string::npos,"wrong explicit fingerprint");
        auto source=draft->PrepareLocalPreview(draft->CandidateSha256(),error);Need(bool(source),error);
        Need(source->RequiresExternalReview()&&source->ActorCount()==count&&!Preview::Open({},error),"actual local-only source");
        if(argc==4){
            std::cout<<"LocalDraftPreviewStaleReady"<<std::endl;std::string action;
            Need(bool(std::getline(std::cin,action))&&action=="mutated","fixture stale handshake");
            Need(!draft->PrepareLocalPreview(draft->CandidateSha256(),error)&&error.find("dependency changed")!=std::string::npos,
                "actual stale opened draft refuses new local token");
            Need(!Preview::Open(source,error)&&error.find("dependency changed")!=std::string::npos,"actual retained source stale before Jolt");
            std::cout<<"LocalDraftPreviewStaleRefused\n";return 0;
        }
        auto other=draft->PrepareLocalPreview(draft->CandidateSha256(),error);Need(other&&other!=source,"independent local source issuance");
        auto preview=Preview::Open(source,error);Need(bool(preview),error);
        Need(!preview->LastCompleteFrame()&&!Preview::Open(other,error)&&error.find("process-global Jolt owner")!=std::string::npos,"actual exclusive Jolt owner refused");
        auto foreign=NativeVerifiedPhysicalCpuSession::OpenBoundedDoorless({},error);Need(!foreign,"reviewed opener requires separate reviewed owner");
        constexpr double dt=PhysicsWorld::fixed_step;
        using Frame=Preview::Frame;std::optional<Frame> first,last;
        std::vector<float> max_cloth(count);std::vector<unsigned> support(count),grounded(count),moving(count),pub(count),pose_changes(count);
        for(unsigned tick=1;tick<=96;++tick){
            const float x=tick>=6&&tick<=61?-1.F:0.F;
            auto r=preview->Advance(dt,x,0,false,error);Need(r.ok&&r.completed.size()==1,error);
            const auto& f=r.completed.front();Need(f.tick==tick&&f.actors.size()==count&&f.candidate_sha256==draft->CandidateSha256()&&f.RequiresExternalReview(),"exact local complete frame");
            if(tick==1)first=f;
            Need(f.SameEpoch(*first)&&f.SameSource(*first),"actual local source/session epoch retained");
            for(unsigned i=0;i<count;++i){
                const auto& a=f.actors[i];Need(a.id==first->actors[i].id&&a.runtime_sha256==first->actors[i].runtime_sha256&&
                    a.material_sha256==first->actors[i].material_sha256&&a.pose_nodes>0&&a.cloth_vertices>0&&a.cloth_steps==tick*2&&
                    a.exposure_tick>0&&a.exposure_tick<=tick&&a.cloth_steps_at_exposure==a.exposure_tick*2&&
                    a.pin_error<.002F&&a.max_edge_strain<.5F&&a.mapped_strain<.5F&&a.min_capsule_clearance>-.04F&&a.max_displacement<.5F,
                    "actual per-role support/pose/raw cloth gates");
                if(last&&a.exposure_tick==last->actors[i].exposure_tick)
                    Need(a.raw_cloth_fingerprint==last->actors[i].raw_cloth_fingerprint&&a.cloth_driver_fingerprint==last->actors[i].cloth_driver_fingerprint,"actual held driver/cloth exact");
                max_cloth[i]=std::max(max_cloth[i],a.max_displacement);support[i]+=a.support_changed;
                grounded[i]+=a.grounded;moving[i]+=a.speed>.16F;pub[i]+=a.published;pose_changes[i]+=a.pose_fingerprint!=first->actors[i].pose_fingerprint;
            }
            last=f;
            if(tick==10){
                auto paused=preview->Advance(4*dt,1,0,true,error);
                Need(paused.ok&&paused.completed.empty()&&preview->LastCompleteFrame()->tick==tick&&preview->LastCompleteFrame()->actors==f.actors,"actual pause retains complete frame");
                auto invalid=preview->Advance(dt,2,0,false,error);
                Need(!invalid.ok&&invalid.completed.empty()&&preview->LastCompleteFrame()->actors==f.actors&&!preview->Poisoned(),"actual invalid input no mutation");
            }
        }
        Need(first&&last&&first->tick==1&&last->tick==96,"actual retained frame");
        for(unsigned i=0;i<count;++i){
            const auto& a=last->actors[i];const auto travel=Travel(first->actors[i].feet,a.feet);
            Need(travel>1.F&&max_cloth[i]>.015F&&support[i]>0&&grounded[i]>80&&moving[i]>30&&pub[i]==20&&pose_changes[i]>0,"actual local moving actor and nontrivial independent simulation");
            if(a.id=="primary")Need(a.feet[0]<first->actors[i].feet[0]-1.F&&a.speed<.08F,"actual local player direction/stop");
            else{
                const auto row=std::ranges::find(draft->Rows(),a.id,&NativeBoundedActorDraftEditPeer::id);
                Need(row!=draft->Rows().end()&&Travel(first->actors[i].feet,row->start)<.15F&&Travel(a.feet,row->goal)<.1F&&a.arrived&&a.speed<.05F,
                    "actual edited source route endpoint and arrival");
            }
            std::cout<<"LocalDraftPreviewActor id="<<a.id<<",travel="<<travel<<",support="<<support[i]<<",cloth="<<max_cloth[i]<<'\n';
        }
        preview.reset();
        auto reopened=Preview::Open(source,error);Need(bool(reopened),error);
        auto one=reopened->Advance(2*dt,0,0,false,error);
        Need(one.ok&&one.completed.size()==2&&one.completed[0].tick==1&&one.completed[1].tick==2&&
            one.completed[0].SameEpoch(one.completed[1])&&one.completed[0].SameSource(*first)&&!one.completed[0].SameEpoch(*first)&&
            one.completed[0].actors==first->actors,"actual same-source fresh actor epoch and per-tick batched inputs");
        reopened.reset();
        auto separate=Preview::Open(other,error);Need(bool(separate),error);
        auto tick=separate->Advance(dt,0,0,false,error);
        Need(tick.ok&&tick.completed.size()==1&&!tick.completed[0].SameSource(*first)&&!tick.completed[0].SameEpoch(*first),"actual separate local source/session identity");
        std::cout<<"LocalDraftPreviewActual count="<<count<<",ticks=96,cloth_steps=192,reviewed=false,render=false,production=false\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
