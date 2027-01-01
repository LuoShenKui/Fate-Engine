// Actual reviewed B1/B2 CPU scene -> unsigned inspection only, no product Fidelity.
#include "native_verified_physical_cpu_session.h"
#include "scene_renderer.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
namespace {
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using Session=NativeVerifiedPhysicalCpuSession;
using B=NativeReviewedInspectionBinding;
using C=NativeOwnedGradeSelection;
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
constexpr unsigned W=768,H=432;
// Actual street corridor observation, no source geometry/actor relocation.
// If any owner or reviewed Door remains occluded, report failed visibility.
const CameraPlacement camera{{-2.F,11.5F,-1.7F},{-1.5F,1.F,0.F},true};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Harness{
 SceneRenderer& renderer;std::uint32_t frame;
 ~Harness(){const auto f=bgfx::frame();(void)renderer.AcknowledgeOwnedTrioFrame(f,false);}
 void Advance(bool adopt){const auto f=bgfx::frame();Need(f==frame+1&&renderer.AcknowledgeOwnedTrioFrame(f,adopt),"one genuine caller ack");frame=f;}
 Image Copy(bgfx::TextureHandle color,bool adopt){
  auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
  Need(bgfx::isValid(color)&&bgfx::isValid(read),"actual color/readback");
  bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});Advance(adopt);
  Image pixels(W*H);const auto ready=bgfx::read({.handle=read},pixels.data());Need(ready!=UINT32_MAX,"actual readback submitted");
  do{Advance(false);}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
  bgfx::destroy(read);bgfx::resetView(fate::npr::viewport_resolve);return pixels;
 }
};
Scene Tick(Session& session,float x=0){
 std::string error;auto r=session.Advance(PhysicsWorld::fixed_step,x,0,false,error);
 if(!r.ok)throw std::runtime_error(error);
 Need(r.completed.size()==1&&r.completed[0].scene==session.LastCompleteScene()&&r.completed[0].edges.empty()&&r.completed[0].actions.empty(),"actual verified CPU scene");
 if(!r.completed[0].scene->world->doors.empty())Need(session.BasicDoorCollidersMatch(),"actual Rust/Jolt closed Door");
 return r.completed[0].scene;
}
std::size_t Changes(const Image& a,const Image& b){
 Need(a.size()==W*H&&a.size()==b.size(),"full actual images");std::size_t n=0;for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;
}
Image Legacy(const B::Candidate& candidate,const NativeActorPhysicalPresentation::ActorPresentation* row,bool doors){
 const auto& s=candidate.Scene();const auto& plan=*candidate.Grade();const auto& grade=plan.Source()->Profile();
 SceneViewportTarget out;SceneRenderer r;
 Need(r.Initialize(s->verified_owner->Geometry(),false),"independent exact verified world");
 if(doors)for(std::size_t i=0;i<candidate.Doors().size();++i)Need(r.SetDoorPose(candidate.Doors()[i],i),"independent actual Door pose");
 if(row){
  const auto& owners=s->actors->owners->actors;const auto owner=std::ranges::find(owners,row->receipt.id,&NativeActorPhysicalPresentation::SealedOwner::id);
  Need(owner!=owners.end(),"exact independent owner");std::vector<CharacterExpressionAmount> face;for(const auto& e:*row->face)face.push_back({e.id,e.weight});
  Need(r.SetCharacter(*owner->asset,row->receipt.origin)&&r.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
    r.SetCharacterPoseExpression(row->pose,face,!row->receipt.published,false),"independent actual actor geometry");
  r.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
 }
 r.SetCamera(camera);r.ApplyFidelity(grade);
 Need(r.ApplyActorMood(grade,plan.ActorGrade().mood)&&r.ApplySceneMood(grade,plan.SceneGrade().mood),"independent exact unsigned grade");
 const auto color=r.SubmitViewport(out,W,H);
 auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 Need(bgfx::isValid(color)&&bgfx::isValid(read),"independent actual raster");
 bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});auto frame=bgfx::frame();Image pixels(W*H);
 const auto ready=bgfx::read({.handle=read},pixels.data());Need(ready!=UINT32_MAX,"independent actual readback");
 do{frame=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
 bgfx::destroy(read);bgfx::resetView(fate::npr::viewport_resolve);return pixels;
}
void Oracle(const B::Candidate& candidate,const Image& actual){
 const auto world=Legacy(candidate,nullptr,true);auto expected=world;std::vector<bool> support(world.size());
 if(!candidate.Doors().empty()){
  const auto no_door=Legacy(candidate,nullptr,false);const auto n=Changes(world,no_door);
  std::cout<<"ReviewedDoor visible pixels="<<n<<'\n';Need(n>=16,"positive actual reviewed Door geometry");
 }
 for(const auto& row:candidate.Scene()->actors->actors){
  const auto solo=Legacy(candidate,&row,true);std::size_t n=0;
  for(std::size_t i=0;i<world.size();++i)if(world[i]!=solo[i]){Need(!support[i],"independent owner supports disjoint");support[i]=true;expected[i]=solo[i];++n;}
  std::cout<<"ReviewedOwner tick="<<candidate.Scene()->tick<<",id="<<row.receipt.id<<",visible_pixels="<<n<<'\n';
  Need(n>=16,"positive actual owner visibility");
 }
 Need(actual==expected,"whole actual reviewed inspection image exact independent world/three actors");
}
void Test(const char* path,const char* sha,bool door,bool interactive=false){
 std::string error;auto a=OpenReviewedPhysicalSceneV2(path,sha,error);if(!a)throw std::runtime_error(error);
 auto b=OpenReviewedPhysicalSceneV2(path,sha,error);if(!b)throw std::runtime_error(error);
 const auto open=[&](const auto& owner){auto s=interactive?Session::OpenInteractiveBasicDoor(owner,error):door?Session::OpenBasicDoor(owner,error):Session::Open(owner,error);if(!s)throw std::runtime_error(error);return s;};
 auto session=open(a);const auto first=Tick(*session);Scene held,later;
 for(unsigned t=2;t<=6;++t){auto s=Tick(*session,t>=6?-1.F:0.F);if(t==2)held=s;if(t==6)later=s;}
 Scene denied,unlocked,opened,blocked_close,closed,relocked;
 if(interactive){
  using I=NativeActorCpuScheduler::DoorIntent;using O=NativeActorCpuScheduler::DoorOutcome;
  const auto dt=PhysicsWorld::fixed_step;std::uint64_t seq=0;
  const auto advance=[&](float z=0.F,double seconds=PhysicsWorld::fixed_step){
   auto r=session->Advance(seconds,0,z,false,error);Need(r.ok&&!r.completed.empty()&&session->BasicDoorCollidersMatch(),"actual interactive physical advances");
   for(const auto& e:r.completed){
    Need(e.scene->tick==e.tick&&e.scene->actors->tick==e.tick&&bool(e.player_door)==bool(e.scene->player_door),"exact complete current-tick outcome membership");
    if(e.player_door){const auto& x=*e.player_door;const auto& y=*e.scene->player_door;
     Need(y.tick==e.tick&&y.sequence==x.sequence&&y.id==x.id&&y.door==x.door&&y.intent==x.intent&&y.outcome==x.outcome&&
      y.distance_m==x.distance_m&&(x.outcome==O::RustReply?y.rust_reply_json==std::optional<std::string>{x.rust_reply.dump()}:!y.rust_reply_json),"actual exact sealed tick outcome");}
   }
   return r;
  };
  const auto queue=[&](I intent){Need(session->QueuePlayerDoor(session->LastCompleteScene(),++seq,"interactive-door",intent,error),"actual queued current scene request");};
  const auto command=[&](I intent){queue(intent);auto r=advance();Need(r.completed.size()==1&&r.completed[0].player_door,"one actual command event");return r.completed[0];};
  auto deny=command(I::Interact);denied=deny.scene;Need(deny.player_door->outcome==O::RustReply&&deny.player_door->rust_reply.at("event").at("event")=="OnDenied","actual locked denial");
  auto unlock=command(I::SetUnlocked);unlocked=unlock.scene;Need(!unlocked->world->doors[0].locked&&!unlocked->world->doors[0].open,"actual unlocked closed state");
  for(unsigned i=0;i<48;++i)advance(1.F);
  queue(I::Interact);auto batch=advance(1.F,100.);
  Need(batch.completed.size()==4&&batch.completed[0].player_door&&batch.completed[0].scene->world->doors[0].open,"actual first substep opened");
  opened=batch.completed[0].scene;later=batch.completed.back().scene;
  Need(later->world->doors[0].open&&!later->player_door&&opened->player_door,"skipped action tick, authoritative open state without event");
  const auto feet=[&]{return session->LastCompleteSnapshot()->inputs.Find("primary")->feet;};
  for(unsigned i=0;i<60&&feet()[2]<1.16F;++i)advance(1.F);
  Need(feet()[2]>=1.16F&&feet()[2]<1.3F,"actual capsule in candidate closed slab");
  auto blocked=command(I::Interact);blocked_close=blocked.scene;
  Need(blocked.player_door->outcome==O::BlockedByActor&&!blocked_close->player_door->rust_reply_json&&blocked_close->world->doors[0].open,"actual blocked close remains open");
  for(unsigned i=0;i<60&&feet()[2]>.5F;++i)advance(-1.F);
  Need(feet()[2]<=.5F,"actual capsule clear");
  auto close=command(I::Interact);closed=close.scene;Need(!closed->world->doors[0].open&&!closed->world->doors[0].locked,"actual clear close");
  auto lock=command(I::SetLocked);relocked=lock.scene;
  Need(*relocked->world==*first->world&&opened->world->doors[0].open&&opened->player_door,"actual relock and retained open evidence");
 }
 session.reset();session=open(a);const auto reopened=Tick(*session);session.reset();session=open(b);const auto foreign=Tick(*session);session.reset();
 Need(first->verified_owner==reopened->verified_owner&&first->actors->owners!=reopened->actors->owners&&foreign->verified_owner!=first->verified_owner,"actual foreign source/session witnesses");
 Need(held->actors->actors[0].exposure_tick==first->actors->actors[0].exposure_tick&&later->actors->actors[0].exposure_tick>held->actors->actors[0].exposure_tick,"actual held and next exposed frames");
 Image base_pixels,held_pixels,later_pixels;B::Prepared base_receipt,held_receipt,later_receipt;
 std::vector<std::pair<Image,B::Prepared>> dynamic_frames;
 {
  SceneRenderer renderer;const auto initial=bgfx::frame();
  Need(!renderer.InitializeOwnedTrioTechnicalSceneViewport(first,initial,error),"reviewed not a technical source");
  const auto policy=interactive?B::Policy::InteractiveBasicDoorGradeOnly1xNoShadows:B::Policy::GradeOnly1xNoShadows;
  Need(!B::Bind(first,interactive?B::Policy::GradeOnly1xNoShadows:B::Policy::InteractiveBasicDoorGradeOnly1xNoShadows,error),"exclusive actual reviewed static/dynamic policies");
  Need(renderer.InitializeOwnedTrioReviewedInspectionViewport(first,policy,initial,error),"actual optional reviewed inspection renderer");
  Harness h{renderer,initial};renderer.SetCamera(camera);
  const auto resources=renderer.InspectOwnedTrioResources();
  Need(bool(resources),"actual independently resident physical GPU owners");
  for(unsigned i=0;i<3;++i){
   const auto& gpu=(*resources)[i];
   Need(gpu.owner_slot==i+1&&!gpu.streams.empty()&&!gpu.indices.empty(),"actual owner slot and GPU resources");
   for(unsigned j=0;j<i;++j){
    for(auto stream:gpu.streams)Need(std::ranges::find((*resources)[j].streams,stream)==(*resources)[j].streams.end(),"distinct actor vertex streams");
    for(auto index:gpu.indices)Need(std::ranges::find((*resources)[j].indices,index)==(*resources)[j].indices.end(),"distinct actor index resources");
   }
  }
  const auto render=[&](const Scene& scene,C channel,std::string_view mood,bool adopt){
   if(!renderer.PublishOwnedTrioReviewedInspectionScene(scene,channel,mood,error))throw std::runtime_error(error);
   const auto receipt=renderer.SubmitOwnedTrioViewport(W,H,error);if(!receipt)throw std::runtime_error(error);
   Need(receipt->physical&&receipt->physical->source==scene->actors&&receipt->reviewed_binding&&receipt->reviewed_inspection&&
     receipt->reviewed_inspection->Scene()==scene&&receipt->reviewed_binding->BoundPolicy()==policy&&!receipt->technical_scene&&!receipt->technical_grade&&
     receipt->reviewed_binding->Omitted().runtime_supersample&&receipt->reviewed_binding->Omitted().actor_cast&&receipt->reviewed_binding->Omitted().static_shadows,
     "same actual verified source, actor epoch, unsigned grade omissions and final surface evidence");
   const auto& physical=*receipt->physical;
   Need(physical.ids==std::array<std::string,3>{"primary","alpha","beta"},"exact actual physical GPU slot IDs");
   for(unsigned i=0;i<3;++i){
    const auto* row=scene->actors->Find(physical.ids[i]);const auto& garment=physical.garment[i];
    Need(row&&physical.exposure_ticks[i]==row->exposure_tick&&garment.vertices==row->raw_cloth->size()&&
     garment.final_positions&&garment.final_positions->size()==garment.vertices&&garment.garment_triangles&&
     garment.signed_body_triangles&&garment.full_body_triangles>=garment.signed_body_triangles&&
     garment.solver.remaining_pairs==0&&garment.measured_signed_pairs==0&&garment.measured_full_body_pairs==0,
     "actual final presented garment, independent signed/full-body zero contacts");
   }
   for(const auto& pair:physical.peer_body)Need(pair.body_triangles&&pair.pairs==0,"all six actual directed peer-body zero contacts");
   for(const auto& exposure:receipt->reviewed_owner_exposure)Need(exposure==receipt->reviewed_inspection->Grade()->ActorGrade().exposure,"actual independent GPU exposure");
   const auto previous=renderer.CommittedOwnedTrioViewport();
   Need(receipt->frame==h.frame+1&&!renderer.AcknowledgeOwnedTrioFrame(h.frame+2U,true),"wrong ack on valid pending actual candidate rejects");
   const auto still=renderer.CommittedOwnedTrioViewport();
   Need(bool(previous)==bool(still)&&(!previous||(still->reviewed_inspection==previous->reviewed_inspection&&
    still->revision==previous->revision&&still->color.idx==previous->color.idx)),"wrong ack cannot adopt candidate");
   const auto pixels=h.Copy(receipt->color,adopt);
   if(adopt)Need(renderer.CommittedOwnedTrioViewport()->reviewed_inspection==receipt->reviewed_inspection,"actual ack committed matching whole scene");
   return std::pair{pixels,receipt->reviewed_inspection};
  };
  auto base=render(first,C::Base,{},true);base_pixels=std::move(base.first);base_receipt=base.second;
  auto hold=render(held,C::Base,{},true);held_pixels=std::move(hold.first);held_receipt=hold.second;
  auto prior=renderer.CommittedOwnedTrioViewport();
  if(interactive){
   dynamic_frames.push_back(render(denied,C::Base,{},true));
   dynamic_frames.push_back(render(unlocked,C::Base,{},true));
   dynamic_frames.push_back(render(opened,C::Base,{},false));
   Need(dynamic_frames.back().second->Scene()->player_door==opened->player_door,"actual action-tick receipt");
   prior=renderer.CommittedOwnedTrioViewport();
  }
  const auto selected=interactive?C::Base:C::Paired;
  const std::string_view mood=interactive?"":"sunset-backlight";
  auto aborted=render(later,selected,mood,false);
  Need(renderer.CommittedOwnedTrioViewport()->reviewed_inspection==prior->reviewed_inspection&&h.Copy(prior->color,false)==(interactive?dynamic_frames[1].first:held_pixels),"aborted later actual scene/grade preserves prior image");
  auto end=render(later,selected,mood,true);later_pixels=std::move(end.first);later_receipt=end.second;
  Need(later_pixels==aborted.first,"same actual scene/grade replay exact");
  prior=renderer.CommittedOwnedTrioViewport();
  const auto refuse=[&](const Scene& s){Need(!renderer.PublishOwnedTrioReviewedInspectionScene(s,C::Base,{},error),"foreign/stale actual scene refused");h.Advance(false);
   Need(renderer.CommittedOwnedTrioViewport()->reviewed_inspection==prior->reviewed_inspection&&h.Copy(prior->color,false)==later_pixels,"foreign refusal preserves actual committed pixels");};
  refuse(first);refuse(reopened);refuse(foreign);
  Need(!renderer.PublishOwnedTrioTechnicalGradedScene(later,C::Base,{},error),"wrong route refuses");h.Advance(false);
  Need(!renderer.PublishOwnedTrioPhysicalPresentation(later->actors,error),"actor-only route refuses");h.Advance(false);
  Need(!renderer.SetDoorPose({{0,0,0},0},0),"raw Door mutation refuses");h.Advance(false);
  Need(h.Copy(prior->color,false)==later_pixels&&renderer.CommittedOwnedTrioViewport()->reviewed_inspection==prior->reviewed_inspection,"all wrong routes retain committed reviewed scene");
  if(interactive){
   Need(!later_receipt->Scene()->player_door&&later_receipt->Scene()->world->doors[0].open,"render skip never invents event");
   auto previous=renderer.CommittedOwnedTrioViewport();
   const auto saved=later_pixels;
   Need(renderer.PublishOwnedTrioReviewedInspectionScene(blocked_close,C::Base,{},error),"actual blocked-close candidate");
   Need(!renderer.SubmitOwnedTrioViewport(0,H,error),"invalid resize refused");
   h.Advance(false);
   Need(renderer.CommittedOwnedTrioViewport()->reviewed_inspection==previous->reviewed_inspection&&h.Copy(previous->color,false)==saved,"invalid resize leaves prior front");
   dynamic_frames.push_back(render(blocked_close,C::Base,{},true));
   dynamic_frames.push_back(render(closed,C::Base,{},true));
   dynamic_frames.push_back(render(relocked,C::Base,{},true));
  }
  const auto final_resources=renderer.InspectOwnedTrioResources();Need(bool(final_resources),"actual persistent GPU resources");
  for(unsigned i=0;i<3;++i){
   const auto& before=(*resources)[i];const auto& after=(*final_resources)[i];
   Need(before.id==after.id&&before.streams==after.streams&&before.indices==after.indices&&before.textures==after.textures&&
    after.pose_revision>=before.pose_revision,"actual owner GPU buffers and textures unchanged across frames");
  }
 }
 Oracle(*base_receipt,base_pixels);Oracle(*held_receipt,held_pixels);Oracle(*later_receipt,later_pixels);
 if(interactive){
  for(const auto& f:dynamic_frames)Oracle(*f.second,f.first);
  const auto world_closed=Legacy(*base_receipt,nullptr,true),world_open=Legacy(*later_receipt,nullptr,true);
  Need(Changes(world_closed,world_open)>=16,"actual visible open/closed Door change independent of moving actors");
  Need(Legacy(*dynamic_frames[0].second,nullptr,true)==world_closed&&
   Legacy(*dynamic_frames[3].second,nullptr,true)==world_open&&
   Legacy(*dynamic_frames[4].second,nullptr,true)==world_closed&&Legacy(*dynamic_frames[5].second,nullptr,true)==world_closed,
   "actual blocked close stays open; close/relock world geometry exact");
 }
 Need(Changes(base_pixels,later_pixels)>=16&&!a->RenderAdmissionAllowed(),"actual changed inspection only; full signed remains refused");
}
}
int main(int argc,char** argv){
 if(argc!=3&&!(argc==5&&std::string_view(argv[3])=="--basic-door")&&!(argc==4&&std::string_view(argv[3])=="--interactive-door"))return 1;
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
 if(!bgfx::init(init))return 3;bool ok=false;
 try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");Test(argv[1],argv[2],argc==5,argc==4);ok=true;}
 catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
 bgfx::shutdown();return ok?0:4;
}
