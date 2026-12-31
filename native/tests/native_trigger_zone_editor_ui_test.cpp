#include "editor_workspace.h"
#include "native_project_files.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
void Require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
bool CheckUi(const char* path,const char* root,const char* destination,bool bound,bool audio)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    const std::size_t base_count=bound?2:1;
    Require(edit&&edit->Project().bricks.size()==base_count&&
        (!bound||edit->Project().bricks[1].door_instance_id.empty()),"anonymous door-only editor project");
    const auto old_project=ReadNativeSourceFile(path);
    const auto recipe=std::filesystem::path(path).parent_path()/"navigation.recipe.json";
    const auto lock=std::filesystem::path(path).parent_path()/"navigation.brick.lock.json";
    auto old_recipe=ReadNativeSourceFile(recipe);
    const auto old_lock=ReadNativeSourceFile(lock);
    ImGui::CreateContext();
    try
    {
        {
            auto& io=ImGui::GetIO();
            io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1600,900};
            EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
            Require(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1600,900),"real viewport init");
            const auto draw=[&] {
                ImGui::NewFrame();workspace.Draw();ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                const bool result=gui.Submit(*ImGui::GetDrawData(),4,1600,900);bgfx::frame();return result;
            };
            const auto mouse=[&](SDL_EventType t,ImVec2 p) {
                SDL_Event e{};e.type=t;
                if(t==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
                else {e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
                return QueueEditorInput(e,1)&&draw();
            };
            const auto click=[&](ImVec2 p){return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();};
            const auto click_item=[&](const char* window_name,const char* label,float fraction=.5F,int component=-1) {
                auto* window=ImGui::FindWindowByName(window_name);
                if(!window||!window->Active)return false;
                const auto old=io.MousePos;
                auto id=window->GetID(label);
                if(component>=0)id=ImHashStr("",0,ImHashData(&component,sizeof(component),id));
                ImGui::DebugLocateItem(id);
                if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Cannot find "<<label<<'\n';return false;}
                const auto top=window->Pos,bottom=ImVec2{top.x+window->Size.x,top.y+window->Size.y};
                float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(const auto* list:ImGui::GetDrawData()->CmdLists)
                    for(const auto& v:list->VtxBuffer)
                    {
                        if((v.col&0x00ffffffU)!=0x0000ff00U||v.pos.x<top.x-4||v.pos.x>bottom.x+4||
                            v.pos.y<top.y-4||v.pos.y>bottom.y+4||
                            (std::abs(v.pos.x-old.x)<4&&std::abs(v.pos.y-old.y)<4))continue;
                        x0=std::min(x0,v.pos.x);x1=std::max(x1,v.pos.x);
                        y0=std::min(y0,v.pos.y);y1=std::max(y1,v.pos.y);
                    }
                if(!(x1>x0&&y1>y0)){std::cerr<<"No visible item "<<label<<'\n';return false;}
                return click({std::lerp(x0,x1,fraction),.5F*(y0+y1)});
            };
            const auto key=[&](SDL_Keycode code,SDL_Scancode sc,SDL_Keymod modifiers) {
                SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.key=code;e.key.scancode=sc;e.key.mod=modifiers;
                if(!QueueEditorInput(e,1)||!draw())return false;
                e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;
                return QueueEditorInput(e,1)&&draw()&&draw();
            };
            Require(draw()&&draw()&&draw(),"initial dock");
            if(audio)
            {
                Require(click_item("Scene Hierarchy","Door Brick · step 1")&&draw(),"actual select stable Door");
                const auto stable=edit->Project().bricks[0].door_instance_id;
                Require(stable=="primary_door"&&!edit->SelectedDoorAudioBinding(),"initial fallback");
                const auto type_path=[&]{
                    if(!click_item("Inspector","##Door audio manifest",.25F))return false;
                    auto* window=ImGui::FindWindowByName("Inspector");
                    if(!window||ImGui::GetActiveID()!=window->GetID("##Door audio manifest"))return false;
                    const auto id=window->GetID("##Door audio manifest");
                    SDL_Event text{};text.type=SDL_EVENT_TEXT_INPUT;text.text.windowID=1;text.text.text="door-click.asset.json";
                    if(!QueueEditorInput(text,1)||!draw()||ImGui::GetActiveID()!=id)return false;
                    const auto* state=ImGui::GetInputTextState(id);
                    return state&&state->TextA.Data&&std::string_view(state->TextA.Data)=="door-click.asset.json";
                };
                Require(type_path()&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==old_recipe,"actual typed manifest draft only");
                Require(click_item("Inspector","Revert Door audio draft")&&draw()&&!edit->IsDirty(),"actual revert draft");
                Require(type_path()&&click_item("Inspector","Apply Door audio")&&draw()&&edit->IsDirty()&&
                    edit->SelectedDoorAudioBinding()&&edit->SelectedDoorAudioBinding()->manifest=="door-click.asset.json"&&
                    edit->Project().bricks[0].door_audio&&ReadNativeSourceFile(recipe)==old_recipe,"actual audio Apply");
                const auto binding=edit->SelectedDoorAudioBinding();
                Require(key(SDLK_Z,SDL_SCANCODE_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&!edit->SelectedDoorAudioBinding(),"actual bind undo");
                Require(key(SDLK_Y,SDL_SCANCODE_Y,SDL_KMOD_CTRL)&&edit->SelectedDoorAudioBinding()==binding,"actual bind redo");
                Require(click_item("Inspector","Clear Door audio")&&draw()&&!edit->SelectedDoorAudioBinding()&&!edit->IsDirty(),"actual clear");
                Require(key(SDLK_Z,SDL_SCANCODE_Z,SDL_KMOD_CTRL)&&edit->SelectedDoorAudioBinding()==binding,"actual clear undo");
                Require(key(SDLK_Y,SDL_SCANCODE_Y,SDL_KMOD_CTRL)&&!edit->SelectedDoorAudioBinding(),"actual clear redo");
                Require(key(SDLK_Z,SDL_SCANCODE_Z,SDL_KMOD_CTRL)&&edit->SelectedDoorAudioBinding()==binding,"actual undo to bound");
                Require(key(SDLK_S,SDL_SCANCODE_S,SDL_KMOD_CTRL)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)!=old_recipe&&
                    ReadNativeSourceFile(lock)==old_lock&&ReadNativeSourceFile(path)==old_project,"actual audio Save only recipe");
                auto cold=NativeEditSession::Open(path,error);
                Require(cold&&cold->SelectStep(0)&&cold->SelectedDoorAudioBinding()==binding&&cold->Project().bricks[0].door_audio,"cold exact UI binding");
                EditorExport job;std::string status;
                Require(job.Start(*cold,std::filesystem::u8path(root),std::filesystem::u8path(destination),status),"actual audio player export start");
                const auto deadline=SDL_GetTicks()+45000;
                while(job.Running()&&SDL_GetTicks()<deadline){SDL_Delay(5);job.Poll(status);}
                Require(!job.Running()&&status=="Verified standalone bundle exported.","actual audio EditorExport");
                bgfx::resetView(4);
            }
            else {
            Require(click_item("Scene Hierarchy","Install TriggerZone Brick")&&draw(),"actual install click");
            Require(ReadNativeSourceFile(path)!=old_project&&ReadNativeSourceFile(lock)==old_lock&&
                ReadNativeSourceFile(recipe)==old_recipe&&!edit->IsDirty(),"installed exact lock revision only");
            if(bound)
            {
                Require(click_item("Scene Hierarchy","Door Brick · step 2")&&draw(),"actual select anonymous Door");
                Require(click_item("Inspector","Door ID",.25F),"actual Door ID field");
                SDL_Event id{};id.type=SDL_EVENT_TEXT_INPUT;id.text.windowID=1;id.text.text="side_door";
                Require(QueueEditorInput(id,1)&&draw()&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==old_recipe,"typing ID is draft");
                Require(click_item("Inspector","Apply Door ID")&&draw()&&edit->IsDirty()&&
                    edit->Project().bricks[1].door_instance_id=="side_door"&&ReadNativeSourceFile(recipe)==old_recipe,"actual ID Apply");
                Require(key(SDLK_Z,SDL_SCANCODE_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&edit->Project().bricks[1].door_instance_id.empty(),"SDL identity undo");
                Require(key(SDLK_Y,SDL_SCANCODE_Y,SDL_KMOD_CTRL)&&edit->IsDirty()&&edit->Project().bricks[1].door_instance_id=="side_door","SDL identity redo");
                Require(key(SDLK_S,SDL_SCANCODE_S,SDL_KMOD_CTRL)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)!=old_recipe&&
                    ReadNativeSourceFile(lock)==old_lock,"SDL save ID only");
                old_recipe=ReadNativeSourceFile(recipe);
            }
            Require(click_item("Scene Hierarchy","Add TriggerZone")&&draw(),"actual add draft click");
            Require(edit->Project().bricks.size()==base_count&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==old_recipe,"add draft wrote");
            Require(click_item("Inspector","Trigger ID",.25F),"actual ID field");
            Require(key(SDLK_A,SDL_SCANCODE_A,SDL_KMOD_CTRL),"select ID text");
            SDL_Event text{};text.type=SDL_EVENT_TEXT_INPUT;text.text.windowID=1;text.text.text="zone_ui";
            Require(QueueEditorInput(text,1)&&draw(),"actual text entry");
            const auto enter_number=[&](const char* label,const char* number) {
                if(!click_item("Inspector",label,.5F,2)||!key(SDLK_A,SDL_SCANCODE_A,SDL_KMOD_CTRL))return false;
                SDL_Event input{};input.type=SDL_EVENT_TEXT_INPUT;input.text.windowID=1;input.text.text=number;
                return QueueEditorInput(input,1)&&draw()&&key(SDLK_RETURN,SDL_SCANCODE_RETURN,SDL_KMOD_NONE);
            };
            Require(enter_number("Trigger center (m)","1.35"),"actual center field entry");
            Require(enter_number("Trigger half extents (m)","0.45"),"actual extents field entry");
            Require(edit->Project().bricks.size()==base_count&&ReadNativeSourceFile(recipe)==old_recipe,"typing wrote");
            if(bound)
            {
                const auto choose=[&](const char* label) {
                    if(!click_item("Inspector",label,.25F)||!draw())return false;
                    auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
                    if(stack.empty()||!stack.back().Window)return false;
                    const std::string popup=stack.back().Window->Name;
                    return click_item(popup.c_str(),"side_door")&&draw();
                };
                Require(choose("OnEnter: Interact")&&choose("OnLeave: Interact"),"actual SDL link target combo choices");
                Require(edit->Project().bricks.size()==base_count&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==old_recipe,"combo choices must remain draft");
            }

            Require(click_item("Inspector","Apply trigger draft")&&draw(),"actual Apply click");
            Require(edit->Project().bricks.size()==base_count+1&&edit->Project().bricks[base_count].trigger_zone&&
                edit->Project().bricks[base_count].trigger_zone->instance_id=="zone_ui"&&
                (!bound||(edit->Project().bricks[base_count].trigger_zone->enter_door=="side_door"&&
                    edit->Project().bricks[base_count].trigger_zone->leave_door=="side_door"))&&
                edit->Project().bricks[base_count].position[2]==1.35F&&edit->Project().bricks[base_count].trigger_zone->half_extents[2]==.45F&&
                edit->IsDirty()&&ReadNativeSourceFile(recipe)==old_recipe,"add committed in memory only");
            std::size_t wire_vertices=0;
            for(const auto* list:ImGui::GetDrawData()->CmdLists)
                for(const auto& vertex:list->VtxBuffer)
                    wire_vertices+=(vertex.col&0x00ffffffU)==(IM_COL32(255,206,120,255)&0x00ffffffU);
            Require(wire_vertices>=24,"selected trigger wireframe not submitted");
            Require(click_item("Inspector","Trigger enabled")&&edit->Project().bricks[base_count].trigger_zone->enabled,
                "checkbox draft committed prematurely");
            Require(click_item("Inspector","Apply trigger draft")&&!edit->Project().bricks[base_count].trigger_zone->enabled,"actual configure click");
            Require(key(SDLK_Z,SDL_SCANCODE_Z,SDL_KMOD_CTRL)&&edit->Project().bricks[base_count].trigger_zone->enabled,"SDL undo");
            Require(key(SDLK_Y,SDL_SCANCODE_Y,SDL_KMOD_CTRL)&&!edit->Project().bricks[base_count].trigger_zone->enabled,"SDL redo");
            Require(key(SDLK_Z,SDL_SCANCODE_Z,SDL_KMOD_CTRL)&&edit->Project().bricks[base_count].trigger_zone->enabled,"SDL undo to enabled");
            Require(click_item("Inspector","Remove TriggerZone")&&edit->Project().bricks.size()==base_count,"actual remove click");
            Require(key(SDLK_Z,SDL_SCANCODE_Z,SDL_KMOD_CTRL)&&edit->Project().bricks.size()==base_count+1,"undo remove");
            Require(key(SDLK_S,SDL_SCANCODE_S,SDL_KMOD_CTRL)&&!edit->IsDirty(),"SDL Save");
            const auto saved_recipe=ReadNativeSourceFile(recipe);
            Require(saved_recipe!=old_recipe&&ReadNativeSourceFile(lock)==old_lock,"recipe saved only");
            auto cold=NativeEditSession::Open(path,error);
            Require(cold&&cold->Project().bricks.size()==base_count+1&&cold->Project().bricks[base_count].trigger_zone&&
                cold->Project().bricks[base_count].trigger_zone->instance_id=="zone_ui"&&cold->Project().bricks[base_count].trigger_zone->enabled&&
                (!bound||(cold->Project().bricks[base_count].trigger_zone->enter_door=="side_door"&&
                    cold->Project().bricks[base_count].trigger_zone->leave_door=="side_door"))&&
                cold->Project().bricks[base_count].position[2]==1.35F&&cold->Project().bricks[base_count].trigger_zone->half_extents[2]==.45F,
                "cold reopen");
            // Actual editor exporter, with exact player companion; no shell.
            EditorExport job;std::string status;
            Require(job.Start(*cold,std::filesystem::u8path(root),std::filesystem::u8path(destination),status),"editor player export start");
            const auto deadline=SDL_GetTicks()+45000;
            while(job.Running()&&SDL_GetTicks()<deadline){SDL_Delay(5);job.Poll(status);}
            if(job.Running()||status!="Verified standalone bundle exported.")std::cerr<<status<<'\n';
            Require(!job.Running()&&status=="Verified standalone bundle exported.","actual EditorExport");
            bgfx::resetView(4);
            }
        }
        ImGui::DestroyContext();
        if(audio)std::cout<<"Actual SDL Door audio draft/Apply/Clear/Undo/Redo/Save, cold exact binding and EditorExport PASS\n";
        else std::cout<<"Actual SDL/ImGui install, add draft, typed ID/center/extents, wireframe, Apply, toggle, Undo/Redo, remove, Save, cold reopen and EditorExport PASS\n";
        return true;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';ImGui::DestroyContext();return false;}
}
}

int main(int argc,char** argv)
{
    if(argc!=4&&argc!=5)return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;
    bool ok=false;
    try{ok=CheckUi(argv[1],argv[2],argv[3],argc==5&&std::string_view(argv[4])=="--actions",argc==5&&std::string_view(argv[4])=="--audio");}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();
    return ok?0:3;
}
