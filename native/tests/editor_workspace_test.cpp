#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>

#include <iostream>
#include <iterator>
#include <vector>
#include <filesystem>
#include <fstream>
#include <SDL3/SDL_mouse.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>
#include <utility>

namespace
{
bool VerifySceneCharacterAuthoringUi(const char* path,const char* manifest)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if(!edit||!edit->Project().character||!edit->Project().additional_actors.empty())
    {std::cerr<<error<<'\n';return false;}
    const auto original=ReadNativeSourceFile(path);
    const auto primary=edit->Project().character_runtime_sha256;
    const auto recipe=edit->Project().recipe_sha256;
    auto position=edit->Project().character_position;position[0]+=2.F;
    ImGui::CreateContext();
    const bool ok=[&]{
        auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;io.DisplaySize={1280,760};
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        SceneViewportTarget composite;
        if(!gui.Initialize()||!workspace.Initialize()||!composite.Resize(1280,760))return false;
        const auto draw=[&]{
            ImGui::NewFrame();workspace.Draw();ImGui::Render();
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            const bool result=gui.Submit(*ImGui::GetDrawData(),4,1280,760);
            bgfx::frame();return result;
        };
        const auto mouse=[&](SDL_EventType type,const ImVec2& p){
            SDL_Event e{};e.type=type;
            if(type==SDL_EVENT_MOUSE_MOTION)
            {e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
            else{e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
            return QueueEditorInput(e,1)&&draw();
        };
        const auto click=[&](const ImVec2& p){
            return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&
                mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();
        };
        // Pinned ImGui's real debug-locate hook emits a green rectangle around
        // the matching item ID. Use its submitted geometry for SDL interaction,
        // not brittle pixel coordinates or a test-only editor control.
        const auto click_item=[&](ImGuiWindow* window,const char* label,bool menu_bar=false){
            if(!window||!window->Active)return false;
            const auto target=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,window->ID)):window->GetID(label);
            const auto old_mouse=io.MousePos;
            ImGui::DebugLocateItem(target);
            if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0)
            {std::cerr<<"Could not locate real ImGui item: "<<label<<'\n';return false;}
            const auto top=window->Pos,bottom=ImVec2{top.x+window->Size.x,top.y+window->Size.y};
            float min_x=INFINITY,min_y=INFINITY,max_x=-INFINITY,max_y=-INFINITY;
            for(const auto* list:ImGui::GetDrawData()->CmdLists)
                for(const auto& v:list->VtxBuffer)
                {
                    if((v.col&0x00ffffffU)!=0x0000ff00U)continue;
                    if(v.pos.x<top.x-4.F||v.pos.x>bottom.x+4.F||v.pos.y<top.y-4.F||v.pos.y>bottom.y+4.F)continue;
                    if(std::abs(v.pos.x-old_mouse.x)<4.F&&std::abs(v.pos.y-old_mouse.y)<4.F)continue;
                    min_x=std::min(min_x,v.pos.x);max_x=std::max(max_x,v.pos.x);
                    min_y=std::min(min_y,v.pos.y);max_y=std::max(max_y,v.pos.y);
                }
            if(!(max_x>min_x&&max_y>min_y))
            {std::cerr<<"No visible item rectangle for "<<label<<'\n';return false;}
            return click({(min_x+max_x)*.5F,(min_y+max_y)*.5F});
        };
        const auto modal=[](const char* name){return ImGui::FindWindowByName(name);};
        const auto open_add=[&]{
            if(!click_item(modal("##MainMenuBar"),"Actor",true))return false;
            const auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
            if(popups.empty()||!click_item(popups.back().Window,"Add Scene Character...")||!draw())return false;
            auto* bind=modal("Bind Additional Scene Character");
            return bind&&bind->Active;
        };
        const auto unchanged=[&]{
            return edit->Project().additional_actors.empty()&&workspace.SelectedSceneCharacterId().empty()&&
                !edit->IsDirty()&&edit->Project().character_runtime_sha256==primary&&
                edit->Project().recipe_sha256==recipe&&ReadNativeSourceFile(path)==original;
        };
        if(!draw()||!draw()||!draw()||!open_add()||
            !click_item(modal("Bind Additional Scene Character"),"Cancel")||!unchanged()||
            !open_add()||!click_item(modal("Bind Additional Scene Character"),"##CookedAssetManifest"))return false;
        SDL_Event typing{};typing.type=SDL_EVENT_TEXT_INPUT;typing.text.windowID=1;
        typing.text.text=manifest;
        if(!QueueEditorInput(typing,1)||!draw()||!draw()||
            !click_item(modal("Bind Additional Scene Character"),"Bind and Save Project")||!draw()||!draw())return false;

        const auto peer_bound=ReadNativeSourceFile(path);
        const auto& actors=edit->Project().additional_actors;
        if(actors.size()!=1||actors.front().id!="scene_2"||actors.front().binding.character_position!=position||
            actors.front().binding.character_runtime_sha256==primary||workspace.SelectedSceneCharacterId()!="scene_2"||
            !workspace.CanPlay()||edit->IsDirty()||edit->Project().recipe_sha256!=recipe||peer_bound==original)return false;
        auto cold=NativeEditSession::Open(path,error);
        if(!cold||cold->Project().additional_actors.size()!=1||
            cold->Project().additional_actors.front().id!="scene_2")return false;
        auto open_remove=[&]{
            return click_item(modal("Inspector"),"Remove Scene Character...")&&draw()&&
                modal("Remove Additional Scene Character")&&modal("Remove Additional Scene Character")->Active;
        };
        if(!open_remove()||!click_item(modal("Remove Additional Scene Character"),"Cancel")||
            ReadNativeSourceFile(path)!=peer_bound||edit->Project().additional_actors.size()!=1||
            !open_remove()||!click_item(modal("Remove Additional Scene Character"),"Remove and Save Project")||
            !draw()||!unchanged())return false;
        cold=NativeEditSession::Open(path,error);
        return cold&&cold->Project().additional_actors.empty()&&cold->Project().recipe_sha256==recipe;
    }();
    ImGui::DestroyContext();
    if(ok)std::cout<<"Actual native UI: added a cooked scene character via Actor menu and SDL input, selected it, cold reopened, cancelled remove, and removed only the scene binding.\n";
    return ok;
}

bool VerifyStaticActorGroundSnapUi(const char* path)
{
    const auto fail=[](const std::string& stage){std::cerr<<"Ground snap UI: "<<stage<<'\n';return false;};
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if(!edit||edit->Project().additional_actors.size()!=1)return fail("open bound original fixture: "+error);
    const auto initial=ReadNativeSourceFile(path);
    const auto actor=edit->Project().additional_actors.front();
    const auto old=actor.binding.character_position;
    const auto expected=edit->SuggestAdditionalActorGroundPlacement(actor.id,old,error);
    if(!expected||*expected==old)return fail("compute expected read-only ground draft: "+error);
    ImGui::CreateContext();
    const bool ok=[&]{
        auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;io.DisplaySize={1280,760};
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        SceneViewportTarget composite;
        if(!gui.Initialize())return fail("initialize ImGui renderer");
        if(!workspace.Initialize())return fail("prepare actual editor scene");
        if(!composite.Resize(1280,760))return fail("resize editor composite");
        const auto draw=[&]{
            ImGui::NewFrame();workspace.Draw();ImGui::Render();
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            const bool result=gui.Submit(*ImGui::GetDrawData(),4,1280,760);
            bgfx::frame();return result;
        };
        const auto mouse=[&](SDL_EventType type,const ImVec2& p){
            SDL_Event e{};e.type=type;
            if(type==SDL_EVENT_MOUSE_MOTION)
            {e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
            else{e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
            return QueueEditorInput(e,1)&&draw();
        };
        const auto click=[&](const ImVec2& p){
            return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&
                mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();
        };
        // Pinned ImGui's real debug-locate hook emits a green rectangle around
        // the matching item ID. Use its submitted geometry for SDL interaction,
        // not brittle pixel coordinates or a test-only editor control.
        const auto click_item=[&](ImGuiWindow* window,const char* label,bool menu_bar=false){
            if(!window||!window->Active)return fail(std::string("missing/inactive native window for item: ")+label);
            const auto target=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,window->ID)):window->GetID(label);
            const auto old_mouse=io.MousePos;
            ImGui::DebugLocateItem(target);
            if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0)
            {std::cerr<<"Could not locate real ImGui item: "<<label<<'\n';return false;}
            const auto top=window->Pos,bottom=ImVec2{top.x+window->Size.x,top.y+window->Size.y};
            float min_x=INFINITY,min_y=INFINITY,max_x=-INFINITY,max_y=-INFINITY;
            for(const auto* list:ImGui::GetDrawData()->CmdLists)
                for(const auto& v:list->VtxBuffer)
                {
                    if((v.col&0x00ffffffU)!=0x0000ff00U)continue;
                    if(v.pos.x<top.x-4.F||v.pos.x>bottom.x+4.F||v.pos.y<top.y-4.F||v.pos.y>bottom.y+4.F)continue;
                    if(std::abs(v.pos.x-old_mouse.x)<4.F&&std::abs(v.pos.y-old_mouse.y)<4.F)continue;
                    min_x=std::min(min_x,v.pos.x);max_x=std::max(max_x,v.pos.x);
                    min_y=std::min(min_y,v.pos.y);max_y=std::max(max_y,v.pos.y);
                }
            if(!(max_x>min_x&&max_y>min_y))
            {std::cerr<<"No visible item rectangle for "<<label<<'\n';return false;}
            return click({(min_x+max_x)*.5F,(min_y+max_y)*.5F});
        };
        if(!draw()||!draw()||!draw())return fail("draw initial actual native workspace");
        const auto label="Character ("+actor.id+")";
        if(!click_item(ImGui::FindWindowByName("Scene Hierarchy"),label.c_str())||!draw())
            return fail("select actor through actual Scene Hierarchy");
        if(workspace.SelectedSceneCharacterId()!=actor.id)return fail("wrong selected stable scene actor ID");
        if(!click_item(ImGui::FindWindowByName("Inspector"),"Snap draft Y to ground"))
            return fail("click real snap draft button");
        if(ReadNativeSourceFile(path)!=initial||edit->Project().additional_actors.front().binding.character_position!=old)
            return fail("draft-only click published a descriptor");
        if(!click_item(ImGui::FindWindowByName("Inspector"),"Apply actor placement")||!draw())
            return fail("click real Apply placement button");
        auto cold=NativeEditSession::Open(path,error);
        if(!cold||cold->Project().additional_actors.size()!=1)return fail("cold reopen after Apply: "+error);
        const auto& placed=cold->Project().additional_actors.front();
        if(placed.id!=actor.id||placed.binding.character_position!=*expected||placed.yaw_degrees!=actor.yaw_degrees||
            placed.binding.character_runtime_sha256!=actor.binding.character_runtime_sha256)
            return fail("cold Apply did not preserve ID, XZ/yaw, body digest and expected snapped Y");
        auto restored=cold->ConfigureAdditionalActorPlacement(actor.id,old,actor.yaw_degrees,error);
        if(!restored||ReadNativeSourceFile(path)!=initial)return fail("manual original Y exact restore: "+error);
        return true;
    }();
    ImGui::DestroyContext();
    if(ok)std::cout<<"Actual native UI: explicit ground-snap draft button changed no file, Apply saved exact Y, cold reopen and manual restore passed.\n";
    return ok;
}

