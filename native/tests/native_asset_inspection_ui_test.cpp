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

bool TestUi(const char* path,const char* primary,const char* candidate,const char* bound_sha,const char* unbound_sha)
{
    std::string error;auto edit=NativeEditSession::Open(path,error);Need(bool(edit),error);
    const auto original=ReadNativeSourceFile(path);const auto recipe=edit->Project().recipe_sha256;const auto scene=edit->Project().scene_runtime_sha256;
    Need(edit->Project().character&&edit->Project().character_runtime_sha256==bound_sha&&std::string_view(bound_sha)!=unbound_sha,"Exact bound/unbound fixture mismatch");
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
            const auto modal=[](){return ImGui::FindWindowByName("Cooked Asset Inspection");};
            const auto open_modal=[&] {
                if(!click_item(ImGui::FindWindowByName("##MainMenuBar"),"View",true))return false;
                const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
                return !popups.empty()&&click_item(popups.back().Window,"Inspect Cooked Asset...")&&draw()&&modal()&&modal()->Active;
            };
            const auto type_asset=[&](const char* value) {
                if(!click_item(modal(),"##CookedAssetManifest"))return false;
                SDL_Event text{};text.type=SDL_EVENT_TEXT_INPUT;text.text.windowID=1;text.text.text=value;
                return QueueEditorInput(text,1)&&draw()&&draw();
            };
            const auto unchanged=[&](){return ReadNativeSourceFile(path)==original&&edit->Project().character_runtime_sha256==bound_sha&&edit->Project().recipe_sha256==recipe&&edit->Project().scene_runtime_sha256==scene&&!edit->IsDirty()&&workspace.CanPlay();};
            Need(draw()&&draw()&&draw()&&unchanged(),"Initial rendered saved workspace");
            Need(open_modal()&&type_asset("../outside.asset.json")&&click_item(modal(),"Inspect saved asset")&&draw(true),"Actual unsafe inspection UI action");
            Need(drawn_text.find("Inspection refused:")!=std::string::npos&&drawn_text.find("Runtime GLB SHA-256 (matched):")==std::string::npos&&unchanged(),"Unsafe inspection unexpectedly admitted or wrote");
            Need(click_item(modal(),"Close")&&draw(),"Close refused asset");
            Need(open_modal()&&type_asset(primary)&&click_item(modal(),"Inspect saved asset")&&draw(true),"Actual bound inspection UI action");
            Need(drawn_text.find(bound_sha)!=std::string::npos&&drawn_text.find("Saved uses: 1")!=std::string::npos&&drawn_text.find("Material profile")!=std::string::npos&&drawn_text.find("Face field")!=std::string::npos&&drawn_text.find("Locomotion move")!=std::string::npos&&drawn_text.find("Decoded skin joint nodes: 38")!=std::string::npos&&drawn_text.find("Independent eye-joint gaze blocked")!=std::string::npos&&drawn_text.find("positive catchlight blocked by material rule")!=std::string::npos&&unchanged(),"Actual bound dependency/sha not visible or changed project/viewport");
            Need(click_item(modal(),"Close")&&draw(),"Close bound read-only snapshot");
            Need(open_modal()&&type_asset(candidate)&&click_item(modal(),"Inspect saved asset")&&draw(true),"Actual unbound inspection UI action");
            Need(drawn_text.find(unbound_sha)!=std::string::npos&&drawn_text.find("Unbound in saved Project")!=std::string::npos&&drawn_text.find("Consumed dependency files")==std::string::npos&&drawn_text.find("Verified material roles:")==std::string::npos&&drawn_text.find("Decoded skin joint nodes:")!=std::string::npos&&unchanged(),"Unbound asset guessed dependencies or altered open editor");
            Need(click_item(modal(),"Close")&&draw()&&unchanged(),"Close unbound read-only snapshot");
            bgfx::resetView(4);
        }
        ImGui::DestroyContext();
        std::cout<<"Actual cooked asset SDL/Vulkan inspector: unsafe path refused, bound exact runtime/material/Face/motion shown, distinct unbound no inferred profiles, saved and viewport model unchanged. No art approval.\n";return true;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';ImGui::DestroyContext();return false;}
}
}
int main(int argc,char** argv)
{
    if(argc!=6)return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&TestUi(argv[1],argv[2],argv[3],argv[4],argv[5]);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();return ok?0:3;
}
