#include "native_reviewed_player.h"
#include "native_verified_physical_cpu_session.h"
#include "native_window.h"
#include "scene_renderer.h"
#include "player_camera.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <vector>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
using Session=NativeVerifiedPhysicalCpuSession;
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using I=NativeActorCpuScheduler::DoorIntent;
using O=NativeActorCpuScheduler::DoorOutcome;
using B=NativeReviewedInspectionBinding;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct HostWindow {
 SDL_Window* window{};bool sdl{},graphics{};
 ~HostWindow(){if(graphics)bgfx::shutdown();if(window)SDL_DestroyWindow(window);if(sdl)SDL_Quit();}
};
bool SizeOkay(int w,int h){return w>0&&h>0&&w<=1280&&h<=800;}
struct FrameDrain {
 SceneRenderer& renderer;std::uint32_t& frame;bool active=true;
 ~FrameDrain(){if(active){const auto next=bgfx::frame();(void)renderer.AcknowledgeOwnedTrioFrame(next,false);frame=next;}}
 bool Complete(bool adopt){
  const auto next=bgfx::frame();const bool ordered=next==frame+1;
  const bool accepted=renderer.AcknowledgeOwnedTrioFrame(next,adopt&&ordered);
  frame=next;active=false;return ordered&&accepted;
 }
};
std::vector<SceneRenderer::TrioPixel> CommittedOffscreenReadback(SceneRenderer& renderer,std::uint32_t& frame,
    unsigned width,unsigned height,const Scene& scene)
{
 const auto committed=renderer.CommittedOwnedTrioViewport();
 Need(committed&&committed->width==width&&committed->height==height&&
    committed->reviewed_inspection&&committed->reviewed_inspection->Scene()==scene&&bgfx::isValid(committed->color),
    "actual committed offscreen source");
 auto read=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
 Need(bgfx::isValid(read),"actual offscreen readback allocation");
 struct Cleanup {bgfx::TextureHandle h;~Cleanup(){bgfx::resetView(fate::npr::viewport_resolve);bgfx::destroy(h);}} cleanup{read};
 const auto tick=[&]{FrameDrain drain{renderer,frame};Need(drain.Complete(false),"actual offscreen readback frame acknowledged");};
 bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=committed->color});tick();
 std::vector<SceneRenderer::TrioPixel> pixels(std::size_t(width)*height);
 const auto ready=bgfx::read({.handle=read},pixels.data());Need(ready!=UINT32_MAX,"actual offscreen readback requested");
 // Wait for the backend to finish writing before releasing pixel storage.
 // The existing CTest timeout bounds a backend that does not complete.
 bool acknowledged=true;do{FrameDrain drain{renderer,frame};acknowledged=drain.Complete(false)&&acknowledged;}
 while(!fate::npr::TrioReadbackFrameReached(frame,ready));
 Need(acknowledged,"all actual offscreen readback frames acknowledged");
 const auto n=std::ranges::count_if(pixels,[&](const auto& px){
    return !std::equal(px.begin(),px.begin()+3,pixels.front().begin());});
 Need(n>=16&&renderer.CommittedOwnedTrioViewport()->reviewed_inspection==committed->reviewed_inspection,
    "actual nonuniform committed offscreen pixels and retained receipt");
 std::cout<<"ReviewedPlayerOffscreen tick="<<scene->tick<<",revision="<<committed->revision<<",size="<<width<<'x'<<height
    <<",nonuniform_pixels="<<n<<'\n';
 return pixels;
}
// Preserve physical WASD precedence under remapped keyboard layouts:
// logical V on a movement scancode is still movement, never a face toggle.
constexpr bool FaceInspectionKey(SDL_Keycode key,SDL_Scancode scan,bool down,bool repeat)
{
 return key==SDLK_V&&down&&!repeat&&scan!=SDL_SCANCODE_W&&scan!=SDL_SCANCODE_A&&
    scan!=SDL_SCANCODE_S&&scan!=SDL_SCANCODE_D;
}
static_assert(!FaceInspectionKey(SDLK_V,SDL_SCANCODE_W,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_A,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_S,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_D,true,false)&&
 FaceInspectionKey(SDLK_V,SDL_SCANCODE_V,true,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_V,false,false)&&
 !FaceInspectionKey(SDLK_V,SDL_SCANCODE_V,true,true));