bool VerifyOpenProject(const char* street,const char* second)
{
    namespace fs=std::filesystem;
    const auto read=[](const fs::path& p) {
        std::ifstream input(p,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),{});
    };
    const auto original_street=read(street),original_second=read(second);
    if (original_street.empty() || original_second.empty()) return false;
    const auto street_folder=fs::canonical(street).parent_path();
    auto edit=NativeEditSession::StartScreen();
    ImGui::CreateContext();
    const bool ok=[&] {
        auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;io.DisplaySize={1280,720};
        EditorImguiRenderer gui;
        EditorWorkspace workspace(edit);
        SceneViewportTarget composite;
        if (!gui.Initialize() || !workspace.Initialize()) return false;
        const auto draw=[&] {
            ImGui::NewFrame();workspace.Draw();ImGui::Render();
            if (!composite.Resize(1280,720)) return false;
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            const bool ok=gui.Submit(*ImGui::GetDrawData(),4,1280,720);
            bgfx::frame();return ok;
        };
        std::string error;
        if (!draw() || edit.HasSource() || workspace.CanPlay() ||
            workspace.OpenProject(street_folder/"missing-project.json",error) || error.empty() || edit.HasSource() ||
            !workspace.OpenProject(street_folder,error) || !edit.HasSource() || !workspace.CanPlay() ||
            edit.ProjectFolder()!=street_folder || edit.Project().static_instances.empty() || !draw() || !draw()) return false;
        auto recipe=edit.Project().recipe_sha256;
        const auto instance=edit.Project().static_instances.back();
        auto position=instance.position;position[0]+=.25F;
        if (!edit.MoveStaticInstance(instance.id,position,error) || !edit.IsDirty() ||
            workspace.OpenProject(second,error) || error.empty() || !edit.IsDirty() || edit.ProjectFolder()!=street_folder ||
            !edit.Undo(&error) || edit.IsDirty() || !draw()) return false;
        // Existing JSON that is not a Project must exercise schema rejection,
        // not just the filesystem check. It is also not writable by Open.
        const auto invalid=fs::path(second).parent_path()/"navigation.recipe.json";
        const auto original_invalid=read(invalid);
        if (original_invalid.empty() || workspace.OpenProject(invalid,error) || error.empty() ||
            edit.Project().recipe_sha256!=recipe || edit.ProjectFolder()!=street_folder || !draw() ||
            !workspace.OpenProject(second,error) || edit.ProjectFolder()!=fs::canonical(second).parent_path() ||
            !edit.Project().static_instances.empty() || !draw() || !workspace.OpenProject(street,error) ||
            edit.Project().recipe_sha256!=recipe || edit.IsDirty() || !workspace.SelectedStaticId().empty() ||
            !workspace.CanPlay() || !draw() || !draw() || read(invalid)!=original_invalid) return false;
        return read(street)==original_street && read(second)==original_second;
    }();
    ImGui::DestroyContext();
    if (ok) std::cout<<"Open Project: startup, directory, file, invalid schema, dirty protection, Undo, switching and read-only source verified on Vulkan.\n";
    return ok;
}

