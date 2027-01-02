#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "native_npr_pass_schedule.h"
#include "native_character_motion.h"
#include "native_project_files.h"
#include <SDL3/SDL.h>
#include <imgui_internal.h>
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
void Need(bool ok,std::string_view msg){if(!ok)throw std::runtime_error(std::string(msg));}
std::string ReadFile(const fs::path& p){return ReadNativeSourceFile(p);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
constexpr auto panel=fate::npr::comparison_ui;
constexpr auto copy=fate::npr::probe_copy;
using Bytes=std::vector<std::uint8_t>;
struct Backend {
    Backend(){
        bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
        Need(bgfx::init(init),"Actual offscreen Vulkan backend initialization.");
        if(bgfx::getRendererType()!=bgfx::RendererType::Vulkan){bgfx::shutdown();throw std::runtime_error("Actual Vulkan backend mismatch.");}
    }
    ~Backend(){bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(panel);bgfx::resetView(copy);bgfx::shutdown();}
};
struct GuiContext {
    GuiContext(){ImGui::CreateContext();auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;io.DisplaySize={1440,900};}
    ~GuiContext(){ImGui::DestroyContext();}
};
Bytes Read(const SceneViewportTarget& target){
    const auto w=target.Width(),h=target.Height();
    Need(w&&h&&bgfx::isValid(target.Color()),"Actual ordinary viewport target.");
    auto staging=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
    Need(bgfx::isValid(staging)&&staging.idx!=target.Color().idx,"Distinct actual readback texture.");
    Bytes rgba(std::size_t(w)*h*4);
    auto order=fate::npr::BuildNativePassOrder(bgfx::getCaps()->limits.maxViews,false);
    Need(fate::npr::Before(order,fate::npr::viewport_color,panel)&&fate::npr::Before(order,panel,copy),"Actual producer/UI/copy order.");
    bgfx::setViewOrder(0,order.count,order.ids.data());bgfx::setViewMode(copy,bgfx::ViewMode::Sequential);
    bgfx::blit(copy,{.handle=staging},{.handle=target.Color()});auto frame=bgfx::frame();
    const auto ready=bgfx::read({.handle=staging},rgba.data());unsigned advances=0;
    while(!fate::npr::TrioReadbackFrameReached(frame,ready)){frame=bgfx::frame();if(advances<33)++advances;}
    bgfx::destroy(staging);bgfx::resetView(copy);
    Need(advances<=32,"Actual readback complete before release.");
    return rgba;
}
struct Ui {
    EditorImguiRenderer gui;
    EditorWorkspace workspace;
    SceneViewportTarget composite;
    std::string logged;
    explicit Ui(NativeEditSession& edit):workspace(edit){
        Need(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1440,900),"Actual ordinary GUI and viewport.");
    }
    bool Draw(bool log=false) {
        ImGui::NewFrame();if(log)ImGui::LogToBuffer(0);
        workspace.Draw();
        if(log){logged=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}
        ImGui::Render();
        const auto order=fate::npr::BuildNativePassOrder(bgfx::getCaps()->limits.maxViews,false);
        Need(fate::npr::Before(order,fate::npr::viewport_color,panel),"Actual editor producer before UI.");
        bgfx::setViewOrder(0,order.count,order.ids.data());bgfx::setViewFrameBuffer(panel,composite.Framebuffer());
        const bool ok=gui.Submit(*ImGui::GetDrawData(),panel,1440,900);
        const auto completed=bgfx::frame();if(ok)workspace.ProcessEnvironmentRevisionAfterFrame(completed);return ok;
    }
    bool Mouse(SDL_EventType kind,ImVec2 p){
        SDL_Event e{};e.type=kind;
        if(kind==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
        else{e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
        return QueueEditorInput(e,1)&&Draw();
    }
    bool Hit(ImGuiWindow* w,const char* label,bool menu=false,bool nested=false,bool disabled=false,
             ImGuiID explicit_id=0,bool control=false){
        if(!w||!w->Active){std::cerr<<"Inactive actual item "<<label<<'\n';return false;}
        auto id=explicit_id?explicit_id:(menu?ImHashStr(label,0,ImHashStr("##MenuBar",0,w->ID)):
            nested?ImHashStr(label,0,ImHashStr(label,0,w->ID)):w->GetID(label));
        const auto old=ImGui::GetIO().MousePos;
        ImGui::DebugLocateItem(id);
        if(!Draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Unresolved actual item "<<label<<'\n';return false;}
        float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;const auto lo=w->Pos,hi=ImVec2{lo.x+w->Size.x,lo.y+w->Size.y};
        for(const auto* list:ImGui::GetDrawData()->CmdLists)if(list==ImGui::GetForegroundDrawList(w))
            for(const auto& v:list->VtxBuffer)if((v.col&0xffffffU)==0xff00U&&v.pos.x>=lo.x-8&&v.pos.x<=hi.x+8&&v.pos.y>=lo.y-8&&v.pos.y<=hi.y+8&&
                (std::abs(v.pos.x-old.x)>=4||std::abs(v.pos.y-old.y)>=4)){
                x0=std::min(x0,v.pos.x);y0=std::min(y0,v.pos.y);x1=std::max(x1,v.pos.x);y1=std::max(y1,v.pos.y);
            }
        if(!menu){const auto clip=w->InnerClipRect;x0=std::max(x0+3,clip.Min.x+1);x1=std::min(x1-3,clip.Max.x-1);
            y0=std::max(y0+3,clip.Min.y+1);y1=std::min(y1-3,clip.Max.y-1);}
        if(!(x1>x0&&y1>y0)){std::cerr<<"No visible actual item "<<label<<'\n';return false;}
        for(float x:{.2F,.5F,.8F}){
            ImVec2 p{x0+x*(x1-x0),(y0+y1)*.5F};if(!Mouse(SDL_EVENT_MOUSE_MOTION,p))return false;
            auto& g=*ImGui::GetCurrentContext();
            if(g.HoveredWindow!=w||g.HoveredId!=id||g.HoveredIdIsDisabled!=disabled)continue;
            if(!control)return Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&Mouse(SDL_EVENT_MOUSE_BUTTON_UP,p);
            SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.scancode=SDL_SCANCODE_LCTRL;
            e.key.key=SDLK_LCTRL;e.key.mod=SDL_KMOD_CTRL;
            if(!QueueEditorInput(e,1)||!Draw())return false;
            const bool clicked=Mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&Mouse(SDL_EVENT_MOUSE_BUTTON_UP,p);
            e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;
            return QueueEditorInput(e,1)&&Draw()&&clicked;
        }
        std::cerr<<"Actual item hover/ID mismatch "<<label<<'\n';return false;
    }
    bool Key(SDL_Scancode scan,SDL_Keycode code,SDL_Keymod mod=SDL_KMOD_NONE){
        SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.scancode=scan;e.key.key=code;e.key.mod=mod;
        if(!QueueEditorInput(e,1)||!Draw())return false;
        e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;return QueueEditorInput(e,1)&&Draw()&&Draw();
    }
    bool Field(ImGuiWindow* w,const char* label,const char* value){
        if(!Hit(w,label)||!Key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_CTRL))return false;
        SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
        return QueueEditorInput(e,1)&&Draw()&&Key(SDL_SCANCODE_RETURN,SDLK_RETURN)&&Draw();
    }
    bool Menu(const char* menu,const char* item){
        if(!Hit(ImGui::FindWindowByName("##MainMenuBar"),menu,true))return false;
        auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
        return !stack.empty()&&Hit(stack.back().Window,item)&&Draw();
    }
};

auto MotionFiles(const fs::path& root){
    std::map<std::string,std::string> files;
    for(const auto& row:fs::directory_iterator(root)){
        const auto name=row.path().filename().generic_string();
        if(name.starts_with("motion-")&&name.ends_with(".motion.json")){
            Need(!row.is_symlink()&&row.is_regular_file(),"Actual canonical generated motion payload.");
            files.emplace(name,Hash(ReadFile(row.path())));
        }
    }
    return files;
}
ImGuiWindow* Modal(){return ImGui::FindWindowByName("Bind Scene Motion");}
bool OpenMotion(Ui& ui){return ui.Menu("Actor","Scene Motion...")&&ui.Draw(true)&&Modal()&&Modal()->Active&&
    !ui.workspace.CanPlay()&&!ui.workspace.MayClose();}
bool Nonuniform(const Bytes& pixels){
    if(pixels.size()<8||pixels.size()%4)return false;
    for(std::size_t i=4;i<pixels.size();i+=4)
        if(pixels[i]!=pixels[0]||pixels[i+1]!=pixels[1]||pixels[i+2]!=pixels[2])return true;
    return false;
}
struct OccupiedTextures {
    std::vector<bgfx::TextureHandle> handles;
    void Exhaust(){
        const auto cap=bgfx::getCaps()->limits.maxTextures;
        Need(cap>0&&cap<=8192,"Actual bounded backend texture capacity.");
        handles.reserve(cap);
        for(unsigned i=0;i<cap;++i){
            auto h=bgfx::createTexture2D(1,1,false,1,bgfx::TextureFormat::RGBA8);
            if(!bgfx::isValid(h))break;
            handles.push_back(h);
        }
        Need(!handles.empty()&&handles.size()<cap,"Actual backend texture handle exhaustion.");
        std::cout<<"Actual Scene Motion texture exhaustion handles "<<handles.size()<<'\n';
    }
    ~OccupiedTextures(){for(auto h:handles)bgfx::destroy(h);}
};
void DrainReleasedTextures(){for(unsigned i=0;i<4;++i)bgfx::frame();}
void CheckAcceptedPose(Ui& ui,const CharacterMotionClip& clip,const NativeProject& p){
    NativeCharacterMotion raw;
    const auto actual=ui.workspace.PresentedCharacterPose();
    Need(p.character&&raw.Initialize(*p.character,clip)&&raw.SampleLoop(0.F)&&actual&&
        std::ranges::equal(*actual,raw.WorldPose()),"Actual accepted first selected native pose.");
}
bool Hit(Ui& ui,const char* label,bool disabled=false){
    return ui.Hit(Modal(),label,false,false,disabled)&&ui.Draw(true);
}
bool ClipRow(Ui& ui,int row,bool disabled=false){
    auto* parent=Modal();if(!parent)return false;
    const auto list_id=parent->GetID("Clip");
    ImGuiWindow* child=nullptr;
    for(auto* w:ImGui::GetCurrentContext()->Windows)
        if(w->ParentWindow==parent&&w->ChildId==list_id&&w->Active){child=w;break;}
    if(!child)return false;
    // Existing editor list row is PushID(i) then Selectable("##motion-clip").
    const auto id=ImHashStr("##motion-clip",0,child->GetID(row));
    return ui.Hit(child,"##motion-clip",false,false,disabled,id)&&ui.Draw(true);
}
bool ReadCatalog(Ui& ui,const fs::path& clip){
    if(!ui.Field(Modal(),"##motion-glb-path",clip.string().c_str()))return false;
    // Actual picker preselects the explicitly typed canonical file in its
    // actual directory. Confirm through the visible Browse/Use File controls.
    if(!Hit(ui,"Browse...##motion-glb"))return false;
    auto* picker=ImGui::FindWindowByName("Choose Motion GLB");
    if(!ui.Hit(picker,"Use File")||!ui.Draw())return false;
    return Hit(ui,"Read Clips");
}
void CheckColdPose(const fs::path& project,const CharacterMotionClip& reference,
    std::string_view digest,std::string_view rig){
    std::string error;const auto cold=NativeEditSession::Open(project.string().c_str(),error);
    Need(bool(cold)&&!cold->IsDirty(),"Actual independent cold scene motion open.");
    const auto& p=cold->Project();
    Need(p.character&&p.character_motion&&!p.character_binds_player&&!p.character_route_goal&&
         p.character_runtime_sha256==rig&&p.character_motion_sha256==digest&&
         p.character_motion->duration_seconds==reference.duration_seconds,"Actual cold saved clip/rig identity.");
    NativeCharacterMotion bound,raw;
    Need(bound.Initialize(*p.character,*p.character_motion)&&raw.Initialize(*p.character,reference),"Actual two native samplers.");
    std::vector<CharacterMatrix> start;
    for(float f:{0.F,.25F,.5F,.75F}){
        const auto t=f*reference.duration_seconds;
        Need(bound.SampleLoop(t)&&raw.SampleLoop(t)&&std::ranges::equal(bound.WorldPose(),raw.WorldPose()),
            "Actual same-rig source vs SDL-bound clip cold pose.");
        if(f==0)start.assign(bound.WorldPose().begin(),bound.WorldPose().end());
        if(f==.25F)Need(!std::ranges::equal(bound.WorldPose(),start),"Actual nontrivial selected motion.");
    }
}
}
void RunSceneMotionBindUi(NativeEditSession& edit,const fs::path& project,const fs::path& clip,
    const CharacterMotionClip& clip_a,const CharacterMotionClip& clip_b)
{
    // The caller shares the exact CPU fixture's owned-temp/inventory guard,
    // confined native preflight and actual unanimated actor binding.
    const auto root=project.parent_path(),recipe=root/"navigation.recipe.json";
    const auto seed=ReadFile(project),recipe_bytes=ReadFile(recipe),rig=edit.Project().character_runtime_sha256,
        material=edit.Project().character_material_sha256;
    Need(!edit.Project().character_motion&&MotionFiles(root).empty(),"No clip bound/staged before actual SDL action.");
    Backend backend;GuiContext context;Ui ui(edit);
    Need(ui.Draw()&&ui.Draw()&&ui.Draw(),"Actual ordinary unanimated Editor frames.");
    // Actual typed, noncommitted placement form (not injected controller state).
    Need(ui.Hit(ImGui::FindWindowByName("Fate Scene"),"Place Static Asset")&&ui.Draw()&&
        ui.Field(ImGui::FindWindowByName("Static Scene Placement"),"##CookedAssetManifest","unapplied-placement-draft.asset.json")&&
        ui.Hit(ImGui::FindWindowByName("Static Scene Placement"),"Cancel")&&ui.Draw()&&
        ui.workspace.StaticPlacementManifestDraft()=="unapplied-placement-draft.asset.json"&&!edit.IsDirty(),
        "Actual retained value-only placement draft.");
    const auto initial=Read(ui.workspace.OrdinaryViewportTarget());
    const auto initial_handle=ui.workspace.OrdinaryViewportTarget().Color().idx;
    Need(Nonuniform(initial),"Actual nonuniform ordinary scene viewport.");
    Need(OpenMotion(ui)&&ReadCatalog(ui,clip)&&ClipRow(ui,0),"Actual SDL scene motion modal/file picker/list selected first clip.");
    Need(Hit(ui,"Stage Scene Clip"),"Actual SDL Stage first clip.");
    const auto one=MotionFiles(root);
    Need(one.size()==1&&ReadFile(project)==seed&&ReadFile(recipe)==recipe_bytes&&
        !edit.Project().character_motion&&ui.logged.find("Staged immutable motion asset")!=std::string::npos,
        "Actual Stage writes only immutable clip, no descriptor/binding.");
    const auto [a_name,a_sha]=*one.begin();
    // Changing the selection invalidates the exact receipt. No automatic bind.
    Need(ClipRow(ui,1)&&Hit(ui,"Validate and Bind Scene Clip",true)&&
        ReadFile(project)==seed&&MotionFiles(root)==one,"Actual different selected row invalidates Stage token.");
    Need(ClipRow(ui,0)&&Hit(ui,"Stage Scene Clip")&&MotionFiles(root)==one,"Actual SDL restage first clip.");
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(Hit(ui,"Validate and Bind Scene Clip")&&ReadFile(project)==seed&&ReadFile(recipe)==recipe_bytes&&
            MotionFiles(root)==one&&!edit.Project().character_motion&&
            ui.workspace.OrdinaryViewportTarget().Color().idx==initial_handle&&
            ui.workspace.StaticPlacementManifestDraft()=="unapplied-placement-draft.asset.json"&&
            ui.logged.find("renderer")!=std::string::npos&&ui.logged.find("Project unchanged")!=std::string::npos,
            "Actual GUI candidate renderer resource refusal before descriptor CAS.");
    }
    DrainReleasedTextures();
    Need(Read(ui.workspace.OrdinaryViewportTarget())==initial&&ReadFile(project)==seed,
        "Actual exact retained old native pixels after candidate failure and drain.");
    Need(Hit(ui,"Validate and Bind Scene Clip")&&
        ui.logged.find("Current accepted native candidate frame (verified before Save)")!=std::string::npos&&
        ui.workspace.OrdinaryViewportTarget().Color().idx!=initial_handle&&
        ui.workspace.StaticPlacementManifestDraft()=="unapplied-placement-draft.asset.json",
        "Actual SDL first Bind adopts accepted native frame and preserves placement draft.");
    CheckAcceptedPose(ui,clip_a,edit.Project());
    Need(Hit(ui,"Close")&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&!edit.IsDirty()&&
        ui.workspace.StaticPlacementManifestDraft()=="unapplied-placement-draft.asset.json",
        "Actual ordinary workspace after explicit Bind, unchanged value-only draft.");
    auto expected=J::parse(seed);expected["character"]["motion"]={{"path",a_name},{"sha256",a_sha}};
    Need(J::parse(ReadFile(project))==expected&&ReadFile(recipe)==recipe_bytes&&edit.Project().character_motion&&
        edit.Project().character_material_sha256==material,"Only first motion binding field changes.");
    CheckColdPose(project,clip_a,a_sha,rig);
    Need(Nonuniform(Read(ui.workspace.OrdinaryViewportTarget())),"Actual nonuniform prepared first scene clip viewport.");
    // This cue setup/clear is explicitly the existing author API, not a
    // simulated SDL cue operation. Its own real cue UI has separate proof.
    std::string error;
    Need(bool(edit.ConfigureClipHitstop(NativeClipHitstop{.25,6},error)),"Existing explicit saved cue setup API: "+error);
    Need(ui.workspace.OpenProject(project,error)&&ui.Draw()&&ui.Draw(),"Cold actual Editor reload with saved cue.");
    const auto marked=ReadFile(project);Need(edit.Project().character_clip_hitstop.has_value(),"Actual existing saved marker.");
    Need(OpenMotion(ui)&&ReadCatalog(ui,clip)&&ClipRow(ui,1)&&Hit(ui,"Stage Scene Clip"),"Actual SDL second clip staged with old marker.");
    const auto two=MotionFiles(root);
    Need(two.size()==2&&two.contains(a_name)&&two.at(a_name)==a_sha&&ReadFile(project)==marked,
        "Actual second digest asset only while old cue is saved.");
    Need(Hit(ui,"Validate and Bind Scene Clip",true)&&ReadFile(project)==marked&&
        ui.logged.find("Clear saved hitstop and smear markers explicitly")!=std::string::npos,
        "Actual disabled Bind with existing marker, exact source unchanged.");
    Need(Hit(ui,"Cancel")&&ui.Draw()&&ui.workspace.CanPlay()&&ReadFile(project)==marked,"Actual SDL Cancel leaves marker and Stage unbound.");
    Need(bool(edit.ConfigureClipHitstop(std::nullopt,error)),"Existing explicit marker clear API: "+error);
    Need(ui.workspace.OpenProject(project,error)&&ui.Draw()&&ui.Draw()&&!edit.Project().character_clip_hitstop,
        "Actual cold reopen after explicit marker clear.");
    const auto cleared=ReadFile(project);
    Need(OpenMotion(ui)&&ReadCatalog(ui,clip)&&ClipRow(ui,1)&&Hit(ui,"Stage Scene Clip")&&
        MotionFiles(root)==two&&ReadFile(project)==cleared,"Actual explicit restage on new saved revision, no auto bind.");
    const auto b=std::ranges::find_if(two,[&](const auto& row){return row.first!=a_name;});
    const auto previous_handle=ui.workspace.OrdinaryViewportTarget().Color().idx;
    Need(b!=two.end()&&Hit(ui,"Validate and Bind Scene Clip")&&
        ui.logged.find("Current accepted native candidate frame (verified before Save)")!=std::string::npos&&
        ui.workspace.OrdinaryViewportTarget().Color().idx!=previous_handle,
        "Actual SDL replacement Bind accepted exact new viewport owner.");
    CheckAcceptedPose(ui,clip_b,edit.Project());
    Need(Hit(ui,"Close")&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay(),"Actual ordinary workspace after replacement.");
    const auto& [b_name,b_sha]=*b;
    expected["character"]["motion"]={{"path",b_name},{"sha256",b_sha}};
    Need(J::parse(ReadFile(project))==expected&&ReadFile(recipe)==recipe_bytes&&MotionFiles(root)==two&&
        edit.Project().character_runtime_sha256==rig&&edit.Project().character_material_sha256==material&&
        !edit.IsDirty()&&!ui.workspace.PlayRequested(),"Actual replacement changes only motion mapping, old source retained.");
    CheckColdPose(project,clip_b,b_sha,rig);
    Need(Nonuniform(Read(ui.workspace.OrdinaryViewportTarget())),"Actual nonuniform prepared replacement scene clip viewport.");
    std::cout<<"SceneMotionBinding,"<<a_name<<','<<b_name<<'\n';
    std::cout<<"ACTUAL_SCENE_MOTION_BIND_UI actual SDL Browse/Read Clips/selection/Stage/Bind A and B, token-invalid and saved-marker disabled checks, API cue setup/explicit clear, cold native pose, completed native candidate frame/readback, resource refusal/drain and retained value-only placement draft. No Play or normal window.\n";
}

