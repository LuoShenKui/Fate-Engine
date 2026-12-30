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
    std::string error;auto edit=NativeEditSession::Open(path,error);Need(bool(edit),error);
    const auto descriptor=ReadNativeSourceFile(path);const auto recipe=std::filesystem::u8path(path).parent_path()/"navigation.recipe.json";const auto persisted=ReadNativeSourceFile(recipe);
    const auto before=edit->Project().static_instances;const auto geometry=edit->Project().geometry.positions;
    Need(before.size()==4&&before[0].id=="prop"&&before[0].runtime_sha256!=runtime_sha,"Exact old/new geometry fixture mismatch");
    auto after=before;after[0].manifest=candidate;after[0].runtime_sha256=runtime_sha;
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
            const auto click_item=[&](ImGuiWindow* window,const char* label,bool menu_bar=false,const char* pushed_id=nullptr) {
                if(!window||!window->Active){std::cerr<<"Missing active window for "<<label<<'\n';return false;}
                const auto old=io.MousePos;
                auto id=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,window->ID)):pushed_id?ImHashStr(label,0,ImHashStr(pushed_id,0,window->ID)):window->GetID(label);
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
            const auto modal=[](){return ImGui::FindWindowByName("Reviewed Static Asset Replacement");};
            const auto open_modal=[&](){return click_item(ImGui::FindWindowByName("Inspector"),"Replace Reviewed Static Asset...")&&draw()&&modal()&&modal()->Active;};
            const auto type_asset=[&](const char* value){if(!click_item(modal(),"##CookedAssetManifest"))return false;SDL_Event text{};text.type=SDL_EVENT_TEXT_INPUT;text.text.windowID=1;text.text.text=value;return QueueEditorInput(text,1)&&draw()&&draw();};
            const auto menu=[&](const char* name,const char* item){if(!click_item(ImGui::FindWindowByName("##MainMenuBar"),name,true))return false;const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;return !popups.empty()&&click_item(popups.back().Window,item)&&draw();};
            const auto original=[&](){return edit->Project().static_instances==before&&edit->Project().geometry.positions==geometry&&!edit->IsDirty()&&workspace.CanPlay()&&ReadNativeSourceFile(recipe)==persisted&&ReadNativeSourceFile(path)==descriptor;};
            Need(draw()&&draw()&&draw()&&original(),"Initial rendered workspace");
            Need(click_item(ImGui::FindWindowByName("Scene Hierarchy"),"prop",false,"prop")&&draw()&&workspace.SelectedStaticId()=="prop","Actual hierarchy static selection");
            Need(open_modal()&&type_asset("../outside.asset.json")&&click_item(modal(),"Review candidate hashes")&&draw(true),"Actual unsafe static revision review");
            Need(drawn_text.find("Candidate revision (observed hashes;")==std::string::npos&&original(),"Unsafe review admitted or wrote");
            Need(click_item(modal(),"Close")&&draw()&&open_modal()&&type_asset(candidate)&&click_item(modal(),"Review candidate hashes")&&draw(true),"Actual valid static revision review");
            Need(drawn_text.find(manifest_sha)!=std::string::npos&&drawn_text.find(runtime_sha)!=std::string::npos&&drawn_text.find(before[0].runtime_sha256)!=std::string::npos&&original(),"Actual exact review not shown or mutated saved geometry");
            Need(click_item(modal(),"Apply reviewed static replacement")&&draw()&&draw()&&edit->Project().static_instances==after&&edit->Project().geometry.positions!=geometry&&edit->IsDirty()&&workspace.CanPlay()&&ReadNativeSourceFile(recipe)==persisted,"Actual Apply did not preserve instance or staged changed geometry");
            const auto changed=edit->Project().geometry.positions;
            Need(menu("Edit","Undo")&&original(),"Actual Undo did not restore source geometry");
            Need(menu("Edit","Redo")&&edit->Project().static_instances==after&&edit->Project().geometry.positions==changed&&edit->IsDirty()&&workspace.CanPlay(),"Actual Redo did not restore reviewed geometry");
            Need(menu("File","Save Recipe")&&!edit->IsDirty()&&workspace.CanPlay()&&ReadNativeSourceFile(recipe)!=persisted&&ReadNativeSourceFile(path)==descriptor,"Actual Save Recipe did not publish only new revision");
            auto cold=NativeEditSession::Open(path,error);Need(cold&&cold->Project().static_instances==after&&cold->Project().geometry.positions==changed,error);
            bgfx::resetView(4);
        }
        ImGui::DestroyContext();
        std::cout<<"Actual static revision SDL/Vulkan: hierarchy selected, unsafe refused, exact old/new hashes, staged Apply, real changed geometry, Undo/Redo, Save Recipe and cold reopen, stable instance and other assets. No art approval.\n";return true;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';ImGui::DestroyContext();return false;}
}
}
int main(int argc,char** argv)
{
    if(argc!=5)return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&TestUi(argv[1],argv[2],argv[3],argv[4]);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();return ok?0:3;
}