bool VerifyDockWorkspace(const char* path)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if (!edit || edit->Project().static_instances.empty()) return false;
    const auto initial=edit->Project().recipe_sha256;
    std::optional<EditorWorkspace::PresentationState> presentation;
    std::string layout;
    CameraPlacement previous_camera;
    ImGui::CreateContext();
    const bool ok=[&] {
        auto& io=ImGui::GetIO(); io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr; io.DisplaySize={1280,720};
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        SceneViewportTarget composite;
        if (!gui.Initialize() || !workspace.Initialize()) return false;
        struct ImageRect { float left{},top{},right{},bottom{}; } image;
        const auto draw=[&] {
            ImGui::NewFrame(); workspace.Draw(); ImGui::Render();
            auto w=std::uint16_t(io.DisplaySize.x),h=std::uint16_t(io.DisplaySize.y);
            if (!composite.Resize(w,h)) return false;
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            if (!gui.Submit(*ImGui::GetDrawData(),4,w,h)) return false;
            image={};
            for (const auto* list : ImGui::GetDrawData()->CmdLists)
                for (const auto& cmd : list->CmdBuffer)
                {
                    const auto id=cmd.GetTexID();
                    const auto payload=id&0xffff;
                    if (!payload || !cmd.ElemCount) continue;
                    const bgfx::TextureHandle handle{static_cast<std::uint16_t>(payload-1)};
                    if (EditorImguiRenderer::TextureId(handle,true)!=id) continue;
                    image={INFINITY,INFINITY,-INFINITY,-INFINITY};
                    for (unsigned i=0;i<cmd.ElemCount;++i)
                    {
                        const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+i]];
                        image.left=std::min(image.left,v.pos.x);image.right=std::max(image.right,v.pos.x);
                        image.top=std::min(image.top,v.pos.y);image.bottom=std::max(image.bottom,v.pos.y);
                    }
                }
            bgfx::frame(); return true;
        };
        const auto docked=[&] {
            const auto* scene=ImGui::FindWindowByName("Fate Scene");
            const auto* hierarchy=ImGui::FindWindowByName("Scene Hierarchy");
            const auto* inspector=ImGui::FindWindowByName("Inspector");
            if (!scene || !hierarchy || !inspector || !scene->DockNode || !hierarchy->DockNode || !inspector->DockNode ||
                scene->DockId==hierarchy->DockId || hierarchy->DockId==inspector->DockId ||
                scene->DockId==inspector->DockId) return false;
            return image.right-image.left>260.F && image.bottom-image.top>100.F &&
                image.right<=hierarchy->Pos.x+1.F &&
                hierarchy->Pos.y+hierarchy->Size.y<=inspector->Pos.y+2.F;
        };
        if (!draw() || !draw() || !draw() || !docked())
        {
            std::cerr<<"Failed actual dock layout or viewport image.\n";return false;
        }
        const auto* presentation_window=ImGui::FindWindowByName("Presentation");
        const auto* inspector_window=ImGui::FindWindowByName("Inspector");
        if (!presentation_window || !inspector_window || presentation_window->DockId!=inspector_window->DockId ||
            image.bottom-image.top<440.F)
        {
            std::cerr<<"Presentation controls did not leave sufficient space for the scene: height="<<image.bottom-image.top<<"\n";
            return false;
        }
        const auto original=ImGui::FindWindowByName("Scene Hierarchy");
        const auto position=original->Pos;
        const auto click=[&](float x,float y) {
            SDL_Event e{};e.type=SDL_EVENT_MOUSE_MOTION; e.motion.windowID=1;e.motion.x=x;e.motion.y=y;
            if (!QueueEditorInput(e,1) || !draw()) return false;
            e={};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.windowID=1;e.button.x=x;e.button.y=y;e.button.button=SDL_BUTTON_LEFT;
            if (!QueueEditorInput(e,1) || !draw()) return false;
            e.type=SDL_EVENT_MOUSE_BUTTON_UP;
            return QueueEditorInput(e,1) && draw();
        };
        // Click the real File menu and its Open Project item. The wide
        // menu uses the same native transactional modal as the compact button.
        const auto* menu_bar=ImGui::FindWindowByName("##MainMenuBar");
        if (!menu_bar || !menu_bar->Active || !click(18,8) || !click(85,51) || !draw()) return false;
        const auto* open_modal=ImGui::FindWindowByName("Open Existing Project");
        if (!open_modal || !open_modal->Active ||
            !click(open_modal->Pos.x+76.F,open_modal->Pos.y+98.F) || !draw() ||
            edit->Project().recipe_sha256!=initial || edit->IsDirty())
        {
            std::cerr<<"Native File menu Open/Cancel failed.\n";return false;
        }
        const std::string id=edit->Project().static_instances.back().id;
        // Relative coordinates of the actual filter and first result in the
        // pinned ImGui hierarchy; not coordinates of a fabricated panel.
        if (!click(position.x+70,position.y+94)) return false;
        SDL_Event typing{};typing.type=SDL_EVENT_TEXT_INPUT;typing.text.windowID=1;typing.text.text=id.c_str();
        if (!QueueEditorInput(typing,1) || !draw() || !draw() ||
            !click(position.x+70,position.y+113) || workspace.SelectedStaticId()!=id || edit->IsDirty())
        {
            std::cerr<<"Actual hierarchy filter/select did not select "<<id<<" (got "<<workspace.SelectedStaticId()<<").\n";
            return false;
        }
        // Menu commands must operate on the same undo history as the
        // toolbar, not merely dismiss the popup or mutate a separate model.
        const auto original_position=edit->Project().static_instances.back().position;
        auto altered=original_position;altered[0]+=.25F;
        if (!edit->MoveStaticInstance(id,altered,error) || !draw() ||
            !click(69,8) || !click(74,33) || !draw() || !draw() ||
            edit->Project().static_instances.back().position!=original_position || edit->IsDirty())
        {
            std::cerr<<"Native Edit menu Undo failed.\n";return false;
        }
        if (!click(69,8) || !click(74,50) || !draw() || !draw() ||
            edit->Project().static_instances.back().position!=altered || !edit->IsDirty() ||
            !click(69,8) || !click(74,33) || !draw() || !draw() ||
            edit->Project().static_instances.back().position!=original_position || edit->IsDirty())
        {
            std::cerr<<"Native Edit menu Redo or second Undo failed.\n";return false;
        }
        const auto press=[&](SDL_Scancode scancode,SDL_Keycode keycode) {
            SDL_Event key{};key.type=SDL_EVENT_KEY_DOWN;key.key.windowID=1;key.key.scancode=scancode;key.key.key=keycode;
            if (!QueueEditorInput(key,1) || !draw()) return false;
            key.type=SDL_EVENT_KEY_UP;
            return QueueEditorInput(key,1) && draw() && draw();
        };
        if (!press(SDL_SCANCODE_F7,SDLK_F7) || !workspace.CapturePresentation().outline ||
            !press(SDL_SCANCODE_F12,SDLK_F12) || !workspace.CapturePresentation().actor_light)
        {
            std::cerr<<"Detached Presentation keyboard access failed.\n";return false;
        }
        const auto no_horizontal_clip=[&] {
            const auto* window=ImGui::FindWindowByName("Presentation");
            if (!window || !window->DockNode || window->Hidden) return false;
            const float visible=window->InnerRect.GetWidth()-2.F*window->WindowPadding.x;
            if (window->ContentSize.x>visible+3.F)
            {
                std::cerr<<"Presentation content wider than visible dock: "<<window->ContentSize.x
                         <<" / "<<visible<<" px."<<'\n';
                return false;
            }
            return true;
        };
        if (!draw() || !draw() || !no_horizontal_clip()) return false;
        // Keep the rest of the docking test focused on geometry and selection.
        io.DisplaySize={1500,900};
        if (!draw() || !draw() || !draw()) return false;
        const auto* left_hierarchy=ImGui::FindWindowByName("Scene Hierarchy");
        const auto* wide_scene=ImGui::FindWindowByName("Fate Scene");
        const auto* right_inspector=ImGui::FindWindowByName("Inspector");
        if (!left_hierarchy || !wide_scene || !right_inspector ||
            left_hierarchy->Pos.x+left_hierarchy->Size.x>wide_scene->Pos.x+2.F ||
            wide_scene->Pos.x+wide_scene->Size.x>right_inspector->Pos.x+2.F ||
            image.right-image.left<380.F) return false;
        io.DisplaySize={1000,600};
        if (!draw() || !draw() || !draw() || !docked() || workspace.SelectedStaticId()!=id ||
            edit->Project().recipe_sha256!=initial || edit->IsDirty())
        {
            std::cerr<<"Resized dock or selection state failed.\n";return false;
        }
        // Both open sections must fit in the narrower stacked sidebar too.
        if (!press(SDL_SCANCODE_F7,SDLK_F7) || !press(SDL_SCANCODE_F7,SDLK_F7) ||
            !workspace.CapturePresentation().outline || !workspace.CapturePresentation().actor_light ||
            !draw() || !draw() || !no_horizontal_clip()) return false;
        // Capture a real editor camera and selection after SDL input, then
        // reinitialize the workspace and ImGui like actual Play/Stop.
        SDL_Event key{};key.type=SDL_EVENT_KEY_DOWN;key.key.windowID=1;key.key.scancode=SDL_SCANCODE_F10;key.key.key=SDLK_F10;
        if (!QueueEditorInput(key,1) || !draw()) return false;
        key.type=SDL_EVENT_KEY_UP;
        if (!QueueEditorInput(key,1) || !draw() || !workspace.ObservationCamera().follow) return false;
        previous_camera=workspace.ObservationCamera();
        presentation=workspace.CapturePresentation();
        std::size_t length{};
        const char* saved=ImGui::SaveIniSettingsToMemory(&length);
        layout.assign(saved,length);
        std::cout<<"Actual native ImGui docking rendered independent hierarchy, Inspector and scene. SDL filter/select and resize retained the live viewport and selection.\n";
        return presentation->selected_static==id && std::string(presentation->hierarchy_filter.data())==id;
    }();
    ImGui::DestroyContext();
    if (!ok || !presentation) return false;
    ImGui::CreateContext();
    const bool resumed=[&] {
        auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;io.DisplaySize={1000,600};
        ImGui::LoadIniSettingsFromMemory(layout.data(),layout.size());
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        SceneViewportTarget composite;
        if (!gui.Initialize() || !workspace.Initialize() || !workspace.RestorePresentation(*presentation) ||
            !composite.Resize(1000,600)) return false;
        const auto draw=[&] {
            ImGui::NewFrame();workspace.Draw();ImGui::Render();
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            if (!gui.Submit(*ImGui::GetDrawData(),4,1000,600)) return false;
            bgfx::frame();return true;
        };
        if (!draw() || !draw() || !draw()) return false;
        auto state=workspace.CapturePresentation();
        auto camera=workspace.ObservationCamera();
        const auto* h=ImGui::FindWindowByName("Scene Hierarchy");
        const auto* i=ImGui::FindWindowByName("Inspector");
        if (!h || !i || !h->DockNode || !i->DockNode || h->DockId==i->DockId ||
            state.selected_static!=presentation->selected_static ||
            state.hierarchy_filter!=presentation->hierarchy_filter ||
            camera.eye!=previous_camera.eye || camera.target!=previous_camera.target || !camera.follow ||
            !state.hierarchy || !state.inspector ||
            state.active_side_tab!=presentation->active_side_tab || edit->IsDirty() ||
            edit->Project().recipe_sha256!=initial) return false;
        auto different=*presentation;different.project+=".wrong";
        if (workspace.RestorePresentation(different) || workspace.SelectedStaticId()!=state.selected_static) return false;
        // A closed panel remains closed rather than being reopened by default docking.
        state.inspector=false;
        if (!workspace.RestorePresentation(state) || !draw() || workspace.CapturePresentation().inspector) return false;
        std::cout<<"Recreated workspace retains exact camera, static selection, filter and docking; closed Inspector stays closed; wrong Project rejected.\n";
        return true;
    }();
    ImGui::DestroyContext();
    return resumed;
}

