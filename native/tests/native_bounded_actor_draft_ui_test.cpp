#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <picosha2.h>
#include <algorithm>
#include <cctype>
#include <vector>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#ifdef FATE_NATIVE_LOCAL_DRAFT_PARENT_UI_TEST
#include <map>
#include <utility>
#include <unistd.h>
#endif

namespace {
namespace fs=std::filesystem;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
constexpr std::string_view source_pin="78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6";
constexpr std::string_view recipe_pin="793d58c88d251579081b24e7e5e4e7166a4a7b8e0ef1e0ccb27fbec48f36a027";
bool CanonicalSingleFile(const fs::path& file,std::uintmax_t bytes){
    return file.is_absolute()&&file==file.lexically_normal()&&fs::is_regular_file(fs::symlink_status(file))&&
        fs::canonical(file)==file&&fs::hard_link_count(file)==1&&fs::file_size(file)==bytes;
}
std::string Digest(std::string_view bytes){
    return picosha2::hash256_hex_string(bytes.begin(),bytes.end());
}
void GuardDisposable(const fs::path& source,const fs::path& recipe){
    const auto saved=source.parent_path(),temporary=saved.parent_path();
    const auto home=fs::canonical(fs::temp_directory_path());
    Need(saved.filename()=="saved-v1"&&temporary.filename().string().starts_with("fate-native-bounded-draft-")&&
         temporary.parent_path()==home&&fs::is_directory(fs::symlink_status(temporary))&&
         fs::is_directory(fs::symlink_status(saved))&&fs::canonical(temporary)==temporary&&fs::canonical(saved)==saved,
         "Create UI requires the dedicated canonical disposable pinned fixture root.");
    Need(source==saved/"cooked.project.json"&&recipe==saved/"n129-selected-upper-front34.recipe.json"&&
         CanonicalSingleFile(source,3230)&&CanonicalSingleFile(recipe,5391)&&
         CanonicalSingleFile(saved/"unconsumed-sentinel.txt",16)&&
         ReadNativeSourceFile(saved/"unconsumed-sentinel.txt")=="not a dependency"&&
         Digest(ReadNativeSourceFile(source))==source_pin&&Digest(ReadNativeSourceFile(recipe))==recipe_pin,
         "Create UI requires exact pinned source, Recipe and disposable sentinel, no symlink or hardlink.");
}
constexpr std::string_view initial_draft_pin="665f8349e1eb21465a72ff71ad8045eb96cd651bbe4f7cbbc954a15f11b99119";
void GuardEditDisposable(const fs::path& source,const fs::path& recipe,const fs::path& draft,
    std::string_view expected_sha,bool mutation)
{
    GuardDisposable(source,recipe);
    const auto parent=source.parent_path().parent_path(),folder=parent/"candidate";
    const auto dep=folder/"n129-selected-upper-front34.recipe.json",sentinel=folder/"draft-edit-disposable.txt";
    constexpr std::string_view text="Fate bounded draft edit disposable clone";
    Need(draft==folder/"bounded.draft.project.json"&&fs::is_directory(fs::symlink_status(folder))&&
         fs::canonical(folder)==folder&&fs::is_regular_file(fs::symlink_status(draft))&&
         fs::file_size(draft)>0&&fs::file_size(draft)<=1024U*1024U&&
         CanonicalSingleFile(draft,fs::file_size(draft))&&CanonicalSingleFile(dep,5391)&&
         CanonicalSingleFile(sentinel,text.size())&&ReadNativeSourceFile(sentinel)==text&&
         Digest(ReadNativeSourceFile(dep))==recipe_pin&&Digest(ReadNativeSourceFile(draft))==expected_sha&&
         (!mutation||expected_sha==initial_draft_pin),
         "Exact disposable generated draft, pinned Recipe and sentinel required for actual editor test.");
}
void WriteRecipe(const fs::path& file,std::string_view before,std::string_view after){
    Need(before.size()==5391&&after.size()==5391&&CanonicalSingleFile(file,before.size())&&
         ReadNativeSourceFile(file)==before,"Refuse writing a changed or noncanonical disposable Recipe.");
    std::ofstream f(file,std::ios::binary|std::ios::trunc);
    f.write(after.data(),static_cast<std::streamsize>(after.size()));f.close();
    Need(bool(f),"Could not modify isolated Recipe fixture.");
}
struct Restore{
    fs::path file;std::string bytes,changed;fs::file_time_type stamp;
    ~Restore(){try{
        // Do not overwrite an unexpected replacement, link or third-party
        // edit after our deliberate disposable-fixture challenge.
        WriteRecipe(file,changed,bytes);fs::last_write_time(file,stamp);
    }catch(...){}}
};
std::string VisibleText(std::string_view value){
    std::string out;for(unsigned char c:value)if(!std::isspace(c))out.push_back(char(c));return out;
}
bool Exists(const fs::path& p){return fs::exists(fs::symlink_status(p));}
#ifdef FATE_NATIVE_LOCAL_DRAFT_PARENT_UI_TEST
using DraftStamp=std::pair<std::string,fs::file_time_type>;
std::map<std::string,DraftStamp> DraftInventory(const fs::path& folder){
    Need(fs::is_directory(fs::symlink_status(folder))&&fs::canonical(folder)==folder,
         "Exact owned disposable draft directory required.");
    std::map<std::string,DraftStamp> result;
    std::uintmax_t bytes=0;
    for(const auto& entry:fs::recursive_directory_iterator(folder)){
        const auto path=entry.path();const auto kind=entry.symlink_status().type();
        if(kind==fs::file_type::directory)continue;
        Need(kind==fs::file_type::regular&&fs::canonical(path)==path&&fs::hard_link_count(path)==1&&
             fs::file_size(path)>0&&fs::file_size(path)<=128U*1024U*1024U&&
             result.size()<4096&&fs::file_size(path)<=512U*1024U*1024U-bytes,
             "Disposable draft inventory exceeds exact local bounds or contains a link.");
        bytes+=fs::file_size(path);
        result.emplace(path.lexically_relative(folder).generic_string(),
                       DraftStamp{Digest(ReadNativeSourceFile(path)),fs::last_write_time(path)});
    }
    return result;
}
#endif

bool TestUi(const char* input,const fs::path& recipe,std::string_view mode,
    const fs::path& external_draft={},std::string_view draft_sha={},const std::array<std::string,3>& alpha_digests={})
{
    const bool enabled=mode!="--absent",editing=mode=="--edit-negative"||mode=="--edit-distinct";
    const bool mutation=mode=="--edit-negative";
    const auto path=fs::absolute(fs::u8path(input));std::string error;
    if(enabled)GuardDisposable(fs::u8path(input),recipe);
    if(editing)GuardEditDisposable(fs::u8path(input),recipe,external_draft,draft_sha,mutation);
    auto edit=NativeEditSession::Open(input,error);Need(bool(edit),error);
    if(enabled)Need(edit->ProjectFile()==path&&edit->Project().recipe_sha256==recipe_pin,
        "Opened disposable fixture binding must match the exact pinned Recipe.");
    const auto source=ReadNativeSourceFile(path),recipe_bytes=ReadNativeSourceFile(recipe);
    const auto descriptor_time=fs::last_write_time(path),recipe_time=fs::last_write_time(recipe);
    const auto old_selected=edit->SelectedStep();const auto old_revision=edit->GeometryRevision();
    const auto old_scene=edit->Project().scene_runtime_sha256,old_recipe=edit->Project().recipe_sha256;
    const auto old_actor=edit->Project().character;const auto old_fidelity=edit->Project().active_fidelity;
    ImGui::CreateContext();
    try{
        {
            auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1600,1040};
            EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
            Need(gui.Initialize(),"Initialize actual Vulkan ImGui renderer.");
            Need(workspace.Initialize(),"Initialize actual Vulkan editor scene/actor renderer.");
            Need(composite.Resize(1600,1040),"Allocate actual Vulkan editor composite.");
            std::string drawn;
            const auto draw=[&](bool log=false){
                ImGui::NewFrame();
                if(log)ImGui::LogToBuffer(0);
                workspace.Draw();
                if(log){drawn=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}
                ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                const bool ok=gui.Submit(*ImGui::GetDrawData(),4,1600,1040);bgfx::frame();return ok;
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
            const auto item_id=[&](ImGuiWindow* w,ImGuiID id,const char* label,bool checkbox=false,bool strict_hover=false,bool expect_disabled=false){
                if(!w||!w->Active){std::cerr<<"Missing active window for "<<label<<'\n';return false;}
                const auto old=io.MousePos;
                ImGui::DebugLocateItem(id);
                if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Cannot locate "<<label<<'\n';return false;}
                const auto top=w->Pos,bottom=ImVec2{top.x+w->Size.x,top.y+w->Size.y};
                float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer){
                    if(strict_hover&&list!=ImGui::GetForegroundDrawList(w))continue;
                    if((v.col&0x00ffffffU)!=0x0000ff00U||v.pos.x<top.x-4||v.pos.x>bottom.x+4||
                       v.pos.y<top.y-4||v.pos.y>bottom.y+4||
                       (std::abs(v.pos.x-old.x)<4&&std::abs(v.pos.y-old.y)<4))continue;
                    x0=std::min(x0,v.pos.x);x1=std::max(x1,v.pos.x);
                    y0=std::min(y0,v.pos.y);y1=std::max(y1,v.pos.y);
                }
                if(!(x1>x0&&y1>y0)){std::cerr<<"No visible rectangle for "<<label<<'\n';return false;}
                const ImVec2 point{checkbox?x0+std::min(10.F,.5F*(x1-x0)):.5F*(x0+x1),.5F*(y0+y1)};
                if(!strict_hover){
                    if(!w->ClipRect.Contains(point)&&!std::string_view(w->Name).starts_with("##MainMenuBar"))return false;
                    return click(point); // exact original Create navigation
                }
                // Test-only readback. DebugLocate draws a rectangle AND a
                // line from the previous mouse; a visible bounding box alone
                // does not establish that the actual control is hit. Probe
                // only its visible intersection using real SDL pointer moves.
                // Pinned ImGui ItemHoverable records HoveredId even for a
                // disabled item. Never click another widget on a near miss.
                const auto clip=w->InnerClipRect;
                const float left=std::max(x0+3.F,clip.Min.x+1.F),right=std::min(x1-3.F,clip.Max.x-1.F);
                const float upper=std::max(y0+3.F,clip.Min.y+1.F),lower=std::min(y1-3.F,clip.Max.y-1.F);
                if(!(right>left&&lower>upper))return false;
                const float target_x=checkbox?std::min(left+8.F,right):left+.20F*(right-left);
                const ImVec2 points[]={{target_x,(upper+lower)*.5F},{(left+right)*.5F,(upper+lower)*.5F},
                    {target_x,upper+.25F*(lower-upper)},{target_x,lower-.25F*(lower-upper)}};
                for(const auto p:points){
                    if(!mouse(SDL_EVENT_MOUSE_MOTION,p))return false;
                    const auto& ctx=*ImGui::GetCurrentContext();
                    if(ctx.HoveredWindow!=w||ctx.HoveredId!=id)continue;
                    if(expect_disabled&&!ctx.HoveredIdIsDisabled){
                        std::cerr<<"Expected actual disabled control is enabled: "<<label<<'\n';return false;
                    }
                    return mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();
                }
                const auto& ctx=*ImGui::GetCurrentContext();
                std::cerr<<"Actual pointer target mismatch "<<label<<": expected="<<id<<" hovered="<<ctx.HoveredId
                         <<" active="<<ctx.ActiveId<<" scroll="<<w->Scroll.y<<" max="<<w->ScrollMax.y<<'\n';
                return false;
            };
            const auto item=[&](ImGuiWindow* w,const char* label,bool menu_bar=false,bool checkbox=false,bool strict_hover=false,bool expect_disabled=false){
                if(!w)return false;
                const auto id=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,w->ID)):w->GetID(label);
                return item_id(w,id,label,checkbox,strict_hover,expect_disabled);
            };
            const auto modal=[&](){return ImGui::FindWindowByName(editing?"Edit Unreviewed Bounded Actor Draft":"Create Bounded Actor Project Draft");};
            const auto file_menu=[&](){return item(ImGui::FindWindowByName("##MainMenuBar"),"File",true)&&draw(true);};
            const auto says=[&](std::string_view text){return VisibleText(drawn).find(VisibleText(text))!=std::string::npos;};
            const auto open=[&](){
                if(!file_menu())return false;
                const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
                return !popups.empty()&&item(popups.back().Window,editing?"Edit Unreviewed Bounded Actor Draft...":"Create Bounded Actor Project Draft...")&&draw()&&modal()&&modal()->Active;
            };
            const auto button=[&](const char* label,bool checkbox=false){return item(modal(),label,false,checkbox,editing);};
            const auto disabled_edit_button=[&](const char* label){return item(modal(),label,false,false,true,true);};
            const auto key=[&](SDL_Scancode sc,SDL_Keycode code,SDL_Keymod mod=SDL_KMOD_NONE){
                SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.scancode=sc;e.key.key=code;e.key.mod=mod;
                if(!QueueEditorInput(e,1)||!draw())return false;
                e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;return QueueEditorInput(e,1)&&draw();
            };
            const auto replace_text=[&](const char* value){
                if(!key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_CTRL))return false;
                SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
                return QueueEditorInput(e,1)&&draw()&&key(SDL_SCANCODE_RETURN,SDLK_RETURN)&&draw();
            };
            const auto child=[]()->ImGuiWindow*{
                for(auto* w:ImGui::GetCurrentContext()->Windows)
                    if(w->Active&&std::string_view(w->Name).find("Routed peer drafts")!=std::string_view::npos)return w;
                return nullptr;
            };
            const auto wheel=[&](float delta){
                auto* w=child();if(!w)return false;
                // Preserve the actual passing Create pointer location.
                const auto inner=w->InnerRect;
                const ImVec2 pos=editing?ImVec2{inner.Max.x-12.F,inner.Min.y+20.F}:
                    ImVec2{w->Pos.x+w->Size.x-25.F,w->Pos.y+35.F};
                if(!mouse(SDL_EVENT_MOUSE_MOTION,pos))return false;
                SDL_Event e{};e.type=SDL_EVENT_MOUSE_WHEEL;e.wheel.windowID=1;e.wheel.y=delta;
                return QueueEditorInput(e,1)&&draw()&&draw();
            };
            const auto int_id=[](ImGuiID seed,int n){return ImHashData(&n,sizeof(n),seed);};
            const auto row_item=[&](int row,const char* label,bool checkbox=false,int component=-1){
                // Actual ID stack for PushID(row), InputScalarN PushID(label),
                // PushID(component), InputScalar(""). No widget state edits.
                const auto locate=[&](){
                    auto* w=child();if(!w)return false;
                    auto id=ImHashStr(label,0,int_id(w->ID,row));
                    if(component>=0)id=ImHashStr("",0,int_id(id,component));
                    return item_id(w,id,label,checkbox,editing);
                };
                if(!editing){
                    // Exact previously accepted Create input traversal; the
                    // new Edit form's deeper child must not regress it.
                    for(unsigned attempt=0;attempt<12;++attempt){
                        if(locate())return true;
                        if(!wheel(attempt==0?8.F:-1.F))return false;
                    }
                    return false;
                }
                if(locate())return true;
                // The Edit row is taller than the old Create row (template,
                // provenance and extra confirmation). A fixed 12-attempt
                // scroll may end before a later peer's sole control. Traverse
                // the actual visible child's measured scroll range instead.
                // ImGui's pinned wheel step is trunc(min(5*FontRefSize,
                // .67*InnerRect height)); use half notches to sample overlap.
                auto* w=child();if(!w)return false;
                const float unit=std::floor(std::min(5.F*w->FontRefSize,.67F*w->InnerRect.GetHeight()));
                if(!(unit>=1.F&&std::isfinite(unit)&&std::isfinite(w->ScrollMax.y)))return false;
                if(w->Scroll.y>1.F){
                    const auto reset=std::ceil(w->ScrollMax.y/unit)+2.F;
                    if(!wheel(reset))return false;
                    w=child();if(!w||w->Scroll.y>1.F){
                        std::cerr<<"Roster scroll reset refused row "<<row<<" "<<label
                                 <<", actual scroll="<<(w?w->Scroll.y:-1.F)<<'\n';return false;
                    }
                }
                constexpr unsigned max_scroll_steps=128;
                for(unsigned attempt=0;attempt<max_scroll_steps;++attempt){
                    if(locate())return true;
                    w=child();if(!w)return false;
                    const float before=w->Scroll.y;
                    if(before>=w->ScrollMax.y-1.F)break;
                    if(!wheel(-.5F))return false;
                    w=child();if(!w||w->Scroll.y<=before){
                        std::cerr<<"Actual SDL roster scroll did not advance row "<<row<<" "<<label
                                 <<", before="<<before<<", after="<<(w?w->Scroll.y:-1.F)<<'\n';return false;
                    }
                }
                w=child();
                std::cerr<<"Exhausted actual roster scroll row "<<row<<" "<<label<<", actual scroll="
                         <<(w?w->Scroll.y:-1.F)<<" max="<<(w?w->ScrollMax.y:-1.F)<<'\n';
                return false;
            };
            const auto enter_row=[&](int row,const char* label,const char* value,int component=-1){
                return row_item(row,label,false,component)&&replace_text(value);
            };
            // Read the exact row's actual drawn text, not the retained form
            // buffer. Logging may include an offscreen row, or require scroll
            // when its heading and value were separated by the clip boundary.
            const auto observe_row=[&](int row,std::string_view expected){
                const auto match=[&](){
                    const auto log=VisibleText(drawn),header="Routedpeer"+std::to_string(row+1);
                    const auto pos=log.find(header);
                    if(pos==std::string::npos)return false;
                    const auto end=log.find("Routedpeer",pos+header.size());
                    return log.substr(pos,end==std::string::npos?end:end-pos).find(VisibleText(expected))!=std::string::npos;
                };
                if(draw(true)&&match())return true;
                auto* w=child();if(!w)return false;
                const float unit=std::floor(std::min(5.F*w->FontRefSize,.67F*w->InnerRect.GetHeight()));
                if(!(unit>=1.F&&std::isfinite(unit)&&std::isfinite(w->ScrollMax.y)))return false;
                if(w->Scroll.y>1.F&&!wheel(std::ceil(w->ScrollMax.y/unit)+2.F))return false;
                w=child();if(!w||w->Scroll.y>1.F)return false;
                for(unsigned step=0;step<128;++step){
                    if(!draw(true))return false;
                    if(match())return true;
                    w=child();if(!w||w->Scroll.y>=w->ScrollMax.y-.01F)break;
                    const auto before=w->Scroll.y;
                    if(!wheel(-.5F))return false;
                    w=child();if(!w||w->Scroll.y<=before)break;
                }
                std::cerr<<"Actual row "<<row<<" rendered value not observed: "<<expected<<'\n';
                return false;
            };
            const auto choose_sole=[&](int row){
                if(!editing){
                    if(!row_item(row,"Inspected sole material")||!draw(true)||!says("Fate_BaseBody_Neutral"))return false;
                    const auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
                    if(stack.size()<2||!stack.back().Window)return false;
                    auto* popup=stack.back().Window;
                    return item_id(popup,ImHashStr("Choose##SignedSole",0,int_id(popup->ID,0)),"actual inspected sole choice")&&draw(true);
                }
                if(!row_item(row,"Inspected sole material")){std::cerr<<"Edit sole control not hit, row "<<row<<'\n';return false;}
                if(!draw(true))return false;
                const auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
                if(stack.size()!=2||!stack.back().Window){
                    std::cerr<<"Edit sole popup not open, row "<<row<<" stack="<<stack.size()<<'\n';return false;
                }
                if(!says("Fate_BaseBody_Neutral")){std::cerr<<"Edit sole option absent, row "<<row<<'\n';return false;}
                auto* popup=stack.back().Window;
                if(!item_id(popup,ImHashStr("Choose##SignedSole",0,int_id(popup->ID,0)),"actual inspected sole choice",false,true)||!draw(true)){
                    std::cerr<<"Edit sole popup option not hit, row "<<row<<'\n';return false;
                }
                if(ImGui::GetCurrentContext()->OpenPopupStack.size()!=1){
                    std::cerr<<"Edit sole popup remained open, row "<<row<<'\n';return false;
                }
                return observe_row(row,"Exact sole material: Fate_BaseBody_Neutral");
            };
            const auto choose_template=[&](int row,const char* id){
                if(!row_item(row,"Existing source template")){std::cerr<<"Edit template control not hit, row "<<row<<'\n';return false;}
                if(!draw(true))return false;
                const auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
                if(stack.size()!=2||!stack.back().Window){
                    std::cerr<<"Edit template popup not open, row "<<row<<" stack="<<stack.size()<<'\n';return false;
                }
                if(!says(id)){std::cerr<<"Edit template option absent, row "<<row<<" id="<<id<<'\n';return false;}
                if(!item(stack.back().Window,id,false,false,true)||!draw(true)){
                    std::cerr<<"Edit template popup option not hit, row "<<row<<" id="<<id<<'\n';return false;
                }
                if(ImGui::GetCurrentContext()->OpenPopupStack.size()!=1){
                    std::cerr<<"Edit template popup remained open, row "<<row<<" id="<<id<<'\n';return false;
                }
                return observe_row(row,"{"+std::string(id)+"}Existing source template");
            };
            const auto unchanged_session=[&](){
                return edit->ProjectFile()==path&&workspace.Session().ProjectFile()==path&&
                       edit->Project().character==old_actor&&edit->Project().scene_runtime_sha256==old_scene&&
                       edit->Project().recipe_sha256==old_recipe&&edit->SelectedStep()==old_selected&&
                       edit->GeometryRevision()==old_revision&&edit->Project().active_fidelity==old_fidelity&&
                       !edit->IsDirty()&&!workspace.PlayRequested()&&ReadNativeSourceFile(path)==source&&fs::last_write_time(path)==descriptor_time;
            };
            const auto unchanged=[&](){return unchanged_session()&&ReadNativeSourceFile(recipe)==recipe_bytes&&fs::last_write_time(recipe)==recipe_time;};
            const auto dest_one=path.parent_path().parent_path()/(path.parent_path().filename().string()+".bounded-draft");
            const auto dest_four=path.parent_path().parent_path()/"candidate-four";
            const auto pending=[](const fs::path& d){return fs::path(d).concat(".fate-bounded-draft-pending");};
            const auto absent=[&](const fs::path& d){return !Exists(d)&&!Exists(pending(d));};
            const char* ack="I understand this is an UNREVIEWED draft of saved bound assets; the current editor stays open.";
            const auto candidate=[&](const fs::path& dest,unsigned count){
                const auto descriptor=dest/"bounded.draft.project.json";const auto bytes=descriptor.u8string();
                const std::string display(bytes.begin(),bytes.end());const std::string tag="UNREVIEWEDcandidatecontentSHA256:";
                const auto logged=VisibleText(drawn);const auto at=logged.find(tag);
                Need(says("UNREVIEWED draft created and validated as a candidate.")&&says("Candidate descriptor: "+display)&&
                     says("Actors: "+std::to_string(count)+"; exact bound dependency files:")&&at!=std::string::npos&&
                     Exists(descriptor)&&!Exists(pending(dest))&&unchanged(),"Actual candidate UI output and source unchanged.");
                const auto digest=logged.substr(at+tag.size(),64);
                const auto hex=[](std::string_view d){return d.size()==64&&std::ranges::all_of(d,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});};
                const std::string source_tag=editing?"UNREVIEWEDsourcedraftcontentSHA256:":"SavedsourceV1SHA256:",dependency_tag="exactbounddependencyfiles:";
                const auto sa=logged.find(source_tag),da=logged.find(dependency_tag);
                Need(hex(digest)&&sa!=std::string::npos&&da!=std::string::npos,"Actual displayed candidate/source fingerprint and dependency count.");
                const auto source_digest=logged.substr(sa+source_tag.size(),64);
                auto n=da+dependency_tag.size(),end=n;while(end<logged.size()&&logged[end]>='0'&&logged[end]<='9')++end;
                Need(hex(source_digest)&&end>n,"Actual displayed source identity/count.");
                std::cout<<(editing?"DRAFT_EDIT_UI_CANDIDATE ":"DRAFT_UI_CANDIDATE ")<<count<<' '<<digest<<' '<<source_digest<<' '<<logged.substr(n,end-n)<<'\n';
            };
            Need(draw()&&draw()&&draw()&&unchanged(),"Initial actual saved V1 editor.");
            const bool playable=workspace.CanPlay();
            if(!enabled){
                Need(file_menu()&&says("Fork Saved Project Revision")&&!says("Create Bounded Actor Project Draft")&&!says("Edit Unreviewed Bounded Actor Draft")&&unchanged(),
                     "Default-off File menu unexpectedly exposed draft creation.");
            }else if(editing){
                const auto destination=external_draft.parent_path().parent_path()/"candidate.revision";
                const auto draft_recipe=external_draft.parent_path()/"n129-selected-upper-front34.recipe.json";
                const auto draft_recipe_bytes=ReadNativeSourceFile(draft_recipe),draft_bytes=ReadNativeSourceFile(external_draft);
                const auto draft_stamp=fs::last_write_time(external_draft),draft_recipe_stamp=fs::last_write_time(draft_recipe);
                const auto draft_unchanged=[&](){return unchanged()&&ReadNativeSourceFile(external_draft)==draft_bytes&&
                    ReadNativeSourceFile(draft_recipe)==draft_recipe_bytes&&fs::last_write_time(external_draft)==draft_stamp&&
                    fs::last_write_time(draft_recipe)==draft_recipe_stamp;};
                const char* edit_ack="I understand Save As creates an UNREVIEWED revision; the opened draft and current editor stay unchanged.";
                const char* save="Save as new unreviewed draft";
                Need(absent(destination)&&open()&&draw(true)&&!says("Opened local draft:"),"Actual File edit entry opens without implicit source.");
                if(mutation){
                    Need(button("Local unreviewed draft descriptor")&&replace_text(path.string().c_str())&&
                         button("Open unreviewed draft for editing")&&draw(true)&&says("bounded.draft.project.json to open as UNREVIEWED")&&
                         !says("Opened local draft:")&&draft_unchanged(),"Actual ordinary V1 input refused by draft opener.");
                }
                Need(button("Local unreviewed draft descriptor")&&replace_text(external_draft.string().c_str())&&
                     button("Open unreviewed draft for editing")&&draw(true)&&draw(true)&&
                     says("Opened local draft: "+external_draft.string())&&says("UNREVIEWED source draft content SHA256: "+std::string(draft_sha))&&
                     says("Source templates: 4; bound dependency files:")&&says("Actor count: 4 (one player + 3 routed peers)")&&draft_unchanged(),
                     "Actual opened unreviewed source identity and roster count.");
                // Values are logged by the actual InputText/InputScalarN and
                // combo preview draw. Scroll the existing child to inspect
                // each complete visible prefilled row, not direct form state.
                const char* ids[]={"beta","alpha","gamma"};
                const char* start_tokens[]={"{-8.000}{-0.100}{-1.400}WorldstartXYZ(m)","{-4.000}{-0.100}{1.400}WorldstartXYZ(m)","{7.000}{-0.100}{-1.400}WorldstartXYZ(m)"};
                const char* goal_tokens[]={"{-10.800}{-0.100}{-1.400}WorldgoalXYZ(m)","{-6.800}{-0.100}{1.400}WorldgoalXYZ(m)","{7.000}{-0.100}{1.200}WorldgoalXYZ(m)"};
                for(int i=0;i<3;++i){
                    Need(wheel(30.F),"Scroll roster back to first row.");
                    bool found=false;
                    for(unsigned k=0;k<30&&!found;++k){
                        Need(draw(true),"Actual prefilled roster text draw.");
                        const auto log=VisibleText(drawn),header="Routedpeer"+std::to_string(i+1);
                        const auto pos=log.find(header);
                        if(pos!=std::string::npos){
                            const auto end=log.find("Routedpeer",pos+header.size());
                            const auto row=log.substr(pos,end==std::string::npos?end:end-pos);
                            const std::string id=ids[i];
                            found=row.find("{"+id+"}StablepeerID")!=std::string::npos&&
                                row.find("{"+id+"}Existingsourcetemplate")!=std::string::npos&&
                                row.find(start_tokens[i])!=std::string::npos&&row.find(goal_tokens[i])!=std::string::npos&&
                                row.find("Exactsolematerial:Fate_BaseBody_Neutral")!=std::string::npos;
                        }
                        if(!found)Need(wheel(-.5F),"Actual SDL scroll to prefilled row.");
                    }
                    Need(found,"Exact prefilled peer ID, template, world coordinates and sole not drawn.");
                }
                Need(disabled_edit_button(save)&&draw(true)&&absent(destination)&&draft_unchanged(),"Unacknowledged Save As was not blocked.");
                if(mutation){
                    Need(fs::create_directory(destination)&&fs::create_directory(destination/"sentinel"),"Occupied edit fixture setup.");
                    Need(button(edit_ack,true)&&button(save)&&draw(true)&&says("Draft destination already exists")&&
                         fs::is_directory(fs::symlink_status(destination/"sentinel"))&&fs::is_empty(destination/"sentinel")&&
                         !Exists(pending(destination))&&draft_unchanged(),"Actual occupied Save As refused.");
                    Need(fs::canonical(destination)==destination&&fs::canonical(destination/"sentinel")==destination/"sentinel"&&
                         fs::remove(destination/"sentinel")&&fs::remove(destination),"Occupied owned fixture cleanup.");
                    {
                        GuardEditDisposable(path,recipe,external_draft,draft_sha,true);
                        auto changed=draft_recipe_bytes;const auto space=changed.find(' ');
                        Need(space!=std::string::npos,"Exact stale challenge whitespace.");changed[space]='\t';
                        Restore restore{draft_recipe,draft_recipe_bytes,changed,draft_recipe_stamp};
                        WriteRecipe(draft_recipe,draft_recipe_bytes,changed);
                        Need(button(edit_ack,true)&&button(save)&&draw(true)&&says("Opened draft dependency changed")&&
                             absent(destination)&&unchanged(),"Actual stale draft Save As refused without changing active V1.");
                    }
                    Need(draft_unchanged()&&button("Cancel draft")&&draw()&&draw()&&unchanged()&&workspace.CanPlay()==playable,
                         "Cancel refused edit keeps source and active editor unchanged.");
                }else{
                    // Source templates alpha/beta have distinct actual
                    // technical GLBs. Retain alpha via route-beta, drop
                    // beta, retain gamma, add delta from primary.
                    Need(button(edit_ack,true)&&enter_row(0,"World goal XYZ (m)","-10.6",0)&&draw(true)&&
                         says("Select and confirm an existing source template")&&disabled_edit_button(save)&&absent(destination),
                         "Actual coordinate edit revoked confirmations and final acknowledgement.");
                    Need(enter_row(0,"Stable peer ID","route-beta"),"Actual existing peer rename.");
                    Need(choose_template(0,"alpha"),"Actual source alpha template selection and preview.");
                    Need(choose_sole(0),"Actual source alpha inspected sole selection and preview.");
                    Need(row_item(0,"Exact source template provenance")&&draw(true)&&
                         says("Manifest SHA256: "+alpha_digests[0])&&says("GLB SHA256: "+alpha_digests[1])&&
                         says("Material SHA256: "+alpha_digests[2]),"Actual selected template's exact source hashes not drawn.");
                    Need(row_item(0,"Exact source template provenance")&&row_item(0,"Confirm start world position",true)&&
                         row_item(0,"Confirm goal world position",true)&&row_item(0,"Confirm source template and sole",true),
                         "Actual edited route and template confirmed.");
                    Need(row_item(1,"Remove peer")&&draw(true)&&says("Actor count: 3 (one player + 2 routed peers)")&&
                         button("Add routed peer")&&draw(true)&&says("Actor count: 4 (one player + 3 routed peers)"),
                         "Actual remove unused row and add new peer.");
                    Need(enter_row(2,"Stable peer ID","delta"),"Actual new peer stable ID.");
                    Need(choose_template(2,"primary"),"Actual new peer selected source template preview.");
                    Need(choose_sole(2),"Actual new peer inspected sole selection.");
                    const char* start[]={"-4","-0.1","1.4"},*goal[]={"-6.6","-0.1","1.4"};
                    for(int k=0;k<3;++k)Need(enter_row(2,"World start XYZ (m)",start[k],k),"Actual new peer start coordinate.");
                    for(int k=0;k<3;++k)Need(enter_row(2,"World goal XYZ (m)",goal[k],k),"Actual new peer goal coordinate.");
                    Need(row_item(2,"Confirm start world position",true)&&row_item(2,"Confirm goal world position",true)&&
                         row_item(2,"Confirm source template and sole",true)&&draw(true)&&
                         disabled_edit_button(save)&&absent(destination)&&draft_unchanged(),"Edited complete rows still require fresh final acknowledgement.");
                    Need(button(edit_ack,true)&&button(save)&&draw(true),"Actual independent Save As.");
                    candidate(destination,4);
                    Need(draft_unchanged()&&button("Close draft")&&draw()&&draw()&&unchanged()&&workspace.CanPlay()==playable,
                         "Actual edit Save As retained prior draft and active V1; no launch.");
                }
            }else{
                Need(absent(dest_one)&&absent(dest_four)&&open()&&draw(true)&&says("Actor count: 1 (one player + 0 routed peers)"),"Actual default one-player draft.");
                Need(button("Create unreviewed draft")&&draw(true)&&absent(dest_one),"Unacknowledged draft created.");
                Need(fs::create_directory(dest_one)&&fs::create_directory(dest_one/"sentinel"),"Occupied challenge setup.");
                Need(button(ack,true)&&button("Create unreviewed draft")&&draw(true)&&says("Draft destination already exists")&&
                     fs::is_directory(fs::symlink_status(dest_one/"sentinel"))&&fs::is_empty(dest_one/"sentinel")&&!Exists(pending(dest_one))&&unchanged(),"Actual occupied draft refusal.");
                Need(fs::canonical(dest_one)==dest_one&&fs::canonical(dest_one/"sentinel")==dest_one/"sentinel"&&
                     fs::remove(dest_one/"sentinel")&&fs::remove(dest_one),"Occupied owned fixture cleanup.");
                Need(button(ack,true)&&button("Create unreviewed draft")&&draw(true),"Actual one-player draft create.");
                candidate(dest_one,1);
#ifdef FATE_NATIVE_LOCAL_DRAFT_PARENT_UI_TEST
                if(mode=="--preview-parent"){
                    // The real Create operator has just published this fresh
                    // exact sibling. No helper bypass: use the visible
                    // saved-result button and real SDL pointer/keyboard input.
                    const auto descriptor=dest_one/"bounded.draft.project.json";
                    const auto candidate_recipe=dest_one/"n129-selected-upper-front34.recipe.json";
                    const auto bytes=ReadNativeSourceFile(descriptor),fingerprint=Digest(bytes);
                    const auto initial=DraftInventory(dest_one);
                    const auto source_before=DraftInventory(path.parent_path());
                    constexpr auto check="Run Offscreen Local Draft Preview Check";
                    constexpr auto completed="Offscreen local draft check completed (CPU/Vulkan, child exited and reaped; saved draft revalidated).";
                    Need(playable&&workspace.MayClose()&&draw(true)&&says(check)&&
                         item(modal(),check,false,false,true)&&draw(true)&&
                         !workspace.MayClose()&&!workspace.CanPlay()&&!workspace.PlayRequested()&&
                         says("Offscreen local draft check running")&&unchanged(),
                         "Actual saved-result button must start occupied same-editor offscreen check.");
                    std::cout<<"DRAFT_PARENT_UI_BUSY "<<fingerprint<<' '<<::getpid()<<std::endl;
                    // Real global chords, while the result modal owns input.
                    // The starting ordinary editor is clean; this does not
                    // claim an actual nonempty Undo history or a rollback.
                    unsigned busy_chords=0;
                    const auto protected_key=[&](SDL_Scancode sc,SDL_Keycode code,SDL_Keymod mod){
                        if(!workspace.MayClose())++busy_chords;
                        return key(sc,code,mod)&&unchanged()&&!workspace.PlayRequested();
                    };
                    Need(protected_key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&
                         protected_key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&
                         protected_key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&
                         protected_key(SDL_SCANCODE_F8,SDLK_F8,SDL_KMOD_NONE)&&busy_chords>=1,
                         "Actual modal save/undo/redo/reload chords must retain ordinary project.");
                    std::cout<<"DRAFT_PARENT_UI_BUSY_CHORDS "<<busy_chords<<std::endl;
                    const auto deadline=SDL_GetTicks()+140000;
                    while(!workspace.MayClose()&&SDL_GetTicks()<deadline){
                        Need(draw(true)&&unchanged()&&!workspace.PlayRequested(),
                             "Actual occupied editor state changed while child runs.");
                        SDL_Delay(10);
                    }
                    Need(workspace.MayClose()&&draw(true)&&says(completed)&&
                         says("Still UNREVIEWED; no window, Play or production admission.")&&
                         says("UNREVIEWED candidate content SHA256: "+fingerprint)&&
                         DraftInventory(dest_one)==initial&&DraftInventory(path.parent_path())==source_before&&unchanged(),
                         "Actual strict same-editor receipt/reap and unchanged source/full draft inventory.");
                    std::cout<<"DRAFT_PARENT_UI_COMPLETED "<<fingerprint<<std::endl;
                    // Deliberate stale prelaunch challenge on the newly
                    // created, guarded disposable sibling only. Restore the
                    // exact same bytes and mtime; no existing user file write.
                    GuardDisposable(path,recipe);
                    Need(dest_one==path.parent_path().parent_path()/"saved-v1.bounded-draft"&&
                         fs::canonical(dest_one)==dest_one&&CanonicalSingleFile(descriptor,bytes.size())&&
                         ReadNativeSourceFile(descriptor)==bytes&&CanonicalSingleFile(candidate_recipe,5391)&&
                         Digest(ReadNativeSourceFile(candidate_recipe))==recipe_pin&&DraftInventory(dest_one)==initial,
                         "Refuse stale challenge outside exact fresh disposable candidate.");
                    {
                        const auto prior=ReadNativeSourceFile(candidate_recipe);auto changed=prior;
                        const auto space=changed.find(' ');Need(space!=std::string::npos,"Stale candidate Recipe whitespace.");
                        changed[space]='\t';
                        Restore restore{candidate_recipe,prior,changed,fs::last_write_time(candidate_recipe)};
                        WriteRecipe(candidate_recipe,prior,changed);
                        Need(item(modal(),check,false,false,true)&&draw(true)&&workspace.MayClose()&&
                             says("V2 dependency digest mismatch")&&!says(completed)&&unchanged()&&!workspace.PlayRequested(),
                             "Actual stale saved candidate must refuse before child launch or accepted result.");
                    }
                    Need(DraftInventory(dest_one)==initial&&DraftInventory(path.parent_path())==source_before&&
                         item(modal(),"Close draft",false,false,true)&&draw()&&draw()&&unchanged()&&workspace.CanPlay()==playable,
                         "Actual stale-refusal restore and close retain original ordinary editor.");
                    std::cout<<"DRAFT_PARENT_UI_STALE_REFUSED "<<fingerprint<<std::endl;
                }else
#endif
                {
                Need(button("Close draft")&&draw()&&draw()&&unchanged()&&workspace.CanPlay()==playable,"Original editor retained after one-player draft.");
                Need(open()&&button("New absolute sibling folder")&&replace_text(dest_four.string().c_str())&&button("Add routed peer")&&
                     draw(true)&&says("Confirm the start and goal of every routed peer"),"Actual new destination and blank route row.");
                Need(button(ack,true)&&button("Create unreviewed draft")&&draw(true)&&absent(dest_four)&&unchanged(),"Unconfirmed route was not blocked.");
                Need(row_item(0,"Remove peer")&&draw(true)&&says("Actor count: 1 (one player + 0 routed peers)")&&
                     button("Add routed peer")&&draw(),"Actual Remove peer and fresh Add.");
                Need(button("Inspect saved sole materials")&&draw(true)&&says("Inspected signed sole materials: 1"),"Actual existing signed sole inspection.");
                const char* ids[]={"beta","beta","gamma"};
                const char* starts[][3]={{"-8","-0.1","-1.4"},{"-4","-0.1","1.4"},{"7","-0.1","-1.4"}};
                const char* goals[][3]={{"-10.8","-0.1","-1.4"},{"-6.8","-0.1","1.4"},{"7","-0.1","1.2"}};
                for(int i=0;i<3;++i){
                    if(i)Need(button("Add routed peer")&&draw(),"Actual Add routed peer.");
                    Need(enter_row(i,"Stable peer ID",ids[i]),"Actual typed stable peer ID.");
                    for(int k=0;k<3;++k)Need(enter_row(i,"World start XYZ (m)",starts[i][k],k),"Actual numeric start component.");
                    Need(row_item(i,"Confirm start world position",true),"Actual start confirmation.");
                    for(int k=0;k<3;++k)Need(enter_row(i,"World goal XYZ (m)",goals[i][k],k),"Actual numeric route goal component.");
                    Need(row_item(i,"Confirm goal world position",true)&&choose_sole(i),"Actual goal confirmation and selected named sole.");
                }
                Need(button("Add routed peer")&&draw(true)&&says("Actor count: 4 (one player + 3 routed peers)")&&says("Peer IDs must be unique")&&
                     button(ack,true)&&button("Create unreviewed draft")&&absent(dest_four)&&unchanged(),"Duplicate stable ID gated actual GUI.");
                Need(enter_row(1,"Stable peer ID","alpha")&&draw(true)&&!says("Peer IDs must be unique"),"Actual duplicate corrected by editing row.");
                {
                    GuardDisposable(path,recipe);auto changed=recipe_bytes;
                    const auto space=changed.find(' ');Need(space!=std::string::npos,"Stale whitespace challenge.");changed[space]='\t';
                    Restore restore{recipe,recipe_bytes,changed,recipe_time};WriteRecipe(recipe,recipe_bytes,changed);
                    Need(button(ack,true)&&button("Create unreviewed draft")&&draw(true)&&says("Opened dependency changed")&&
                         absent(dest_four)&&unchanged_session(),"Actual stale opened dependency refusal.");
                }
                Need(unchanged(),"Restored deliberate stale challenge.");
                Need(button(ack,true)&&button("Create unreviewed draft")&&draw(true),"Actual four-owner draft create.");
                candidate(dest_four,4);
                Need(button("Close draft")&&draw()&&draw()&&unchanged()&&workspace.CanPlay()==playable,"Original editor retained and no launch.");
                }
            }
            bgfx::resetView(4);
        }
        ImGui::DestroyContext();
        auto cold=NativeEditSession::Open(input,error);
        Need(cold&&cold->Project().scene_runtime_sha256==old_scene&&cold->Project().recipe_sha256==old_recipe&&
             ReadNativeSourceFile(path)==source&&ReadNativeSourceFile(recipe)==recipe_bytes,
             "Independent source editor cold-open: "+error);
        std::cout<<"Actual SDL/Vulkan File/menu "<<(mode=="--preview-parent"?"one saved-draft parent offscreen check and stale refusal":editing?"edit and Save As unreviewed source template routes":enabled?"create-only unreviewed draft 1 and 4 actor routes":"default-off draft absent")
                 <<"; original editor retained. Offscreen UI, no live window or reviewed admission.\n";return true;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';if(ImGui::GetCurrentContext())ImGui::DestroyContext();return false;}
}
}
#ifdef FATE_NATIVE_LOCAL_DRAFT_PARENT_UI_TEST
int RunLocalDraftParentOperatorFixture(const char* source,const char* recipe)
{
    // This test mode lives inside the actual installed Editor executable.
    // No process or executable injection; only the known disposable clone.
    try{
        Need(source&&recipe,"Exact disposable source and Recipe required.");
        GuardDisposable(fs::u8path(source),fs::u8path(recipe));
        const auto temp=fs::u8path(source).parent_path().parent_path();
        Need(!Exists(temp/"saved-v1.bounded-draft")&&!Exists(temp/"saved-v1.bounded-draft.fate-bounded-draft-pending")&&
             !Exists(temp/"candidate-four")&&!Exists(temp/"candidate-four.fate-bounded-draft-pending"),
             "Same-editor parent test needs fresh owned candidate destinations.");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 3;}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;
    bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&TestUi(source,fs::u8path(recipe),"--preview-parent");}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();return ok?0:3;
}
#else
int main(int argc,char** argv)
{
    if(argc!=4&&argc!=6&&argc!=9)return 1;const std::string mode=argv[3];
    if((argc==4&&mode!="--create"&&mode!="--absent")||(argc==6&&mode!="--edit-negative")||
       (argc==9&&mode!="--edit-distinct"))return 1;
    const bool editing=argc>4;
    const auto draft=editing?fs::u8path(argv[4]):fs::path{};
    const std::string sha=editing?argv[5]:"";
    const std::array<std::string,3> alpha_digests=argc==9?std::array<std::string,3>{argv[6],argv[7],argv[8]}:std::array<std::string,3>{};
    try{
        if(mode=="--create")GuardDisposable(fs::u8path(argv[1]),fs::u8path(argv[2]));
        if(editing)GuardEditDisposable(fs::u8path(argv[1]),fs::u8path(argv[2]),draft,sha,mode=="--edit-negative");
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 3;}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&TestUi(argv[1],fs::u8path(argv[2]),mode,draft,sha,alpha_digests);}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();return ok?0:3;
}

#endif
