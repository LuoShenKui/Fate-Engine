#include "native_local_draft_preview_host.h"
#include "native_bounded_actor_draft.h"
#include "native_local_draft_cpu_preview.h"
#include "native_verified_physical_cpu_session.h"
#include "native_window.h"
#include "scene_renderer.h"
#include <Jolt/Core/Factory.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <chrono>
#ifdef __linux__
#include <poll.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
namespace {
using Preview=NativeLocalDraftCpuPreview;
using Receipt=SceneRenderer::LocalDraftViewportReceipt;
using Image=std::vector<SceneRenderer::TrioPixel>;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
struct GraphicsLifetime {
 bool initialized=false;
 ~GraphicsLifetime(){if(initialized)bgfx::shutdown();}
};
struct FrameDrain {
 SceneRenderer& renderer;std::uint32_t& frame;bool completed=false;
 bool Complete(bool adopt){
  if(completed)return false;
  const auto next=bgfx::frame();const bool ordered=next==frame+1U;
  const bool accepted=renderer.AcknowledgeOwnedLocalDraftFrame(next,adopt);
  frame=next;completed=true;return ordered&&accepted;
 }
 ~FrameDrain(){if(!completed)(void)Complete(false);}
};
bool Same(const Receipt& a,const Receipt& b){
 return a.SameEpoch(b)&&a.candidate_sha256==b.candidate_sha256&&a.selected_id==b.selected_id&&
        a.tick==b.tick&&a.revision==b.revision&&a.frame==b.frame&&a.width==b.width&&a.height==b.height&&a.actors==b.actors&&
        a.directed_peer_pairs==b.directed_peer_pairs;
}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
}
// Actual host-only access to the committed local target for the bounded
// headless witness. Neither a raw GPU handle nor a scene/pose pointer is
// exposed to UI, CLI, source files, Player or any public receipt.
class NativeLocalDraftPreviewHost {
 static Image Read(SceneRenderer& renderer,std::uint32_t& frame,const Receipt& expected)
 {
  const auto& internal=renderer.owned_bounded_front_;const auto& b=renderer.owned_local_draft_binding_;
  const auto& scene=renderer.owned_local_draft_committed_;
  const auto& public_front=renderer.CommittedOwnedLocalDraftViewport();
  Need(b&&scene&&public_front&&Same(*public_front,expected)&&scene->local_draft_owner==b->source&&
      !scene->verified_owner&&!scene->technical_owner&&scene->tick==expected.tick&&
      internal&&internal->physical&&internal->physical->source==scene->actors&&!internal->reviewed_inspection&&!internal->reviewed_binding&&
      internal->frame==expected.frame&&internal->revision==expected.revision&&internal->width==expected.width&&internal->height==expected.height,
      "actual headless readback is exact committed local source/scene/frame");
  const auto color=internal->color;
  const auto read=bgfx::createTexture2D(expected.width,expected.height,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
  struct Cleanup{bgfx::TextureHandle handle;~Cleanup(){if(bgfx::isValid(handle))bgfx::destroy(handle);bgfx::resetView(fate::npr::viewport_resolve);}} cleanup{read};
  Need(bgfx::isValid(color)&&bgfx::isValid(read)&&read.idx!=color.idx,"actual separate local committed readback");
  Image pixels(std::size_t(expected.width)*expected.height);
  bgfx::blit(fate::npr::viewport_resolve,{.handle=read},{.handle=color});
  FrameDrain copy{renderer,frame};bool acknowledged=copy.Complete(false);
  const auto ready=bgfx::read({.handle=read},pixels.data());
  if(ready!=UINT32_MAX)do{FrameDrain idle{renderer,frame};acknowledged=idle.Complete(false)&&acknowledged;}
  while(!fate::npr::TrioReadbackFrameReached(frame,ready));
  Need(ready!=UINT32_MAX&&acknowledged,"actual local headless GPU readback fully drained");
  const auto& after=renderer.CommittedOwnedLocalDraftViewport();
  Need(after&&Same(*after,expected)&&renderer.owned_bounded_front_&&renderer.owned_bounded_front_->color.idx==color.idx,
       "actual readback did not replace local adopted front");
  unsigned nonuniform=0;
  for(const auto& px:pixels)nonuniform+=!std::equal(px.begin(),px.begin()+3,pixels.front().begin());
  Need(nonuniform>=16,"actual positive nonuniform local committed RGB");
  std::cout<<"LocalDraftHostReadback tick="<<expected.tick<<",frame="<<expected.frame<<",revision="<<expected.revision
      <<",size="<<expected.width<<'x'<<expected.height<<",nonuniform_rgb="<<nonuniform<<'\n';
  return pixels;
 }
 static Receipt Submit(SceneRenderer& renderer,Preview& preview,PlayerCamera& camera,std::uint32_t& frame,
                       unsigned w,unsigned h,std::string& error,
                       std::optional<SceneRenderer::LocalDraftWindowReceipt>* shown=nullptr)
 {
  FrameDrain drain{renderer,frame};
  if(shown){
   shown->reset();
   const auto ticket=renderer.CommittedOwnedLocalDraftWindowTicket();
   if(ticket&&ticket->Width()==w&&ticket->Height()==h){
    *shown=renderer.SubmitOwnedLocalDraftCommittedWindow(ticket,w,h,error);
    if(!*shown)throw std::runtime_error(error);
    Need((*shown)->ticket==ticket&&(*shown)->window&&(*shown)->present_frame==frame+1U,
         "actual prior local committed window queued");
   }
  }
  const auto scene=preview.RetainedSceneForViewport();
  const auto placement=preview.session_->PlaceReviewedCamera(camera,scene);
  Need(placement.has_value(),"actual local follow camera from completed physical tick");
  renderer.SetCamera(*placement);
  if(!renderer.PublishOwnedLocalDraftViewport(preview,error))throw std::runtime_error(error);
  auto receipt=renderer.SubmitOwnedLocalDraftViewport(w,h,error);
  if(!receipt)throw std::runtime_error(error);
  const auto& value=*preview.LastCompleteFrame();
  Need(receipt->RequiresExternalReview()&&receipt->candidate_sha256==value.candidate_sha256&&receipt->tick==value.tick&&
       receipt->actors.size()==value.actors.size()&&receipt->frame==frame+1U&&receipt->width==w&&receipt->height==h&&
       receipt->directed_peer_pairs.size()==value.actors.size()*(value.actors.size()-1)&&
       std::ranges::all_of(receipt->directed_peer_pairs,[](auto p){return p==0;}),
       "actual local per-fixed-tick render receipt and all directed peer contacts");
  for(const auto& a:receipt->actors){
   const auto row=std::ranges::find(value.actors,a.id,&Preview::Actor::id);
   Need(row!=value.actors.end()&&a.exposure_tick==row->exposure_tick&&a.final_garment_vertices==row->cloth_vertices&&
        a.pose_revision>0&&a.signed_pairs==0&&a.full_body_pairs==0,"actual complete per-owner local pose/cloth evidence");
  }
  const auto before=renderer.CommittedOwnedLocalDraftViewport();
  Need(!renderer.AcknowledgeOwnedBoundedFrame(frame+1U,true)&&!renderer.AcknowledgeOwnedTrioFrame(frame+1U,true)&&
       !renderer.CommittedOwnedBoundedViewport()&&!renderer.CommittedOwnedTrioViewport()&&!renderer.CommittedOwnedBoundedTaggedPhysicalViewport()&&
       (!before||(renderer.CommittedOwnedLocalDraftViewport()&&Same(*before,*renderer.CommittedOwnedLocalDraftViewport()))),
       "actual wrong reviewed routes cannot adopt local candidate");
  Need(drain.Complete(true),"actual local host frame acknowledgment");
  if(shown&&*shown){
   const auto ack=renderer.LastAcknowledgedOwnedLocalDraftWindow();
   Need(ack&&ack->ticket==(*shown)->ticket&&ack->present_frame==frame&&ack->window,
        "actual local normal-window old committed point-copy acknowledged");
  }
  const auto& committed=renderer.CommittedOwnedLocalDraftViewport();
  if(shown){
   const auto ticket=renderer.CommittedOwnedLocalDraftWindowTicket();
   Need(ticket&&ticket->Revision()==receipt->revision&&ticket->Tick()==receipt->tick&&
        ticket->SourceFrame()==receipt->frame&&ticket->Width()==w&&ticket->Height()==h&&
        (!*shown||(*shown)->ticket!=ticket),"actual new local window ticket only after adopted frame");
  }else Need(!renderer.CommittedOwnedLocalDraftWindowTicket()&&!renderer.LastAcknowledgedOwnedLocalDraftWindow(),
             "headless local host never issues window ticket");
  Need(committed&&Same(*committed,*receipt)&&!renderer.CommittedOwnedBoundedWindowTicket()&&!renderer.LastAcknowledgedOwnedBoundedWindow()&&
       !renderer.CommittedOwnedTrioWindowTicket()&&!renderer.LastAcknowledgedOwnedTrioWindow(),
       "actual local committed candidate; no reviewed window authority");
  return std::move(*receipt);
 }
 static NativeLocalDraftPreviewSource::Ptr OpenSource(const char* input,std::string_view expected,std::string& error)
 {
   Need(input&&Digest(expected)&&GetRequestedRenderer()==bgfx::RendererType::Vulkan,
        "Local draft preview requires exact local SHA256 and Vulkan editor build.");
   const auto path=std::filesystem::u8path(input);
   Need(path.is_absolute()&&path==path.lexically_normal()&&path.filename()=="bounded.draft.project.json"&&
        std::filesystem::is_regular_file(std::filesystem::symlink_status(path))&&std::filesystem::canonical(path)==path,
        "Local draft preview requires exact canonical saved bounded.draft.project.json, not arbitrary source.");
   auto draft=NativeBoundedActorDraftSession::Open(path,error);
   if(!draft)throw std::runtime_error(error);
   auto source=draft->PrepareLocalPreview(expected,error);
   if(!source)throw std::runtime_error(error);
   Need(source->RequiresExternalReview()&&source->CandidateSha256()==expected&&source->ActorCount()>=1&&source->ActorCount()<=4,
        "actual unreviewed local immutable candidate");
   return source;
 }
public:
 static void ObserveKernel(Preview& preview)
 {
#ifdef __linux__
  const auto pid=preview.KernelPidForHost();
  Need(pid>0,"actual local WorldKernel SDL process identity");
  // Test only: block before graphics until the external observer has
  // independently opened this actual child. No PID input or process control.
  std::cout<<"LocalDraftHostKernelStart pid="<<pid<<std::endl;
  constexpr std::string_view ack="observed\n";
  const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
  for(char expected:ack){
   const auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
   Need(remaining>0,"local kernel observer timed out");
   pollfd input{STDIN_FILENO,POLLIN,0};
   Need(::poll(&input,1,static_cast<int>(remaining))==1&&(input.revents&POLLIN),"local kernel observer missing");
   char actual{};
   Need(::read(STDIN_FILENO,&actual,1)==1&&actual==expected,"local kernel observer acknowledgement invalid");
  }
  // Exact token and EOF, under the same total deadline. A valid prefix
  // followed by arbitrary bytes is not an accepted observer handshake.
  const auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
  Need(remaining>0,"local kernel observer timed out");
  pollfd end{STDIN_FILENO,POLLIN,0};
  Need(::poll(&end,1,static_cast<int>(remaining))==1&&(end.revents&(POLLIN|POLLHUP)),"local kernel observer missing EOF");
  char extra{};
  Need(::read(STDIN_FILENO,&extra,1)==0,"local kernel observer acknowledgement invalid");
#else
  (void)preview;
  throw std::runtime_error("local kernel observer requires Linux");
#endif
 }
 static int Run(const char* input,std::string_view expected,bool observe_kernel)
 {
  bool booted=false;
  try{
   std::string error;
   auto source=OpenSource(input,expected,error);

   auto preview=Preview::Open(source,error);if(!preview)throw std::runtime_error(error);
   booted=true;
   constexpr double dt=PhysicsWorld::fixed_step;
   auto tick=preview->Advance(dt,0,0,false,error);
   if(!tick.ok)throw std::runtime_error(error);
   Need(tick.completed.size()==1,"actual local one boot tick");
   Need(preview->LastCompleteFrame()&&preview->LastCompleteFrame()->tick==1,"actual local boot tick");
   if(observe_kernel)ObserveKernel(*preview);
   auto camera=preview->session_->CreateReviewedCamera();
   Receipt resized;unsigned changes=0,nonuniform=0;
   {
   GraphicsLifetime graphics;bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
   graphics.initialized=bgfx::init(init);Need(graphics.initialized&&bgfx::getRendererType()==init.type,"actual offscreen Vulkan init");
   SceneRenderer renderer;auto frame=bgfx::frame();
   if(!renderer.InitializeOwnedLocalDraftViewport(*preview,frame,error))throw std::runtime_error(error);
   constexpr unsigned W=768,H=432,RW=640,RH=360;
   const auto first=Submit(renderer,*preview,camera,frame,W,H,error);
   const auto first_image=Read(renderer,frame,first);
   const auto boot=*preview->LastCompleteFrame();
   const auto paused=preview->Advance(4*dt,1,0,true,error);
   Need(paused.ok&&paused.completed.empty()&&preview->LastCompleteFrame()->SameEpoch(boot)&&preview->LastCompleteFrame()->tick==boot.tick&&
        preview->LastCompleteFrame()->actors==boot.actors,"actual pause preserves local tick and held pose/cloth");
   const auto paused_frame=Submit(renderer,*preview,camera,frame,W,H,error);
   Need(paused_frame.tick==first.tick&&paused_frame.SameEpoch(first)&&Read(renderer,frame,paused_frame)==first_image,
        "actual paused local raster exact, no source replacement");
   const auto primary=std::ranges::find(boot.actors,std::string("primary"),&Preview::Actor::id);
   Need(primary!=boot.actors.end(),"actual local primary");
   float travel=0.F;unsigned loops=0;
   while(travel<.14F&&loops++<12){
    const auto update=preview->Advance(4*dt,-1,0,false,error);
    Need(update.ok&&update.completed.size()==4,"actual bounded moving fixed ticks");
    const auto& next=*preview->LastCompleteFrame();
    const auto actor=std::ranges::find(next.actors,std::string("primary"),&Preview::Actor::id);
    Need(actor!=next.actors.end()&&next.SameEpoch(boot),"actual local move retains source epoch");
    travel=std::hypot(actor->feet[0]-primary->feet[0],actor->feet[2]-primary->feet[2]);
   }
   Need(travel>=.14F&&loops<=12,"actual local primary moved along approved input");
   const auto moved=Submit(renderer,*preview,camera,frame,W,H,error);const auto moved_image=Read(renderer,frame,moved);
   Need(moved_image.size()==first_image.size(),"actual same-size local move raster");
   for(std::size_t i=0;i<moved_image.size();++i)
    changes+=!std::equal(moved_image[i].begin(),moved_image[i].begin()+3,first_image[i].begin());
   Need(changes>=16&&moved.tick>first.tick&&moved.SameEpoch(first),"actual moved local committed RGB");
   {
    FrameDrain refused{renderer,frame};
    if(!renderer.PublishOwnedLocalDraftViewport(*preview,error))throw std::runtime_error(error);
    Need(!renderer.SubmitOwnedLocalDraftViewport(0,RH,error),"actual invalid local resize refused");
    Need(refused.Complete(false),"actual refused local resize acknowledged");
   }
   Need(Read(renderer,frame,moved)==moved_image,"actual invalid resize retains committed local raster");
   resized=Submit(renderer,*preview,camera,frame,RW,RH,error);const auto resized_image=Read(renderer,frame,resized);
   for(const auto& px:resized_image)nonuniform+=!std::equal(px.begin(),px.begin()+3,resized_image.front().begin());
   Need(resized.SameEpoch(first)&&resized.tick==moved.tick&&resized.width==RW&&resized.height==RH&&
        resized.revision>moved.revision,"actual resized local front only after real acknowledgement");
   } // Destroy renderer first, then actual bgfx owner, before CPU teardown.
   preview.reset(); // Scheduler destroys/reaps its existing WorldKernel child.
   Need(!JPH::Factory::sInstance,"actual local Jolt owner released after orderly shutdown");
   // Bounded single final value line for a parent companion supervisor.
   // It becomes a successful offscreen check only together with process exit0.
   std::cout<<"LocalDraftHostReceipt {\"kind\":\"local_draft_preview\",\"mode\":\"headless\",\"local_sha256\":\""
      <<source->CandidateSha256()<<"\",\"actors\":"<<source->ActorCount()<<",\"tick\":"<<resized.tick
      <<",\"frame\":"<<resized.frame<<",\"revision\":"<<resized.revision<<",\"width\":"<<resized.width
      <<",\"height\":"<<resized.height<<",\"nonuniform_rgb\":"<<nonuniform<<",\"moved_rgb\":"<<changes
      <<",\"paused\":true,\"resized\":true,\"quit\":true,\"shutdown_complete\":true,\"requires_external_review\":true,\"reviewed\":false,\"production\":false,\"window\":false}\n";
   return EXIT_SUCCESS;
  }catch(const std::exception& e){
   // Scope unwind already retired renderer/bgfx and local CPU/WorldKernel.
   if(booted)std::cerr<<"LocalDraftHostErrorCleanup jolt_released="<<(!JPH::Factory::sInstance)<<'\n';
   std::cerr<<"Local draft preview refused: "<<e.what()<<'\n';return EXIT_FAILURE;
  }
 }
 static void ObserveWindowKernel(Preview& preview,const NativeLocalDraftPreviewSource& source)
 {
#ifdef __linux__
  const auto pid=preview.KernelPidForHost();
  const auto host_pid=::getpid();
  Need(pid>0&&host_pid>0&&pid!=host_pid,"Actual parent-observed local WorldKernel identity missing.");
  // This private diagnostic grants no review/Play authority. Parent must
  // independently inspect actual child identities before sending ACK.
  std::cout<<"LocalDraftWindowKernelStart {\"host_pid\":"<<host_pid
    <<",\"kernel_pid\":"<<pid<<",\"local_sha256\":\""<<source.CandidateSha256()
    <<"\",\"actors\":"<<source.ActorCount()<<"}"<<std::endl;
  constexpr std::string_view token="OBSERVED\n";
  const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
  for(char expected:token){
   const auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
   Need(remaining>0,"Local window parent observer timed out.");
   pollfd p{STDIN_FILENO,POLLIN,0};
   Need(::poll(&p,1,static_cast<int>(remaining))==1&&(p.revents&POLLIN)&&
        !(p.revents&(POLLHUP|POLLERR|POLLNVAL)),"Local window parent observer missing or closed.");
   char actual{};
   Need(::read(STDIN_FILENO,&actual,1)==1&&actual==expected,"Local window parent observer ACK invalid.");
  }
  // Unlike finite headless observation, ACK must leave the private control
  // pipe open for later STOP/EOF. No pipelining: parent waits for READY before
  // sending STOP. Extra/trailing queued data or EOF rejects this handshake.
  pollfd trailing{STDIN_FILENO,POLLIN,0};
  Need(std::chrono::steady_clock::now()<deadline&&::poll(&trailing,1,0)==0,
       "Local window parent observer ACK trailing data or closed control pipe.");
#else
  (void)preview;(void)source;throw std::runtime_error("Local window parent observer requires Linux.");
#endif
 }
 static int RunWindow(const char* input,std::string_view expected,bool parent_observed)
 {
#ifdef __linux__
  struct WindowLifetime {
   SDL_Window* window{};bool sdl{},graphics{};
   ~WindowLifetime(){if(graphics)bgfx::shutdown();if(window)SDL_DestroyWindow(window);if(sdl)SDL_Quit();}
  };
  // The inherited, private parent-owned stdin FIFO is the only external
  // stop channel. No named endpoint, caller PID, shell command or signal.
  struct StopPipe {
   unsigned length{};
   const char* Poll(){
    constexpr std::string_view token="STOP\n";
    // At most six bytes per poll: exact STOP then EOF, or empty EOF.
    for(unsigned i=0;i<=token.size();++i){
     pollfd p{STDIN_FILENO,POLLIN,0};const auto ready=::poll(&p,1,0);
     Need(ready>=0&&!(p.revents&(POLLERR|POLLNVAL)),"Local window stop pipe failed.");
     if(!ready)return nullptr;
     Need(p.revents&(POLLIN|POLLHUP),"Local window stop pipe unexpected event.");
     char byte{};const auto n=::read(STDIN_FILENO,&byte,1);
     Need(n>=0,"Local window stop pipe read failed.");
     if(n==0){Need(length==0||length==token.size(),"Local window incomplete STOP.");return length?"stop":"eof";}
     Need(length<token.size()&&byte==token[length],"Local window invalid STOP.");++length;
    }
    return nullptr;
   }
  };
  bool booted=false;
  try{
   struct stat control{};
   Need(::fstat(STDIN_FILENO,&control)==0&&S_ISFIFO(control.st_mode),"Local window requires inherited private control pipe.");
   std::string error;const auto source=OpenSource(input,expected,error);
   const auto size_ok=[](int w,int h){return w>0&&h>0&&w<=1280&&h<=800;};
   // Real OS/SDL/native handle preflight before constructing Jolt/WorldKernel.
   // No offscreen fallback and no READY on a missing display.
   bool ready=false;std::uint64_t last_tick{},last_revision{};std::uint32_t last_present{};
   int last_width{},last_height{};const char* reason=nullptr;
   {
   WindowLifetime host;int width=768,height=432;
   host.sdl=SDL_Init(SDL_INIT_VIDEO);Need(host.sdl,"Local window SDL video unavailable; no offscreen fallback.");
   host.window=SDL_CreateWindow("Fate Editor | UNREVIEWED LOCAL DRAFT | Base 1x / no shadows | P pause, N step, RMB orbit, Esc close",
      width,height,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);
   Need(host.window,"Local window SDL window unavailable; no offscreen fallback.");
   SDL_SetWindowMaximumSize(host.window,1280,800);
   NativeWindowHandles handles;
   Need(GetNativeWindowHandles(host.window,handles)&&handles.native_window&&handles.native_display&&
        SDL_GetWindowSizeInPixels(host.window,&width,&height)&&size_ok(width,height),
        "Local window requires supported actual drawable/native X11 backend.");
   bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.platformData.type=handles.handle_type;
   init.swapChain.nwh=handles.native_window;init.swapChain.ndt=handles.native_display;
   init.swapChain.width=width;init.swapChain.height=height;
   init.swapChain.flags=NativeWindowSwapChainFlags(NativeWindowPresentation::LinearScene);
   init.swapChain.formatDepthStencil=NativeWindowDepthFormat(init.type);init.reset=NativeWindowResetFlags;
   host.graphics=bgfx::init(init);Need(host.graphics&&bgfx::getRendererType()==init.type,"Local window actual Vulkan swapchain unavailable.");
   auto frame=bgfx::frame();
   const auto* stats=bgfx::getStats();
   Need(stats&&stats->width&&stats->height&&stats->width==width&&stats->height==height,
        "Local window requires actual initial Vulkan backbuffer equal to SDL drawable; no offscreen fallback.");
   auto preview=Preview::Open(source,error);if(!preview)throw std::runtime_error(error);
   booted=true;constexpr double dt=PhysicsWorld::fixed_step;
   const auto boot=preview->Advance(dt,0,0,false,error);
   if(!boot.ok)throw std::runtime_error(error);
   Need(boot.completed.size()==1&&preview->LastCompleteFrame()&&preview->LastCompleteFrame()->tick==1,"Actual local window boot tick.");
   if(parent_observed)ObserveWindowKernel(*preview,*source);
   auto camera=preview->session_->CreateReviewedCamera();
   {
   SceneRenderer renderer;
   if(!renderer.InitializeOwnedLocalDraftViewport(*preview,frame,error)||!renderer.EnableOwnedLocalDraftWindowPresentation(error))
       throw std::runtime_error(error);
   const auto id=SDL_GetWindowID(host.window);Need(id!=0,"Actual local SDL window identity.");
   StopPipe stop;bool paused=true,focus=(SDL_GetWindowFlags(host.window)&SDL_WINDOW_INPUT_FOCUS)!=0,w=false,a=false,s=false,d=false;
   const auto deadline=std::chrono::steady_clock::now()+std::chrono::minutes(30);
   auto prior=std::chrono::steady_clock::now();
   while(!reason){
    const auto now=std::chrono::steady_clock::now();
    if(now>=deadline){reason="time_limit";break;}
    if((reason=stop.Poll()))break;
    const double elapsed=std::clamp(std::chrono::duration<double>(now-prior).count(),0.,4*dt);prior=now;
    bool step=false;SDL_Event event;
    // Bounded event drain prevents a busy producer starving the control pipe.
    for(unsigned n=0;n<256&&SDL_PollEvent(&event);++n){
     if(event.type==SDL_EVENT_QUIT||(event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED&&event.window.windowID==id)){reason="close";break;}
     if(event.type==SDL_EVENT_WINDOW_FOCUS_LOST&&event.window.windowID==id){focus=false;w=a=s=d=false;}
     if(event.type==SDL_EVENT_WINDOW_FOCUS_GAINED&&event.window.windowID==id)focus=true;
     if((event.type==SDL_EVENT_KEY_DOWN||event.type==SDL_EVENT_KEY_UP)&&event.key.windowID==id){
      const bool down=event.type==SDL_EVENT_KEY_DOWN;
      if(down&&!event.key.repeat&&event.key.key==SDLK_ESCAPE){reason="escape";break;}
      if(!focus)continue;
      switch(event.key.scancode){
       case SDL_SCANCODE_W:w=down;break;case SDL_SCANCODE_A:a=down;break;
       case SDL_SCANCODE_S:s=down;break;case SDL_SCANCODE_D:d=down;break;
       default:break;
      }
      if(down&&!event.key.repeat&&event.key.key==SDLK_P){paused=!paused;step=false;}
      if(down&&!event.key.repeat&&event.key.key==SDLK_N&&paused)step=true;
      if(down&&!event.key.repeat&&event.key.key==SDLK_V)camera.HandleEvent(event);
     }
     if(focus&&event.type==SDL_EVENT_MOUSE_MOTION&&event.motion.windowID==id&&
        std::isfinite(event.motion.xrel)&&std::isfinite(event.motion.yrel))camera.HandleEvent(event);
     if(focus&&event.type==SDL_EVENT_MOUSE_WHEEL&&event.wheel.windowID==id&&std::isfinite(event.wheel.y))camera.HandleEvent(event);
    }
    if(reason)break;
    int dw{},dh{};Need(SDL_GetWindowSizeInPixels(host.window,&dw,&dh),"Local actual drawable query failed.");
    if(dw<=0||dh<=0){SDL_Delay(10);continue;}
    Need(size_ok(dw,dh),"Local actual drawable exceeds supported bounds.");
    if(dw!=width||dh!=height){
     ResizeSwapChain(host.window,handles,width,height,NativeWindowPresentation::LinearScene);
     Need(width==dw&&height==dh,"Local actual drawable resize mismatch.");
    }
    const auto movement=camera.ReviewedHorizontalInput(float(d)-float(a),float(w)-float(s));
    const auto before=preview->LastCompleteFrame()->tick;
    // First renderer frame consumes completed boot tick, not an extra
    // uncontrolled fixed step. Paused step uses the real existing scheduler.
    if(renderer.CommittedOwnedLocalDraftViewport()){
     const auto update=preview->Advance(step?dt:elapsed,movement[0],movement[1],paused&&!step,error);
     if(!update.ok)throw std::runtime_error(error);
     if(paused)Need(step?(update.completed.size()==1&&preview->LastCompleteFrame()->tick==before+1):
         (update.completed.empty()&&preview->LastCompleteFrame()->tick==before),"Actual local pause/single step.");
    }
    std::optional<SceneRenderer::LocalDraftWindowReceipt> shown;
    (void)Submit(renderer,*preview,camera,frame,width,height,error,&shown);
    if(shown){
     const auto& t=*shown->ticket;last_tick=t.Tick();last_revision=t.Revision();last_present=shown->present_frame;
     last_width=t.Width();last_height=t.Height();
     if(!ready){
      ready=true;
      std::cout<<"LocalDraftWindowReady {\"kind\":\"local_draft_preview\",\"mode\":\"window\",\"local_sha256\":\""
       <<source->CandidateSha256()<<"\",\"actors\":"<<source->ActorCount()<<",\"tick\":"<<last_tick
       <<",\"revision\":"<<last_revision<<",\"source_frame\":"<<t.SourceFrame()<<",\"present_frame\":"<<last_present
       <<",\"width\":"<<last_width<<",\"height\":"<<last_height
       <<",\"requires_external_review\":true,\"reviewed\":false,\"production\":false,\"window\":true}"<<std::endl;
     }
    }
   }
   } // renderer and all frame drains retire before CPU and SDL/bgfx.
   preview.reset();
   Need(!JPH::Factory::sInstance,"Actual local window Jolt owner released.");
   } // actual bgfx/SDL window retired before closed receipt.
   Need(reason&&(!ready||last_present>0),"Actual local window termination.");
   std::cout<<"LocalDraftWindowClosed {\"kind\":\"local_draft_preview\",\"mode\":\"window\",\"local_sha256\":\""
    <<source->CandidateSha256()<<"\",\"actors\":"<<source->ActorCount()<<",\"reason\":\""<<reason
    <<"\",\"tick\":"<<last_tick<<",\"revision\":"<<last_revision<<",\"present_frame\":"<<last_present
    <<",\"width\":"<<last_width<<",\"height\":"<<last_height<<",\"shutdown_complete\":true"
    <<",\"requires_external_review\":true,\"reviewed\":false,\"production\":false,\"window\":"<<(ready?"true":"false")<<"}"<<std::endl;
   return EXIT_SUCCESS;
  }catch(const std::exception& ex){
   if(booted)std::cerr<<"LocalDraftWindowErrorCleanup jolt_released="<<(!JPH::Factory::sInstance)<<'\n';
   std::cerr<<"Local draft window refused: "<<ex.what()<<'\n';return EXIT_FAILURE;
  }
#else
  (void)input;(void)expected;(void)parent_observed;std::cerr<<"Local draft window requires Linux Vulkan companion.\n";return EXIT_FAILURE;
#endif
 }
};
int RunLocalDraftPreviewHeadless(const char* path,std::string_view expected_local_sha,bool observe_kernel)
{return NativeLocalDraftPreviewHost::Run(path,expected_local_sha,observe_kernel);}
int RunLocalDraftPreviewWindow(const char* path,std::string_view expected_local_sha,bool parent_observed)
{return NativeLocalDraftPreviewHost::RunWindow(path,expected_local_sha,parent_observed);}
