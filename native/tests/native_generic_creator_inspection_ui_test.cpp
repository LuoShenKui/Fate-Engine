#include "editor_workspace.h"
#include "editor_generic_creator_inspection.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "native_project_files.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <tuple>
#include <bit>
#include <iomanip>
#include <limits>
#include <stdexcept>

namespace {
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
using Pixels=std::vector<std::uint32_t>;
struct AcceptedCapture
{
    int key{};
    float seconds{};
    unsigned width{},height{},covered{},matched{},foreground{};
    bool origin_bottom_left{};
    std::array<float,3> eye{},target{};
    std::array<float,4> panel_rect{};
    std::vector<CharacterMatrix> actual_pose;
    Pixels stage,composite;
};
// Test-only destination is a fresh isolated staging directory owned by this
// invocation. Never emit pixels before Test completes all its SDL gates.
void WriteAcceptedCapture(const std::filesystem::path& output,const std::vector<AcceptedCapture>& frames)
{
    Need(std::endian::native==std::endian::little,"capture requires little-endian RGBA8 readback");
    Need(frames.size()==2&&frames[0].key==-1&&frames[1].key==0,"exact approved capture inventory");
    Need(output.is_absolute()&&std::filesystem::canonical(output.parent_path())==output.parent_path()&&
         output.filename()!="."&&output.filename()!=".."&&std::filesystem::create_directory(output),
         "capture needs a fresh absolute staging directory");
    const auto bytes=[](const auto& file,const void* data,std::size_t size){
        std::ofstream out(file,std::ios::binary|std::ios::out);
        out.write(static_cast<const char*>(data),static_cast<std::streamsize>(size));out.close();
        Need(bool(out),"capture raw write failed");
    };
    std::ofstream info(output/"frames.tsv");
    info<<std::setprecision(std::numeric_limits<float>::max_digits10);
    for(unsigned i=0;i<frames.size();++i){
        const auto& f=frames[i];const std::string name=i==0?"bind-front":"key1-oblique";
        Need(f.stage.size()==std::size_t(f.width)*f.height&&f.composite.size()==1440U*900U&&f.actual_pose.size()==20,
             "capture actual stage/composite/pose size mismatch");
        bytes(output/(name+"-stage.rgba"),f.stage.data(),f.stage.size()*4);
        bytes(output/(name+"-gui.rgba"),f.composite.data(),f.composite.size()*4);
        bytes(output/(name+"-pose.f32le"),f.actual_pose.data(),f.actual_pose.size()*sizeof(CharacterMatrix));
        info<<name<<'\t'<<f.key<<'\t'<<f.seconds<<'\t'<<f.width<<'\t'<<f.height
            <<'\t'<<f.origin_bottom_left<<'\t'<<f.covered<<'\t'<<f.matched<<'\t'<<f.foreground;
        for(float x:f.eye)info<<'\t'<<x;
        for(float x:f.target)info<<'\t'<<x;
        for(float x:f.panel_rect)info<<'\t'<<x;
        info<<'\n';
    }
    info.close();Need(bool(info),"capture metadata write failed");
}
bool Test(const char* ordinary,const char* reviewed,const char* sha,const char* relocated,const char* foreign,const char* foreign_sha,std::vector<AcceptedCapture>* capture)
{
    std::string error;auto edit=NativeEditSession::Open(ordinary,error);Need(bool(edit),error);
    auto reference=OpenReviewedGenericCreatorV2(reviewed,sha,error);Need(bool(reference),error);
    const auto original=ReadNativeSourceFile(ordinary);const auto revision=edit->GeometryRevision();
    const auto descriptor_time=std::filesystem::last_write_time(std::filesystem::u8path(ordinary));
    const auto recipe_path=std::filesystem::u8path(ordinary).parent_path()/"navigation.recipe.json";
    const auto recipe_time=std::filesystem::last_write_time(recipe_path);const auto recipe_bytes=ReadNativeSourceFile(recipe_path);
    const auto selected_step=edit->SelectedStep();
    const auto recipe=edit->Project().recipe_sha256;const auto scene=edit->Project().scene_runtime_sha256;
    ImGui::CreateContext();
    struct Cleanup {~Cleanup(){ImGui::DestroyContext();}} cleanup;
    auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1440,900};
    EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
    Need(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1440,900),"actual Vulkan workspace initialize");
    std::string logged;bool panel_present=false;ImVec2 panel_center{},panel_lo{},panel_hi{};
    const auto draw=[&](bool log=false){
        ImGui::NewFrame();if(log)ImGui::LogToBuffer(0);workspace.Draw();
        if(log){logged=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}
        ImGui::Render();panel_present=false;
        const auto* state=workspace.GenericCreatorInspection();
        if(state&&state->Submitted()){
            const auto id=EditorImguiRenderer::TextureId(state->Target().Color(),true);
            unsigned scene_images=0;
            for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& cmd:list->CmdBuffer)if(cmd.ElemCount){
                // Same linear scene texture tag used by the ordinary
                // workspace; no second scene texture producer is visible.
                if((cmd.GetTexID()&(ImTextureID{1}<<16))!=0)++scene_images;
                if(cmd.GetTexID()!=id)continue;
                float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(unsigned k=0;k<cmd.ElemCount;++k){const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                    x0=std::min(x0,v.pos.x);y0=std::min(y0,v.pos.y);x1=std::max(x1,v.pos.x);y1=std::max(y1,v.pos.y);}
                panel_present=x1>x0&&y1>y0;panel_center={(x0+x1)/2,(y0+y1)/2};panel_lo={x0,y0};panel_hi={x1,y1};
                const bool flip=bgfx::getCaps()->originBottomLeft;
                for(unsigned k=0;k<cmd.ElemCount;++k){const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                    Need(std::abs(v.uv.x-(v.pos.x==x0?0.F:1.F))<1e-5F&&
                         std::abs(v.uv.y-(v.pos.y==y0?(flip?1.F:0.F):(flip?0.F:1.F)))<1e-5F,
                         "actual ImGui image UV orientation mismatch");}

            }
            Need(scene_images==1&&panel_present,"exactly one active generic inspection scene texture");
        }
        bgfx::setViewFrameBuffer(4,composite.Framebuffer());
        const bool result=gui.Submit(*ImGui::GetDrawData(),4,1440,900);bgfx::frame();return result;
    };
    const auto mouse=[&](SDL_EventType t,ImVec2 p,Uint8 button=SDL_BUTTON_LEFT){
        SDL_Event e{};e.type=t;
        if(t==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
        else {e.button.windowID=1;e.button.button=button;e.button.x=p.x;e.button.y=p.y;}
        return QueueEditorInput(e,1)&&draw();
    };
    const auto click=[&](ImVec2 p){return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();};
    const auto click_item=[&](ImGuiWindow* window,const char* label,bool menu_bar=false){
        if(!window||!window->Active)return false;
        const auto old=io.MousePos;
        const auto id=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,window->ID)):window->GetID(label);
        ImGui::DebugLocateItem(id);
        if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Cannot locate "<<label<<'\n';return false;}
        float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
        const auto p=window->Pos,q=ImVec2{p.x+window->Size.x,p.y+window->Size.y};
        for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer){
            if((v.col&0xffffffU)!=0xff00U||v.pos.x<p.x-4||v.pos.y<p.y-4||v.pos.x>q.x+4||v.pos.y>q.y+4||
                (std::abs(v.pos.x-old.x)<4&&std::abs(v.pos.y-old.y)<4))continue;
            x0=std::min(x0,v.pos.x);y0=std::min(y0,v.pos.y);x1=std::max(x1,v.pos.x);y1=std::max(y1,v.pos.y);
        }
        return x1>x0&&y1>y0&&click({(x0+x1)*.5F,(y0+y1)*.5F});
    };
    const auto modal=[](){return ImGui::FindWindowByName("Reviewed Generic Rig");};
    const auto top=[](){return ImGui::FindWindowByName("Fate Creator - Reviewed Generic Rig");};
    const auto stage=[]()->ImGuiWindow*{
        for(auto* w:ImGui::GetCurrentContext()->Windows)if(w->Active&&std::string_view(w->Name).find("Generic inspection stage")!=std::string_view::npos)return w;return nullptr;
    };
    const auto enter=[&](const char* label,const char* text){
        if(!click_item(modal(),label))return false;
        SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=text;
        return QueueEditorInput(e,1)&&draw()&&draw();
    };
    const auto request=[&](const char* source,const char* digest){
        if(!click_item(ImGui::FindWindowByName("##MainMenuBar"),"View",true))return false;
        const auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
        return !stack.empty()&&click_item(stack.back().Window,"Inspect Reviewed Generic Rig...")&&draw()&&modal()&&
            enter("##ReviewedGenericPath",source)&&enter("##ReviewedGenericSHA",digest)&&click_item(modal(),"Verify and inspect");
    };
    const auto unchanged=[&]{
        return ReadNativeSourceFile(ordinary)==original&&ReadNativeSourceFile(recipe_path)==recipe_bytes&&
            std::filesystem::last_write_time(std::filesystem::u8path(ordinary))==descriptor_time&&
            std::filesystem::last_write_time(recipe_path)==recipe_time&&edit->GeometryRevision()==revision&&edit->SelectedStep()==selected_step&&
            edit->Project().recipe_sha256==recipe&&edit->Project().scene_runtime_sha256==scene&&!edit->IsDirty()&&!workspace.PlayRequested();
    };
    const auto state=[&]()->const EditorGenericCreatorInspection&{
        auto* s=workspace.GenericCreatorInspection();Need(s&&s->Active()&&s->Submitted()&&panel_present,"actual reviewed stage texture present in ImGui");
        Need(s->Owner()->Source().project_sha256==sha&&s->Owner()->Source().dependency_sha256.size()==10,"exact retained owner");
        Need(!workspace.CanPlay()&&unchanged(),"ordinary mutation or play while inspecting");
        return *s;
    };
    const auto selected=[&](int k){
        const auto& s=state();const auto& f=k<0?reference->Bind():reference->Keys()[static_cast<std::size_t>(k)];
        const auto actual=s.Renderer()->SnapshotCharacterPublishedPose();
        Need(s.SelectedKey()==k&&actual&&*actual==f.pose,"actual rendered published pose differs from independently reopened typed witness");
        const auto w=s.Target().Width(),h=s.Target().Height();
        for(const auto& r:f.skin)for(const auto& p:r.positions){
            const auto uv=s.Renderer()->ProjectViewport(w,h,p);
            Need(uv&&(*uv)[0]>0&&(*uv)[0]<1&&(*uv)[1]>0&&(*uv)[1]<1,"actual matrix fit clipped a skin vertex");
        }
    };
    const auto read=[&](bool verify_composite=false,bool retain=false){
        const auto& s=state();const auto w=s.Target().Width(),h=s.Target().Height();
        auto tex=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
        Need(bgfx::isValid(tex),"actual stage readback allocation");
        bgfx::blit(5,{.handle=tex},{.handle=s.Target().Color()});bgfx::frame();
        Pixels out(std::size_t(w)*h);const auto ready=bgfx::read({.handle=tex},out.data());
        if(ready!=UINT32_MAX){unsigned n=0;while(bgfx::frame()<ready&&++n<32){}Need(n<32,"bounded readback completion");}
        bgfx::destroy(tex);Need(ready!=UINT32_MAX,"actual stage readback");
        const auto clear=out.front();unsigned count=0;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(out[std::size_t(y)*w+x]!=clear){
            ++count;Need(x>0&&x+1<w&&y>0&&y+1<h,"fit stage foreground clipped border");
        }
        Need(count>100,"actual rendered stage non-background silhouette");
        if(verify_composite){
            // Verify actual rendered stage texels are visible inside the real
            // GUI composite, not only a matching texture handle. Initial
            // panel dimensions match the 1440x900 native test target.
            Need(io.DisplaySize.x==1440&&io.DisplaySize.y==900,"matched composite fixture dimensions");
            auto panel=bgfx::createTexture2D(1440,900,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
            Need(bgfx::isValid(panel),"composite readback allocation");
            bgfx::blit(5,{.handle=panel},{.handle=composite.Color()});bgfx::frame();
            Pixels composed(1440*900);const auto done=bgfx::read({.handle=panel},composed.data());
            if(done!=UINT32_MAX){unsigned n=0;while(bgfx::frame()<done&&++n<32){}Need(n<32,"bounded composite readback completion");}
            bgfx::destroy(panel);Need(done!=UINT32_MAX,"actual GUI composite readback");
            const auto encode=[](unsigned byte){const float v=byte/255.F;return int(std::lround(255.F*(v<=.0031308F?12.92F*v:1.055F*std::pow(v,1.F/2.4F)-.055F)));};
            unsigned covered=0,matched=0;
            // Sample only homogeneous interior texels to avoid integer
            // pixel-center rounding at triangle/texture edges.
            for(int y=int(std::ceil(panel_lo.y))+2;y<int(panel_hi.y)-2;++y)
                for(int x=int(std::ceil(panel_lo.x))+2;x<int(panel_hi.x)-2;++x){
                    const float u=(x+.5F-panel_lo.x)/(panel_hi.x-panel_lo.x),v=(y+.5F-panel_lo.y)/(panel_hi.y-panel_lo.y);
                    const int sx=int(u*w),sy=int((bgfx::getCaps()->originBottomLeft?1.F-v:v)*h);
                    if(sx<1||sy<1||sx+1>=w||sy+1>=h||x<0||x>=1440||y<0||y>=900)continue;
                    const auto base=out[std::size_t(sy)*w+sx];if(base==clear||((base>>24)&255U)!=255U)continue;
                    bool homogeneous=true;for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i)
                        homogeneous&=out[std::size_t(sy+j)*w+sx+i]==base;
                    if(!homogeneous)continue;
                    ++covered;const auto actual=composed[std::size_t(y)*1440+x];bool same=true;
                    for(unsigned c=0;c<3;++c)same&=std::abs(int((actual>>(8*c))&255U)-encode((base>>(8*c))&255U))<=2;
                    matched+=same;
                }
            Need(covered>50&&matched*100U>=covered*95U,"actual GUI composite differs from stage transfer/orientation");
            if(retain&&capture){
                const auto& camera=s.Renderer()->CurrentCamera();const auto key=s.SelectedKey();
                const auto pose=s.Renderer()->SnapshotCharacterPublishedPose();Need(pose.has_value(),"capture actual pose not published");
                AcceptedCapture f;f.key=key;f.seconds=key<0?0.F:s.Owner()->Keys()[static_cast<std::size_t>(key)].seconds;
                f.width=w;f.height=h;f.covered=covered;f.matched=matched;f.foreground=count;
                f.origin_bottom_left=bgfx::getCaps()->originBottomLeft;f.eye=camera.eye;f.target=camera.target;
                f.panel_rect={panel_lo.x,panel_lo.y,panel_hi.x,panel_hi.y};f.actual_pose=*pose;
                f.stage=out;f.composite=std::move(composed);capture->push_back(std::move(f));
            }
        }
        return out;
    };
    const auto diff=[](const Pixels& a,const Pixels& b){Need(a.size()==b.size(),"matched viewport dimensions");
        std::size_t n=0;for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;};
    Need(draw()&&draw()&&draw()&&unchanged(),"initial ordinary workspace");
    const auto camera=workspace.ObservationCamera();
    const bool was_playable=workspace.CanPlay();
    Need(request(reviewed,std::string(64,'0').c_str())&&draw(true),"actual wrong reviewed digest interaction");
    Need(logged.find("Inspection refused")!=std::string::npos&&!workspace.GenericCreatorInspection()->Active()&&unchanged(),"wrong digest opened inspection");
    Need(click_item(modal(),"Cancel")&&draw(),"cancel refusal");
    Need(request(foreign,foreign_sha)&&draw(true),"actual rehashed foreign semantic plan interaction");
    Need(logged.find("unknown stable ID")!=std::string::npos&&!workspace.GenericCreatorInspection()->Active()&&unchanged(),"reviewed foreign plan unexpectedly admitted");
    Need(click_item(modal(),"Cancel")&&draw(),"cancel semantic refusal");
    Need(request(reviewed,sha)&&draw()&&draw(true),"actual reviewed inspection action");
    Need(logged.find("Deform bones: 18 | Semantic groups: 7")!=std::string::npos&&logged.find("TailAccent")!=std::string::npos&&
        logged.find("wing-a | wing | root WingA")!=std::string::npos&&logged.find("No production admission")!=std::string::npos,"actual semantic hierarchy/read-only text");
    selected(-1);auto bind=read(true,capture!=nullptr);
    // Real SDL shortcuts used by the ordinary editor. The private
    // inspection Draw must never process them. Play is a menu/button,
    // not a keyboard shortcut in this baseline; assert no ordinary Run
    // menu/scene producer and blocked CanPlay/PlayRequested instead.
    const auto key=[&](SDL_Scancode scan,SDL_Keycode keycode,SDL_Keymod mod){
        SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.scancode=scan;e.key.key=keycode;e.key.mod=mod;
        if(!QueueEditorInput(e,1)||!draw())return false;
        e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;return QueueEditorInput(e,1)&&draw();
    };
    const std::array<std::tuple<SDL_Scancode,SDL_Keycode,SDL_Keymod>,6> shortcuts{{
        {SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL},{SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL},
        {SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL},{SDL_SCANCODE_F8,SDLK_F8,SDL_KMOD_NONE},
        {SDL_SCANCODE_DELETE,SDLK_DELETE,SDL_KMOD_CTRL},
        {SDL_SCANCODE_N,SDLK_N,static_cast<SDL_Keymod>(SDL_KMOD_CTRL|SDL_KMOD_SHIFT)}}};
    for(const auto& [scan,code,mod]:shortcuts){
        Need(key(scan,code,mod)&&unchanged(),"active inspection leaked ordinary SDL shortcut");
        selected(-1);
    }
    const auto* ordinary_menu=ImGui::FindWindowByName("##MainMenuBar");
    Need((!ordinary_menu||!ordinary_menu->Active)&&!workspace.CanPlay()&&!workspace.PlayRequested(),"ordinary play controls present while inspecting");

    Need(click_item(stage(),"Key 3")&&draw(),"actual authored midpoint-key click");selected(2);auto mid=read();Need(diff(bind,mid)>20,"actual authored motion did not change stage pixels");
    Need(click_item(stage(),"Key 5")&&draw(),"actual loop key click");selected(4);auto end=read();
    Need(click_item(stage(),"Key 1")&&draw(),"actual first key click");selected(0);Need(diff(end,read())==0,"exact authored loop return in matched render");
    Need(click_item(stage(),"45 degrees")&&draw(),"actual 45 degree view");auto oblique=read(true,capture!=nullptr);Need(diff(end,oblique)>20,"actual camera view unchanged");
    Need(click_item(stage(),"+X")&&draw(),"actual side view");Need(diff(oblique,read())>20,"actual side view unchanged");
    Need(click_item(stage(),"-Z")&&draw(),"actual rear view");selected(0);(void)read();
    const auto eye=state().Renderer()->CurrentCamera().eye;
    auto p=panel_center;Need(mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p,SDL_BUTTON_RIGHT)&&
        mouse(SDL_EVENT_MOUSE_MOTION,{p.x+25,p.y+12})&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,{p.x+25,p.y+12},SDL_BUTTON_RIGHT)&&draw(),"actual right-drag orbit");
    Need(state().Renderer()->CurrentCamera().eye!=eye,"right drag did not change actual camera");
    const auto eye2=state().Renderer()->CurrentCamera().eye;
    SDL_Event wheel{};wheel.type=SDL_EVENT_MOUSE_WHEEL;wheel.wheel.windowID=1;wheel.wheel.y=-1;
    Need(QueueEditorInput(wheel,1)&&draw()&&draw()&&state().Renderer()->CurrentCamera().eye!=eye2,"actual wheel zoom");
    Need(click_item(stage(),"Fit all poses")&&draw(),"actual fit button");selected(0);
    // One actual resized panel, with full native matrix guard on all poses.
    io.DisplaySize={1000,740};Need(draw()&&draw(),"resized viewport");selected(0);(void)read();
    io.DisplaySize={1440,900};Need(draw()&&draw(),"restore panel size");
    // Exact retained source remains immutable even when the disposable
    // fixture bytes change. A new open, not the retained preview, must fail.
    const auto wrapper=std::filesystem::u8path(reviewed).parent_path()/"semantics/rig-semantics.json";
    const auto raw=ReadNativeSourceFile(wrapper);
    struct Restore {std::filesystem::path p;std::string bytes;~Restore(){std::ofstream f(p,std::ios::binary|std::ios::trunc);f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));}} restore{wrapper,raw};
    {std::ofstream f(wrapper,std::ios::binary|std::ios::app);f.put(' ');Need(bool(f),"disposable stale fixture write");}
    Need(draw(),"retained preview redraw after source change");selected(0);
    Need(click_item(top(),"Close inspection")&&draw()&&draw()&&unchanged(),"return to unchanged ordinary editor");
    Need(request(reviewed,sha)&&draw(true)&&logged.find("Inspection refused")!=std::string::npos&&
        !workspace.GenericCreatorInspection()->Active(),"stale changed dependency accepted through UI");
    Need(click_item(modal(),"Cancel")&&draw(),"close stale source refusal");
    {std::ofstream f(wrapper,std::ios::binary|std::ios::trunc);f.write(raw.data(),static_cast<std::streamsize>(raw.size()));Need(bool(f),"restore disposable fixture");}
    Need(workspace.CanPlay()==was_playable&&workspace.ObservationCamera().eye==camera.eye&&workspace.ObservationCamera().target==camera.target,
        "ordinary workspace camera or play state changed");
    Need(request(relocated,sha)&&draw()&&draw(),"exact relocated reviewed owner reopened through UI");selected(-1);
    Need(click_item(top(),"Close inspection")&&draw()&&unchanged(),"close relocated inspection");
    bgfx::resetView(4);
    std::cout<<"Actual SDL/Vulkan generic Creator: explicit digest refusal, 18 bones/7 branches, exact Bind and reviewed key poses, actual silhouette/motion and orbit pixels, resized matrix fit, relocated reopen, unchanged ordinary Project. No production admission.\n";
    return true;
}
}
int main(int argc,char** argv)
{
    if(argc!=7&&argc!=8)return 1;
    std::vector<AcceptedCapture> capture;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&Test(argv[1],argv[2],argv[3],argv[4],argv[5],argv[6],argc==8?&capture:nullptr);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();
    if(ok&&argc==8){
        try{
            const auto output=std::filesystem::u8path(argv[7]);
            const auto review=std::filesystem::canonical(std::filesystem::u8path(argv[2]));
            Need(output.parent_path()==review.parent_path().parent_path()&&output.filename()=="accepted-capture",
                "capture staging must be the fixture's fresh sibling");
            WriteAcceptedCapture(output,capture);
        }
        catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 4;}
    }
    return ok?0:3;
}
