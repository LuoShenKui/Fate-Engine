// Actual native SDL3/Vulkan backbuffer of the existing reviewed B4 owner.
// The production window API never exposes texture handles. This separate
// harness reads the old offscreen receipt ONLY for an independent pixel oracle.
#include "native_verified_physical_cpu_session.h"
#include "scene_renderer.h"
#include "native_window.h"
#include "npr_stage_compare.h"
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <map>
#include <stdexcept>
#include <vector>
namespace {
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
using Ticket=SceneRenderer::OwnedTrioWindowTicketPtr;
using C=NativeOwnedGradeSelection;
constexpr CameraPlacement camera{{-2.F,11.5F,-1.7F},{-1.5F,1.F,0.F},true};
void Need(bool v,const char* why){if(!v)throw std::runtime_error(why);}
struct Screens final:bgfx::CallbackI
{
    struct Shot{unsigned width{},height{};Image pixels;};
    std::mutex mutex;std::map<std::string,Shot> shots;
    void fatal(const char*,std::uint16_t,bgfx::Fatal::Enum,const char* text)override{
        std::cerr<<"bgfx fatal "<<text<<'\n';std::abort();
    }
    void traceVargs(const char*,std::uint16_t,const char*,va_list)override{}
    void screenShot(const char* label,std::uint32_t w,std::uint32_t h,std::uint32_t pitch,bgfx::TextureFormat::Enum format,
        const void* data,std::uint32_t size,bool flip)override
    {
        Shot result;result.width=w;result.height=h;
        if(data&&w&&h&&w<=1280&&h<=800&&pitch>=w*4&&std::uint64_t(pitch)*h<=size&&
            (format==bgfx::TextureFormat::BGRA8||format==bgfx::TextureFormat::RGBA8)){
            result.pixels.resize(std::size_t(w)*h);
            const auto* src=static_cast<const std::uint8_t*>(data);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                const auto* a=src+std::size_t(flip?h-1-y:y)*pitch+x*4;
                result.pixels[y*w+x]=format==bgfx::TextureFormat::BGRA8?Pixel{a[2],a[1],a[0],a[3]}:Pixel{a[0],a[1],a[2],a[3]};
            }
        }
        std::lock_guard lock(mutex);shots.emplace(label,std::move(result));
    }
    std::optional<Shot> Take(const std::string& label){
        std::lock_guard lock(mutex);auto i=shots.find(label);if(i==shots.end())return {};
        auto result=std::move(i->second);shots.erase(i);return result;
    }
};
struct Harness
{
    SceneRenderer& r;std::uint32_t frame;
    ~Harness(){const auto f=bgfx::frame();(void)r.AcknowledgeOwnedTrioFrame(f,false);}
    void Advance(bool adopt){
        const auto f=bgfx::frame();Need(f==frame+1U&&r.AcknowledgeOwnedTrioFrame(f,adopt),"one real host frame acknowledges renderer");frame=f;
    }
    void WaitSize(int w,int h){
        for(unsigned i=0;i<16;++i){const auto* stats=bgfx::getStats();if(stats&&stats->width==w&&stats->height==h)return;Advance(false);}
        Need(false,"actual Vulkan backbuffer dimensions after host reset/ack");
    }
    Image Candidate(const SceneRenderer::OwnedTrioViewportReceipt& v,bool adopt){
        // Test-only separate view7 consumer. View4 belongs to the actual
        // native window compositor and cannot be reused by this oracle.
        constexpr auto view=fate::npr::probe_copy;
        const auto read=bgfx::createTexture2D(v.width,v.height,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        Need(bgfx::isValid(read)&&bgfx::isValid(v.color),"actual independent candidate texture readback");
        bgfx::blit(view,{.handle=read},{.handle=v.color});
        Advance(adopt);
        Image out(std::size_t(v.width)*v.height);const auto ready=bgfx::read({.handle=read},out.data());
        do{Advance(false);}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
        bgfx::destroy(read);bgfx::resetView(view);return out;
    }
    Screens::Shot Screenshot(Screens& s,const std::string& label){
        for(unsigned i=0;i<16;++i){if(auto shot=s.Take(label))return std::move(*shot);Advance(false);}
        throw std::runtime_error("actual Vulkan native window screenshot unavailable");
    }
};
void CheckWindow(const Image& linear,const Screens::Shot& screenshot,unsigned w,unsigned h,const char* label)
{
    Need(screenshot.width==w&&screenshot.height==h&&linear.size()==std::size_t(w)*h&&screenshot.pixels.size()==linear.size(),
        "actual main swapchain screenshot and independent committed logical image dimensions");
    auto expected=linear;
    Need(fate::npr::EncodeLinearRgba8Srgb({reinterpret_cast<std::uint8_t*>(expected.data()),expected.size()*sizeof(Pixel)}),"independent single sRGB transfer");
    unsigned max_delta=0,varied=0;std::size_t bad=0,alpha255=0;
    for(std::size_t i=0;i<expected.size();++i){
        varied+=expected[i]!=expected.front();alpha255+=screenshot.pixels[i][3]==255;
        for(unsigned c=0;c<3;++c){const unsigned delta=std::abs(int(expected[i][c])-int(screenshot.pixels[i][c]));
            max_delta=std::max(max_delta,delta);bad+=delta>1;}
    }
    std::cout<<"ReviewedWindow actual screen "<<label<<" "<<w<<'x'<<h<<" varied="<<varied<<" max_rgb_error="<<max_delta<<
        " bad_rgb="<<bad<<" opaque_alpha="<<alpha255<<'\n';
    Need(varied>=100&&bad==0,"actual native window exact one RGB display transfer (UNORM rounding only)");
}
void Verify(const Scene& first,Screens& screens,SDL_Window* window,const NativeWindowHandles& handles,int width,int height)
{
    std::string error;Ticket old_ticket;
    {
        auto initial=bgfx::frame();SceneRenderer r;Harness h{r,initial};
        Need(r.InitializeOwnedTrioReviewedInspectionViewport(first,NativeReviewedInspectionBinding::Policy::InteractiveBasicDoorGradeOnly1xNoShadows,initial,error),
            "actual existing interactive reviewed B4 renderer");
        h.WaitSize(width,height);
        Need(r.EnableOwnedTrioReviewedWindowPresentation(error),"actual explicit reviewed 1x window compositor");
        r.SetCamera(camera);
        const auto candidate=[&](C channel,std::string_view mood,int w,int ht){
            Need(r.PublishOwnedTrioReviewedInspectionScene(first,channel,mood,error),"actual same verified scene grade");
            auto out=r.SubmitOwnedTrioViewport(static_cast<std::uint16_t>(w),static_cast<std::uint16_t>(ht),error);
            if(!out)std::cerr<<error<<'\n';
            Need(out&&out->reviewed_inspection&&out->reviewed_inspection->Scene()==first&&!out->technical_grade&&!out->technical_supersample_active,
                "actual reviewed unsigned 1x candidate, no full admission");
            return *out;
        };
        Need(!r.CommittedOwnedTrioWindowTicket()&&!r.SubmitOwnedTrioCommittedWindow({},width,height,error),"initial absent ticket cannot present");
        auto a=candidate(C::Base,{},width,height);
        Need(!r.CommittedOwnedTrioWindowTicket()&&!r.SubmitOwnedTrioCommittedWindow({},width,height,error)&&
            !r.AcknowledgeOwnedTrioFrame(h.frame+2U,true),"actual pending not exposed or forged acknowledgement");
        const auto image_a=h.Candidate(a,true);
        const auto ticket_a=r.CommittedOwnedTrioWindowTicket();
        Need(ticket_a&&ticket_a->Revision()==a.revision&&ticket_a->SourceFrame()==a.frame,"actual adopted ticket provenance");old_ticket=ticket_a;
        // Present A and independently prepare B on this SAME actual frame.
        const auto window_a=r.SubmitOwnedTrioCommittedWindow(ticket_a,width,height,error);
        Need(window_a&&window_a->revision==a.revision&&window_a->present_frame==h.frame+1U&&
            !r.SubmitOwnedTrioCommittedWindow(ticket_a,width,height,error),"exact old committed window and duplicate refusal");
        auto b=candidate(C::Paired,"sunset-backlight",width,height);
        Need(r.CommittedOwnedTrioWindowTicket()==ticket_a,"pending B not exposed to actual main backbuffer");
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE,"actual-A");
        auto image_b=h.Candidate(b,true);
        const auto ticket_b=r.CommittedOwnedTrioWindowTicket();
        Need(ticket_b&&ticket_b!=ticket_a&&ticket_b->Revision()==b.revision&&r.LastAcknowledgedOwnedTrioWindow()->revision==a.revision&&
            r.LastAcknowledgedOwnedTrioWindow()->present_frame==window_a->present_frame&&image_b!=image_a,"actual one-frame-lag A display and B commit");
        CheckWindow(image_a,h.Screenshot(screens,"actual-A"),width,height,"A while B candidate");
        Need(!r.SubmitOwnedTrioCommittedWindow(ticket_a,width,height,error)&&!r.SubmitOwnedTrioCommittedWindow(ticket_b,width-1,height,error),
            "actual stale and wrong logical dimensions refuse");
        const auto window_b=r.SubmitOwnedTrioCommittedWindow(ticket_b,width,height,error);
        Need(window_b&&r.PublishOwnedTrioReviewedInspectionScene(first,C::Base,{},error)&&!r.SubmitOwnedTrioViewport(0,0,error)&&
            r.CommittedOwnedTrioWindowTicket()==ticket_b,"actual B displayed even when next valid prepared candidate fails");
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE,"actual-B-failed");h.Advance(false);
        Need(r.LastAcknowledgedOwnedTrioWindow()->revision==b.revision&&r.CommittedOwnedTrioWindowTicket()==ticket_b,"actual failed candidate doesn't roll back old window");
        CheckWindow(image_b,h.Screenshot(screens,"actual-B-failed"),width,height,"B despite failed next producer");
        // Resize after the preceding actual host frame/ack. A mismatched
        // old logical front is retained but is not claimed as displayed by
        // the newly allocated OS swapchain.
        Need(SDL_SetWindowSize(window,640,360),"actual SDL window resize");
        for(unsigned i=0;i<50;++i){SDL_PumpEvents();int w{},ht{};SDL_GetWindowSizeInPixels(window,&w,&ht);
            if(w==640&&ht==360)break;SDL_Delay(10);}
        ResizeSwapChain(window,handles,width,height,NativeWindowPresentation::LinearScene);
        Need(width==640&&height==360,"actual SDL drawable resized");h.Advance(false);h.WaitSize(width,height);
        Need(r.CommittedOwnedTrioWindowTicket()==ticket_b&&!r.SubmitOwnedTrioCommittedWindow(ticket_b,width,height,error),
            "resize retains prior logical ticket but refuses mismatch instead of scaling or claiming display");
        auto c=candidate(C::Base,{},width,height);
        const auto image_c=h.Candidate(c,true);const auto ticket_c=r.CommittedOwnedTrioWindowTicket();
        Need(ticket_c&&ticket_c->Width()==width&&ticket_c->Height()==height&&ticket_c->Revision()==c.revision,
            "actual resized candidate adopted prior to any new window presentation");
        const auto window_c=r.SubmitOwnedTrioCommittedWindow(ticket_c,width,height,error);
        Need(bool(window_c),"actual resized committed front now presentable");
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE,"actual-resized");h.Advance(false);
        Need(r.LastAcknowledgedOwnedTrioWindow()->revision==c.revision&&r.LastAcknowledgedOwnedTrioWindow()->width==width,
            "actual resized native window ack");
        CheckWindow(image_c,h.Screenshot(screens,"actual-resized"),width,height,"resized C");
        old_ticket=ticket_c; // same dimensions as the next independent renderer
    }
    // Old ticket remains a valid C++ value, not authority for another owner.
    const auto initial=bgfx::frame();SceneRenderer foreign;Harness h{foreign,initial};
    Need(foreign.InitializeOwnedTrioReviewedInspectionViewport(first,NativeReviewedInspectionBinding::Policy::InteractiveBasicDoorGradeOnly1xNoShadows,initial,error)&&
        foreign.EnableOwnedTrioReviewedWindowPresentation(error),"fresh reviewed renderer same source");
    foreign.SetCamera(camera);
    Need(foreign.PublishOwnedTrioReviewedInspectionScene(first,C::Base,{},error),"fresh renderer candidate");
    const auto out=foreign.SubmitOwnedTrioViewport(width,height,error);Need(bool(out),"fresh renderer actual viewport");
    (void)h.Candidate(*out,true);
    Need(foreign.CommittedOwnedTrioWindowTicket()&&foreign.CommittedOwnedTrioWindowTicket()!=old_ticket&&
        old_ticket->Width()==width&&old_ticket->Height()==height&&
        !foreign.SubmitOwnedTrioCommittedWindow(old_ticket,width,height,error),"foreign retained same-size ticket deliberately refused");
    std::cout<<"Actual SDL/Vulkan committed reviewed 1x presentation only; no full signed admission\n";
}
}
int main(int argc,char** argv)
{
    if(argc!=4||std::string_view(argv[3])!="--interactive-door")return 1;
    std::string error;auto owner=OpenReviewedPhysicalSceneV2(argv[1],argv[2],error);
    if(!owner){std::cerr<<error<<'\n';return 2;}
    auto session=NativeVerifiedPhysicalCpuSession::OpenInteractiveBasicDoor(owner,error);
    if(!session){std::cerr<<error<<'\n';return 2;}
    const auto tick=session->Advance(PhysicsWorld::fixed_step,0,0,false,error);
    if(!tick.ok||tick.completed.size()!=1||!session->BasicDoorCollidersMatch()){std::cerr<<error<<'\n';return 2;}
    const auto first=session->LastCompleteScene();session.reset();
    SDL_SetMainReady();
    if(!SDL_Init(SDL_INIT_VIDEO)){std::cerr<<SDL_GetError()<<'\n';return 3;}
    SDL_Window* window=SDL_CreateWindow("Fate reviewed window technical test",768,432,SDL_WINDOW_RESIZABLE);
    if(!window){std::cerr<<SDL_GetError()<<'\n';SDL_Quit();return 3;}
    NativeWindowHandles handles;int width{},height{};
    if(!GetNativeWindowHandles(window,handles)||!SDL_GetWindowSizeInPixels(window,&width,&height)||width!=768||height!=432){
        SDL_DestroyWindow(window);SDL_Quit();return 3;}
    Screens screens;bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.callback=&screens;
    init.platformData.type=handles.handle_type;init.swapChain.nwh=handles.native_window;init.swapChain.ndt=handles.native_display;
    init.swapChain.width=width;init.swapChain.height=height;init.swapChain.flags=NativeWindowSwapChainFlags(NativeWindowPresentation::LinearScene);
    init.swapChain.formatDepthStencil=NativeWindowDepthFormat(init.type);init.reset=NativeWindowResetFlags;
    if(!bgfx::init(init)){SDL_DestroyWindow(window);SDL_Quit();return 3;}
    bool ok=false;try{Need(bgfx::getRendererType()==init.type,"actual Vulkan native window");Verify(first,screens,window,handles,width,height);ok=true;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::shutdown();SDL_DestroyWindow(window);SDL_Quit();return ok?0:4;
}