bool VerifyObservationCamera(const char* path,bool motion_test=false,bool light_test=false)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if (!edit || !edit->Project().character || edit->Project().bricks.empty())
    {
        std::cerr << "Observation editor could not open the actor project: " << error << '\n';
        return false;
    }
    const auto room=edit->Project().scene_runtime_sha256, recipe=edit->Project().recipe_sha256;
    const auto original_door=edit->Project().bricks.front().position;
    ImGui::CreateContext();
    const auto verify=[&] {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io=ImGui::GetIO();
        io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;
        io.DisplaySize={720,460};
        SceneViewportTarget composite;
        if (!gui.Initialize()) { std::cerr << "Editor UI GPU initialization failed.\n"; return false; }
        if (!workspace.Initialize()) { std::cerr << "Editor scene GPU initialization failed.\n"; return false; }

        struct Panel { float x{},y{},right{},bottom{}; bgfx::TextureHandle texture=BGFX_INVALID_HANDLE; };
        Panel panel;
        const auto draw=[&] (std::vector<std::uint32_t>* pixels=nullptr) {
            ImGui::NewFrame();
            workspace.Draw();
            ImGui::Render();
            panel={};
            auto w=std::uint16_t(io.DisplaySize.x),h=std::uint16_t(io.DisplaySize.y);
            if (!composite.Resize(w,h)) return false;
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            if (!gui.Submit(*ImGui::GetDrawData(),4,w,h)) return false;
            for (const auto* list : ImGui::GetDrawData()->CmdLists)
            for (const auto& cmd : list->CmdBuffer)
            {
                const auto id=cmd.GetTexID();
                const auto payload=id&0xffff;
                if (!payload) continue;
                const bgfx::TextureHandle handle{static_cast<std::uint16_t>(payload-1)};
                if (EditorImguiRenderer::TextureId(handle,true)!=id || !cmd.ElemCount) continue;
                float left=INFINITY,top=INFINITY,right=-INFINITY,bottom=-INFINITY;
                for (unsigned k=0;k<cmd.ElemCount;++k)
                {
                    const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                    left=std::min(left,v.pos.x); right=std::max(right,v.pos.x);
                    top=std::min(top,v.pos.y); bottom=std::max(bottom,v.pos.y);
                }
                panel={left,top,right,bottom,handle};
            }
            if (!pixels) { bgfx::frame(); return true; }
            if (!bgfx::isValid(panel.texture)) { std::cerr << "No tagged viewport texture to capture.\n"; return false; }
            w=std::uint16_t(panel.right-panel.x); h=std::uint16_t(panel.bottom-panel.y);
            if (!w || !h) return false;
            const auto copy=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
                BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
            if (!bgfx::isValid(copy)) return false;
            bgfx::blit(5,{.handle=copy},{.handle=panel.texture});
            bgfx::frame();
            pixels->resize(std::size_t(w)*h);
            const auto ready=bgfx::read({.handle=copy},pixels->data());
            if (ready!=UINT32_MAX) while (bgfx::frame()<ready) {}
            bgfx::destroy(copy);
            return ready!=UINT32_MAX;
        };
        const auto key=[&] (SDL_Scancode code,SDL_Keycode keycode,SDL_Keymod mod=SDL_KMOD_NONE) {
            SDL_Event e{};
            e.type=SDL_EVENT_KEY_DOWN; e.key.windowID=1; e.key.scancode=code; e.key.key=keycode; e.key.mod=mod;
            if (!QueueEditorInput(e,1) || !draw()) return false;
            e.type=SDL_EVENT_KEY_UP; e.key.mod=SDL_KMOD_NONE;
            return QueueEditorInput(e,1) && draw();
        };
        const auto mouse=[&] (SDL_EventType type, float x,float y,std::uint8_t button=SDL_BUTTON_RIGHT) {
            SDL_Event e{};
            e.type=type;
            if (type==SDL_EVENT_MOUSE_MOTION) { e.motion.windowID=1; e.motion.x=x; e.motion.y=y; }
            else { e.button.windowID=1;e.button.x=x;e.button.y=y;e.button.button=button; }
            return QueueEditorInput(e,1) && draw();
        };
        const auto diff=[](const auto& a,const auto& b) {
            std::size_t altered=0;
            if (a.size()!=b.size()) return altered;
            for (std::size_t i=0;i<a.size();++i) altered+=a[i]!=b[i];
            return altered;
        };
        const auto reject=[](const char* step) {
            std::cerr << "Observation camera gate failed: " << step << '\n';
            return false;
        };
        if (light_test)
        {
            if (!edit->Project().SelectedFidelity()) return reject("missing verified Fidelity");
            const auto legacy=*edit->Project().SelectedFidelity();
            std::vector<std::uint32_t> original_image, lit, restored_image;
            if (!draw() || !draw() || !key(SDL_SCANCODE_F8,SDLK_F8) ||
                !key(SDL_SCANCODE_F10,SDLK_F10) || !workspace.ObservationCamera().follow ||
                !key(SDL_SCANCODE_F12,SDLK_F12) || !draw(&original_image) ||
                edit->ActorKeyLightPreview()) return reject("initial character light panel");
            for (unsigned i=0;i<4;++i)
                if (!key(SDL_SCANCODE_D,SDLK_D,SDL_KMOD_ALT)) return reject("rotate scoped character light");
            const auto key_preview=edit->ActorKeyLightPreview();
            if (!key_preview || !draw(&lit) || panel.bottom-panel.y<160.F ||
                diff(original_image,lit)<100 || edit->IsDirty() ||
                edit->Project().SelectedFidelity()->actor_key_light!=legacy.actor_key_light ||
                edit->CreatePlayProject().SelectedFidelity()->actor_key_light!=key_preview)
                return reject("actor key image, scope or Play copy");
            if (!key(SDL_SCANCODE_F12,SDLK_F12) || !key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_ALT) ||
                edit->ActorKeyLightPreview()!=key_preview || !key(SDL_SCANCODE_F12,SDLK_F12))
                return reject("closed panel applied shortcut");
            if (!key(SDL_SCANCODE_F8,SDLK_F8) || edit->ActorKeyLightPreview() ||
                edit->CreatePlayProject().SelectedFidelity()->actor_key_light!=legacy.actor_key_light ||
                edit->Project().SelectedFidelity()->signed_preset_sha256!=legacy.signed_preset_sha256 ||
                edit->Project().recipe_sha256!=recipe || !draw(&restored_image) || restored_image!=original_image)
                return reject("native character key reload or exact rollback");
            std::cout << "SDL character key preview changed " << diff(original_image,lit)
                << " original viewport pixels; closed panel ignored shortcuts; F8 exact, Play preview only.\n";
            return true;
        }
        if (motion_test)
        {
            if (!edit->Project().character_motion) return reject("test requires authenticated standalone motion");
            const auto initial_actor=edit->Project().character_runtime_sha256;
            const auto initial_motion=edit->Project().character_motion_sha256;
            if (!draw() || !draw() || !key(SDL_SCANCODE_F10,SDLK_F10) ||
                !workspace.ObservationCamera().follow || workspace.MotionPreviewTime())
                return reject("camera or initial bind state");
            if (!key(SDL_SCANCODE_F11,SDLK_F11) || !draw() || !draw() ||
                !workspace.MotionPreviewTime() || *workspace.MotionPreviewTime()<=0.F ||
                !key(SDL_SCANCODE_F11,SDLK_F11)) return reject("first play and pause");
            if (!edit->Project().character_spring_roots.empty())
            {
                if (edit->Project().character_pose_hz!=12 || !key(SDL_SCANCODE_F11,SDLK_F11))
                    return reject("spring asset or restart at 12 fps");
                std::vector<std::uint32_t> previous,frame;
                if (!draw(&previous)) return reject("spring preview initial readback");
                unsigned held=0,updated=0;
                for (unsigned i=0;i<10;++i)
                {
                    if (!draw(&frame)) return reject("spring preview readback");
                    if (frame==previous) ++held;
                    else ++updated;
                    previous.swap(frame);
                }
                if (held!=8 || updated!=2 || !key(SDL_SCANCODE_F11,SDLK_F11))
                    return reject("spring preview did not hold exactly four out of five frames");
                std::cout<<"Editor secondary motion with the real signed rig: "<<held<<" exact held frames and "<<updated<<" new exposures.\n";
            }
            const auto paused=workspace.MotionPreviewTime();
            if (!paused || !draw() || paused!=workspace.MotionPreviewTime()) return reject("pause advanced");
            const auto prev=[&] { return key(SDL_SCANCODE_LEFT,SDLK_LEFT,SDL_KMOD_ALT); };
            const auto next=[&] { return key(SDL_SCANCODE_RIGHT,SDLK_RIGHT,SDL_KMOD_ALT); };
            for (unsigned i=0; i<14 && workspace.MotionPreviewTime()!=0.F; ++i)
                if (!prev()) return reject("backward step event");
            std::vector<std::uint32_t> zero,one,two,restored;
            if (workspace.MotionPreviewTime()!=0.F || !draw(&zero) || !next() ||
                !workspace.MotionPreviewTime() || *workspace.MotionPreviewTime()<0.03F ||
                !draw(&one) || !next() || !draw(&two)) return reject("time step or raster");
            if (diff(zero,one)<10 || diff(one,two)<10 || !prev() || !prev() ||
                workspace.MotionPreviewTime()!=0.F || !draw(&restored) || zero!=restored)
                return reject("pose differences or exact rewind");
            if (!key(SDL_SCANCODE_F8,SDLK_F8) || workspace.MotionPreviewTime() ||
                !workspace.ObservationCamera().follow || edit->IsDirty() ||
                edit->Project().recipe_sha256!=recipe || edit->Project().scene_runtime_sha256!=room ||
                edit->Project().character_runtime_sha256!=initial_actor ||
                edit->Project().character_motion_sha256!=initial_motion ||
                edit->CreatePlayProject().character_motion_sha256!=initial_motion ||
                edit->Project().bricks.front().position!=original_door) return reject("F8 or authoring isolation");
            if (!key(SDL_SCANCODE_F11,SDLK_F11) || !workspace.MotionPreviewTime())
                return reject("preview cannot restart after F8");
            std::cout << "SDL motion preview: real signed pose changes " << diff(zero,one) << '/' << diff(one,two)
                << " scene pixels; exact rewind and pause, F8 clears and restarts, unchanged Recipe and Play motion.\n";
            return true;
        }
        std::vector<std::uint32_t> top, initial, rotated, restored;
        if (!draw() || !draw() || !key(SDL_SCANCODE_F8,SDLK_F8) || !draw(&top) || workspace.ObservationCamera().follow ||
            !key(SDL_SCANCODE_F10,SDLK_F10) || !draw(&initial)) return reject("initial F8, viewport or F10");
        const auto orbit=workspace.ObservationCamera();
        if (!orbit.follow || diff(top,initial)<100) return reject("switch or initial color/size");
        const auto x=(panel.x+panel.right)*0.5F,y=(panel.y+panel.bottom)*0.5F;
        if (!mouse(SDL_EVENT_MOUSE_MOTION,x,y) || !mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,x,y) ||
            !mouse(SDL_EVENT_MOUSE_MOTION,x+42,y+11) || !draw(&rotated) ||
            workspace.ObservationCamera().eye==orbit.eye || diff(initial,rotated)<100) return reject("right drag");
        if (!mouse(SDL_EVENT_MOUSE_MOTION,-30,-30)) return reject("leave");
        const auto outside=workspace.ObservationCamera().eye;
        if (!mouse(SDL_EVENT_MOUSE_MOTION,x,y) || workspace.ObservationCamera().eye!=outside ||
            !mouse(SDL_EVENT_MOUSE_BUTTON_UP,x,y)) return reject("gesture release/leave/focus");
        if (!mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,x,y)) return reject("right press again");
        SDL_Event focus{}; focus.type=SDL_EVENT_WINDOW_FOCUS_LOST;focus.window.windowID=1;
        if (!QueueEditorInput(focus,1) || !draw()) return reject("focus lost");
        focus.type=SDL_EVENT_WINDOW_FOCUS_GAINED;
        if (!QueueEditorInput(focus,1) || !draw() || !mouse(SDL_EVENT_MOUSE_MOTION,x+25,y) ||
            workspace.ObservationCamera().eye!=outside || !mouse(SDL_EVENT_MOUSE_BUTTON_UP,x,y)) return reject("gesture release/leave/focus");
        SDL_Event wheel{}; wheel.type=SDL_EVENT_MOUSE_WHEEL;wheel.wheel.windowID=1;wheel.wheel.y=1.F;
        if (!QueueEditorInput(wheel,1) || !draw() || workspace.ObservationCamera().eye==outside) return reject("wheel");

        // A free rotation may put the prop behind the camera. Return to the
        // standard orbit composition and validate a new aspect, then pick.
        if (!key(SDL_SCANCODE_F10,SDLK_F10) || workspace.ObservationCamera().follow ||
            !key(SDL_SCANCODE_F10,SDLK_F10) || !workspace.ObservationCamera().follow)
            return reject("reset orbit for pick");
        io.DisplaySize={640,400};
        if (!draw() || !draw() || !bgfx::isValid(panel.texture)) return reject("resized viewport");
        const auto width=std::uint16_t(panel.right-panel.x),height=std::uint16_t(panel.bottom-panel.y);
        SceneRenderer projection;
        const auto& project=edit->Project();
        if (!projection.Initialize(project.geometry,false) ||
            !projection.SetDoorPose(PoseFromDoorHinge(project.bricks.front().position,false))) return reject("pick renderer");
        projection.SetCamera(workspace.ObservationCamera());
        std::optional<std::array<float,2>> hit;
        for (int row=2;row<94 && !hit;++row)
        for (int col=2;col<94 && !hit;++col)
        {
            const auto can_pick=[&](float x,float y) {
                return projection.PickViewportDoor(project.geometry,width,height,x/96.F,y/96.F).has_value();
            };
            if (can_pick(col,row) && can_pick(col+1,row) && can_pick(col-1,row) &&
                can_pick(col,row+1) && can_pick(col,row-1))
                hit=std::array{panel.x+width*col/96.F,panel.y+height*row/96.F};
        }
        if (!hit) return reject("no visible door in resized perspective");
        if (!mouse(SDL_EVENT_MOUSE_MOTION,(*hit)[0],(*hit)[1]) ||
            !mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,(*hit)[0],(*hit)[1],SDL_BUTTON_LEFT) ||
            !mouse(SDL_EVENT_MOUSE_BUTTON_UP,(*hit)[0],(*hit)[1],SDL_BUTTON_LEFT) || edit->SelectedStep()!=0)
            return reject("visible door did not select through resized panel");
        if (!key(SDL_SCANCODE_F8,SDLK_F8) || !workspace.ObservationCamera().follow ||
            edit->SelectedStep() || !key(SDL_SCANCODE_F10,SDLK_F10) || workspace.ObservationCamera().follow) return reject("reload preserve / F10 fallback");
        // A clean reopen gives the same authored state; compare viewport
        // bytes after matching the original reload banner and aspect.
        io.DisplaySize={720,460};
        if (!draw() || !draw(&restored) || top!=restored || edit->IsDirty() || edit->Project().recipe_sha256!=recipe ||
            edit->Project().scene_runtime_sha256!=room || edit->Project().bricks.front().position!=original_door) return reject("orthographic bytes or authored data restored");
        std::cout << "SDL orbit: perspective pixels=" << diff(top,initial) << ", right-drag pixels=" << diff(initial,rotated)
            << ", exact orthographic restore, wheel zoom, focus/leave and resized left-pick passed; Recipe unchanged.\n";
        return true;
    };
    const auto ok=verify();
    ImGui::DestroyContext();
    return ok;
}