#ifdef FATE_NATIVE_SCENE_MOTION_AUDITION_UI_TEST
namespace {
std::map<std::string,std::string> PreviewInventory(const fs::path& root){
    std::map<std::string,std::string> rows;
    for(const auto& entry:fs::recursive_directory_iterator(root)){
        Need(!entry.is_symlink()&&fs::canonical(entry.path())==entry.path(),"Canonical generated preview input.");
        const auto name=entry.path().lexically_relative(root).generic_string();
        if(entry.is_directory())rows.emplace(name,"directory");
        else{
            Need(entry.is_regular_file()&&entry.file_size()<=32*1024*1024,"Bounded generated preview input.");
            rows.emplace(name,Hash(ReadFile(entry.path())));
        }
    }
    return rows;
}
bool AuditionSlider(Ui& ui,const char* value){
    auto* modal=Modal();if(!modal)return false;
    const auto id=modal->GetID("Audition phase");
    if(!ui.Hit(modal,"Audition phase",false,false,false,id,true)||ImGui::GetCurrentContext()->ActiveId!=id||
        !ui.Key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_CTRL))return false;
    SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
    return QueueEditorInput(e,1)&&ui.Draw()&&ui.Key(SDL_SCANCODE_RETURN,SDLK_RETURN)&&ui.Draw();
}
}
void RunSceneMotionAuditionUi(NativeEditSession& edit,const fs::path& project,const fs::path& clip,
    const fs::path& bad,const CharacterMotionClip& a,const CharacterMotionClip& b){
    const auto root=project.parent_path(),recipe=root/"navigation.recipe.json";
    const auto seed=ReadFile(project),recipe_bytes=ReadFile(recipe),source=ReadFile(clip),wrong=ReadFile(bad);
    const auto digest=Hash(source),bad_digest=Hash(wrong);
    const auto initial_inventory=PreviewInventory(root);
    Need(!edit.Project().character_motion&&MotionFiles(root).empty(),"Actual initially unanimated actor/no staged files.");
    std::string error;const auto catalog=NativeGlbMotionSource::Open(clip,error);
    Need(catalog&&catalog->Sha256()==digest,"Exact actual immutable source catalog.");
    const auto raw=edit.PreviewSceneGlbMotion(*catalog,0,error);
    Need(raw&&raw->duration_seconds==a.duration_seconds&&raw->tracks.size()==a.tracks.size()&&raw->tracks.size()==1&&raw->tracks.front().node==a.tracks.front().node&&
        raw->tracks.front().keys.size()==a.tracks.front().keys.size(),
        "Actual core read-only clip preview preflight.");
    for(std::size_t i=0;i<a.tracks.front().keys.size();++i)
        Need(raw->tracks.front().keys[i].time_seconds==a.tracks.front().keys[i].time_seconds&&
            raw->tracks.front().keys[i].local_rotation_xyzw==a.tracks.front().keys[i].local_rotation_xyzw,
            "Actual immutable catalog local preview track equality.");
    Need(!edit.PreviewSceneGlbMotion(*catalog,2,error)&&error.find("listed motion clip")!=std::string::npos,
        "Actual out-of-range selected row refusal.");
    Backend backend;GuiContext context;Ui ui(edit);
    Need(ui.Draw()&&ui.Draw()&&ui.Draw(),"Actual ordinary initial scene frames.");
    const auto old_handle=ui.workspace.OrdinaryViewportTarget().Color().idx;
    const auto old_pose=ui.workspace.PresentedCharacterPose();
    const auto old_pixels=Read(ui.workspace.OrdinaryViewportTarget());
    Need(old_pose&&Nonuniform(old_pixels),"Actual old ordinary viewport and pose.");
    const auto unchanged=[&]{
        return ReadFile(project)==seed&&ReadFile(recipe)==recipe_bytes&&ReadFile(clip)==source&&ReadFile(bad)==wrong&&
            MotionFiles(root).empty()&&PreviewInventory(root)==initial_inventory&&!edit.IsDirty()&&!edit.Project().character_motion&&
            ui.workspace.OrdinaryViewportTarget().Color().idx==old_handle&&
            ui.workspace.PresentedCharacterPose()==old_pose&&!ui.workspace.PlayRequested();
    };
    const auto check=[&](const CharacterMotionClip& reference,int row,float phase){
        NativeCharacterMotion sampler;
        const auto pose=ui.workspace.SceneMotionAuditionPose();
        const auto* target=ui.workspace.SceneMotionAuditionTarget();
        Need(target&&target->Color().idx!=old_handle&&ui.workspace.SceneMotionAuditionPhase()==phase&&
            ui.workspace.SceneMotionAuditionDigest()==digest&&ui.workspace.SceneMotionAuditionRow()==row&&
            sampler.Initialize(*edit.Project().character,reference)&&
            sampler.SampleLoop(NativeMotionAudition::SecondsAtPhase(phase,reference.duration_seconds))&&
            pose&&std::ranges::equal(*pose,sampler.WorldPose())&&unchanged(),
            "Actual independent selected source pose and retained old Project/pose.");
        const auto pixels=Read(*target);
        Need(Nonuniform(pixels)&&target->Width()==ui.workspace.OrdinaryViewportTarget().Width()&&
            target->Height()==ui.workspace.OrdinaryViewportTarget().Height()&&pixels.size()==old_pixels.size()&&
            Read(ui.workspace.OrdinaryViewportTarget())==old_pixels,
            "Actual fixed-size candidate readback and unchanged retained ordinary pixels.");
        return pixels;
    };
    Need(OpenMotion(ui)&&ReadCatalog(ui,clip)&&ClipRow(ui,0)&&Hit(ui,"Preview Selected Clip"),
        "Actual SDL first raw clip audition without Stage.");
    const auto first_pixels=check(a,0,0.F);
    std::size_t max_changed=0;
    const auto first=ui.workspace.SceneMotionAuditionPose();
    for(const auto& [phase,text]:std::array<std::pair<float,const char*>,3>{{{.25F,"0.25"},{.5F,"0.5"},{.75F,"0.75"}}}){
        Need(AuditionSlider(ui,text)&&Hit(ui,"Sample Preview Phase"),"Actual SDL nontrivial audition phase.");
        const auto pixels=check(a,0,phase);
        Need(ui.workspace.SceneMotionAuditionPose()!=first,"Actual nontrivial selected raw pose.");
        std::size_t changed=0;
        for(std::size_t k=0;k<pixels.size();k+=4)
            if(!std::equal(pixels.begin()+k,pixels.begin()+k+4,first_pixels.begin()+k))++changed;
        max_changed=std::max(max_changed,changed);
        std::cout<<"SceneMotionAuditionPixels,"<<phase<<','<<changed<<'\n';
    }
    Need(max_changed>=16,"Actual visible motion: at least 16 changed fixed-frame native RGBA pixel centers across predefined phases.");
    Need(Hit(ui,"Stage Scene Clip",true)&&ClipRow(ui,1,true)&&Hit(ui,"Read Clips",true)&&
        ui.workspace.SceneMotionAuditionRow()==0&&ui.workspace.SceneMotionAuditionDigest()==digest&&unchanged(),
        "Actual Stage/catalog/other row disabled while audition owns separate preview.");
    const auto* retained=ui.workspace.SceneMotionAuditionTarget();
    Need(retained,"Actual retained audition target.");
    const auto retained_handle=retained->Color().idx;const auto retained_pixels=Read(*retained);
    const auto retained_pose=ui.workspace.SceneMotionAuditionPose();
    Need(AuditionSlider(ui,"0.5"),"Actual new preview phase draft.");
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(Hit(ui,"Sample Preview Phase")&&ui.logged.find("renderer")!=std::string::npos&&unchanged()&&
            ui.workspace.SceneMotionAuditionTarget()&&ui.workspace.SceneMotionAuditionTarget()->Color().idx==retained_handle&&
            ui.workspace.SceneMotionAuditionPhase()==.75F&&ui.workspace.SceneMotionAuditionPose()==retained_pose,
            "Actual texture allocation refusal retains prior audition and ordinary owner.");
    }
    DrainReleasedTextures();
    Need(Read(*ui.workspace.SceneMotionAuditionTarget())==retained_pixels&&
        Read(ui.workspace.OrdinaryViewportTarget())==old_pixels&&unchanged(),"Actual resource drain retains both exact fronts.");
    Need(Hit(ui,"Close Preview")&&!ui.workspace.SceneMotionAuditionTarget()&&unchanged(),"Actual close retires only audition.");
    Need(ClipRow(ui,1)&&Hit(ui,"Preview Selected Clip"),"Actual second selected clip preview, no stale row.");
    check(b,1,0.F);
    Need(AuditionSlider(ui,"0.5")&&Hit(ui,"Sample Preview Phase"),"Actual second selected clip phase.");
    check(b,1,.5F);
    Need(Hit(ui,"Close Preview")&&!ui.workspace.SceneMotionAuditionTarget()&&ReadCatalog(ui,bad)&&ClipRow(ui,0)&&
        Hit(ui,"Preview Selected Clip")&&ui.logged.find("hierarchy")!=std::string::npos&&!ui.workspace.SceneMotionAuditionTarget()&&unchanged(),
        "Actual incompatible ancestry refused, no stale preview or writes.");
    Need(Hit(ui,"Cancel")&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&unchanged()&&
        Read(ui.workspace.OrdinaryViewportTarget())==old_pixels,"Actual close/cancel retains ordinary native scene.");
    Need(Hash(ReadFile(clip))==digest&&Hash(ReadFile(bad))==bad_digest,"Exact source bytes unchanged.");
    std::cout<<"ACTUAL_SCENE_MOTION_AUDITION_UI two actual GLB rows, independent raw poses at three nontrivial phases, retained old front, no Stage or Bind, wrong ancestry and real resource failure/drain.\\n";
}
#endif
