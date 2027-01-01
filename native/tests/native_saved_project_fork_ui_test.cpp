#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <algorithm>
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
    Need(bool(f),"Could not modify isolated inactive manifest fixture.");
}
struct Restore{fs::path file;std::string bytes;~Restore(){try{Write(file,bytes);}catch(...){}}};
bool Exists(const fs::path& p){return fs::exists(fs::symlink_status(p));}
bool HexDigest(std::string_view s){
    return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}

bool TestUi(const char* input,const fs::path& recipe,bool catalog,std::size_t expected_files)
{
    const auto path=fs::absolute(fs::u8path(input));std::string error;
    auto edit=NativeEditSession::Open(input,error);Need(bool(edit),error);
    const auto source=ReadNativeSourceFile(path),recipe_bytes=ReadNativeSourceFile(recipe);
    const auto old_asset=edit->Project().character_runtime_sha256;
    const auto old_identity=edit->Project().character_identity_sha256;
    const auto old_scene=edit->Project().scene_runtime_sha256,old_recipe=edit->Project().recipe_sha256;
    const auto old_selected=edit->SelectedStep();
    const auto old_fidelity=edit->Project().active_fidelity;
    const auto old_actor=edit->Project().character;
    auto newname=path.parent_path().filename();newname+=".fork";
    const auto dest=path.parent_path().parent_path()/newname;
    const auto pending=fs::path(dest).concat(".fate-fork-pending");
    const auto fork_project=dest/path.filename();
    const auto fork_path_utf8=fork_project.u8string();
    const std::string fork_path(fork_path_utf8.begin(),fork_path_utf8.end());
    Need(!Exists(dest)&&!Exists(pending),"Fresh GUI fork fixture required.");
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
            const auto modal=[](){return ImGui::FindWindowByName("Fork Saved Project Revision");};
            const auto open=[&](){
                if(!item(ImGui::FindWindowByName("##MainMenuBar"),"File",true))return false;
                const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
                return !popups.empty()&&item(popups.back().Window,"Fork Saved Project Revision...")&&draw()&&modal()&&modal()->Active;
            };
            const auto button=[&](const char* label){return item(modal(),label);};
            const auto box=[&](const char* label){return item(modal(),label,false,true);};
            const char* include="Include reviewed hair catalog##ForkHairCatalog";
            const char* ack_bound="I understand only saved bound assets are copied; current local drafts stay in the original.##ForkScopeAcknowledgement";
            const char* ack_hair="I understand saved bound assets and this exact reviewed hair catalog are copied; local drafts stay in the original.##ForkScopeAcknowledgement";
            const auto unchanged=[&](){
                return edit->ProjectFile()==path&&workspace.Session().ProjectFile()==path&&
                       edit->Project().character==old_actor&&edit->Project().character_runtime_sha256==old_asset&&
                       edit->Project().character_identity_sha256==old_identity&&edit->Project().scene_runtime_sha256==old_scene&&
                       edit->Project().recipe_sha256==old_recipe&&edit->SelectedStep()==old_selected&&
                       edit->Project().active_fidelity==old_fidelity&&!edit->IsDirty()&&
                       ReadNativeSourceFile(path)==source&&ReadNativeSourceFile(recipe)==recipe_bytes;
            };
            const auto absent=[&](){return !Exists(dest)&&!Exists(pending);};
            const auto says=[&](std::string_view text){return drawn.find(text)!=std::string::npos;};
            const auto get_token=[&](){
                constexpr std::string_view prefix="Exact review: ";
                const auto at=drawn.find(prefix);
                if(at==std::string::npos)return std::string{};
                auto token=drawn.substr(at+prefix.size(),64);
                return HexDigest(token)?token:std::string{};
            };
            Need(draw()&&draw()&&draw()&&workspace.CanPlay()&&unchanged(),"Initial real editor.");
            Need(open()&&draw(true)&&says("Bound-only scope:")&&!says("Exact review:")&&unchanged()&&absent(),"Default modal bound-only.");
            // Clicking the actual disabled creation control must not create
            // anything before the explicit saved-only acknowledgement.
            Need(button("Create verified fork")&&draw(true)&&absent()&&unchanged(),"Unacknowledged GUI fork was not blocked.");
            Need(box(ack_bound)&&draw(),"Actual default scope acknowledgement.");
            std::string token;
            if(!catalog){
                Need(button("Create verified fork")&&draw(true)&&says("Verified editable fork created.")&&says(fork_path)&&unchanged(),
                     "Actual default bound-only create did not return verified descriptor.");
            }else{
                Need(button("Create verified fork")&&draw(true)&&says("editor-only asset catalog")&&absent()&&unchanged(),
                     "Default UI unexpectedly included editor catalog.");
                Need(box(include)&&draw(true)&&says("Review required before creation")&&absent()&&unchanged(),
                     "Actual include checkbox did not require review.");
                Need(button("Create verified fork")&&draw(true)&&absent()&&unchanged(),"Unreviewed optional GUI create was not blocked.");
                const auto expected_counts="Verified hair members: 3; complete bound + catalog files: "+std::to_string(expected_files);
                Need(button("Review complete hair catalog")&&draw(true)&&says(expected_counts)&&unchanged()&&absent(),
                     "Actual optional typed review did not show the decoded member/dependency counts.");
                token=get_token();Need(HexDigest(token),"Actual review digest not displayed.");
                Need(box(ack_hair)&&box(include)&&draw(true)&&says("Bound-only scope:")&&!says("Exact review:"),
                     "Removing optional scope did not revoke review.");
                Need(box(include)&&draw(true)&&says("Review required before creation")&&!says("Exact review:")&&
                     button("Create verified fork")&&absent()&&unchanged(),"Scope toggle did not clear review and acknowledgement.");
                Need(button("Review complete hair catalog")&&draw(true)&&get_token()==token&&
                     button("Create verified fork")&&absent()&&unchanged(),"Fresh review must not silently restore acknowledgement.");
                Need(box(ack_hair)&&draw(),"Actual optional acknowledgement.");
                {
                    // The inactive manifest's runtime link remains valid.
                    // Only disposable fixture bytes change after the real UI
                    // read-only review, so submission must rederive its token.
                    const auto manifest=path.parent_path()/"families/standard/classic/pixie/character.asset.json";
                    Restore restore{manifest,ReadNativeSourceFile(manifest)};Write(manifest,restore.bytes+"\n ");
                    Need(button("Create verified fork")&&draw(true)&&says("Hair catalog review closure changed")&&
                         says("Review required before creation")&&absent()&&unchanged(),"Actual stale optional fork was not refused.");
                }
                Need(button("Review complete hair catalog")&&draw(true)&&get_token()==token&&
                     box(ack_hair)&&button("Create verified fork")&&draw(true)&&
                     says("Verified editable fork created.")&&says(fork_path)&&unchanged(),
                     "Actual reviewed hair GUI create did not return the exact verified descriptor.");
            }
            Need(Exists(fork_project)&&!Exists(pending),"GUI reported success without actual Project directory.");
            Need(button("Close")&&draw()&&draw()&&unchanged()&&workspace.CanPlay(),
                 "Original editor was switched or lost state after fork.");
            // Independent verification only after the actual File/modal
            // interaction, not a replacement for it.
            const auto utf8=fork_project.u8string();
            auto fork=NativeEditSession::Open(reinterpret_cast<const char*>(utf8.c_str()),error);
            Need(fork&&fork->Project().character_runtime_sha256==old_asset&&fork->Project().scene_runtime_sha256==old_scene&&
                 fork->Project().character_identity_sha256==old_identity&&fork->Project().recipe_sha256==old_recipe&&
                 ReadNativeSourceFile(fork_project)==source,"Independent actual fork cold-open failed: "+error);
            if(catalog){
                const auto verified=fork->ReviewSavedHairCatalogClosure(error,token);
                Need(verified&&verified->dependencies.size()==expected_files&&verified->members.size()==3,
                     "Actual GUI fork review differs from displayed digest: "+error);
            }
            Need(open()&&draw(true)&&says("Bound-only scope:")&&!says("Exact review:")&&button("Cancel")&&draw()&&unchanged(),
                 "Fresh modal did not reset optional scope or preserve active source.");
            bgfx::resetView(4);
        }
        ImGui::DestroyContext();
        std::cout<<"Actual SDL/Vulkan editor File/modal "<<(catalog?"optional reviewed hair catalog":"default bound-only")
                 <<" fork, verified cold destination, active source unchanged. Offscreen UI, no OS-window or art claim.\n";return true;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';ImGui::DestroyContext();return false;}
}
}
int main(int argc,char** argv)
{
    if(argc!=5)return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    try{
        const std::string mode=argv[3];
        Need(mode=="bound"||mode=="hair","Unknown GUI fixture mode.");
        ok=bgfx::getRendererType()==init.type&&TestUi(argv[1],fs::u8path(argv[2]),mode=="hair",std::stoull(argv[4]));
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();return ok?0:3;
}