bool VerifyCharacterReload(const char* path,const char* manifest_path,const char* replacement_path)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if (!edit || !edit->Project().character || edit->Project().bricks.empty()) return false;
    const auto initial_digest=edit->Project().character_runtime_sha256;
    const auto original_recipe=edit->Project().recipe_sha256;
    const auto door=edit->Project().bricks.front().position;
    const auto read=[](const char* file) {
        std::ifstream input(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    };
    const auto write=[&](const std::string& bytes) {
        std::ofstream output(manifest_path,std::ios::binary|std::ios::trunc);
        output << bytes;
        output.close();
        return static_cast<bool>(output);
    };
    const auto old_bytes=read(manifest_path), new_bytes=read(replacement_path);
    if (old_bytes.empty() || new_bytes.empty() || old_bytes==new_bytes) return false;
    ImGui::CreateContext();
    const auto verify=[&] {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io=ImGui::GetIO();
        io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;
        io.DisplaySize={720,460};
        constexpr std::uint16_t w=720,h=460;
        SceneViewportTarget composite;
        if (!gui.Initialize() || !workspace.Initialize() || !composite.Resize(w,h)) return false;
        const auto frame=[&](bgfx::TextureHandle readback=BGFX_INVALID_HANDLE) {
            ImGui::NewFrame();
            workspace.Draw();
            ImGui::Render();
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            bgfx::setViewClear(4,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH,0x212630ff,1.F,0);
            bgfx::touch(4);
            const bool drawn=gui.Submit(*ImGui::GetDrawData(),4,w,h);
            if (bgfx::isValid(readback)) bgfx::blit(5,{.handle=readback},{.handle=composite.Color()});
            bgfx::frame();
            return drawn;
        };
        const auto press=[&] {
            SDL_Event event{};
            event.type=SDL_EVENT_KEY_DOWN;
            event.key.windowID=1;
            event.key.key=SDLK_F8;
            event.key.scancode=SDL_SCANCODE_F8;
            if (!QueueEditorInput(event,1) || !frame()) return false;
            event.type=SDL_EVENT_KEY_UP;
            return QueueEditorInput(event,1) && frame();
        };
        const auto sample=[&] {
            std::vector<std::uint32_t> pixels;
            const auto rb=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
                BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
            if (!bgfx::isValid(rb)) return pixels;
            if (frame(rb))
            {
                pixels.resize(w*h);
                const auto ready=bgfx::read({.handle=rb},pixels.data());
                if (ready==UINT32_MAX) pixels.clear();
                else while (bgfx::frame()<ready) {}
            }
            bgfx::destroy(rb);
            return pixels;
        };
        // Start and end each visual snapshot with the same verified reload
        // banner so its text does not shift the docked image rectangle.
        if (!frame() || !frame() || !frame() || !press()) return false;
        const auto before=sample();
        if (before.empty() || !write("not an actor manifest") || !press() ||
            edit->Project().character_runtime_sha256!=initial_digest || !edit->Project().character ||
            edit->IsDirty() || !write(new_bytes)) return false;
        auto moved=door;
        moved[0]+=0.2F;
        if (!edit->SelectStep(0) || !edit->MoveSelected(moved) || !press() || !edit->IsDirty() ||
            edit->Project().character_runtime_sha256!=initial_digest || edit->Project().bricks.front().position!=moved ||
            !edit->Undo() || !press() || edit->IsDirty() || edit->SelectedStep() ||
            edit->Project().character_runtime_sha256==initial_digest || edit->Project().recipe_sha256!=original_recipe ||
            edit->Project().bricks.front().position!=door ||
            edit->CreatePlayProject().character_runtime_sha256!=edit->Project().character_runtime_sha256) return false;
        const auto after=sample();
        if (after.size()!=before.size() || !write(old_bytes) || !press() ||
            edit->Project().character_runtime_sha256!=initial_digest) return false;
        // The successful reload banner is identical in all three snapshots.
        const auto restored=sample();
        std::size_t bump=0;
        for (std::size_t i=0;i<before.size() && i<restored.size();++i)
            bump+=before[i]==restored[i] && before[i]!=after[i];
        std::cout << "Native SDL F8 reload: rejected malformed manifests and kept dirty edits; the same Recipe switched characters and restored, reversible viewport pixels=" << bump << '\n';
        return bump>20;
    };
    const bool ok=verify();
    const bool restored=write(old_bytes);
    ImGui::DestroyContext();
    return ok && restored;
}