struct Controls {
 bool w{},a{},s{},d{},paused{},quit{},focus=true;
 std::optional<I> door;
 void Clear(){w=a=s=d=false;door.reset();}
 // Platform-neutral command decoding. Headless smoke calls this directly
 // with explicit deterministic key intents; only the SDL host receives SDL events.
 void Key(SDL_Keycode key,SDL_Scancode scan,bool down,bool repeat,bool interactive){
  if(!focus)return;
  switch(scan){
  case SDL_SCANCODE_W:w=down;return;
  case SDL_SCANCODE_A:a=down;return;
  case SDL_SCANCODE_S:s=down;return;
  case SDL_SCANCODE_D:d=down;return;
  default:break;
  }
  if(!down||repeat)return;
  switch(key){
  case SDLK_ESCAPE:quit=true;return;
  case SDLK_P:paused=!paused;Clear();return;
  case SDLK_E:case SDLK_U:case SDLK_L:
   if(!interactive||paused||door){std::cerr<<"Reviewed input refused: Door request not available.\n";return;}
   door=key==SDLK_E?I::Interact:key==SDLK_U?I::SetUnlocked:I::SetLocked;return;
  case SDLK_C:case SDLK_SPACE:case SDLK_LSHIFT:case SDLK_RSHIFT:
  case SDLK_F6:case SDLK_F7:case SDLK_F10:
   std::cerr<<"Reviewed input refused: unsupported camera, jump, sprint or Fidelity control.\n";return;
  default:return;
  }
 }
 void Handle(const SDL_Event& e,SDL_WindowID window,PlayerCamera& camera,bool interactive){
  if(e.type==SDL_EVENT_QUIT){quit=true;return;}
  if(e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED&&e.window.windowID==window){quit=true;return;}
  if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST&&e.window.windowID==window){focus=false;Clear();return;}
  if(e.type==SDL_EVENT_WINDOW_FOCUS_GAINED&&e.window.windowID==window){focus=true;return;}
  if(e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_KEY_UP){
   if(e.key.windowID!=window||!focus)return;
   if(FaceInspectionKey(e.key.key,e.key.scancode,e.type==SDL_EVENT_KEY_DOWN,e.key.repeat)){camera.HandleEvent(e);return;}
   Key(e.key.key,e.key.scancode,e.type==SDL_EVENT_KEY_DOWN,e.key.repeat,interactive);return;
  }
  if(!focus)return;
  if(e.type==SDL_EVENT_MOUSE_MOTION&&e.motion.windowID==window&&std::isfinite(e.motion.xrel)&&std::isfinite(e.motion.yrel))camera.HandleEvent(e);
  if(e.type==SDL_EVENT_MOUSE_WHEEL&&e.wheel.windowID==window)camera.HandleEvent(e);
 }
 std::array<float,2> Movement(const PlayerCamera& camera)const{
  return camera.ReviewedHorizontalInput(float(d)-float(a),float(w)-float(s));
 }
};
void PushKey(SDL_WindowID id,SDL_Keycode key,SDL_Scancode scan,bool down=true,bool repeat=false){
 SDL_Event e{};e.type=down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;e.key.windowID=id;
 e.key.key=key;e.key.scancode=scan;e.key.down=down;e.key.repeat=repeat;
 Need(SDL_PushEvent(&e),"actual SDL test event enqueue");
}
// Same deterministic smoke state machine for actual window and offscreen CLI.
// Window dispatches SDL events, offscreen dispatches direct semantic input;
// neither invokes physics or Rust outside the shared host. Exact private
// original fixture camera yaw 45 degrees means W+A
// moves down the signed +Z corridor. No other Project is assumed to match it.
struct Smoke {
 bool interactive{};unsigned phase{},loops{},move_loops{},presented{},resized_presented{};bool resized{},paused_seen{};
 float start_z{},blocked_z{};std::uint64_t paused_tick{};
 std::function<void(SDL_Keycode,SDL_Scancode,bool,bool)> dispatch;
 std::function<void()> resize;
 void Forward(bool down){dispatch(SDLK_W,SDL_SCANCODE_W,down,false);dispatch(SDLK_A,SDL_SCANCODE_A,down,false);}
 void Back(bool down){dispatch(SDLK_S,SDL_SCANCODE_S,down,false);dispatch(SDLK_D,SDL_SCANCODE_D,down,false);}
 void Key(SDL_Keycode key,SDL_Scancode scan){dispatch(key,scan,true,false);dispatch(key,scan,false,false);}
 static float Z(Session& s){return s.LastCompleteSnapshot()->inputs.Find("primary")->feet[2];}
 // Returns fixed-step smoke time; real user mode uses measured elapsed time.
 double Before(Session& s){
  Need(++loops<170,"bounded actual reviewed Player smoke");
  const auto dt=PhysicsWorld::fixed_step;
  if(phase==0){start_z=Z(s);paused_tick=s.LastCompleteScene()->tick;Key(SDLK_P,SDL_SCANCODE_P);phase=1;return dt;}
  if(phase==1){Need(s.LastCompleteScene()->tick==paused_tick,"actual pause freezes tick");paused_seen=true;Key(SDLK_P,SDL_SCANCODE_P);phase=2;return dt;}
  if(!interactive){
   if(phase==2){Forward(true);phase=3;return 4*dt;}
   if(phase==3&&Z(s)<start_z+.14F)return 4*dt;
   if(phase==3){Forward(false);phase=10;}
  }else{
   if(phase==2){Key(SDLK_E,SDL_SCANCODE_E);dispatch(SDLK_E,SDL_SCANCODE_E,true,true);phase=3;return dt;}
   if(phase==3){Key(SDLK_U,SDL_SCANCODE_U);phase=4;return dt;}
   if(phase==4){Forward(true);move_loops=0;phase=5;}
   if(phase==5&&move_loops++<12)return 4*dt;
   if(phase==5){blocked_z=Z(s);Need(blocked_z>start_z+.25F&&blocked_z<.95F,"actual closed signed collider stops Player");Key(SDLK_E,SDL_SCANCODE_E);phase=6;return 4*dt;}
   if(phase==6){Need(Z(s)>blocked_z+.04F,"actual open collider releases next fixed steps");phase=7;}
   if(phase==7&&Z(s)<1.16F)return dt;
   if(phase==7){Need(Z(s)<1.30F,"actual capsule in candidate panel");Forward(false);Key(SDLK_E,SDL_SCANCODE_E);phase=8;return dt;}
   if(phase==8){Back(true);phase=9;}
   if(phase==9&&Z(s)>.5F)return dt;
   if(phase==9){Back(false);Key(SDLK_E,SDL_SCANCODE_E);phase=11;return dt;}
   if(phase==11){Key(SDLK_L,SDL_SCANCODE_L);phase=10;return dt;}
  }
  if(phase==10&&!resized){resize();resized=true;return dt;}
  if(phase==10&&resized_presented>=2){Key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE);phase=12;}
  return dt;
 }
 void After(const NativeActorCpuScheduler::UpdateResult& r){
  if(!interactive)return;
  if(phase!=3&&phase!=4&&phase!=6&&phase!=8&&phase!=11&&phase!=10)return;
  const NativeActorCpuScheduler::PlayerDoorOutcome* outcome=nullptr;
  for(const auto& tick:r.completed)if(tick.player_door){Need(!outcome,"one actual fixed Door edge");outcome=&*tick.player_door;}
  if(!outcome){Need(phase==10,"expected actual Door outcome");return;}
  const auto event=[&](std::string_view name,std::string_view suffix){
   const auto& reply=outcome->rust_reply.at("event");
   return outcome->outcome==O::RustReply&&reply.at("event").get<std::string>()==name&&reply.at("payload").get<std::string>().ends_with(suffix);
  };
  if(phase==3)Need(event("OnDenied","reason=locked"),"actual Player locked denial");
  if(phase==4)Need(event("OnStateChanged","key=locked,value=false"),"actual Player unlock");
  if(phase==6)Need(r.completed.size()==4&&r.completed.front().player_door&&event("OnUsed","state=Open"),"actual Player first fixed open");
  if(phase==8)Need(outcome->outcome==O::BlockedByActor&&outcome->rust_reply.is_null(),"actual Player blocked close");
  if(phase==11)Need(event("OnUsed","state=Closed"),"actual Player close");
  if(phase==10)Need(event("OnStateChanged","key=locked,value=true"),"actual Player relock");
 }
};
}
int RunReviewedNativePlayer(const char* path,std::string_view sha,bool interactive,std::string_view target,bool smoke,bool headless)
{
 try{
  Need(GetRequestedRenderer()==bgfx::RendererType::Vulkan&&(!headless||smoke),"Reviewed Player requires Vulkan; offscreen is explicit acceptance only.");
  std::string error;auto owner=OpenReviewedPhysicalSceneV2(path,sha,error);
  if(!owner)throw std::runtime_error(error);
  Need(!owner->RenderAdmissionAllowed(),"Full signed render admission is not this diagnostic.");
  auto session=interactive?Session::OpenInteractiveBasicDoor(owner,error):Session::Open(owner,error);
  if(!session)throw std::runtime_error(error);
  const auto initial=session->InitialWorldTable();
  Need(initial&&(!interactive?target.empty()&&initial->doors.empty():
   std::ranges::any_of(initial->doors,[&](const auto& d){return d.id==target;})),"Reviewed Player requires explicit existing signed Door ID in interactive mode.");
  const auto boot=session->Advance(PhysicsWorld::fixed_step,0,0,false,error);
  if(!boot.ok||boot.completed.size()!=1)throw std::runtime_error(error);
  auto camera=session->CreateReviewedCamera();
  HostWindow host;
  NativeWindowHandles handles;int width=768,height=432;
  bgfx::Init init;init.type=bgfx::RendererType::Vulkan;
  if(!headless){
   host.sdl=SDL_Init(SDL_INIT_VIDEO);Need(host.sdl,"SDL video initialization failed");
   const std::string caption="Fate Native Player | Reviewed 1x/no-shadow diagnostic (not full signed Fidelity)"+
    (interactive?std::string(" | Door ")+std::string(target)+" E use, U unlock, L lock":" | Doorless");
   host.window=SDL_CreateWindow(caption.c_str(),width,height,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);
   Need(host.window,"SDL reviewed Player window failed");
   SDL_SetWindowMaximumSize(host.window,1280,800);
   Need(GetNativeWindowHandles(host.window,handles)&&SDL_GetWindowSizeInPixels(host.window,&width,&height)&&SizeOkay(width,height),"Reviewed Player drawable outside supported bounds");
   init.platformData.type=handles.handle_type;
   init.swapChain.nwh=handles.native_window;init.swapChain.ndt=handles.native_display;
   init.swapChain.width=static_cast<unsigned>(width);init.swapChain.height=static_cast<unsigned>(height);
   init.swapChain.flags=NativeWindowSwapChainFlags(NativeWindowPresentation::LinearScene);
   init.swapChain.formatDepthStencil=NativeWindowDepthFormat(init.type);init.reset=NativeWindowResetFlags;
  }else{
   init.swapChain.width=init.swapChain.height=0;init.reset=BGFX_RESET_NONE;
  }
  host.graphics=bgfx::init(init);Need(host.graphics&&bgfx::getRendererType()==init.type,"Reviewed Player Vulkan init failed");
  SceneRenderer renderer;auto frame=bgfx::frame();
  const auto policy=interactive?B::Policy::InteractiveBasicDoorGradeOnly1xNoShadows:B::Policy::GradeOnly1xNoShadows;
  if(!renderer.InitializeOwnedTrioReviewedInspectionViewport(session->LastCompleteScene(),policy,frame,error)||
     (!headless&&!renderer.EnableOwnedTrioReviewedWindowPresentation(error)))throw std::runtime_error(error);
  const auto id=headless?SDL_WindowID{}:SDL_GetWindowID(host.window);
  Need(headless||id!=0,"actual SDL window identity");
  Controls controls;Smoke test;test.interactive=interactive;
  int offscreen_width=width,offscreen_height=height;
  test.dispatch=[&](SDL_Keycode key,SDL_Scancode scan,bool down,bool repeat){
   if(headless)controls.Key(key,scan,down,repeat,interactive);else PushKey(id,key,scan,down,repeat);
  };
  test.resize=[&]{
   if(headless){offscreen_width=640;offscreen_height=360;}
   else Need(SDL_SetWindowSize(host.window,640,360),"actual SDL resize request");
  };
  std::uint64_t sequence=0,last_time=headless?0:SDL_GetTicksNS();bool first=true;bool resized_readback=false,moved_readback=false;
  std::vector<SceneRenderer::TrioPixel> first_pixels;
  std::shared_ptr<const NativeCpuScenePresentation> rendered;
  std::cout<<"Reviewed Player source "<<owner->ReviewedProjectSha256()<<" | 1x/no shadows only; unsupported: jump/sprint/save/audio/full Fidelity. "<<(headless?"Offscreen deterministic input acceptance (no SDL window/input).":"WASD, RMB orbit, wheel, V face, P pause, Esc quit.")<<"\n";
  while(!controls.quit){
   double delta=0.;if(!headless){const auto now=SDL_GetTicksNS();delta=double(now-last_time)*1e-9;last_time=now;}
   // First actual GPU candidate binds the already complete tick 1.
   if(smoke)delta=first?0.:test.Before(*session);
   if(!headless){SDL_Event e;while(SDL_PollEvent(&e))controls.Handle(e,id,camera,interactive);}
   if(controls.quit)break;
   if(headless){width=offscreen_width;height=offscreen_height;}
   else{
    int w{},h{};Need(SDL_GetWindowSizeInPixels(host.window,&w,&h),"actual drawable query failed");
    if(w<=0||h<=0){SDL_Delay(10);continue;}
    Need(SizeOkay(w,h),"Reviewed Player drawable too large; no fallback.");
    if(w!=width||h!=height){ResizeSwapChain(host.window,handles,width,height,NativeWindowPresentation::LinearScene);
     Need(width==w&&height==h,"actual drawable resize mismatch");}
   }
   Need(SizeOkay(width,height),"actual reviewed target bounds");
   FrameDrain drain{renderer,frame};
   const auto current=headless?SceneRenderer::OwnedTrioWindowTicketPtr{}:renderer.CommittedOwnedTrioWindowTicket();
   std::optional<SceneRenderer::OwnedTrioWindowReceipt> window_receipt;
   if(current&&current->Width()==width&&current->Height()==height){
    window_receipt=renderer.SubmitOwnedTrioCommittedWindow(current,width,height,error);
    if(!window_receipt)throw std::runtime_error(error);
   }
   bool ok=true;std::string why;
   if(controls.door){
    if(sequence==std::numeric_limits<std::uint64_t>::max()||
       !session->QueuePlayerDoor(session->LastCompleteScene(),sequence+1,target,*controls.door,error)){
      if(smoke)throw std::runtime_error(error);
      std::cerr<<"Reviewed Door request refused: "<<error<<'\n';
    }else ++sequence;
    controls.door.reset();
   }
   const auto move=controls.Movement(camera);
   const auto update=session->Advance(first?0.:delta,move[0],move[1],controls.paused||!controls.focus,error);
   if(!update.ok){ok=false;why=error;}
   if(smoke&&!first&&ok)test.After(update);
   for(const auto& tick:update.completed)if(tick.player_door){
    const auto& x=*tick.player_door;
    std::cout<<"ReviewedPlayerDoor tick="<<tick.tick<<",sequence="<<x.sequence<<",id="<<x.id<<",outcome="<<static_cast<int>(x.outcome)<<",reply="<<x.rust_reply.dump()<<'\n';
   }
   std::optional<SceneRenderer::OwnedTrioViewportReceipt> candidate;
   const auto scene=session->LastCompleteScene();
   if(ok){
    const auto placement=session->PlaceReviewedCamera(camera,scene);
    if(!placement){ok=false;why="Reviewed Player camera requires actual complete physical tick.";}
    else{
     renderer.SetCamera(*placement);
     if(!renderer.PublishOwnedTrioReviewedInspectionScene(scene,NativeOwnedGradeSelection::Base,{},error)) {ok=false;why=error;}
     else{
      candidate=renderer.SubmitOwnedTrioViewport(width,height,error);
      if(!candidate){ok=false;why=error;}
      else {
       Need(candidate->physical&&candidate->physical->source==scene->actors&&candidate->reviewed_inspection&&
        candidate->reviewed_inspection->Scene()==scene&&candidate->reviewed_binding&&candidate->reviewed_binding->BoundPolicy()==policy&&
        candidate->physical->ids==std::array<std::string,3>{"primary","alpha","beta"},"actual complete three-owner diagnostic candidate");
       for(const auto& cloth:candidate->physical->garment)
        Need(cloth.final_positions&&cloth.measured_signed_pairs==0&&cloth.measured_full_body_pairs==0,"actual final garment evidence");
       for(const auto& peer:candidate->physical->peer_body)Need(peer.body_triangles&&peer.pairs==0,"actual directed peer contact evidence");
      }
     }
    }
   }
   Need(drain.Complete(ok&&bool(candidate)),"actual reviewed Player frame acknowledgement");
   if(window_receipt){
    const auto actual=renderer.LastAcknowledgedOwnedTrioWindow();
    Need(actual&&actual->revision==window_receipt->revision&&actual->source_frame==window_receipt->source_frame&&
     actual->present_frame==frame&&actual->width==width&&actual->height==height,"actual prior committed window receipt acknowledged");
    if(smoke){++test.presented;if(width==640&&height==360)++test.resized_presented;}
   }
   if(!ok)throw std::runtime_error(why);
   Need(renderer.CommittedOwnedTrioViewport()&&renderer.CommittedOwnedTrioViewport()->reviewed_inspection->Scene()==scene,"actual complete scene adopted");
   if(headless){
    Need(!renderer.CommittedOwnedTrioWindowTicket()&&!renderer.LastAcknowledgedOwnedTrioWindow(),
        "headless actual render never issues window ticket or acknowledgement");
    ++test.presented;if(width==640&&height==360)++test.resized_presented;
    if(first)first_pixels=CommittedOffscreenReadback(renderer,frame,width,height,scene);
    else if(!moved_readback&&width==768&&height==432&&Smoke::Z(*session)>=test.start_z+.14F){
     const auto moved=CommittedOffscreenReadback(renderer,frame,width,height,scene);
     Need(first_pixels.size()==moved.size(),"same-size actual moved offscreen witness");
     std::size_t changes=0;for(std::size_t i=0;i<moved.size();++i)
      changes+=!std::equal(first_pixels[i].begin(),first_pixels[i].begin()+3,moved[i].begin());
     Need(changes>=16,"actual moved offscreen committed RGB changes");
     std::cout<<"ReviewedPlayerOffscreen moved_rgb_pixels="<<changes<<'\n';
     first_pixels.clear();moved_readback=true;
    }else if(!resized_readback&&width==640&&height==360){
     (void)CommittedOffscreenReadback(renderer,frame,width,height,scene);resized_readback=true;
    }
   }
   rendered=scene;first=false;
  }
  if(smoke){
   Need(!first&&test.phase==12&&test.paused_seen&&test.presented>=3&&test.resized_presented>=2&&rendered&&(!headless||(resized_readback&&moved_readback)),"actual reviewed Player pause/movement/resize/quit/committed frame receipts");
   if(interactive)Need(*session->LastCompleteScene()->world==*initial&&session->BasicDoorCollidersMatch(),"actual Player final relock and collider closure");
   std::cout<<(headless?"ReviewedPlayer actual offscreen Vulkan committed frames=":"ReviewedPlayer actual SDL/Vulkan window acknowledgements=")
       <<test.presented<<",resized="<<test.resized_presented<<",tick="<<rendered->tick<<" | diagnostic only\n";
  }
  return EXIT_SUCCESS;
 }catch(const std::exception& e){std::cerr<<"Reviewed Player: "<<e.what()<<'\n';return EXIT_FAILURE;}
}
