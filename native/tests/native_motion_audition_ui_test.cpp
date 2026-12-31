#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <picosha2.h>
#include <SDL3/SDL_mouse.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

namespace {
namespace fs=std::filesystem;
std::string Hash(std::string_view b){return picosha2::hash256_hex_string(b.begin(),b.end());}
void Need(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
std::map<std::string,std::string> Closure(const fs::path& root)
{
    std::map<std::string,std::string> result;
    std::uintmax_t total=0;
    for(const auto& entry:fs::recursive_directory_iterator(root))
    {
        Need(!entry.is_symlink(),"actual test source closure has symlink");
        if(!entry.is_regular_file())continue;
        total+=entry.file_size();Need(total<=96U*1024U*1024U&&result.size()<128,"bounded private fixture closure");
        result.emplace(entry.path().lexically_relative(root).string(),Hash(ReadNativeSourceFile(entry.path())));
    }
    return result;
}
bool Verify(const char* project_path,const char* candidate_path,const char* static_asset,bool held_mode)
{
    const auto root=fs::canonical(project_path).parent_path();
    const auto files=Closure(root);const auto selected=fs::canonical(candidate_path);
    const auto candidate_bytes=ReadNativeSourceFile(selected);
    const auto original=ReadNativeSourceFile(project_path);
    std::string error;auto edit=NativeEditSession::Open(project_path,error);
    Need(edit&&edit->Project().character&&(edit->Project().character_locomotion||edit->Project().character_motion),"actual signed original motion Project");
    if(held_mode)Need(edit->Project().character_pose_hz==12&&!edit->Project().character_spring_roots.empty(),
        "actual signed 12Hz spring compatibility fixture");
    else Need(static_asset&&edit->Project().character_locomotion,"actual original Move/static placement fixture");
    ImGui::CreateContext();
    struct ContextCleanup { ~ContextCleanup(){ImGui::DestroyContext();} } context_cleanup;
    const bool result=[&]{
        auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1280,840};
        EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
        Need(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1280,840),"actual editor initialize");
        struct Panel {float left{},top{},right{},bottom{};bgfx::TextureHandle texture=BGFX_INVALID_HANDLE;};
        Panel panel;
        const auto draw=[&](std::vector<std::uint32_t>* pixels=nullptr)
        {
            ImGui::NewFrame();workspace.Draw();ImGui::Render();panel={};
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            if(!gui.Submit(*ImGui::GetDrawData(),4,1280,840))return false;
            for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& cmd:list->CmdBuffer)
            {
                const auto id=cmd.GetTexID();const auto payload=id&0xffff;
                if(!payload)continue;
                const bgfx::TextureHandle texture{static_cast<std::uint16_t>(payload-1)};
                if(EditorImguiRenderer::TextureId(texture,true)!=id||!cmd.ElemCount)continue;
                float left=INFINITY,top=INFINITY,right=-INFINITY,bottom=-INFINITY;
                for(unsigned k=0;k<cmd.ElemCount;++k)
                {
                    const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                    left=std::min(left,v.pos.x);top=std::min(top,v.pos.y);right=std::max(right,v.pos.x);bottom=std::max(bottom,v.pos.y);
                }
                panel={left,top,right,bottom,texture};
            }
            if(!pixels){bgfx::frame();return true;}
            if(!bgfx::isValid(panel.texture))return false;
            const auto w=std::uint16_t(panel.right-panel.left),h=std::uint16_t(panel.bottom-panel.top);
            if(!w||!h)return false;
            auto target=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
            if(!bgfx::isValid(target))return false;
            bgfx::blit(5,{.handle=target},{.handle=panel.texture});bgfx::frame();
            pixels->resize(std::size_t(w)*h);const auto ready=bgfx::read({.handle=target},pixels->data());
            if(ready!=UINT32_MAX)while(bgfx::frame()<ready){}
            bgfx::destroy(target);return ready!=UINT32_MAX;
        };
        const auto mouse=[&](SDL_EventType type,ImVec2 p)
        {
            SDL_Event e{};e.type=type;
            if(type==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
            else{e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
            return QueueEditorInput(e,1)&&draw();
        };
        const auto click=[&](ImVec2 p){return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&
            mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();};
        const auto locate_window=[&](const char* name,const char* label,bool nested,float xfactor=.5F)
        {
            auto* window=ImGui::FindWindowByName(name);
            if(!window||!window->Active)return false;
            const auto seed=nested?ImHashStr("Motion audition A/B (unsigned)",0,window->ID):window->ID;
            const auto id=ImHashStr(label,0,seed);
            const auto old_mouse=io.MousePos;
            ImGui::DebugLocateItem(id);
            if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0)
            {std::cerr<<"Could not locate actual audition UI item "<<label<<'\n';return false;}
            float left=INFINITY,top=INFINITY,right=-INFINITY,bottom=-INFINITY;
            const auto p=window->Pos,q=ImVec2(p.x+window->Size.x,p.y+window->Size.y);
            for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer)
            {
                if((v.col&0x00ffffffU)!=0x0000ff00U||v.pos.x<p.x-4||v.pos.x>q.x+4||v.pos.y<p.y-4||v.pos.y>q.y+4||
                    (std::abs(v.pos.x-old_mouse.x)<4&&std::abs(v.pos.y-old_mouse.y)<4))continue;
                left=std::min(left,v.pos.x);right=std::max(right,v.pos.x);top=std::min(top,v.pos.y);bottom=std::max(bottom,v.pos.y);
            }
            if(!(right>left&&bottom>top))return false;
            const ImVec2 target{left+(right-left)*xfactor,(top+bottom)*.5F};
            std::cerr<<"LOCATE "<<label<<" rect="<<left<<","<<top<<","<<right<<","<<bottom<<" click="<<target.x<<","<<target.y<<" clip="<<window->ClipRect.Min.x<<","<<window->ClipRect.Min.y<<","<<window->ClipRect.Max.x<<","<<window->ClipRect.Max.y<<"\n";
            return click(target);
        };
        const auto locate=[&](const char* label,bool nested,float xfactor=.5F)
        {return locate_window("Fate Scene",label,nested,xfactor);};
        const auto key=[&](SDL_Scancode code,SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE)
        {
            SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.scancode=code;e.key.key=k;e.key.mod=mod;
            if(!QueueEditorInput(e,1)||!draw())return false;
            e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;return QueueEditorInput(e,1)&&draw();
        };
        const auto diff=[](const auto& a,const auto& b)
        {
            std::size_t n=0;if(a.size()!=b.size())return n;
            for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];
            return n;
        };
        Need(draw()&&draw()&&key(SDL_SCANCODE_F10,SDLK_F10)&&workspace.ObservationCamera().follow,"initial actual actor camera");
        std::vector<std::uint32_t> initial,a,b,repeated,restored;
        std::optional<float> signed_time;
        if(held_mode)
        {
            Need(key(SDL_SCANCODE_F11,SDLK_F11)&&draw()&&workspace.MotionPreviewTime(),"actual spring preview play");
            bool found=false;
            for(unsigned i=0;i<40&&!found;++i)
            {
                const auto previous=workspace.PresentedCharacterPose();const auto time=workspace.MotionPreviewTime();
                Need(previous&&time&&draw(),"actual presented 12Hz pose");
                const auto now=workspace.PresentedCharacterPose();const auto next=workspace.MotionPreviewTime();
                const auto matches=workspace.MotionPreviewSpringMatchesPublished();
                if(now&&next&&time!=next&&*now==*previous&&matches&&!*matches)
                {
                    Need(key(SDL_SCANCODE_F11,SDLK_F11)&&workspace.PresentedCharacterPose()==now&&
                        workspace.MotionPreviewSpringMatchesPublished()==std::optional{false},"pause on actual held pose while newer spring differs");
                    signed_time=workspace.MotionPreviewTime();found=true;
                }
            }
            Need(found&&signed_time,"must observe actual hidden newer solver pose at real 12Hz held sample");
        }
        const auto signed_pose=workspace.PresentedCharacterPose();
        const bool can_play=workspace.CanPlay();
        Need(signed_pose&&draw(&initial)&&!workspace.MotionAuditionActive(),"actual initial signed viewport");
        if(!held_mode)Need(locate("Character motion preview",false),"actual SDL opens character motion preview");
        Need(locate("Motion audition A/B (unsigned)",false)&&locate("Motion JSON",true,.35F),"actual SDL opens audition and focuses path");
        const auto candidate=selected.string();
        const auto* scene_window=ImGui::FindWindowByName("Fate Scene");
        const auto expected_input_id=ImHashStr("Motion JSON",0,ImHashStr("Motion audition A/B (unsigned)",0,scene_window->ID));
        std::cerr<<"AUDITION INPUT active_id="<<ImGui::GetCurrentContext()->ActiveId<<" expected="<<expected_input_id<<"\n";
        Need(ImGui::GetCurrentContext()->ActiveId==expected_input_id,"actual SDL focuses exact path input");
        SDL_Event text{};text.type=SDL_EVENT_TEXT_INPUT;text.text.windowID=1;text.text.text=candidate.c_str();
        Need(QueueEditorInput(text,1)&&draw()&&draw(),"actual SDL type");
        std::cerr<<"AUDITION INPUT typed_equal="<<(workspace.MotionAuditionInputDiagnostic()==candidate)<<" bytes="<<workspace.MotionAuditionInputDiagnostic().size()<<" active_id="<<ImGui::GetCurrentContext()->ActiveId<<"\n";
        Need(workspace.MotionAuditionInputDiagnostic()==candidate,"actual SDL enters exact explicit source path");
        Need(locate("Load unsigned audition",true),"actual SDL clicks load");
        std::cerr<<"AUDITION LOAD actual active="<<workspace.MotionAuditionActive()<<" candidate="<<workspace.MotionAuditionShowsCandidate()
            <<" digest="<<(workspace.MotionAuditionDigest()==Hash(candidate_bytes))<<" can_play="<<workspace.CanPlay()
            <<" time_same="<<(workspace.MotionPreviewTime()==signed_time)<<" path_equal="<<(workspace.MotionAuditionInputDiagnostic()==candidate)
            <<" path_bytes="<<workspace.MotionAuditionInputDiagnostic().size()<<" expected_bytes="<<candidate.size()
            <<" load_error="<<workspace.MotionAuditionErrorDiagnostic()<<"\n";
        Need(workspace.MotionAuditionActive()&&workspace.MotionAuditionShowsCandidate()&&
            workspace.MotionAuditionDigest()==Hash(candidate_bytes)&&!workspace.CanPlay()&&workspace.MotionPreviewTime()==signed_time,
            "read-only unsigned active, saved preview untouched");
        Need(locate("Normalized phase",true,.35F)&&workspace.MotionAuditionPhase()&&*workspace.MotionAuditionPhase()>.1F&&
            *workspace.MotionAuditionPhase()<.9F&&draw(&b),"actual normalized scrub B");
        const auto phase=workspace.MotionAuditionPhase();
        if(!held_mode)
        {
            Need(locate("A: bound raw",true)&&!workspace.MotionAuditionShowsCandidate()&&workspace.MotionAuditionPhase()==phase&&draw(&a)&&
                diff(a,b)>100,"actual same-phase viewport A/B pixels differ");
            Need(locate("B: unsigned raw",true)&&workspace.MotionAuditionShowsCandidate()&&workspace.MotionAuditionPhase()==phase&&
                draw(&repeated)&&repeated==b,"actual repeated B exact");
            const auto audition_pose=workspace.PresentedCharacterPose();
            const auto count=edit->Project().static_instances.size();
            Need(audition_pose&&locate("Place Static Asset",false)&&draw()&&
                locate_window("Static Scene Placement","##CookedAssetManifest",false,.35F),"actual static placement modal during audition");
            SDL_Event asset{};asset.type=SDL_EVENT_TEXT_INPUT;asset.text.windowID=1;asset.text.text=static_asset;
            Need(QueueEditorInput(asset,1)&&draw()&&draw()&&locate_window("Static Scene Placement","Add Placement",false)&&draw(),
                "actual SDL static placement");
            const auto exact_audition=[&]{
                return workspace.MotionAuditionActive()&&workspace.MotionAuditionShowsCandidate()&&workspace.MotionAuditionPhase()==phase&&
                    workspace.PresentedCharacterPose()==audition_pose&&!workspace.CanPlay();
            };
            Need(edit->Project().static_instances.size()==count+1&&exact_audition(),"static geometry rebuild preserves exact active audition matrices");
            Need(key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&edit->Project().static_instances.size()==count&&exact_audition(),
                "actual Undo rebuild exact audition");
            Need(key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&edit->Project().static_instances.size()==count+1&&exact_audition(),
                "actual Redo rebuild exact audition");
            Need(key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&edit->Project().static_instances.size()==count&&exact_audition()&&!edit->IsDirty(),
                "actual final undo source state exact");
        }
        Need(locate("Close audition",true)&&!workspace.MotionAuditionActive()&&workspace.MotionPreviewTime()==signed_time&&
            workspace.CanPlay()==can_play&&workspace.PresentedCharacterPose()==signed_pose,
            "close restores exactly the published prior signed matrices, not newer solver");
        if(held_mode)Need(workspace.MotionPreviewSpringMatchesPublished()==std::optional{false},"paused newer spring solver unchanged");
        Need(locate("Motion audition A/B (unsigned)",false),"close audition controls to restore prior viewport layout");
        if(!held_mode)Need(locate("Character motion preview",false),"restore original panel state");
        Need(draw(&restored)&&restored==initial,"restored prior signed viewport exact");
        Need(ReadNativeSourceFile(project_path)==original&&ReadNativeSourceFile(selected)==candidate_bytes&&Closure(root)==files&&!edit->IsDirty(),
            "actual complete original project/source closure byte unchanged");
        if(held_mode)std::cout<<"Actual SDL 12Hz held published pose restored exactly while newer spring solver remained different; ";
        else std::cout<<"Actual SDL raw Motion audition same normalized phase changed "<<diff(a,b)
                 <<" viewport pixels, repeated B and 3 static/Undo/Redo rebuilds exact; ";
        std::cout<<"unchanged "<<files.size()<<" source files\n";
        return true;
    }();
    return result;
}
}
int main(int argc,char** argv)
{
    const bool held=argc==4&&std::string_view(argv[3])=="--held";
    const bool normal=argc==5&&std::string_view(argv[3])=="--static";
    if(!held&&!normal)return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;
    bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&Verify(argv[1],argv[2],normal?argv[4]:nullptr,held);}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::resetView(5);bgfx::shutdown();
    return ok?0:3;
}