bool VerifyOutlineControls(const char* path)
{
    std::string error;
    auto edit = NativeEditSession::Open(path,error);
    if (!edit || !edit->Project().SelectedFidelity()) return false;
    const auto preset = edit->Project().SelectedFidelity()->actor_outline;
    ImGui::CreateContext();
    bool ok = false;
    {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = nullptr;
        io.DisplaySize = {720,460};
        SceneViewportTarget composite;
        if (gui.Initialize() && workspace.Initialize() && composite.Resize(720,460))
        {
            const auto draw = [&] {
                ImGui::NewFrame();
                workspace.Draw();
                ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                const auto done = gui.Submit(*ImGui::GetDrawData(),4,720,460);
                bgfx::frame();
                return done;
            };
            const auto key = [&](SDL_Keycode code,SDL_Scancode physical,SDL_Keymod modifier) {
                SDL_Event event{};
                event.type = SDL_EVENT_KEY_DOWN;
                event.key.windowID = 1;
                event.key.key = code;
                event.key.scancode = physical;
                event.key.mod = modifier;
                if (!QueueEditorInput(event,1) || !draw()) return false;
                event.type = SDL_EVENT_KEY_UP;
                event.key.mod = SDL_KMOD_NONE;
                return QueueEditorInput(event,1) && draw();
            };
            ok = draw() && draw() && draw() &&
                key(SDLK_RIGHTBRACKET,SDL_SCANCODE_RIGHTBRACKET,SDL_KMOD_ALT) &&
                !edit->ActorOutlinePreview() && key(SDLK_F7,SDL_SCANCODE_F7,SDL_KMOD_NONE) &&
                key(SDLK_RIGHTBRACKET,SDL_SCANCODE_RIGHTBRACKET,SDL_KMOD_ALT) &&
                edit->ActorOutlinePreview() && edit->ActorOutlinePreview()->shadow_pixels == preset.shadow_pixels+0.25F &&
                !edit->IsDirty() && edit->Project().SelectedFidelity()->actor_outline.shadow_pixels == preset.shadow_pixels &&
                edit->CreatePlayProject().SelectedFidelity()->actor_outline.shadow_pixels == preset.shadow_pixels+0.25F;
            if (ok)
            {
                // Closed panel must not accept adjustment; an actual F8 reload
                // then clears the session-only override without touching a preset.
                ok = key(SDLK_F7,SDL_SCANCODE_F7,SDL_KMOD_NONE) &&
                    key(SDLK_LEFTBRACKET,SDL_SCANCODE_LEFTBRACKET,SDL_KMOD_ALT) &&
                    edit->ActorOutlinePreview() && edit->ActorOutlinePreview()->shadow_pixels == preset.shadow_pixels+0.25F &&
                    key(SDLK_F8,SDL_SCANCODE_F8,SDL_KMOD_NONE) && !edit->ActorOutlinePreview() &&
                    edit->CreatePlayProject().SelectedFidelity()->actor_outline.shadow_pixels == preset.shadow_pixels;
            }
        }
    }
    ImGui::DestroyContext();
    if (ok) std::cout << "Real SDL native outline panel: F7 and scoped keys preview line changes; Play copies preview, reloading resets it.\n";
    else std::cerr << "Native outline panel input or reset gate failed.\n";
    return ok;
}

bool VerifyRouteOverlay(const char* path,bool expected)
{
    std::string error;
    auto edit = NativeEditSession::Open(path,error);
    if (!edit || !edit->Project().character_route_goal) return false;
    ImGui::CreateContext();
    bool ok = false;
    {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = nullptr;
        io.DisplaySize = {720,460};
        SceneViewportTarget composite;
        if (gui.Initialize() && workspace.Initialize() && composite.Resize(720,460))
        {
            for (int i = 0; i < 3; ++i)
            {
                ImGui::NewFrame();
                workspace.Draw();
                ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                ok = gui.Submit(*ImGui::GetDrawData(),4,720,460);
                bgfx::frame();
                if (!ok) break;
            }
            std::size_t count = 0;
            float top = std::numeric_limits<float>::infinity(), bottom = -top;
            for (const auto* list : ImGui::GetDrawData()->CmdLists)
                for (const auto& vertex : list->VtxBuffer)
                    if (vertex.col == IM_COL32(105,247,176,255))
                    {
                        ++count;
                        top = std::min(top,vertex.pos.y);
                        bottom = std::max(bottom,vertex.pos.y);
                    }
            ok = ok && workspace.CanPlay() == expected && !edit->IsDirty() &&
                (expected ? count >= 24 && bottom-top > 15.F : count == 0);
            if (ok) std::cout << "Original editor route overlay vertices: " << count
                << "; Play allowed=" << workspace.CanPlay() << (expected ? "; detour vertices present.\n" : ".\n");
        }
    }
    ImGui::DestroyContext();
    return ok;
}
bool VerifyDoorCreation(const char* path)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if (!edit || edit->Project().bricks.size()!=1 || edit->SelectedStep()) return false;
    const auto original=edit->Project().bricks.front();
    ImGui::CreateContext();
    const bool result=[&] {
        auto& io=ImGui::GetIO();
        io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;
        io.DisplaySize={720,540};
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        SceneViewportTarget surface;
        if (!gui.Initialize() || !workspace.Initialize() || !surface.Resize(720,540)) return false;
        const auto draw=[&] {
            ImGui::NewFrame();
            workspace.Draw();
            ImGui::Render();
            bgfx::setViewFrameBuffer(4,surface.Framebuffer());
            const bool submitted=gui.Submit(*ImGui::GetDrawData(),4,720,540);
            bgfx::frame();
            return submitted;
        };
        const auto press=[&](SDL_Scancode code,SDL_Keycode key,bool shift=false) {
            SDL_Event e{};
            e.type=SDL_EVENT_KEY_DOWN;
            e.key.windowID=1;
            e.key.scancode=code;
            e.key.key=key;
#ifdef __APPLE__
            e.key.mod=SDL_KMOD_GUI;
#else
            e.key.mod=SDL_KMOD_CTRL;
#endif
            if (shift) e.key.mod|=SDL_KMOD_SHIFT;
            if (!QueueEditorInput(e,1) || !draw()) return false;
            e.type=SDL_EVENT_KEY_UP; e.key.mod=SDL_KMOD_NONE;
            return QueueEditorInput(e,1) && draw();
        };
        const auto add=[&] {return press(SDL_SCANCODE_N,SDLK_N,true);};
        const auto undo=[&] {return press(SDL_SCANCODE_Z,SDLK_Z);};
        const auto redo=[&] {return press(SDL_SCANCODE_Y,SDLK_Y);};
        if (!draw() || !draw() || !add() || edit->SelectedStep()!=1 || !undo() ||
            edit->SelectedStep() || edit->IsDirty() || !redo() || edit->SelectedStep()!=1 ||
            !add() || edit->SelectedStep()!=2) return false;
        auto position=edit->Project().bricks.at(2).position;
        const auto second=position;
        position[2]+=0.4F;
        if (!edit->MoveSelected(position) || !draw() || !undo() ||
            edit->Project().bricks.at(2).position!=second || !redo() ||
            !press(SDL_SCANCODE_S,SDLK_S) || edit->IsDirty()) return false;
        const auto saved=NativeEditSession::Open(path,error);
        const auto play=edit->CreatePlayProject();
        if (!saved || saved->Project().bricks.size()!=3 || play.bricks.size()!=3) return false;
        const auto& bricks=saved->Project().bricks;
        return bricks[0].position==original.position && bricks[0].locked==original.locked &&
            bricks[1].position!=second && bricks[1].locked==false && bricks[2].locked==false &&
            bricks[2].position==position && play.bricks[2].position==position &&
            saved->Project().recipe_sha256==edit->Project().recipe_sha256;
    }();
    ImGui::DestroyContext();
    if (result) std::cout << "Created two unlocked doors via editor input; move, undo/redo, save, reopen, and Play snapshot passed.\n";
    else std::cerr << "Editor door creation failed: " << error << '\n';
    return result;
}

