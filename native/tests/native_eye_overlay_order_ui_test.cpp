#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <json.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
using Draft=NativeEditSession::EyeOverlayDraft;
bool TestUi(const char* project_file)
{
    const fs::path path=project_file,root=path.parent_path();
    const auto old_descriptor=ReadNativeSourceFile(path);
    const auto doc=[&]{return nlohmann::json::parse(ReadNativeSourceFile(path));};
    const auto profile_path=[&]{return root/doc().at("character").at("material_profile").at("path").get<std::string>();};
    const auto old_profile=profile_path();
    const auto old_bytes=ReadNativeSourceFile(old_profile),glb=ReadNativeSourceFile(root/"overlay-fixture.glb"),
        recipe=ReadNativeSourceFile(root/"navigation.recipe.json");
    std::string error;auto edit=NativeEditSession::Open(project_file,error);Need(bool(edit),error);
    const auto original=edit->CurrentCharacterEyeOverlayDraft();
    Need(original.ranked.empty()&&edit->ValidateCharacterEyeOverlayDraft(original,error),"exact local opened ordinary fixture");
    const auto rows=edit->CharacterEyeOverlayRows();
    const auto row_index=[&](std::string_view slot){const auto i=std::ranges::find(rows,slot,&NativeEditSession::EyeOverlayRow::slot);
        Need(i!=rows.end()&&i->owner.has_value(),"missing eligible material");return static_cast<int>(i-rows.begin());};
    const int red=row_index("Overlay.Red"),green=row_index("Overlay.Green");
    const auto unmodified=[&]{return ReadNativeSourceFile(old_profile)==old_bytes&&ReadNativeSourceFile(root/"overlay-fixture.glb")==glb&&
        ReadNativeSourceFile(root/"navigation.recipe.json")==recipe;};
    const auto count_revisions=[&]{std::size_t n=0;for(const auto& e:fs::directory_iterator(root))
        n+=e.path().filename().string().starts_with("eye-overlay-order-")&&fs::is_regular_file(e.path());return n;};
    ImGui::CreateContext();
    try{
        {
            auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1600,900};
            EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
            Need(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1600,900),"initialize actual Vulkan editor");
            std::string drawn_text;
            const auto draw=[&](bool log=false){
                ImGui::NewFrame();if(log)ImGui::LogToBuffer(0);workspace.Draw();
                if(log){drawn_text=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}
                ImGui::Render();bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                const auto ok=gui.Submit(*ImGui::GetDrawData(),4,1600,900);bgfx::frame();return ok;
            };
            const auto mouse=[&](SDL_EventType t,ImVec2 p){
                SDL_Event e{};e.type=t;
                if(t==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
                else{e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
                return QueueEditorInput(e,1)&&draw();
            };
            const auto click=[&](ImVec2 p){return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();};
            const auto click_id=[&](ImGuiWindow* w,ImGuiID id,float fraction=.5F){
                if(!w||!w->Active)return false;
                const auto old=io.MousePos;ImGui::DebugLocateItem(id);
                if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0)return false;
                const auto top=w->Pos,bottom=ImVec2{top.x+w->Size.x,top.y+w->Size.y};
                float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer){
                    if((v.col&0x00ffffffU)!=0x0000ff00U||v.pos.x<top.x-4||v.pos.x>bottom.x+4||
                        v.pos.y<top.y-4||v.pos.y>bottom.y+4||(std::abs(v.pos.x-old.x)<4&&std::abs(v.pos.y-old.y)<4))continue;
                    x0=std::min(x0,v.pos.x);x1=std::max(x1,v.pos.x);y0=std::min(y0,v.pos.y);y1=std::max(y1,v.pos.y);
                }
                if(!(x1>x0&&y1>y0))return false;
                return click({x0+(x1-x0)*fraction,(y0+y1)*.5F});
            };
            const auto item=[&](ImGuiWindow* w,const char* label,bool menu=false){
                return w&&click_id(w,menu?ImHashStr(label,0,ImHashStr("##MenuBar",0,w->ID)):w->GetID(label));
            };
            const auto modal=[](){return ImGui::FindWindowByName("Eye overlay order");};
            const auto child=[&]()->ImGuiWindow*{
                const auto* p=modal();if(!p)return nullptr;
                const auto id=ImHashStr("Eye material rows",0,p->ID);
                for(auto* w:ImGui::GetCurrentContext()->Windows)
                    if(w->ParentWindow==p&&w->ChildId==id&&w->Active)return w;
                return nullptr;
            };
            const auto row_item=[&](int index,const char* label,float fraction=.5F){
                auto* w=child();if(!w)return false;
                const auto seed=ImHashData(&index,sizeof(index),w->ID);
                return click_id(w,ImHashStr(label,0,seed),fraction);
            };
            const auto select_all=[&]{
                SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.key=SDLK_A;e.key.scancode=SDL_SCANCODE_A;e.key.mod=SDL_KMOD_CTRL;
                if(!QueueEditorInput(e,1)||!draw())return false;
                e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;
                return QueueEditorInput(e,1)&&draw();
            };
            const auto text=[&](const char* value){
                SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
                return QueueEditorInput(e,1)&&draw()&&draw();
            };
            const auto type_row=[&](int index,const char* field,const char* value){
                return row_item(index,field,.30F)&&select_all()&&text(value);
            };
            const auto open=[&]{
                if(!item(ImGui::FindWindowByName("##MainMenuBar"),"Actor",true))return false;
                const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
                return !popups.empty()&&item(popups.back().Window,"Edit Eye Overlay Order...")&&draw()&&modal()&&modal()->Active;
            };
            const auto draft_pair=[&](const char* second_rank){
                return row_item(red,"Ranked")&&type_row(red,"Group","Eye.L")&&type_row(red,"Rank","2")&&
                    row_item(green,"Ranked")&&type_row(green,"Group","Eye.L")&&type_row(green,"Rank",second_rank);
            };
            const auto live_ordinary=[&]{return workspace.Session().CurrentCharacterEyeOverlayDraft().ranked.empty()&&
                workspace.Session().Project().character_runtime_sha256==original.asset_sha256&&workspace.CanPlay();};
            const auto unchanged=[&]{return ReadNativeSourceFile(path)==old_descriptor&&unmodified()&&count_revisions()==0&&live_ordinary();};
            Need(draw()&&draw()&&draw()&&unchanged(),"initial rendered ordinary saved project");
            Need(open()&&draw(true),"open actual Actor eye overlay modal");
            Need(drawn_text.find("Current: ordinary v1")!=std::string::npos&&drawn_text.find("Overlay.Red")!=std::string::npos&&
                drawn_text.find("Overlay.Green")!=std::string::npos&&drawn_text.find("Overlay.Base")!=std::string::npos&&
                drawn_text.find("eligible textured alpha blend")!=std::string::npos&&
                drawn_text.find("without reveal role")!=std::string::npos,"actual role/eligibility text");
            const auto assert_pair=[&](const char* second_rank,bool valid){
                const std::string green_row=std::string("Draft Overlay.Green | group=Eye.L | rank=")+second_rank;
                const bool witness=drawn_text.find("Draft ranked slots: 2")!=std::string::npos&&
                    drawn_text.find("Draft Overlay.Red | group=Eye.L | rank=2")!=std::string::npos&&
                    drawn_text.find(green_row)!=std::string::npos;
                if(!witness||drawn_text.find(valid?"Draft order valid":"Draft order invalid")==std::string::npos)
                    std::cerr<<"Actual eye overlay draft text:\n"<<drawn_text<<'\n';
                Need(witness,"actual SDL input values must match the intended two draft rows");
                Need(drawn_text.find(valid?"Draft order valid":"Draft order invalid")!=std::string::npos,
                    valid?"valid group accepted by UI":"duplicate ranks diagnostic visible");
            };
            Need(draft_pair("2")&&draw(true),"actual SDL duplicate rank draft");
            assert_pair("2",false);
            Need(item(modal(),"Apply explicit v2 revision")&&draw()&&unchanged(),"disabled duplicate-rank Apply does not write");
            Need(type_row(green,"Rank","16")&&draw(true),"actual SDL out-of-range rank edit before losing focus");
            assert_pair("16",false);
            Need(item(modal(),"Apply explicit v2 revision")&&draw()&&unchanged(),"disabled out-of-range Apply does not write");
            Need(item(modal(),"Reset draft to saved order")&&draw(true)&&unchanged(),"draft reset does not write");
            Need(item(modal(),"Cancel")&&draw()&&unchanged(),"Cancel does not write");
            Need(open()&&draft_pair("5")&&draw(true)&&unchanged(),"actual valid draft still read-only");
            assert_pair("5",true);
            // Deterministic private fixture stale-source refusal; do not let
            // the UI's in-memory draft silently publish a changed source.
            {
                std::ofstream f(old_profile,std::ios::binary|std::ios::trunc);f<<old_bytes<<" ";f.close();Need(bool(f),"stale fixture write");
            }
            Need(item(modal(),"Apply explicit v2 revision")&&draw(true),"attempt stale profile Apply");
            Need(drawn_text.find("changed on disk")!=std::string::npos&&ReadNativeSourceFile(path)==old_descriptor&&count_revisions()==0,
                "stale profile refused before publication");
            {
                std::ofstream f(old_profile,std::ios::binary|std::ios::trunc);f<<old_bytes;f.close();Need(bool(f),"restore exact test fixture");
            }
            Need(item(modal(),"Cancel")&&draw()&&unchanged(),"cancel stale draft");
            Need(open()&&draft_pair("5")&&item(modal(),"Apply explicit v2 revision")&&draw()&&draw(),"valid SDL Apply");
            const auto applied=workspace.Session().CurrentCharacterEyeOverlayDraft();
            const auto expected=std::vector<std::pair<std::string,CharacterEyeOverlayStack>>{
                {"Overlay.Red",{"Eye.L",2}},{"Overlay.Green",{"Eye.L",5}}};
            Need(applied.ranked==expected&&applied.asset_sha256==original.asset_sha256&&
                workspace.CanPlay()&&unmodified()&&count_revisions()==1,"actual prepared viewport adopted exact explicit rank revision");
            const auto v2profile=profile_path();const auto v2bytes=ReadNativeSourceFile(v2profile);
            auto cold=NativeEditSession::Open(project_file,error);
            Need(cold&&cold->CurrentCharacterEyeOverlayDraft()==applied&&
                nlohmann::json::parse(v2bytes).at("version")==2,"cold actual v2 exact");
            Need(open()&&draw(true)&&drawn_text.find("Current: explicit v2")!=std::string::npos,"reopened actual ranked UI");
            Need(item(modal(),"Clear all ranking (draft v1)")&&draw()&&
                ReadNativeSourceFile(v2profile)==v2bytes&&workspace.Session().CurrentCharacterEyeOverlayDraft()==applied,
                "clear draft no write");
            Need(item(modal(),"Apply ordinary v1 revision")&&draw()&&draw()&&live_ordinary(),"explicit clear via actual Apply");
            cold=NativeEditSession::Open(project_file,error);
            Need(cold&&cold->CurrentCharacterEyeOverlayDraft().ranked.empty()&&
                nlohmann::json::parse(ReadNativeSourceFile(profile_path())).at("version")==1&&
                unmodified()&&ReadNativeSourceFile(v2profile)==v2bytes&&count_revisions()==2,
                "cold v1 and both immutable prior profile files");
            bgfx::resetView(4);
        }
        ImGui::DestroyContext();
        std::cout<<"Actual SDL/Vulkan eye overlay editor: role eligibility, duplicate ranks refused, reset/cancel read-only, stale input refused, exact v1/v2/clear cold, prepared viewport accepted, prior files retained. No art or generic Undo claim.\n";
        return true;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';ImGui::DestroyContext();return false;}
}
}
int main(int argc,char** argv)
{
    if(argc!=2)return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;
    bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&TestUi(argv[1]);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();return ok?0:3;
}
