#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cctype>
#include <vector>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
namespace fs=std::filesystem;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
void Write(const fs::path& p,std::string_view bytes){
    std::ofstream f(p,std::ios::binary|std::ios::trunc);
    f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));f.close();
    Need(bool(f),"Could not modify isolated Recipe fixture.");
}
struct Restore{fs::path file;std::string bytes;~Restore(){try{Write(file,bytes);}catch(...){}}};

struct ReviewedUiCandidate { std::string path,sha,rows; };
std::string VisibleText(std::string_view value)
{
    std::string out;for(unsigned char c:value)if(!std::isspace(c))out.push_back(char(c));return out;
}
bool TestUi(const char* input,const fs::path& recipe,bool enabled,const char* dependency,
    const char* fidelity,const std::vector<ReviewedUiCandidate>& projects)
{
    const auto path=fs::absolute(fs::u8path(input));std::string error;
    auto edit=NativeEditSession::Open(input,error);Need(bool(edit),error);
    const auto source=ReadNativeSourceFile(path),recipe_bytes=ReadNativeSourceFile(recipe);
    const auto descriptor_time=fs::last_write_time(path),recipe_time=fs::last_write_time(recipe);
    const auto old_selected=edit->SelectedStep();const auto old_revision=edit->GeometryRevision();
    const auto old_scene=edit->Project().scene_runtime_sha256,old_recipe=edit->Project().recipe_sha256;
    const auto old_actor=edit->Project().character;const auto old_fidelity=edit->Project().active_fidelity;
    ImGui::CreateContext();
    try{
        {
            auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1600,900};
            EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
            Need(gui.Initialize(),"Initialize actual Vulkan ImGui renderer.");
            Need(workspace.Initialize(),"Initialize actual Vulkan editor scene/actor renderer.");
            Need(composite.Resize(1600,900),"Allocate actual Vulkan editor composite.");
            std::string drawn;
            const auto draw=[&](bool log=false){
                ImGui::NewFrame();
                if(log)ImGui::LogToBuffer(0);
                workspace.Draw();
                if(log){drawn=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}
                ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                const bool ok=gui.Submit(*ImGui::GetDrawData(),4,1600,900);bgfx::frame();return ok;
            };
            const auto mouse=[&](SDL_EventType t,ImVec2 p){
                SDL_Event e{};e.type=t;
                if(t==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
                else{e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
                return QueueEditorInput(e,1)&&draw();
            };
            const auto click=[&](ImVec2 p){
                return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();
            };
            // Actual widget rectangles and SDL events, following the existing
            // native static-revision and asset-inspector Vulkan UI harnesses.
            // No direct workspace action, injected modal state or helper call.
            const auto item=[&](ImGuiWindow* w,const char* label,bool menu_bar=false,bool checkbox=false){
                if(!w||!w->Active){std::cerr<<"Missing active window for "<<label<<'\n';return false;}
                const auto old=io.MousePos;
                const auto id=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,w->ID)):w->GetID(label);
                ImGui::DebugLocateItem(id);
                if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Cannot locate "<<label<<'\n';return false;}
                const auto top=w->Pos,bottom=ImVec2{top.x+w->Size.x,top.y+w->Size.y};
                float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer){
                    if((v.col&0x00ffffffU)!=0x0000ff00U||v.pos.x<top.x-4||v.pos.x>bottom.x+4||
                       v.pos.y<top.y-4||v.pos.y>bottom.y+4||
                       (std::abs(v.pos.x-old.x)<4&&std::abs(v.pos.y-old.y)<4))continue;
                    x0=std::min(x0,v.pos.x);x1=std::max(x1,v.pos.x);
                    y0=std::min(y0,v.pos.y);y1=std::max(y1,v.pos.y);
                }
                if(!(x1>x0&&y1>y0)){std::cerr<<"No visible rectangle for "<<label<<'\n';return false;}
                return click({checkbox?x0+std::min(10.F,.5F*(x1-x0)):.5F*(x0+x1),.5F*(y0+y1)});
            };
            const auto modal=[](){return ImGui::FindWindowByName("Review 1-4 Actor Project");};
            const auto run_menu=[&](){return item(ImGui::FindWindowByName("##MainMenuBar"),"Run",true)&&draw(true);};
            const auto says=[&](std::string_view text){return drawn.find(text)!=std::string::npos;};
            const auto open=[&](){
                if(!run_menu())return false;
                const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
                return !popups.empty()&&item(popups.back().Window,"Review 1-4 Actor Project...")&&draw()&&modal()&&modal()->Active;
            };
            const auto enter=[&](const char* label,const char* value){
                if(!item(modal(),label))return false;
                SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
                return QueueEditorInput(e,1)&&draw()&&draw();
            };
            const auto button=[&](const char* label){return item(modal(),label);};
            const auto unchanged=[&](){
                return edit->ProjectFile()==path&&workspace.Session().ProjectFile()==path&&
                       edit->Project().character==old_actor&&edit->Project().scene_runtime_sha256==old_scene&&
                       edit->Project().recipe_sha256==old_recipe&&edit->SelectedStep()==old_selected&&
                       edit->GeometryRevision()==old_revision&&edit->Project().active_fidelity==old_fidelity&&
                       !edit->IsDirty()&&!workspace.PlayRequested()&&ReadNativeSourceFile(path)==source&&
                       ReadNativeSourceFile(recipe)==recipe_bytes&&fs::last_write_time(path)==descriptor_time&&fs::last_write_time(recipe)==recipe_time;
            };
            Need(draw()&&draw()&&draw()&&unchanged(),"Initial real editor.");
            const bool playable=workspace.CanPlay();
            if(!enabled){
                Need(projects.empty()&&run_menu()&&says("Play Project")&&!says("Review 1-4 Actor Project")&&unchanged(),
                     "Default-off Run menu unexpectedly exposed reviewed actor roster.");
            }else{
                Need(projects.size()==4,"Four distinct reviewed input descriptors.");
                // No hidden default digest; clicking disabled Verify cannot
                // produce a closure before external path and digest are entered.
                Need(open()&&button("Verify signed closure and roster")&&draw(true)&&!says("Verified closure:")&&unchanged(),"Blank review input not blocked.");
                const std::string bad(64,'0');
                Need(enter("External Project descriptor",projects[0].path.c_str())&&enter("Externally reviewed SHA256",bad.c_str())&&
                    button("Verify signed closure and roster")&&draw(true)&&says("reviewed Project digest mismatch")&&!says("Verified closure:")&&unchanged(),
                    "Actual wrong external SHA not refused.");
                Need(button("Close roster review")&&draw()&&draw()&&unchanged(),"Close refused review.");
                for(std::size_t i=0;i<projects.size();++i){
                    const auto& [candidate,sha,expected]=projects[i];
                    Need(open()&&draw(true)&&!says("Verified closure:")&&enter("External Project descriptor",candidate.c_str())&&
                         enter("Externally reviewed SHA256",sha.c_str())&&button("Verify signed closure and roster")&&draw(true),"Actual external descriptor/SHA input and verification.");
                    const auto count="Verified closure: "+std::to_string(i+1)+" actors; selected Fidelity: "+fidelity;
                    Need(says(count)&&says("Physics ticks, rendering, window and launch readiness were not tested here.")&&unchanged(),
                         "Actual roster count/Fidelity/read-only scope not displayed.");
                    // ImGui logging verifies the actual drawn widget text,
                    // including child contents. The bounded child is also
                    // scrolled via real SDL wheel to expose later peer rows.
                    std::string text=drawn;
                    if(i>=2){
                        ImGuiWindow* child=nullptr;
                        for(auto* w:ImGui::GetCurrentContext()->Windows)
                            if(w->Active&&std::string_view(w->Name).find("Actor roster rows")!=std::string_view::npos){child=w;break;}
                        Need(child&&child->ScrollMax.y>0,"Actual scrollable multi-actor roster.");
                        Need(mouse(SDL_EVENT_MOUSE_MOTION,{child->Pos.x+30,child->Pos.y+40}),"Actual roster scroll pointer.");
                        for(unsigned k=0;k<5;++k){
                            SDL_Event wheel{};wheel.type=SDL_EVENT_MOUSE_WHEEL;wheel.wheel.windowID=1;wheel.wheel.y=-5;
                            Need(QueueEditorInput(wheel,1)&&draw()&&draw(true),"Actual SDL roster scroll.");
                            text+=drawn;
                        }
                        Need(child->Scroll.y>0,"Actual actor roster scroll did not move.");
                    }
                    // Entire expected per-owner rows, including precise
                    // formatted coordinates and both pinned 64-digit digests,
                    // come independently from the signed input fixture. Ignore
                    // only whitespace inserted by ImGui text wrapping/indent.
                    const auto actual=VisibleText(text);
                    const char* names[]={"primary (player)","alpha (routed peer)","beta (routed peer)","gamma (routed peer)"};
                    std::size_t start=0,last_header=0;
                    for(std::size_t row=0;row<=i;++row){
                        const auto stop=expected.find(char(31),start);
                        Need((row==i)==(stop==std::string::npos),"Independent expected row inventory.");
                        const auto wanted=VisibleText(std::string_view(expected).substr(start,stop==std::string::npos?stop:stop-start));
                        const auto header=VisibleText(names[row]);
                        const auto first=actual.find(header);
                        Need(!wanted.empty()&&wanted.starts_with(header)&&first!=std::string::npos&&
                             (row==0||first>last_header)&&actual.find(wanted)!=std::string::npos,
                             "Actual roster ordered actor values, coordinates or exact asset digests differ.");
                        last_header=first;start=stop==std::string::npos?expected.size():stop+1;
                    }
                    for(std::size_t row=i+1;row<4;++row)
                        Need(actual.find(VisibleText(names[row]))==std::string::npos,"Unexpected extra actor row drawn.");
                    if(i==3){
                        // Only the independent external candidate dependency
                        // changes. Active ordinary source is a separate clone.
                        const fs::path dep=fs::u8path(dependency);
                        {
                            Restore restore{dep,ReadNativeSourceFile(dep)};Write(dep,restore.bytes+" ");
                            Need(button("Verify signed closure and roster")&&draw(true)&&says("dependency digest mismatch")&&
                                 !says("Verified closure:")&&unchanged(),"Actual stale closure re-review not refused.");
                        }
                        Need(button("Verify signed closure and roster")&&draw(true)&&says(count)&&unchanged(),"Restored external closure did not reverify.");
                    }
                    Need(button("Close roster review")&&draw()&&draw()&&unchanged()&&workspace.CanPlay()==playable,
                         "Closing real review switched project, lost state or launched play.");
                }
            }
            bgfx::resetView(4);
        }
        ImGui::DestroyContext();
        auto cold=NativeEditSession::Open(input,error);
        Need(cold&&cold->Project().scene_runtime_sha256==old_scene&&cold->Project().recipe_sha256==old_recipe&&
             ReadNativeSourceFile(path)==source&&ReadNativeSourceFile(recipe)==recipe_bytes,
             "Independent ordinary editor cold-open after review: "+error);
        std::cout<<"Actual SDL/Vulkan Run/menu "<<(enabled?"external 1-4 roster review and wrong/stale refusal":"default-off roster absent")
                 <<"; ordinary project retained. Offscreen UI, no live window/play claim.\n";return true;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';if(ImGui::GetCurrentContext())ImGui::DestroyContext();return false;}
}
}
int main(int argc,char** argv)
{
    if(argc!=4&&argc!=18)return 1;
    const bool enabled=argc==18;
    if(std::string_view(argv[3])!=(enabled?"--review":"--absent"))return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    try{
        std::vector<ReviewedUiCandidate> projects;
        if(enabled)for(int i=6;i<argc;i+=3)projects.push_back({argv[i],argv[i+1],argv[i+2]});
        ok=bgfx::getRendererType()==init.type&&TestUi(argv[1],fs::u8path(argv[2]),enabled,
            enabled?argv[4]:nullptr,enabled?argv[5]:nullptr,projects);
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();return ok?0:3;
}