bool VerifyDoorRemoval(const char* path)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if (!edit || edit->Project().bricks.size()!=3 || !edit->SelectStep(0) || edit->CanRemoveSelectedDoor()) return false;
    const auto original=edit->Project().bricks;
    const auto original_sha=edit->Project().recipe_sha256;
    const auto state_matches=[&](const NativeProject& project,bool removed) {
        if (project.bricks.size()!=(removed ? 2U : 3U)) return false;
        for (std::size_t slot=0;slot<project.bricks.size();++slot)
        {
            const auto& a=project.bricks[slot];
            const auto& b=original[removed && slot>0 ? slot+1 : slot];
            if (a.id!=b.id || a.version!=b.version || a.locked!=b.locked || a.position!=b.position) return false;
        }
        return true;
    };
    ImGui::CreateContext();
    const auto test=[&] {
        const auto require=[](bool value,const char* stage) {
            if (!value) std::cerr << "Door removal test failed: " << stage << '\n';
            return value;
        };
        auto& io=ImGui::GetIO();
        io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;
        io.DisplaySize={720,480};
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        SceneViewportTarget composite;
        if (!require(gui.Initialize() && workspace.Initialize() && composite.Resize(720,480),"editor initialize")) return false;
        using Shot=std::vector<std::uint32_t>;
        std::uint16_t locked_w{},locked_h{};
        const auto draw=[&](Shot* shot=nullptr, bool* resized=nullptr) {
            ImGui::NewFrame();
            workspace.Draw();
            ImGui::Render();
            const auto ui_h=static_cast<std::uint16_t>(io.DisplaySize.y);
            if (!composite.Resize(720,ui_h)) return false;
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            if (!gui.Submit(*ImGui::GetDrawData(),4,720,ui_h)) return false;
            if (!shot) { bgfx::frame(); return true; }
            for (const auto* list : ImGui::GetDrawData()->CmdLists)
                for (const auto& cmd : list->CmdBuffer)
                {
                    const auto id=cmd.GetTexID();
                    const auto payload=id&0xffff;
                    if (!payload || !cmd.ElemCount) continue;
                    const bgfx::TextureHandle src{static_cast<std::uint16_t>(payload-1)};
                    if (EditorImguiRenderer::TextureId(src,true)!=id) continue;
                    ImVec2 lo{INFINITY,INFINITY},hi{-INFINITY,-INFINITY};
                    for (unsigned i=0;i<cmd.ElemCount;++i)
                    {
                        const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+i]];
                        lo.x=std::min(lo.x,v.pos.x); lo.y=std::min(lo.y,v.pos.y);
                        hi.x=std::max(hi.x,v.pos.x); hi.y=std::max(hi.y,v.pos.y);
                    }
                    const auto w=static_cast<std::uint16_t>(hi.x-lo.x), h=static_cast<std::uint16_t>(hi.y-lo.y);
                    if (!w || !h) return false;
                    if (!locked_w) { locked_w=w; locked_h=h; }
                    if (w!=locked_w) return false;
                    if (h!=locked_h)
                    {
                        // Hold render extent constant while inspector rows change.
                        // The picture itself always comes from the real editor viewport.
                        io.DisplaySize.y+=static_cast<int>(locked_h)-static_cast<int>(h);
                        *resized=true;
                        bgfx::frame();
                        return true;
                    }
                    const auto dst=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
                        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
                    if (!bgfx::isValid(dst)) return false;
                    bgfx::blit(5,{.handle=dst},{.handle=src});
                    bgfx::frame();
                    shot->resize(std::size_t(w)*h);
                    const auto ready=bgfx::read({.handle=dst},shot->data());
                    if (ready!=UINT32_MAX) while (bgfx::frame()<ready) {}
                    bgfx::destroy(dst);
                    return ready!=UINT32_MAX;
                }
            bgfx::frame();
            return false;
        };
        const auto take=[&](Shot& shot) {
            for (int i=0;i<5;++i)
            {
                bool resized=false;
                if (!draw(&shot,&resized)) return false;
                if (!resized) return true;
                if (!draw()) return false;
            }
            return false;
        };
        const auto press=[&](SDL_Scancode physical,SDL_Keycode key) {
            SDL_Event e{};
            e.type=SDL_EVENT_KEY_DOWN; e.key.windowID=1; e.key.scancode=physical; e.key.key=key;
#ifdef __APPLE__
            e.key.mod=SDL_KMOD_GUI;
#else
            e.key.mod=SDL_KMOD_CTRL;
#endif
            if (!QueueEditorInput(e,1) || !draw()) return false;
            e.type=SDL_EVENT_KEY_UP; e.key.mod=SDL_KMOD_NONE;
            return QueueEditorInput(e,1) && draw();
        };
        const auto remove=[&] {return press(SDL_SCANCODE_DELETE,SDLK_DELETE);};
        const auto undo=[&] {return press(SDL_SCANCODE_Z,SDLK_Z);};
        const auto redo=[&] {return press(SDL_SCANCODE_Y,SDLK_Y);};
        const auto save=[&] {return press(SDL_SCANCODE_S,SDLK_S);};
        Shot before,removed,undone,replayed;
        if (!require(draw() && draw() && remove() && state_matches(edit->Project(),false) && !edit->IsDirty(),
                     "primary door is protected")) return false;
        auto clone=original.front().position;
        clone[2]+=1.1F;
        if (!require(edit->DuplicateSelectedDoor(clone) && draw() && remove() && !edit->IsDirty() &&
                     state_matches(edit->Project(),false) && undo() && edit->Project().bricks.size()==4 &&
                     edit->Project().bricks.back().position==clone && redo() && !edit->IsDirty(),
                     "copy removal, undo and redo")) return false;
        if (!require(edit->SelectStep(1) && draw() && take(before) && remove() && !edit->SelectedStep() &&
                     edit->IsDirty() && state_matches(edit->CreatePlayProject(),true) && take(removed) &&
                     undo() && edit->SelectedStep()==1 && !edit->IsDirty() &&
                     state_matches(edit->Project(),false) && take(undone) &&
                     redo() && !edit->SelectedStep() && take(replayed),"authored middle removal and draw")) return false;
        auto delta=std::size_t{};
        if (before.size()==removed.size())
            for (std::size_t i=0;i<before.size();++i) if (before[i]!=removed[i]) ++delta;
        if (!require(delta>=20 && before==undone && removed==replayed,"exact GPU remove/undo/redo image"))
        {
            std::cerr << "Removal delta=" << delta << " pixels; extent " << locked_w << 'x' << locked_h
                << "; undo exact=" << (before==undone) << "; redo exact=" << (removed==replayed) << ".\n";
            return false;
        }
        const auto untouched=NativeEditSession::Open(path,error);
        if (!require(untouched && state_matches(untouched->Project(),false) && save() && !edit->IsDirty(),
                     "disk untouched until Save")) return false;
        auto saved=NativeEditSession::Open(path,error);
        if (!require(saved && state_matches(saved->Project(),true) && !saved->Undo() &&
                     saved->Project().recipe_sha256!=original_sha &&
                     edit->Project().recipe_sha256==saved->Project().recipe_sha256 &&
                     undo() && edit->IsDirty() && state_matches(edit->Project(),false) &&
                     redo() && !edit->IsDirty(),"save/reopen retained geometry and hash; history still coherent")) return false;
        std::cout << "Actual SDL removal changed " << delta
            << " viewport pixels; undo/redo exact, protected primary retained, middle Recipe instance omitted.\n";
        return true;
    };
    const bool ok=test();
    ImGui::DestroyContext();
    return ok;
}

