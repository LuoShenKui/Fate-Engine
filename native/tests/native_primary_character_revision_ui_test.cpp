#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}

bool TestUi(const char* path,const char* candidate,const char* manifest_sha,const char* runtime_sha)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    Need(bool(edit),error);
    const auto original=ReadNativeSourceFile(path);
    const auto base=edit->CurrentPrimaryCharacterRevision(error);Need(bool(base),error);
    const auto recipe=edit->Project().recipe_sha256;
    const auto scene=edit->Project().scene_runtime_sha256;
    Need(base->runtime_sha256!=runtime_sha,"fixture must contain a distinct actual reviewed payload");
    ImGui::CreateContext();
    try {
        {
            auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1600,900};
            EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
            Need(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1600,900),"initialize actual Vulkan editor");
            std::string drawn_text;
            const auto draw=[&](bool log=false) {
                ImGui::NewFrame();
                if(log)ImGui::LogToBuffer(0);
                workspace.Draw();
                if(log) {
                    drawn_text=ImGui::GetCurrentContext()->LogBuffer.c_str();
                    ImGui::LogFinish();
                }
                ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                const bool result=gui.Submit(*ImGui::GetDrawData(),4,1600,900);bgfx::frame();return result;
            };
            const auto mouse=[&](SDL_EventType t,ImVec2 p) {
                SDL_Event e{};e.type=t;
                if(t==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
                else {e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
                return QueueEditorInput(e,1)&&draw();
            };
            const auto click=[&](ImVec2 p){
                return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();
            };
            // Same pinned ImGui debug-location rectangle and actual SDL
            // event dispatch as the existing scene actor UI test.
            const auto click_item=[&](ImGuiWindow* window,const char* label,bool menu_bar=false) {
                if(!window||!window->Active){std::cerr<<"Missing active window for "<<label<<'\n';return false;}
                const auto old=io.MousePos;
                auto id=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,window->ID)):window->GetID(label);
                ImGui::DebugLocateItem(id);
                if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Cannot locate "<<label<<'\n';return false;}
                const auto top=window->Pos,bottom=ImVec2{top.x+window->Size.x,top.y+window->Size.y};
                float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer) {
                    if((v.col&0x00ffffffU)!=0x0000ff00U||v.pos.x<top.x-4||v.pos.x>bottom.x+4||
                       v.pos.y<top.y-4||v.pos.y>bottom.y+4||(std::abs(v.pos.x-old.x)<4&&std::abs(v.pos.y-old.y)<4))continue;
                    x0=std::min(x0,v.pos.x);x1=std::max(x1,v.pos.x);
                    y0=std::min(y0,v.pos.y);y1=std::max(y1,v.pos.y);
                }
                if(!(x1>x0&&y1>y0)){std::cerr<<"No visible rectangle for "<<label<<'\n';return false;}
                return click({.5F*(x0+x1),.5F*(y0+y1)});
            };
            const auto modal=[](){return ImGui::FindWindowByName("Reviewed Primary Model");};
            const auto open_modal=[&] {
                if(!click_item(ImGui::FindWindowByName("##MainMenuBar"),"Actor",true))return false;
                const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
                return !popups.empty()&&click_item(popups.back().Window,"Replace Reviewed Primary Model...")&&
                    draw()&&modal()&&modal()->Active;
            };
            const auto type_candidate=[&](const char* value) {
                if(!click_item(modal(),"##CookedAssetManifest"))return false;
                SDL_Event text{};text.type=SDL_EVENT_TEXT_INPUT;text.text.windowID=1;text.text.text=value;
                return QueueEditorInput(text,1)&&draw()&&draw();
            };
            const auto known_loaded=[&](std::string_view digest) {
                return edit->Project().character&&edit->Project().character_runtime_sha256==digest&&
                    edit->Project().recipe_sha256==recipe&&edit->Project().scene_runtime_sha256==scene&&
                    !edit->IsDirty()&&workspace.CanPlay();
            };
            const auto cold=[&](std::string_view digest,std::string_view manifest) {
                auto check=NativeEditSession::Open(path,error);
                Need(bool(check),error);
                auto revision=check->CurrentPrimaryCharacterRevision(error);Need(bool(revision),error);
                Need(check->Project().character_runtime_sha256==digest&&revision->runtime_sha256==digest&&
                     revision->manifest.generic_string()==manifest&&check->Project().recipe_sha256==recipe&&
                     check->Project().scene_runtime_sha256==scene,"cold load changed or failed exact reviewed binding");
            };
            Need(draw()&&draw()&&draw()&&known_loaded(base->runtime_sha256),"initial rendered workspace");
            Need(open_modal()&&type_candidate("../outside.asset.json")&&click_item(modal(),"Review exact candidate")&&draw(true),"unsafe path review UI");
            Need(drawn_text.find("Reviewed native payload:")==std::string::npos&&
                 ReadNativeSourceFile(path)==original&&known_loaded(base->runtime_sha256),"unsafe review unexpectedly admitted or wrote");
            Need(click_item(modal(),"Close")&&draw(),"close rejected draft");
            Need(open_modal()&&type_candidate(candidate)&&click_item(modal(),"Review exact candidate")&&draw(true),"review exact real candidate");
            Need(drawn_text.find(manifest_sha)!=std::string::npos&&drawn_text.find(runtime_sha)!=std::string::npos&&
                 drawn_text.find(base->runtime_sha256)!=std::string::npos,"actual modal did not expose current and reviewed candidate digests");
            Need(ReadNativeSourceFile(path)==original&&known_loaded(base->runtime_sha256),"review mutated project or viewport binding");
            Need(click_item(modal(),"Close")&&draw()&&ReadNativeSourceFile(path)==original,"cancel reviewed draft");
            Need(open_modal()&&type_candidate(candidate)&&click_item(modal(),"Review exact candidate")&&draw(true),"reopen and review exact candidate");
            Need(drawn_text.find(manifest_sha)!=std::string::npos&&drawn_text.find(runtime_sha)!=std::string::npos,"reopened reviewed digest missing");
            Need(click_item(modal(),"Apply reviewed model revision")&&draw()&&draw()&&known_loaded(runtime_sha),"actual Apply did not adopt prepared loaded model");
            const auto applied=ReadNativeSourceFile(path);
            Need(applied!=original,"Apply did not publish descriptor");
            cold(runtime_sha,candidate);
            Need(click_item(modal(),"Undo model replacement")&&draw()&&known_loaded(base->runtime_sha256),"actual Undo model replacement");
            Need(ReadNativeSourceFile(path)!=applied,"Undo did not publish prior binding");
            cold(base->runtime_sha256,base->manifest.generic_string());
            Need(click_item(modal(),"Redo model replacement")&&draw()&&known_loaded(runtime_sha),"actual Redo model replacement");
            Need(ReadNativeSourceFile(path)==applied,"Redo did not restore exact Apply descriptor");
            cold(runtime_sha,candidate);
            Need(click_item(modal(),"Close")&&draw(),"close completed review");
            bgfx::resetView(4);
        }
        ImGui::DestroyContext();
        std::cout<<"Actual primary revision UI: unsafe path rejected, exact candidate digests shown, Close no write, SDL Apply/Undo/Redo prepared real viewport and loaded hashes, cold reopen after each PASS. Technical binding only, not artist approval.\n";
        return true;
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';ImGui::DestroyContext();return false;}
}
}
int main(int argc,char** argv)
{
    if(argc!=5)return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;
    bool ok=false;
    try {ok=bgfx::getRendererType()==init.type&&TestUi(argv[1],argv[2],argv[3],argv[4]);}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();
    return ok?0:3;
}