bool Verify(const char* path, bool check_save)
{
    std::string error;
    auto edit = NativeEditSession::Open(path, error);
    if (!edit || edit->Project().bricks.empty() || !edit->SelectStep(0)) return false;
    const auto initial = edit->Project().bricks[0].position;
    auto moved = initial;
    moved[0] += 0.25F;
    if (!edit->MoveSelected(moved)) return false;

    ImGui::CreateContext();
    bool ok = false;
    {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = nullptr;
        io.DisplaySize = {640, 400};
        SceneViewportTarget composite;
        if (gui.Initialize() && workspace.Initialize() && composite.Resize(640, 400))
        {
            const auto draw = [&] {
                ImGui::NewFrame();
                workspace.Draw();
                ImGui::Render();
                bgfx::setViewFrameBuffer(4, composite.Framebuffer());
                const auto submitted = gui.Submit(*ImGui::GetDrawData(), 4, 640, 400);
                bgfx::frame();
                return submitted;
            };
            ok = draw() && draw() && draw() && workspace.Session().IsDirty();
            const auto press = [&](SDL_Keycode key, SDL_Scancode physical) {
                SDL_Event event{};
                event.type = SDL_EVENT_KEY_DOWN;
                event.key.windowID = 1;
                event.key.key = key;
                event.key.scancode = physical;
#ifdef __APPLE__
                event.key.mod = (physical == SDL_SCANCODE_F8 || physical == SDL_SCANCODE_ESCAPE) ? SDL_KMOD_NONE : SDL_KMOD_GUI;
#else
                event.key.mod = (physical == SDL_SCANCODE_F8 || physical == SDL_SCANCODE_ESCAPE) ? SDL_KMOD_NONE : SDL_KMOD_CTRL;
#endif
                if (!QueueEditorInput(event, 1) || !draw()) return false;
                event.type = SDL_EVENT_KEY_UP;
                return QueueEditorInput(event, 1) && draw();
            };
            const auto persisted = [&](const std::array<float, 3>& position) {
                const auto reloaded = NativeEditSession::Open(path, error);
                return reloaded && !reloaded->IsDirty() &&
                    reloaded->Project().bricks[0].position == position;
            };
            ok = ok && press(SDLK_Z, SDL_SCANCODE_Z) &&
                !workspace.Session().IsDirty() && workspace.Session().Project().bricks[0].position == initial;
            ok = ok && press(SDLK_Y, SDL_SCANCODE_Y) &&
                workspace.Session().IsDirty() && workspace.Session().Project().bricks[0].position == moved;
            if (check_save)
            {
                ok = ok && persisted(initial) && press(SDLK_S, SDL_SCANCODE_S) &&
                    !workspace.Session().IsDirty() && persisted(moved);
                ok = ok && press(SDLK_Z, SDL_SCANCODE_Z) &&
                    workspace.Session().IsDirty() && persisted(moved);
                ok = ok && press(SDLK_S, SDL_SCANCODE_S) &&
                    !workspace.Session().IsDirty() && persisted(initial);
            }
            if (ok)
            {
                const auto before_drag = workspace.Session().Project().bricks[0].position;
                const auto cursor = [](bool x_axis) -> std::optional<ImVec2> {
                    const auto color = x_axis ? IM_COL32(250,119,112,255) : IM_COL32(133,190,255,255);
                    const auto white = ImGui::GetFontTexUvWhitePixel();
                    float maximum_x = -std::numeric_limits<float>::infinity();
                    float minimum_x = -maximum_x, minimum_y = minimum_x;
                    float maximum_y = -minimum_y;
                    for (const auto* list : ImGui::GetDrawData()->CmdLists)
                        for (const auto& v : list->VtxBuffer)
                            if (v.col == color && v.uv.x == white.x && v.uv.y == white.y)
                            {
                                maximum_x = std::max(maximum_x,v.pos.x);
                                minimum_x = std::min(minimum_x,v.pos.x);
                                minimum_y = std::min(minimum_y,v.pos.y);
                                maximum_y = std::max(maximum_y,v.pos.y);
                            }
                    if (!std::isfinite(maximum_x)) return std::nullopt;
                    // +X points right and +Z upwards in the top-down editor.
                    if (x_axis) return ImVec2{maximum_x-5.F,(minimum_y+maximum_y)*0.5F};
                    return ImVec2{(minimum_x+maximum_x)*0.5F,minimum_y+5.F};
                };
                const auto mouse = [&](SDL_EventType type,const ImVec2& point) {
                    SDL_Event event{};
                    event.type = type;
                    if (type == SDL_EVENT_MOUSE_MOTION)
                    {
                        event.motion.windowID = 1;
                        event.motion.x = point.x;
                        event.motion.y = point.y;
                    }
                    else
                    {
                        event.button.windowID = 1;
                        event.button.button = SDL_BUTTON_LEFT;
                        event.button.x = point.x;
                        event.button.y = point.y;
                    }
                    return QueueEditorInput(event,1) && draw();
                };
                const auto start = cursor(true);
                if (!start) ok = false;
                else
                {
                    const ImVec2 target{start->x+22.F,start->y};
                    const auto start_drag = [&] {
                        return mouse(SDL_EVENT_MOUSE_MOTION,*start) && mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,*start) &&
                            mouse(SDL_EVENT_MOUSE_MOTION,target) &&
                            workspace.Session().Project().bricks[0].position == before_drag;
                    };
                    ok = start_drag() && press(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE) &&
                        mouse(SDL_EVENT_MOUSE_BUTTON_UP,target) &&
                        workspace.Session().Project().bricks[0].position == before_drag && start_drag() &&
                        mouse(SDL_EVENT_MOUSE_BUTTON_UP,target);
                    const auto after_drag = workspace.Session().Project().bricks[0].position;
                    const auto designed = after_drag[0] > before_drag[0] + 0.1F &&
                        after_drag[1] == before_drag[1] && after_drag[2] == before_drag[2];
                    const bool undo = ok && designed && press(SDLK_Z,SDL_SCANCODE_Z) &&
                        workspace.Session().Project().bricks[0].position == before_drag;
                    const bool redo = undo && press(SDLK_Y,SDL_SCANCODE_Y) &&
                        workspace.Session().Project().bricks[0].position == after_drag;
                    if (!redo) std::cerr << "Gizmo gates: drag=" << ok << ", axis=" << designed
                        << ", undo=" << undo << ", redo=" << redo << ", final X="
                        << workspace.Session().Project().bricks[0].position[0] << ".\n";
                    ok = redo;
                    if (ok) std::cout << "Real SDL editor input: X gizmo preview is transient, Escape cancels, release commits exactly one undo.\n";
                    else std::cerr << "Viewport handle SDL drag failed; X before " << before_drag[0]
                        << ", after " << after_drag[0] << ".\n";
                    if (ok && check_save)
                    {
                        ok = persisted(initial) && press(SDLK_S,SDL_SCANCODE_S) && persisted(after_drag) &&
                            press(SDLK_Z,SDL_SCANCODE_Z) && press(SDLK_S,SDL_SCANCODE_S) && persisted(initial);
                    }
                }
                if (ok)
                {
                    const auto primary = workspace.Session().Project().bricks[0].position;
                    auto sibling = primary;
                    sibling[0] += 1.6F;
                    ok = edit->DuplicateSelectedDoor(sibling) && draw() && draw();
                    const auto z = cursor(false);
                    if (!z) ok = false;
                    else
                    {
                        const ImVec2 target{z->x,z->y-18.F};
                        const auto start_z = [&] {
                            return mouse(SDL_EVENT_MOUSE_MOTION,*z) && mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,*z) &&
                                mouse(SDL_EVENT_MOUSE_MOTION,target) &&
                                edit->Project().bricks[1].position == sibling;
                        };
                        ok = ok && start_z() && mouse(SDL_EVENT_MOUSE_MOTION,{-30,-30}) &&
                            mouse(SDL_EVENT_MOUSE_BUTTON_UP,target) && edit->Project().bricks[1].position == sibling &&
                            start_z() && mouse(SDL_EVENT_MOUSE_BUTTON_UP,target);
                        const auto translated = edit->Project().bricks[1].position;
                        ok = ok && edit->SelectedStep() == 1 && edit->Project().bricks[0].position == primary &&
                            translated[2] > sibling[2]+0.1F && translated[0] == sibling[0] && translated[1] == sibling[1] &&
                            press(SDLK_Z,SDL_SCANCODE_Z) && edit->Project().bricks[1].position == sibling;
                        if (ok && check_save)
                        {
                            const auto persisted_sibling = [&] {
                                const auto reopened = NativeEditSession::Open(path,error);
                                return reopened && reopened->Project().bricks.size() == 2 &&
                                    reopened->Project().bricks[0].position == primary &&
                                    reopened->Project().bricks[1].position == translated;
                            };
                            ok = press(SDLK_Y,SDL_SCANCODE_Y) && press(SDLK_S,SDL_SCANCODE_S) && persisted_sibling() &&
                                press(SDLK_Z,SDL_SCANCODE_Z) && press(SDLK_Z,SDL_SCANCODE_Z) &&
                                press(SDLK_S,SDL_SCANCODE_S);
                            const auto clean = NativeEditSession::Open(path,error);
                            ok = ok && clean && clean->Project().bricks.size() == 1 &&
                                clean->Project().bricks[0].position == primary;
                        }
                        if (!ok) std::cerr << "Second door Z drag, cancellation or persistence failed. Z " << translated[2] << ".\n";
                        else std::cout << "Second door Z handle: leaving cancels, one-step undo and first door are independent.\n";
                    }
                }
            }
            if (ok && check_save)
            {
                const auto authored = workspace.Session().Project().bricks[0].position;
                const auto asset = std::filesystem::path(path).parent_path() / "navigation_ring.glb";
                const auto original_size = std::filesystem::file_size(asset);
                {
                    std::ofstream tamper(asset,std::ios::binary|std::ios::app);
                    tamper.put('x');
                    ok = static_cast<bool>(tamper);
                }
                ok = ok && press(SDLK_F8,SDL_SCANCODE_F8) && workspace.Session().Project().bricks[0].position == authored &&
                    !workspace.Session().IsDirty();
                std::error_code fs_error;
                std::filesystem::resize_file(asset,original_size,fs_error);
                ok = ok && !fs_error;

                // A second editor saves a valid revision while the current
                // session has its own unsaved move. Reload must not lose it.
                auto disk = NativeEditSession::Open(path,error);
                auto external = authored;
                auto dirty = authored;
                external[2] += 0.35F;
                dirty[0] += 0.4F;
                const bool original_guard = ok;
                const bool disk_saved = ok && disk && disk->SelectStep(0) &&
                    disk->MoveSelected(external) && disk->Save(error);
                const bool guarded = disk_saved && edit->SelectStep(0) && edit->MoveSelected(dirty) &&
                    press(SDLK_F8,SDL_SCANCODE_F8) && edit->IsDirty() && edit->Project().bricks[0].position == dirty;
                const bool reloaded = guarded && edit->Undo() && press(SDLK_F8,SDL_SCANCODE_F8) &&
                    !edit->IsDirty() && !edit->SelectedStep() && edit->Project().bricks[0].position == external;
                ok = reloaded && !edit->Undo() && persisted(external);
                if (!ok) std::cerr << "Reload gates: invalid=" << original_guard << ", disk=" << disk_saved
                    << ", dirty=" << guarded << ", clean=" << reloaded << ", position="
                    << edit->Project().bricks[0].position[2] << ", expected=" << external[2]
                    << ", error=" << error << ".\n";
                if (ok) std::cout << "Editor reload: invalid digest and dirty state keep live scene; clean verified disk revision replaces it.\n";
                else std::cerr << "Verified editor reload gate failed.\n";
            }
        }
    }
    ImGui::DestroyContext();
    return ok;
}
}

int main(int argc, char** argv)
{
    const bool ground_ui=argc==3 && std::string_view(argv[2])=="--scene-character-ground-snap-ui";
    const bool peer_ui=argc==4 && std::string_view(argv[2])=="--scene-character-authoring-ui";
    const bool open_project=argc==4 && std::string_view(argv[2])=="--open-project";
    const bool dock_workspace=argc==3 && std::string_view(argv[2])=="--dock-workspace";
    const bool door_creation=argc==3 && std::string_view(argv[2])=="--create-staged-doors";
    const bool door_removal=argc==3 && std::string_view(argv[2])=="--remove-staged-door";
    const bool check_save = argc == 3 && std::string_view(argv[2]) == "--save-staged-recipe";
    const bool route_overlay = argc == 3 && std::string_view(argv[2]) == "--route-overlay";
    const bool route_invalid = argc == 3 && std::string_view(argv[2]) == "--route-unreachable";
    const bool outline_controls = argc == 3 && std::string_view(argv[2]) == "--outline-controls";
    const bool character_reload=argc==5 && std::string_view(argv[2])=="--character-reload";
    const bool orbit=argc==3 && std::string_view(argv[2])=="--observation-camera";
    const bool motion_preview=argc==3 && std::string_view(argv[2])=="--motion-preview";
    const bool light_preview=argc==3 && std::string_view(argv[2])=="--actor-light-preview";
    if (!ground_ui && !peer_ui && !open_project && !dock_workspace && !door_creation && !door_removal && !orbit && !motion_preview && !light_preview && argc != 2 && !check_save && !route_overlay && !route_invalid && !outline_controls && !character_reload) return 1;
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 2;
    const bool ok = bgfx::getRendererType() == init.type &&
        (ground_ui ? VerifyStaticActorGroundSnapUi(argv[1]) : peer_ui ? VerifySceneCharacterAuthoringUi(argv[1],argv[3]) : open_project ? VerifyOpenProject(argv[1],argv[3]) : dock_workspace ? VerifyDockWorkspace(argv[1]) : door_creation ? VerifyDoorCreation(argv[1]) : door_removal ? VerifyDoorRemoval(argv[1]) : orbit || motion_preview || light_preview ? VerifyObservationCamera(argv[1],motion_preview,light_preview) : character_reload ? VerifyCharacterReload(argv[1],argv[3],argv[4]) :
            outline_controls ? VerifyOutlineControls(argv[1]) :
            ((route_overlay || route_invalid) ? VerifyRouteOverlay(argv[1],route_overlay) : Verify(argv[1],check_save)));
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(4);
    bgfx::resetView(5);
    bgfx::shutdown();
    if (ok && !ground_ui && !peer_ui && !open_project && !dock_workspace && !door_creation && !door_removal && !orbit && !motion_preview && !light_preview && !route_overlay && !route_invalid && !outline_controls && !character_reload) std::cout << (check_save
        ? "Actual editor workspace: SDL shortcuts undo, redo, save and reopen the staged original Recipe.\n"
        : "Actual editor workspace: SDL shortcuts undo and redo the original Recipe door in memory.\n");
    return ok ? 0 : 3;
}
