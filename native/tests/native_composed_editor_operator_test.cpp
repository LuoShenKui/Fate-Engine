#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "editor_play.h"
#include "native_session.h"
#include "native_character_motion.h"
#include "native_scene_feature_motion.h"
#include "native_glb_motion.h"
#include "native_motion_json.h"
#include "native_npr_pass_schedule.h"
#include "native_project_files.h"
#include "world_kernel.h"
#include "navigation_mesh.h"
#include "physics_world.h"
#include <SDL3/SDL.h>
#include <imgui_internal.h>
#include <picosha2.h>
#include <json.hpp>
#include <map>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#include <poll.h>
#include <cerrno>
#include <chrono>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
namespace fs=std::filesystem;
void Need(bool ok,std::string_view msg){if(!ok)throw std::runtime_error(std::string(msg));}
constexpr std::string_view sentinel="FATE_COMPOSED_EDITOR_OPERATOR_DISPOSABLE_V1\n";
constexpr auto panel=fate::npr::comparison_ui;
constexpr auto copy=fate::npr::probe_copy;
using Bytes=std::vector<std::uint8_t>;
std::string Digest(const std::string& s){return picosha2::hash256_hex_string(s);}
bool OwnedRegular(const fs::path& p){
    struct stat s{};return fs::canonical(p)==p&&::lstat(p.c_str(),&s)==0&&
        S_ISREG(s.st_mode)&&s.st_uid==::getuid()&&s.st_nlink==1;
}
// Exact private generated input inventory. Validate every regular file and
// every decoder read before creating the mutable session. This fixture is
// trusted/quiescent after preflight (no concurrent writers), not a hostile
// filesystem sandbox or general-purpose user-project editor.
struct InputPin{std::size_t size;std::string sha;};
using Pins=std::map<fs::path,InputPin>;
std::string BoundedRead(const fs::path& p,std::size_t limit){
    Need(OwnedRegular(p),"Generated inventory requires regular owner single-link canonical file.");
    const auto size=fs::file_size(p);Need(size>0&&size<=limit,"Generated input exceeds bounded byte inventory.");
    const auto bytes=ReadNativeSourceFile(p);Need(bytes.size()==size,"Generated bounded file size changed.");return bytes;
}
bool HexSha(std::string_view s){
    return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
Pins VerifyInventory(const fs::path& root,const fs::path& marker,std::string_view marker_sha,
    std::string_view kind="fate.composed-editor-operator-fixture.v1",std::size_t max_file=8*1024*1024){
    Need(max_file<=32*1024*1024,"Bounded test inventory profile.");
    const auto bytes=BoundedRead(marker,128*1024);
    Need(HexSha(marker_sha)&&Digest(bytes)==marker_sha,"Exact inventory SHA mismatch.");
    const auto doc=nlohmann::json::parse(bytes);
    Need(doc.is_object()&&doc.size()==2&&doc.at("schema")==kind&&
        doc.at("files").is_array()&&!doc.at("files").empty()&&doc.at("files").size()<=256,"Exact bounded generated closure schema.");
    Pins pins;std::size_t total=0;
    for(const auto& row:doc.at("files")){
        Need(row.is_object()&&row.size()==3&&row.at("path").is_string()&&row.at("size").is_number_unsigned()&&row.at("sha256").is_string(),
             "Typed generated inventory row.");
        const auto spelling=row.at("path").get<std::string>();const auto rel=fs::path(spelling);
        Need(!spelling.empty()&&spelling.size()<=512&&spelling.find('\\')==std::string::npos&&
             !rel.is_absolute()&&rel.lexically_normal()==rel&&
             std::ranges::none_of(rel,[](const auto& p){return p.empty()||p=="."||p=="..";}),"Generated inventory path not confined.");
        const auto size=row.at("size").get<std::size_t>();const auto digest=row.at("sha256").get<std::string>();
        Need(size>0&&size<=max_file&&total<=32*1024*1024-size&&HexSha(digest),"Generated input budget or digest.");
        total+=size;Need(pins.emplace(root/rel,InputPin{size,digest}).second,"Duplicate generated inventory path.");
    }
    std::set<fs::path> seen;std::size_t directories=0;
    for(const auto& entry:fs::recursive_directory_iterator(root)){
        const auto path=entry.path();struct stat st{};
        Need(::lstat(path.c_str(),&st)==0&&st.st_uid==::getuid()&&fs::canonical(path)==path,
             "Generated inventory directory/file is not owner canonical.");
        if(S_ISDIR(st.st_mode)){Need(++directories<=256,"Generated inventory directory budget.");continue;}
        Need(S_ISREG(st.st_mode)&&st.st_nlink==1,"Generated inventory contains a symlink, special or linked file.");
        const auto found=pins.find(path);
        Need(found!=pins.end()&&seen.insert(path).second&&static_cast<std::size_t>(st.st_size)==found->second.size&&
             Digest(BoundedRead(path,max_file))==found->second.sha,"Generated closure member differs from pinned inventory.");
    }
    Need(seen.size()==pins.size(),"Generated closure inventory incomplete.");
    return pins;
}
class ConfinedRead final:public NativeProjectFileAccess{
public:
    explicit ConfinedRead(const Pins& pins):pins_(pins){}
    void BeforeRead(const fs::path& file)override{
        const auto p=file.lexically_normal();
        const auto it=pins_.find(p);
        Need(file.is_absolute()&&it!=pins_.end(),"Generated decoder read outside exact pinned closure.");
        Need(OwnedRegular(p)&&fs::file_size(p)==it->second.size,"Generated decoder member changed before read.");
    }
    void AfterRead(const fs::path& file,std::string_view bytes)override{
        const auto& pin=pins_.at(file.lexically_normal());
        Need(bytes.size()==pin.size&&picosha2::hash256_hex_string(bytes.begin(),bytes.end())==pin.sha,
             "Generated decoder consumed different bytes.");
    }
private:
    const Pins& pins_;
};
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
void SameIdentity(const NativeProject& p,const std::string& primary,const std::string& peer,const std::string& prop,float scale,
                  const std::vector<NativeStaticInstance>* group=nullptr){
    Need(p.character&&p.character_binds_player&&p.character_runtime_sha256==primary&&
        p.additional_actors.size()==1&&p.additional_actors.front().id=="composition_npc"&&
        p.additional_actors.front().binding.character_runtime_sha256==peer&&
        !p.additional_actors.front().binding.character_binds_player,"Same two independently bound actor identities.");
    if(group)Need(p.static_instances==*group,"Exact committed or copied group rows.");
    Need(p.static_instances.size()==(group?group->size():1)&&p.static_instances.front().id==prop&&
        p.static_instances.front().position==std::array{.25F,.15F,8.75F}&&
        p.static_instances.front().yaw_degrees==90.F&&p.static_instances.front().uniform_scale==scale&&
        p.static_instances.front().mesh_collision,"Same transformed prop identity and exact edited scale.");
    Need(p.bricks.size()==3&&p.bricks[1].door_instance_id=="side_door"&&p.bricks[2].trigger_zone&&
        p.bricks[2].trigger_zone->instance_id=="zone_ui"&&p.bricks[2].trigger_zone->enter_door=="side_door"&&
        p.bricks[2].trigger_zone->leave_door=="side_door","Same authored Trigger/Door relationships.");
}
}
namespace {
bool ExternalStop(unsigned completed_frames,std::int64_t actual_kernel_pid){
    struct stat st{};
    if(::fstat(STDIN_FILENO,&st)!=0||!S_ISFIFO(st.st_mode)||completed_frames!=4||actual_kernel_pid<=0)return false;
    std::cout<<"ComposedOperatorActiveStopReady,"<<completed_frames<<','<<actual_kernel_pid<<'\n'<<std::flush;
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);
    std::string token;
    while(std::chrono::steady_clock::now()<deadline){
        const auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
        if(remaining<=0)return false;
        pollfd in{STDIN_FILENO,POLLIN,0};
        const int result=::poll(&in,1,static_cast<int>(remaining));
        if(result<0&&errno==EINTR)continue;
        if(result<=0||(in.revents&(POLLERR|POLLNVAL)))return false;
        if(!(in.revents&(POLLIN|POLLHUP)))return false;
        char bytes[16];const auto count=::read(STDIN_FILENO,bytes,sizeof(bytes));
        if(count<0&&errno==EINTR)continue;
        if(count<0)return false;
        if(!count)return token=="STOP\n";
        token.append(bytes,static_cast<std::size_t>(count));
        if(token.size()>5||!std::string_view("STOP\n").starts_with(token))return false;
    }
    return false;
}
}
namespace {
struct ActualLayoutSource {
    std::vector<NativeStaticInstance> rows;
    std::string marker_bytes,marker_sha;
};
ActualLayoutSource SaveLayoutSource(const fs::path& root,const fs::path& marker,const Pins& pins)
{
    const auto author=root/"layout-author",project=author/"navigation.project.json",recipe=author/"navigation.recipe.json";
    Pins source_pins;
    for(const auto& [path,stamp]:pins){
        const auto rel=path.lexically_relative(author);
        if(!rel.empty()&&*rel.begin()!="..")source_pins.emplace(path,stamp);
    }
    Need(source_pins.contains(project)&&source_pins.contains(recipe)&&!fs::exists(fs::symlink_status(marker)),
         "Exact separate generated source A and fresh external layout marker.");
    const auto descriptor=BoundedRead(project,8*1024*1024),recipe_before=BoundedRead(recipe,8*1024*1024);
    const auto doc=nlohmann::json::parse(descriptor);
    Need(doc.at("version")==1&&doc.at("recipe")=="navigation.recipe.json"&&doc.at("brick_lockfile")=="navigation.brick.lock.json"&&
         doc.at("asset_manifest")=="navigation.asset.json"&&!doc.contains("character")&&!doc.contains("additional_actors")&&
         doc.at("fidelity").at("default")=="classic-cel","Exact independent generated layout-author project.");
    std::string error;NativeProjectSource source;ConfinedRead gate(source_pins);
    const auto verified=LoadNativeProjectForEdit(project.string().c_str(),error,source,&gate);
    Need(verified&&source.project_path==project&&source.recipe_path==recipe&&source.project_bytes==descriptor&&source.recipe_bytes==recipe_before,
         "Actual source A confined decoder before editable session.");
    auto edit=NativeEditSession::Open(project.string().c_str(),error);
    Need(edit&&!edit->IsDirty()&&edit->Project().static_instances.size()==2&&!edit->Project().character,
         "Actual saved local static layout source A.");
    const auto rows=edit->Project().static_instances;
    Need(rows[0].id=="layout-source-a"&&rows[1].id=="layout-source-b"&&rows[0].manifest=="source-assets/alpha/navigation.asset.json"&&
         rows[1].manifest=="source-assets/beta/navigation.asset.json"&&rows[0].runtime_sha256!=rows[1].runtime_sha256&&
         rows[0].position==std::array<float,3>{}&&rows[1].position==std::array{1.875F,0.F,0.F}&&
         rows[0].yaw_degrees==89.F&&rows[1].yaw_degrees==89.F&&rows[0].uniform_scale==.15F&&rows[1].uniform_scale==.1F&&
         rows[0].mesh_collision&&rows[1].mesh_collision,"Exact two ordinary authored source props and safe relative transform.");
    const auto revision=edit->GeometryRevision();
    Backend backend;GuiContext context;Ui ui(*edit);
    Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay(),"Actual independent source editor viewport.");
    const auto before=Read(ui.workspace.OrdinaryViewportTarget());
    const auto modal=[](){return ImGui::FindWindowByName("Static Prop Layout");};
    const auto child=[&]()->ImGuiWindow*{
        for(auto* win:ImGui::GetCurrentContext()->Windows)
            if(win->Active&&win->ParentWindow==modal()&&std::string_view(win->Name).find("##LayoutSaveRows")!=std::string_view::npos)return win;
        return nullptr;
    };
    const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
    Need(ui.Menu("Edit","Save Prop Layout...")&&ui.Draw()&&ui.Hit(child(),"layout-source-a")&&ui.Hit(child(),"layout-source-b")&&
         ui.Field(modal(),"New layout file",marker.string().c_str())&&hit("Save selected prop layout",true)&&
         !fs::exists(marker)&&hit("Confirm save selected props to new unsigned layout")&&hit("Save selected prop layout")&&
         ui.logged.find("Unsigned static prop layout saved. Source Project unchanged.")!=std::string::npos,
         "Actual source A GUI saves explicitly selected arrangement.");
    const auto bytes=BoundedRead(marker,64*1024),sha=Digest(bytes);
    Need(ui.logged.find(sha)!=std::string::npos&&hit("Close")&&ui.Draw()&&ui.Draw()&&Read(ui.workspace.OrdinaryViewportTarget())==before&&
         edit->Project().static_instances==rows&&edit->GeometryRevision()==revision&&!edit->IsDirty()&&
         ReadNativeSourceFile(project)==descriptor&&ReadNativeSourceFile(recipe)==recipe_before,
         "Actual marker digest, source A renderer/session and source files unchanged.");
    std::cout<<"ComposedOperatorLayoutSource,"<<sha<<','<<rows[0].runtime_sha256<<','<<rows[1].runtime_sha256<<'\n';
    return {rows,bytes,sha};
}
}
int RunComposedEditorOperatorFixture(const char* folder,const char* expected_inventory,bool active_stop,bool environment_revision,bool static_prop_group,bool static_prop_layout,bool paired_mood){
 try{
    Need(unsigned(active_stop)+unsigned(environment_revision)+unsigned(static_prop_group)+unsigned(static_prop_layout)+unsigned(paired_mood)<=1,"Separate operator fixture modes.");
    if(active_stop){
        struct stat in{};
        Need(::fstat(STDIN_FILENO,&in)==0&&S_ISFIFO(in.st_mode),"Active Stop fixture requires explicit inherited control pipe.");
    }
    const auto base=fs::path(folder);
    struct stat st{};Need(base.is_absolute()&&fs::canonical(base)==base&&base.parent_path()==fs::canonical(fs::temp_directory_path())&&base.filename().string().starts_with("fate-composed-operator-")&&
        ::lstat(base.c_str(),&st)==0&&S_ISDIR(st.st_mode)&&st.st_uid==::getuid()&&(st.st_mode&0777)==0700,
        "Exclusive disposable generated operator fixture directory required.");
    const auto token=base/".operator-fixture";
    const auto root=base/"source",project=root/"native/fixtures/navigation.project.json",recipe=project.parent_path()/"navigation.recipe.json";
    const auto output=base/"game",inventory=base/".operator-inventory.json";
    Need(BoundedRead(token,128)==sentinel&&fs::canonical(root)==root&&fs::is_directory(root)&&
         !fs::exists(fs::symlink_status(output)),"Exact generated fixture token/root and fresh output.");
    const auto pins=VerifyInventory(root,inventory,expected_inventory);
    Need(pins.contains(project)&&pins.contains(recipe),"Exact generated Project and Recipe required.");
    const auto original_project=BoundedRead(project,8*1024*1024),original_recipe=BoundedRead(recipe,8*1024*1024);
    const auto j=nlohmann::json::parse(original_project);
    const bool feature_scene=j.contains("additional_actors")&&j.at("additional_actors").is_array()&&j.at("additional_actors").size()==1&&
        j.at("additional_actors").at(0).at("character").contains("scene_feature_motion");
    Need(!feature_scene||(!environment_revision&&!static_prop_group&&!static_prop_layout&&!paired_mood),"Separate scene feature operator fixture.");
    Need(j.at("recipe")=="navigation.recipe.json"&&
        j.at("asset_manifest")=="navigation.asset.json"&&j.at("anime_ramp_profile")== ((environment_revision||static_prop_group||static_prop_layout||paired_mood||feature_scene)?"ramp.json":"../../style/profiles/anime/programmable-cel-v1.json"),
         "Generated Project descriptor must name exact fixture Recipe and environment.");
    if(paired_mood){
        const auto& fidelity=j.at("fidelity");
        const auto& refs=fidelity.at("presets");
        const auto base_preset=project.parent_path()/"composed-base.json";
        const auto candidate=project.parent_path()/"paired-mood.json";
        const auto ramp=project.parent_path()/"paired-mood.ramp.json";
        Need(fidelity.at("default")=="composed-base-fixture"&&refs.is_array()&&refs.size()==1&&
             refs[0].at("path")=="composed-base.json"&&pins.contains(base_preset)&&pins.contains(candidate)&&pins.contains(ramp)&&
             refs[0].at("sha256")==pins.at(base_preset).sha,
             "Exact generated old Fidelity and separately prepared paired local candidate required.");
    }
    // The existing API seed installs the signed TriggerZone Brick and
    // publishes a versioned, content-addressed local lock revision, not the
    // initial uncomposed navigation lock. Do not allow an arbitrary path.
    constexpr std::string_view prefix="brick-trigger-",suffix=".lock.json";
    const auto lock_name=j.at("brick_lockfile").get<std::string>();
    Need(lock_name.size()==prefix.size()+64+suffix.size()&&lock_name.starts_with(prefix)&&lock_name.ends_with(suffix),
         "Generated Project requires content-addressed TriggerZone lock revision.");
    const std::string digest=lock_name.substr(prefix.size(),64);
    Need(HexSha(digest),"Generated TriggerZone lock revision has invalid exact digest.");
    const auto lock_path=project.parent_path()/lock_name;
    const auto lock_pin=pins.find(lock_path);
    Need(lock_pin!=pins.end()&&lock_pin->second.sha==digest,
         "Generated TriggerZone lock revision must be exact pinned content.");
    std::string error;NativeProjectSource preflight;ConfinedRead gate(pins);
    const auto verified=LoadNativeProjectForEdit(project.string().c_str(),error,preflight,&gate);
    Need(bool(verified)&&preflight.project_path==project&&preflight.recipe_path==recipe&&
         preflight.project_bytes==original_project&&preflight.recipe_bytes==original_recipe,
         "Exact generated source/Recipe closure before any mutable editor open.");
    auto edit=NativeEditSession::Open(project.string().c_str(),error);
    Need(bool(edit)&&!edit->IsDirty()&&edit->Project().character&&edit->Project().additional_actors.size()==1&&edit->Project().static_instances.size()==(static_prop_group?2:1),
        "Actual API-seeded public composition source.");
    const auto primary=edit->Project().character_runtime_sha256,peer=edit->Project().additional_actors.front().binding.character_runtime_sha256;
    const auto feature_fingerprint=edit->Project().additional_actors.front().binding.character_scene_feature_sha256;
    Need(feature_scene==!feature_fingerprint.empty(),"Exact feature source fixture binding.");
    if(feature_scene)Need(edit->Project().additional_actors.front().binding.character_position==std::array{2.F,1.65F,.8F}&&
        edit->Project().additional_actors.front().binding.character_scene_features&&
        std::string_view(std::getenv("FATE_NATIVE_SMOKE_SCENE_FEATURE_BINDING_SHA256")?std::getenv("FATE_NATIVE_SMOKE_SCENE_FEATURE_BINDING_SHA256"):"")==feature_fingerprint,
        "Exact authored feature fixture transform and independent source pin.");
    const auto prop=edit->Project().static_instances.front().id;
    const bool group_edit=static_prop_group||static_prop_layout;
    const auto layout_marker=base/"composed-arrangement.fate-prop-layout.json";
    std::optional<ActualLayoutSource> layout_source;
    if(static_prop_layout)layout_source=SaveLayoutSource(root,layout_marker,pins);
    const auto initial_group=edit->Project().static_instances;
    auto copied_group=initial_group;
    std::optional<SceneGeometry> before_group_geometry;
    if(static_prop_group){
        Need(prop=="static-1"&&initial_group[1].id=="static-2"&&initial_group[1].manifest=="props/secondary/navigation.asset.json"&&
             initial_group[1].runtime_sha256!=initial_group[0].runtime_sha256&&initial_group[1].mesh_collision&&
             initial_group[1].position==std::array{2.125F,.15F,8.75F}&&initial_group[1].yaw_degrees==90.F&&initial_group[1].uniform_scale==.1F,
             "Exact second distinct public fixture prop, seeded setup not UI.");
        for(unsigned i=0;i<2;++i){
            auto row=initial_group[i];row.id="static-"+std::to_string(i+3);row.position[0]+=4.F;copied_group.push_back(std::move(row));
        }
        before_group_geometry=edit->Project().geometry;
    }
    if(static_prop_layout){
        Need(prop=="static-1"&&layout_source->rows[0].runtime_sha256==initial_group[0].runtime_sha256,
             "Source A first asset exactly matches bound B prop dependency.");
        for(unsigned i=0;i<2;++i){
            auto row=layout_source->rows[i];row.id="static-"+std::to_string(i+2);
            row.manifest=i==0?"props/navigation.asset.json":"installed/beta/navigation.asset.json";
            row.position[0]+=4.25F;row.position[1]+=.15F;row.position[2]+=8.75F;
            copied_group.push_back(std::move(row));
        }
        before_group_geometry=edit->Project().geometry;
    }
    const auto same=[&](const NativeProject& p,bool applied){
        SameIdentity(p,primary,peer,prop,group_edit?.15F:(applied?.14F:.15F),
                     group_edit?(applied?&copied_group:&initial_group):nullptr);
        Need(p.additional_actors.front().binding.character_scene_feature_sha256==feature_fingerprint&&
            bool(p.additional_actors.front().binding.character_scene_features)==feature_scene,"Exact unrelated feature identity retained");
    };
    Need(primary!=peer,"Distinct source actor assets.");same(edit->Project(),false);
    const auto previous_checkpoint=base/(static_prop_layout?"world-previous-layout.json":static_prop_group?"world-previous-group.json":"world-previous-environment.json");
    std::string previous_checkpoint_bytes;
    if(environment_revision||group_edit){
        Need(!fs::exists(fs::symlink_status(previous_checkpoint)),"Fresh private old environment checkpoint.");
        WorldKernel old_world;
        Need(old_world.Start(edit->Project())&&old_world.Save(previous_checkpoint),"Actual old environment checkpoint.");
        previous_checkpoint_bytes=BoundedRead(previous_checkpoint,1024*1024);
    }
    EditorWorkspace::PresentationState presentation;CameraPlacement camera;std::string layout;
    Bytes before_play;std::optional<std::vector<CharacterMatrix>> before_feature_pose;std::string saved_project=original_project;std::string environment_digest=edit->Project().scene_runtime_sha256;std::size_t revision{};std::optional<std::size_t> selected;
    {
        Backend backend;GuiContext context;Ui ui(*edit);
        Need(ui.Draw()&&ui.Draw()&&ui.Draw(),"Actual initial ordinary editor frames.");
        auto* h=ImGui::FindWindowByName("Scene Hierarchy");
        Need(ui.Field(h,"##FilterInstances",prop.c_str())&&ui.Hit(h,prop.c_str(),false,true)&&ui.Draw()&&
             ui.workspace.SelectedStaticId()==prop,"Actual SDL prop selection.");
        if(paired_mood){
            const auto preset=project.parent_path()/"paired-mood.json",ramp=project.parent_path()/"paired-mood.ramp.json";
            Need(pins.contains(preset)&&pins.contains(ramp)&&edit->Project().fidelity_profiles.size()==1&&
                edit->SavedFidelity()&&edit->SavedFidelity()->id=="composed-base-fixture"&&
                std::string_view(std::getenv("FATE_NATIVE_SMOKE_PAIRED_MOOD_PRESET_SHA256")?
                    std::getenv("FATE_NATIVE_SMOKE_PAIRED_MOOD_PRESET_SHA256"):"")==pins.at(preset).sha,
                "Exact original saved Fidelity and explicit new local preset/ramp pins.");
            const auto& g=edit->Project().geometry;
            const auto cpos=std::vector<float>(g.CollisionPositions().begin(),g.CollisionPositions().end());
            const auto cidx=std::vector<int>(g.CollisionTriangles().begin(),g.CollisionTriangles().end());
            const auto positions=g.positions;const auto triangles=g.triangles;
            const auto camera_before=ui.workspace.ObservationCamera();
            const auto pose_before=ui.workspace.PresentedCharacterPose();
            const auto modal=[](){return ImGui::FindWindowByName("Reviewed Paired Mood Fidelity");};
            const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
            Need(ui.Menu("File","Install Reviewed Paired Mood Fidelity...")&&ui.Draw()&&modal()&&modal()->Active,
                "Actual product reviewed paired Mood operator.");
            Need(ui.Field(modal(),"Project-relative Fidelity preset","paired-mood.json")&&
                 ui.Field(modal(),"Reviewed preset SHA-256",pins.at(preset).sha.c_str())&&hit("Review exact paired Mood Fidelity")&&
                 ui.logged.find(pins.at(preset).sha)!=std::string::npos&&ui.logged.find(pins.at(ramp).sha)!=std::string::npos&&
                 ui.logged.find("New Fidelity ID: paired-composed-fixture")!=std::string::npos,
                 "Actual read-only UI pinned reviewed paired source and ramp.");
            Need(hit("Install and Save Paired Mood Fidelity",true)&&ReadNativeSourceFile(project)==original_project&&
                 ReadNativeSourceFile(recipe)==original_recipe,
                 "Actual mandatory consent before descriptor CAS.");
            Need(hit("Confirm exact paired channels and make this the Project default")&&hit("Install and Save Paired Mood Fidelity")&&
                 ui.logged.find("Actual Base + four paired mood readbacks accepted")!=std::string::npos&&
                 ui.workspace.PairedMoodFrames().size()==5,
                 "Actual reviewed paired candidate native frames before CAS.");
            saved_project=ReadNativeSourceFile(project);
            auto expected=j;expected["fidelity"]["presets"].push_back({{"path","paired-mood.json"},{"sha256",pins.at(preset).sha}});
            expected["fidelity"]["default"]="paired-composed-fixture";
            const auto* selected_f=edit->SavedFidelity();
            Need(nlohmann::json::parse(saved_project)==expected&&ReadNativeSourceFile(recipe)==original_recipe&&selected_f&&
                 selected_f==edit->Project().SelectedFidelity()&&selected_f->signed_preset_sha256==pins.at(preset).sha&&
                 selected_f->signed_ramp_sha256==pins.at(ramp).sha&&selected_f->actor_moods.size()==4&&selected_f->scene_moods.size()==4&&
                 edit->Project().geometry.positions==positions&&edit->Project().geometry.triangles==triangles&&
                 std::ranges::equal(edit->Project().geometry.CollisionPositions(),cpos)&&
                 std::ranges::equal(edit->Project().geometry.CollisionTriangles(),cidx)&&!edit->IsDirty(),
                 "Only actual paired Fidelity append/default changed; original composed source and collision exact.");
            SameIdentity(edit->Project(),primary,peer,prop,.15F);
            const auto image=Read(ui.workspace.OrdinaryViewportTarget());
            const auto& rows=ui.workspace.PairedMoodFrames();
            Need(Digest({reinterpret_cast<const char*>(image.data()),image.size()})==rows.front().rgba_sha256&&
                 rows.front().id=="base"&&rows.front().changed_pixels==0&&hit("Close")&&ui.Draw()&&ui.Draw()&&
                 ui.workspace.SelectedStaticId()==prop&&ui.workspace.PresentedCharacterPose()==pose_before&&
                 ui.workspace.ObservationCamera().eye==camera_before.eye&&ui.workspace.ObservationCamera().target==camera_before.target&&
                 ui.workspace.ObservationCamera().follow==camera_before.follow,
                 "Exact accepted Base target/camera/pose/selection retained after product UI install.");
            // The initial selected side panel remains Inspector; explicitly
            // select it through the same View menu before the old prop edit.
            Need(ui.Menu("View","Inspector")&&ui.Draw()&&ui.Draw(),"Actual restored selected Inspector before ordinary transform.");
            auto* inspector=ImGui::FindWindowByName("Inspector");
            Need(inspector&&inspector->Active&&!inspector->SkipItems&&ui.workspace.SelectedStaticId()==prop,
                 "Actual ordinary selected Inspector is visible.");
            auto cold=NativeEditSession::Open(project.string().c_str(),error);
            Need(cold&&cold->SavedFidelity()&&cold->SavedFidelity()->signed_preset_sha256==pins.at(preset).sha&&
                cold->SavedFidelity()->signed_ramp_sha256==pins.at(ramp).sha&&cold->PresentationMoodPreview().empty(),
                "Actual independent cold paired default.");
            std::cout<<"ComposedOperatorPairedMood,"<<pins.at(preset).sha<<','<<pins.at(ramp).sha<<','<<rows.size()<<'\n';
        }
        if(environment_revision){
            const auto candidate=project.parent_path()/"candidate/navigation.asset.json";
            const auto payload=candidate.parent_path()/"navigation_ring.glb";
            Need(pins.contains(candidate)&&pins.contains(payload),"Exact pinned visual candidate files.");
            const auto old=edit->CurrentEnvironmentRevision(error);Need(bool(old),error);
            const auto& geometry=edit->Project().geometry;
            const auto cpos=std::vector<float>(geometry.CollisionPositions().begin(),geometry.CollisionPositions().end());
            const auto cidx=std::vector<int>(geometry.CollisionTriangles().begin(),geometry.CollisionTriangles().end());
            const auto before=Read(ui.workspace.OrdinaryViewportTarget());
            const auto camera_before=ui.workspace.ObservationCamera();
            const auto modal=[](){return ImGui::FindWindowByName("Reviewed Environment Revision");};
            const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
            Need(ui.Menu("File","Replace Reviewed Environment...")&&ui.Draw()&&modal()&&modal()->Active,
                 "Actual product environment review menu.");
            Need(ui.Field(modal(),"##CookedAssetManifest","candidate/navigation.asset.json")&&
                 hit("Review exact environment candidate")&&
                 ui.logged.find(pins.at(candidate).sha)!=std::string::npos&&ui.logged.find(pins.at(payload).sha)!=std::string::npos&&
                 ui.logged.find("Verified complete collision and indexed render geometry are unchanged")!=std::string::npos&&
                 ui.logged.find("No automatic world-checkpoint migration")!=std::string::npos,
                 "Actual reviewed environment candidate identity and checkpoint warning.");
            Need(hit("Apply and Save Environment Revision",true)&&ReadNativeSourceFile(project)==original_project&&
                 ReadNativeSourceFile(recipe)==original_recipe,"Actual mandatory checkpoint acknowledgment before publication.");
            Need(hit("Acknowledge previous checkpoints are not migrated")&&hit("Apply and Save Environment Revision")&&
                 ui.logged.find("Current accepted native candidate frame (verified before Save)")!=std::string::npos,
                 "Actual accepted candidate native frame before environment CAS.");
            saved_project=ReadNativeSourceFile(project);
            auto expected=j;expected["asset_manifest"]="candidate/navigation.asset.json";
            environment_digest=pins.at(payload).sha;
            Need(nlohmann::json::parse(saved_project)==expected&&ReadNativeSourceFile(recipe)==original_recipe&&
                 edit->Project().scene_runtime_sha256==environment_digest&&environment_digest!=old->runtime_sha256&&
                 std::ranges::equal(edit->Project().geometry.CollisionPositions(),cpos)&&
                 std::ranges::equal(edit->Project().geometry.CollisionTriangles(),cidx)&&!edit->IsDirty(),
                 "Only the exact reviewed environment descriptor changed; collision and Recipe retained.");
            SameIdentity(edit->Project(),primary,peer,prop,.15F);
            Need(hit("Close")&&ui.Draw()&&ui.Draw()&&ui.workspace.SelectedStaticId()==prop&&
                 ui.workspace.ObservationCamera().eye==camera_before.eye&&ui.workspace.ObservationCamera().target==camera_before.target&&
                 ui.workspace.ObservationCamera().follow==camera_before.follow,"Actual retained editor selection and camera.");
            const auto after=Read(ui.workspace.OrdinaryViewportTarget());
            Need(after.size()==before.size(),"Actual equal-size same-camera native readback.");
            unsigned changed=0,known=0;
            // Independent authored linear pigment multiplied by the exact
            // legacy programmable-cel ramp's five constant floor bands.
            constexpr std::array<std::array<float,3>,5> ramp{{{.2F,.24F,.4F},{.42F,.4F,.57F},{.65F,.58F,.68F},{.86F,.78F,.82F},{1.04F,1.02F,1.F}}};
            constexpr std::array<float,3> paint{.18F,.48F,.72F};
            for(std::size_t i=0;i<after.size();i+=4){
                if(std::equal(before.begin()+i,before.begin()+i+4,after.begin()+i))continue;
                ++changed;
                for(const auto& band:ramp){
                    bool matches=true;
                    for(unsigned c=0;c<3;++c)matches&=std::abs(int(after[i+c])-std::lround(255.F*paint[c]*band[c]))<=3;
                    if(matches){++known;break;}
                }
            }
            Need(changed>100&&known>=16,"Actual changed far floor strip known pigment, not arbitrary pixel changes.");
            auto cold=NativeEditSession::Open(project.string().c_str(),error);
            Need(cold&&cold->Project().scene_runtime_sha256==environment_digest&&!cold->IsDirty(),"Actual cold environment revision.");
            SameIdentity(cold->Project(),primary,peer,prop,.15F);
            {
                WorldKernel new_world;
                Need(new_world.Start(cold->Project()),"Actual new environment World Kernel.");
                const auto snapshot=new_world.Request({{"op","snapshot"}});
                Need(snapshot.at("ok")==true&&!new_world.Load(previous_checkpoint)&&
                     new_world.Request({{"op","snapshot"}})==snapshot&&
                     BoundedRead(previous_checkpoint,1024*1024)==previous_checkpoint_bytes,
                     "Same Recipe/prop before edit: previous environment checkpoint actually refused without world or file mutation.");
            }
            std::cout<<"ComposedOperatorPreviousCheckpointRefused,"<<Digest(previous_checkpoint_bytes)<<'\n';
            std::cout<<"ComposedOperatorEnvironment,"<<old->runtime_sha256<<','<<environment_digest<<','<<pins.at(candidate).sha<<','<<changed<<','<<known<<'\n';
        }
        if(group_edit){
            const auto old_pixels=Read(ui.workspace.OrdinaryViewportTarget());
            const auto old_camera=ui.workspace.ObservationCamera();
            if(static_prop_layout){
                const auto modal=[](){return ImGui::FindWindowByName("Static Prop Layout");};
                const auto child=[&]()->ImGuiWindow*{
                    for(auto* win:ImGui::GetCurrentContext()->Windows)
                        if(win->Active&&win->ParentWindow==modal()&&std::string_view(win->Name).find("##LayoutMappingRows")!=std::string_view::npos)return win;
                    return nullptr;
                };
                const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
                Need(ui.Menu("Edit","Place Prop Layout...")&&ui.Draw()&&ui.Field(modal(),"Layout marker path",layout_marker.string().c_str())&&
                     ui.Field(modal(),"Expected layout SHA-256",layout_source->marker_sha.c_str())&&hit("Review exact layout marker")&&
                     ui.logged.find("Verified layout: 2 rows / 2 immutable asset slots")!=std::string::npos,
                     "Actual target B reviews exact external source A layout marker.");
                Need(ui.Field(child(),"Installed manifest slot 1","props/navigation.asset.json")&&
                     ui.Field(child(),"Installed manifest slot 2","installed/beta/navigation.asset.json")&&
                     hit("Verify installed mappings")&&ui.logged.find("Exact installed asset mappings verified.")!=std::string::npos&&
                     ui.Field(modal(),"Anchor X (m)","4.25")&&ui.Field(modal(),"Anchor Y (m)","0.15")&&ui.Field(modal(),"Anchor Z (m)","8.75")&&ui.Draw(true),
                     "Actual B target-local explicit mapping and anchor.");
                Need(ui.logged.find("World (m): 4.2500, 0.1500, 8.7500")!=std::string::npos&&
                     ui.logged.find("World (m): 6.1250, 0.1500, 8.7500")!=std::string::npos&&
                     hit("Place reviewed prop layout",true)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==original_recipe,
                     "Actual reviewed world coordinates and mandatory confirmation before placement.");
                Need(hit("Confirm exact layout, mappings and world anchor")&&hit("Place reviewed prop layout")&&
                     ui.logged.find("Static prop layout draft accepted after actual native frame")!=std::string::npos&&hit("Close")&&
                     ui.Draw()&&ui.Draw()&&edit->IsDirty()&&edit->NextUndoIsStaticPropGroup(),
                     "Actual layout B candidate frame and one ordinary group history entry.");
            }else{
            const auto modal=[](){return ImGui::FindWindowByName("Duplicate Static Prop Group");};
            const auto child=[&]()->ImGuiWindow*{
                for(auto* win:ImGui::GetCurrentContext()->Windows)
                    if(win->Active&&win->ParentWindow==modal()&&std::string_view(win->Name).find("##StaticGroupRows")!=std::string_view::npos)return win;
                return nullptr;
            };
            const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
            Need(ui.Menu("Edit","Duplicate Static Prop Group...")&&ui.Draw()&&modal()&&modal()->Active&&
                 ui.Hit(child(),"static-1")&&ui.Hit(child(),"static-2")&&
                 ui.Field(modal(),"World X (m)","4")&&ui.Draw(true)&&
                 ui.logged.find("2 selected of 2 to 8")!=std::string::npos,
                 "Actual selected two distinct committed props and world +4m X in native Editor.");
            Need(hit("Duplicate selected props",true)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==original_recipe,
                 "Actual group confirmation required before draft.");
            Need(hit("Confirm exact selected props and world translation")&&hit("Duplicate selected props")&&
                 ui.logged.find("Static group draft accepted after actual native frame")!=std::string::npos&&hit("Close")&&
                 ui.Draw()&&ui.Draw()&&edit->IsDirty()&&edit->NextUndoIsStaticPropGroup(),
                 "Actual completed candidate frame and one group history entry.");
            }
            same(edit->Project(),true);
            const auto& old=*before_group_geometry;const auto& next=edit->Project().geometry;
            Need(next.positions.size()==old.positions.size()+192&&next.triangles.size()==old.triangles.size()+96&&
                 next.CollisionPositions().size()==old.CollisionPositions().size()+192&&
                 next.CollisionTriangles().size()==old.CollisionTriangles().size()+96,
                 "Actual two added mesh-colliding prop streams share immutable source assets.");
            Need(ui.workspace.SelectedStaticId()==prop&&ui.workspace.ObservationCamera().eye==old_camera.eye&&
                 ui.workspace.ObservationCamera().target==old_camera.target&&ui.workspace.ObservationCamera().follow==old_camera.follow,
                 "Actual retained selection and camera at group apply.");
            const auto pixels=Read(ui.workspace.OrdinaryViewportTarget());
            Need(pixels.size()==old_pixels.size(),"Actual same-sized native group frame.");
            unsigned changed=0,known=0;
            constexpr std::array<std::array<float,3>,5> ramp{{{.2F,.24F,.4F},{.42F,.4F,.57F},{.65F,.58F,.68F},{.86F,.78F,.82F},{1.04F,1.02F,1.F}}};
            constexpr std::array<float,3> pigment{.18F,.48F,.72F};
            for(std::size_t i=0;i<pixels.size();i+=4){
                if(std::equal(pixels.begin()+i,pixels.begin()+i+4,old_pixels.begin()+i))continue;
                ++changed;
                for(const auto& band:ramp){
                    bool matches=true;for(unsigned c=0;c<3;++c)
                        matches&=std::abs(int(pixels[i+c])-std::lround(255.F*pigment[c]*band[c]))<=3;
                    if(matches){++known;break;}
                }
            }
            Need(changed>100&&known>=16,"Actual far group adds known second prop pigment.");
            Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&edit->NextRedoIsStaticPropGroup()&&
                 Read(ui.workspace.OrdinaryViewportTarget())==old_pixels,"Actual one group Undo and exact old pixels.");
            same(edit->Project(),false);
            Need(ui.Key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&edit->IsDirty()&&edit->NextUndoIsStaticPropGroup()&&
                 Read(ui.workspace.OrdinaryViewportTarget())==pixels,"Actual one group Redo and exact new pixels.");
            same(edit->Project(),true);
            std::cout<<(static_prop_layout?"ComposedOperatorStaticLayout,":"ComposedOperatorStaticGroup,")<<changed<<','<<known<<','<<before_group_geometry->CollisionTriangles().size()<<','<<edit->Project().geometry.CollisionTriangles().size()<<'\n';
        }else{
        auto* inspector=ImGui::FindWindowByName("Inspector");
        Need(ui.Field(inspector,"Uniform scale","0.140")&&ui.Hit(inspector,"Apply Transform")&&ui.Draw(),"Actual SDL safe prop scale edit.");
        SameIdentity(edit->Project(),primary,peer,prop,.14F);Need(edit->IsDirty(),"Actual unsaved transform.");
        Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty(),"Actual SDL nonempty Undo.");
        SameIdentity(edit->Project(),primary,peer,prop,.15F);
        Need(ui.Key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&edit->IsDirty(),"Actual SDL nonempty Redo.");
        SameIdentity(edit->Project(),primary,peer,prop,.14F);
        }
        Need(ReadNativeSourceFile(project)==saved_project&&ReadNativeSourceFile(recipe)==original_recipe,"Actual dirty edit not saved.");
        Need(ui.Draw()&&ui.workspace.CanPlay(),"Actual edited renderer ready for Play.");
        before_play=Read(ui.workspace.OrdinaryViewportTarget());
        if(feature_scene){
            before_feature_pose=ui.workspace.PresentedAdditionalActorPose("composition_npc");
            Need(before_feature_pose&&before_feature_pose->size()==edit->Project().additional_actors.front().binding.character->node_names.size(),"Actual Editor feature initial published pose");
            std::cout<<"ComposedOperatorFeatureInitial,"<<nlohmann::json(*before_feature_pose).dump()<<'\n';
        }
        Need(!before_play.empty(),"Actual pre-Play ordinary pixels.");
        Need(ui.Menu("Run","Play Project")&&ui.workspace.PlayRequested(),"Actual Run menu Play request.");
        presentation=ui.workspace.CapturePresentation();camera=ui.workspace.ObservationCamera();
        revision=edit->GeometryRevision();selected=edit->SelectedStep();std::size_t n{};
        const char* data=ImGui::SaveIniSettingsToMemory(&n);layout.assign(data,n);
    } // Actual editor GPU/context destroyed before finite production Play.
    if(group_edit){
        const auto probe=[&](const SceneGeometry& geometry,float expected_y){
            NavigationMesh nav;
            Need(nav.Bake(geometry.CollisionPositions(),geometry.CollisionTriangles()),"Actual group collision Recast bake.");
            const auto route=nav.FindAuthoredRoute({5.25F,.05F,.45F},{5.25F,.05F,2.64F});
            Need(!route.empty(),"Actual authored lane endpoints remain walkable.");
            PhysicsWorld physics;
            Need(edit->Project().player_spawn&&physics.AddPlayer(geometry,*edit->Project().player_spawn),
                 "Actual group Jolt static room and player.");
            // Interior points of the translated original ring tile and
            // translated secondary tile; no actors, Doors or original props there.
            const auto first=physics.ReadGroundSurfaceAt({4.46F,.15F,8.585F});
            const auto second=physics.ReadGroundSurfaceAt({6.265F,.15F,8.64F});
            Need(first&&second&&std::abs(first->y-expected_y)<.002F&&std::abs(second->y-expected_y)<.002F,
                 "Actual static Jolt ground height changes only at copied prop surfaces.");
            std::cout<<(static_prop_layout?"ComposedOperatorLayoutGround,":"ComposedOperatorGroupGround,")<<expected_y<<','<<first->y<<','<<second->y<<','<<route.size()<<'\n';
        };
        probe(*before_group_geometry,0.F);
        probe(edit->Project().geometry,.15F);
        {
            WorldKernel new_world;
            Need(new_world.Start(edit->Project()),"Actual new group World Kernel.");
            const auto snapshot=new_world.Request({{"op","snapshot"}});
            Need(snapshot.at("ok")==true&&!new_world.Load(previous_checkpoint)&&
                 new_world.Request({{"op","snapshot"}})==snapshot&&BoundedRead(previous_checkpoint,1024*1024)==previous_checkpoint_bytes,
                 "Only changed static group: previous layout checkpoint refused without world/file mutation.");
        }
        std::cout<<(static_prop_layout?"ComposedOperatorLayoutCheckpointRefused,":"ComposedOperatorGroupCheckpointRefused,")<<Digest(previous_checkpoint_bytes)<<'\n';
    }
    // The same exact installed preset and unsaved authored Recipe first
    // complete a full ordinary control; the flag adds observations only.
    if(paired_mood)Need(::setenv("FATE_NATIVE_SMOKE_PAIRED_MOOD_CONTROL","1",1)==0,"Explicit paired ordinary control mode.");
    NativeSmokeEvidence evidence;
    Need(RunEditorPlay(*edit,true,&evidence)==EXIT_SUCCESS&&evidence.frames>0&&(!(group_edit||paired_mood)||evidence.frames==132)&&evidence.backend=="Vulkan",
        "Actual production finite headless Play returned successfully.");
    std::cout<<"ComposedOperatorFinitePlay,"<<evidence.backend<<','<<evidence.frames<<'\n';
    Need(edit->GeometryRevision()==revision&&edit->SelectedStep()==selected&&edit->IsDirty()&&
         ReadNativeSourceFile(project)==saved_project&&ReadNativeSourceFile(recipe)==original_recipe,
         "Actual finite Play leaves original editable history/disk untouched.");
    same(edit->Project(),true);
    if(paired_mood){
        Need(::unsetenv("FATE_NATIVE_SMOKE_PAIRED_MOOD_CONTROL")==0,"Explicit paired causal mode.");
        {
            Backend backend;GuiContext context;
            ImGui::LoadIniSettingsFromMemory(layout.data(),layout.size());Ui ui(*edit);
            Need(ui.workspace.RestorePresentation(presentation)&&ui.Draw()&&ui.Draw()&&ui.Draw()&&
                 ui.workspace.SelectedStaticId()==prop&&ui.workspace.CanPlay()&&
                 Read(ui.workspace.OrdinaryViewportTarget())==before_play&&
                 ui.Menu("Run","Play Project")&&ui.workspace.PlayRequested(),
                 "Actual restored ordinary UI and second operator Play request.");
        }
        std::cout<<"ComposedOperatorPairedAirborneBegin\n"<<std::flush;
        NativeSmokeEvidence causal;
        Need(RunEditorPlay(*edit,true,&causal)==EXIT_SUCCESS&&causal.backend=="Vulkan"&&causal.frames==132,
             "Actual airborne causal Play completes all original 132 frames after exact restoration.");
        std::cout<<"ComposedOperatorPairedAirborneClosed,"<<causal.backend<<','<<causal.frames<<'\n';
        Need(edit->GeometryRevision()==revision&&edit->SelectedStep()==selected&&edit->IsDirty()&&
             ReadNativeSourceFile(project)==saved_project&&ReadNativeSourceFile(recipe)==original_recipe,
             "Actual second finite Play preserves unsaved source/session.");
        same(edit->Project(),true);
    }
    if(active_stop){
        // Actual second operator Play request in the same restored ordinary
        // editor, after the full old finite smoke completed independently.
        {
            Backend backend;GuiContext context;
            ImGui::LoadIniSettingsFromMemory(layout.data(),layout.size());Ui ui(*edit);
            Need(ui.workspace.RestorePresentation(presentation)&&ui.Draw()&&ui.Draw()&&ui.Draw()&&
                 ui.workspace.SelectedStaticId()==prop&&ui.workspace.CanPlay()&&
                 Read(ui.workspace.OrdinaryViewportTarget())==before_play&&
                 ui.Menu("Run","Play Project")&&ui.workspace.PlayRequested(),
                 "Actual restored ordinary UI and second operator Play request before manual Stop.");
        }
        NativeSmokeEvidence stopped;
        NativeEditorPreviewStopControl check{ExternalStop};
        Need(RunEditorPlay(*edit,true,&stopped,&check)==EXIT_SUCCESS&&stopped.backend=="Vulkan"&&
             stopped.frames==4&&HexSha(stopped.preview_digest)&&check.consumed_frames==4&&
             check.completed_world_steps==4&&check.same_kernel_snapshot,
             "Actual active SDL Escape consumed after four GPU frames, exact kernel snapshot, complete runtime return.");
        std::cout<<"ComposedOperatorActiveStopClosed,"<<stopped.backend<<','<<stopped.frames<<','
                 <<check.completed_world_steps<<','<<stopped.preview_digest<<'\n'<<std::flush;
        Need(edit->GeometryRevision()==revision&&edit->SelectedStep()==selected&&edit->IsDirty()&&
             ReadNativeSourceFile(project)==saved_project&&ReadNativeSourceFile(recipe)==original_recipe,
             "Actual active Stop preserves unsaved source/session.");
        same(edit->Project(),true);
    }
    {
        Backend backend;GuiContext context;
        ImGui::LoadIniSettingsFromMemory(layout.data(),layout.size());Ui ui(*edit);
        Need(ui.workspace.RestorePresentation(presentation)&&ui.Draw()&&ui.Draw()&&ui.Draw()&&
            ui.workspace.SelectedStaticId()==prop&&ui.workspace.ObservationCamera().eye==camera.eye&&
            ui.workspace.ObservationCamera().target==camera.target&&ui.workspace.ObservationCamera().follow==camera.follow&&
            !ui.workspace.PlayRequested()&&ui.workspace.CanPlay(),"Actual restored ordinary editor presentation.");
        Need(Read(ui.workspace.OrdinaryViewportTarget())==before_play,"Actual exact ordinary viewport pixels after finite return.");
        if(feature_scene){
            Need(ui.workspace.PresentedAdditionalActorPose("composition_npc")==before_feature_pose,"Actual Editor initial feature pose restored after Play/Stop.");
            std::cout<<"ComposedOperatorFeatureRestored,"<<feature_fingerprint<<'\n';
        }
        Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty(),"Actual retained nonempty Undo after Play.");
        same(edit->Project(),false);
        Need(ui.Key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&edit->IsDirty(),"Actual retained nonempty Redo after Play.");
        same(edit->Project(),true);
        Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&!edit->IsDirty()&&edit->CanExport(),"Actual SDL Save after finite Play.");
        Need(ReadNativeSourceFile(recipe)!=original_recipe,"Actual persisted edited Recipe.");
        auto cold=NativeEditSession::Open(project.string().c_str(),error);Need(bool(cold)&&!cold->IsDirty(),"Actual cold native reload.");
        same(cold->Project(),true);
        Need(cold->Project().scene_runtime_sha256==environment_digest,"Exact environment persists through Play and Save.");
        if(paired_mood)Need(cold->SavedFidelity()&&cold->SavedFidelity()->id=="paired-composed-fixture"&&
            cold->SavedFidelity()->signed_preset_sha256==pins.at(project.parent_path()/"paired-mood.json").sha&&
            cold->SavedFidelity()->signed_ramp_sha256==pins.at(project.parent_path()/"paired-mood.ramp.json").sha&&
            cold->PresentationMoodPreview().empty(),"Exact installed paired default survives ordinary Play, Recipe Save and cold.");
        Need(ui.Menu("File","Export Standalone..."),"Actual saved Project export menu.");
        auto* modal=ImGui::FindWindowByName("Standalone Export");
        Need(ui.Field(modal,"Project root",root.string().c_str())&&ui.Field(modal,"New output folder",output.string().c_str())&&
            ui.Hit(modal,"Build Standalone"),"Actual SDL export fields and Build Standalone.");
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(125);
        bool finished=false;
        do{
            Need(ui.Draw(true),"Actual export wait editor frames.");
            if(ui.logged.find("Verified standalone bundle exported.")!=std::string::npos){finished=true;break;}
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }while(std::chrono::steady_clock::now()<end);
        Need(finished&&fs::is_regular_file(output/"bundle.json"),"Actual verified standalone export from saved edited session.");
        Need(ui.Hit(modal,"Close")&&ui.Draw()&&!edit->IsDirty(),"Actual export modal close, saved edit retained.");
    }
    if(static_prop_layout)Need(BoundedRead(layout_marker,64*1024)==layout_source->marker_bytes,
         "Actual external layout source marker unchanged after Play, Save and export.");
    std::cout<<"ACTUAL_COMPOSED_EDITOR_OPERATOR public API-seeded source; SDL prop edit/undo/redo/Play request, actual finite headless Play return, SDL save/cold/export. No OS window or art admission.\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

// Separate test-only scene-clip fixture; the original composed operator test,
// default limits and production Editor/Player behavior remain unchanged.
namespace {
constexpr std::string_view motion_sentinel="FATE_SCENE_MOTION_OPERATOR_DISPOSABLE_V1\n";
constexpr std::string_view shino_sha="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5";
constexpr std::string_view motion_sha="d861387b036211b68859c29d218a5538de35e7e425fb5d6700b4d286e53f94e2";
constexpr std::string_view imported_motion_sha="804ec5124ef8874163f39441886c8ead96cab1d577831e07961aaeab68401786";
constexpr std::string_view converted_sha="fe6cd588f114393b58dcd016b5209b21e0d5a272d771412e0deca943667150da";
constexpr std::string_view import_motion_sentinel="FATE_SCENE_MOTION_IMPORT_OPERATOR_DISPOSABLE_V1\n";
void ExactImportedTrack(const CharacterMotionClip& a,const CharacterMotionClip& b){
    Need(a.duration_seconds==b.duration_seconds&&a.duration_seconds==1.F&&a.tracks.size()==1&&b.tracks.size()==1,
        "Exact existing standalone technical clip.");
    const auto& x=a.tracks.front();const auto& y=b.tracks.front();
    Need(x.node==y.node&&x.keys.size()==3&&y.keys.size()==3,"Exact track owner and key count.");
    for(unsigned i=0;i<3;++i)Need(x.keys[i].time_seconds==y.keys[i].time_seconds&&
        x.keys[i].local_rotation_xyzw==y.keys[i].local_rotation_xyzw,"Exact existing local authored key.");
}

ImGuiWindow* MotionChild(){
    auto* scene=ImGui::FindWindowByName("Fate Scene");
    for(auto* w:ImGui::GetCurrentContext()->Windows)
        if(w->Active&&w->ParentWindow==scene&&std::string_view(w->Name).find("##CharacterMotionControls")!=std::string_view::npos)return w;
    return nullptr;
}
bool Wheel(Ui& ui,ImGuiWindow* w,float delta){
    if(!w)return false;
    const auto r=w->InnerClipRect;
    if(!ui.Mouse(SDL_EVENT_MOUSE_MOTION,{(r.Min.x+r.Max.x)*.5F,(r.Min.y+r.Max.y)*.5F}))return false;
    if(ImGui::GetCurrentContext()->HoveredWindow!=w)return false;
    SDL_Event e{};e.type=SDL_EVENT_MOUSE_WHEEL;e.wheel.windowID=1;e.wheel.y=delta;
    return QueueEditorInput(e,1)&&ui.Draw()&&ui.Draw();
}
bool MotionHit(Ui& ui,const char* label,const char* tree=nullptr,bool control=false){
    // Use actual item locator, clipping and SDL wheel; never set Scroll or
    // widget values directly. Reacquire the current child after a transaction.
    for(float dir:{-3.F,3.F})for(unsigned k=0;k<24;++k){
        auto* w=MotionChild();if(!w)return false;
        const auto id=ImHashStr(label,0,tree?ImHashStr(tree,0,w->ID):w->ID);
        if(ui.Hit(w,label,false,false,false,id,control))return true;
        if(!Wheel(ui,w,dir))return false;
    }
    return false;
}
bool MotionSlider(Ui& ui,const char* label,const char* value,const char* tree=nullptr){
    auto* w=MotionChild();if(!w)return false;
    const auto id=ImHashStr(label,0,tree?ImHashStr(tree,0,w->ID):w->ID);
    if(!MotionHit(ui,label,tree,true)||ImGui::GetCurrentContext()->ActiveId!=id)return false;
    if(!ui.Key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_CTRL))return false;
    SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
    return QueueEditorInput(e,1)&&ui.Draw()&&ui.Key(SDL_SCANCODE_RETURN,SDLK_RETURN)&&ui.Draw();
}
void SceneClipIdentity(const NativeProject& p,int rate,std::optional<NativeClipHitstop> marker,std::string_view digest=motion_sha){
    Need(p.character&&p.character_motion&&p.character_motion->duration_seconds==1.F&&
         !p.character_locomotion&&!p.character_binds_player&&!p.character_route_goal&&p.additional_actors.empty()&&
         p.character_runtime_sha256==shino_sha&&p.character_motion_sha256==digest&&
         p.character_pose_hz==rate&&p.character_clip_hitstop==marker&&!p.character_clip_smear&&
         p.character_spring_roots.size()==2,"Exact ordinary Shino standalone clip, intended cadence and saved cue.");
}
}
int RunSceneMotionOperatorFixture(const char* folder,const char* expected_inventory,bool from_import){
 try{
    const auto base=fs::path(folder);struct stat st{};
    Need(base.is_absolute()&&fs::canonical(base)==base&&base.parent_path()==fs::canonical(fs::temp_directory_path())&&
        base.filename().string().starts_with(from_import?"fate-scene-motion-import-operator-":"fate-scene-motion-operator-")&&::lstat(base.c_str(),&st)==0&&
        S_ISDIR(st.st_mode)&&st.st_uid==::getuid()&&(st.st_mode&0777)==0700,
        "Exclusive disposable generated motion operator directory required.");
    const auto root=base/"source",project=root/(from_import?"actor.project.json":"native/fixtures/actor.project.json"),
        recipe=project.parent_path()/"navigation.recipe.json",output=base/"game";
    Need(BoundedRead(base/".operator-fixture",128)==(from_import?import_motion_sentinel:motion_sentinel)&&fs::canonical(root)==root&&
        fs::is_directory(root)&&!fs::exists(fs::symlink_status(output)),"Exact motion token and fresh output.");
    const auto pins=VerifyInventory(root,base/".operator-inventory.json",expected_inventory,
        from_import?"fate.scene-motion-import-operator-fixture.v1":"fate.scene-motion-operator-fixture.v1",32*1024*1024);
    Need(pins.contains(project)&&pins.contains(recipe)&&pins.at(project.parent_path()/"actor.vrm").sha==shino_sha&&
        pins.at(project.parent_path()/"shino_arm_motion_receipt.json").sha==motion_sha,"Pinned exact existing Shino and arm clip.");
    const auto original=BoundedRead(project,8*1024*1024),recipe_bytes=BoundedRead(recipe,8*1024*1024);
    auto j=nlohmann::json::parse(original);
    Need(j.at("recipe")=="navigation.recipe.json"&&j.at("asset_manifest")=="navigation.asset.json"&&
        j.at("brick_lockfile")=="navigation.brick.lock.json"&&
        j.at("anime_ramp_profile")==(from_import?"style/profiles/anime/programmable-cel-v1.json":"../../style/profiles/anime/programmable-cel-v1.json")&&
        j.at("character").at("asset_manifest")=="actor.asset.json"&&
        (from_import?!j.at("character").contains("motion"):j.at("character").at("motion").at("path")=="shino_arm_motion_receipt.json"), "Exact generated fixture descriptor.");
    const auto digest=from_import?imported_motion_sha:motion_sha;
    const auto staged_name="motion-"+std::string(imported_motion_sha)+".motion.json";
    const auto input=root/"converted-existing-clip.glb";
    if(from_import){
        Need(pins.contains(input)&&pins.at(input).sha==converted_sha&&!fs::exists(fs::symlink_status(root/staged_name)),
            "Exact prior actual converted source, no Stage output initially.");
        const auto lock=nlohmann::json::parse(BoundedRead(root/"navigation.brick.lock.json",32768));
        const auto& packages=lock.at("packages");
        Need(packages.is_array()&&packages.size()==1&&packages[0].at("package")=="fate.door.basic"&&
            packages[0].at("source").at("uri")=="file://systems/brick/packages/door","Exact localized Door lock path.");
        const auto& presets=j.at("fidelity").at("presets");
        const std::array<std::string,3> names{"classic-cel","bishoujo","volumetric-anime"};
        Need(presets.size()==names.size(),"Exact localized Fidelity catalog.");
        for(std::size_t i=0;i<names.size();++i){
            const auto rel="style/profiles/anime/native-fidelity/"+names[i]+".json";
            Need(presets[i].at("path")==rel&&pins.contains(root/rel)&&presets[i].at("sha256")==pins.at(root/rel).sha,
                "Exact localized Fidelity path and digest.");
        }
    }

    std::string error;NativeProjectSource preflight;ConfinedRead gate(pins);
    const auto verified=LoadNativeProjectForEdit(project.string().c_str(),error,preflight,&gate);
    Need(bool(verified)&&preflight.project_path==project&&preflight.recipe_path==recipe&&
        preflight.project_bytes==original&&preflight.recipe_bytes==recipe_bytes,"Confined independent native cold input.");
    if(from_import){
        Need(verified->character&&!verified->character_motion&&!verified->character_locomotion&&
            !verified->character_binds_player&&!verified->character_route_goal&&verified->additional_actors.empty()&&
            verified->character_runtime_sha256==shino_sha&&verified->character_spring_roots.size()==2&&
            verified->character_pose_hz==0&&!verified->character_clip_hitstop&&!verified->character_clip_smear,
            "Actual initially unanimated stationary ordinary actor.");
    }else SceneClipIdentity(*verified,0,std::nullopt);
    auto edit=NativeEditSession::Open(project.string().c_str(),error);Need(bool(edit)&&!edit->IsDirty(),"Actual saved mutable fixture open.");
    const auto material=edit->Project().character_material_sha256;
    const auto marker=NativeClipHitstop{.25,6};
    std::string saved, bound_descriptor=original;
    const auto prior=from_import?std::optional(DecodeNativeMotionV1(nlohmann::json::parse(
        BoundedRead(root/"shino_arm_motion_receipt.json",4096)),*edit->Project().character)):std::nullopt;
    {
        Backend backend;GuiContext context;Ui ui(*edit);
        if(from_import){
            Need(ui.Draw()&&ui.Draw(),"Actual initially unanimated ordinary scene frames.");
            Need(edit->SceneMotionAuthoringBlocker()==nullptr&&!edit->Project().character_motion,
                "Actual complete local ordinary Project revision seal before Stage.");
            const auto old_target=ui.workspace.OrdinaryViewportTarget().Color().idx;
            Need(ui.Menu("Actor","Scene Motion...")&&ui.Draw(true),"Actual Scene Motion modal.");
            auto* modal=ImGui::FindWindowByName("Bind Scene Motion");
            Need(ui.Field(modal,"##motion-glb-path",input.string().c_str())&&ui.Hit(modal,"Browse...##motion-glb"),
                "Actual SDL typed source and Browse.");
            auto* chooser=ImGui::FindWindowByName("Choose Motion GLB");
            Need(ui.Hit(chooser,"Use File")&&ui.Draw()&&ui.Hit(modal,"Read Clips")&&ui.Draw(true),
                "Actual SDL Use File and Read Clips.");
            ImGuiWindow* child=nullptr;
            const auto list_id=modal->GetID("Clip");
            for(auto* w:ImGui::GetCurrentContext()->Windows)
                if(w->Active&&w->ParentWindow==modal&&w->ChildId==list_id){child=w;break;}
            Need(child&&ui.Hit(child,"##motion-clip",false,false,false,ImHashStr("##motion-clip",0,child->GetID(0)))&&ui.Draw(),
                "Actual exact displayed clip row selection.");
            Need(ui.Hit(modal,"Stage Scene Clip")&&ui.Draw(true)&&
                ReadNativeSourceFile(project)==original&&ReadNativeSourceFile(recipe)==recipe_bytes&&
                !edit->Project().character_motion&&Digest(BoundedRead(root/staged_name,4096))==imported_motion_sha&&
                ui.logged.find("Staged immutable motion asset")!=std::string::npos,
                "Actual immutable Stage only, saved Project unchanged.");
            Need(ui.Hit(modal,"Validate and Bind Scene Clip")&&ui.Draw(true)&&
                ui.logged.find("Current accepted native candidate frame (verified before Save)")!=std::string::npos&&
                ui.workspace.OrdinaryViewportTarget().Color().idx!=old_target,
                "Actual SDL Bind and completed accepted viewport before save.");
            SceneClipIdentity(edit->Project(),0,std::nullopt,digest);
            ExactImportedTrack(*prior,*edit->Project().character_motion);
            NativeCharacterMotion oracle;Need(oracle.Initialize(*edit->Project().character,*prior)&&oracle.SampleLoop(0.F)&&
                ui.workspace.PresentedCharacterPose().has_value()&&std::ranges::equal(*ui.workspace.PresentedCharacterPose(),oracle.WorldPose()),
                "Actual accepted first pose matches old exact clip.");
            j["character"]["motion"]={{"path",staged_name},{"sha256",std::string(imported_motion_sha)}};
            bound_descriptor=ReadNativeSourceFile(project);
            Need(nlohmann::json::parse(bound_descriptor)==j&&ReadNativeSourceFile(recipe)==recipe_bytes&&
                edit->Project().character_material_sha256==material,"Only actual Bind adds motion reference.");
            Need(ui.Hit(modal,"Close")&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay(),"Actual accepted modal Close.");
            std::cout<<"ACTUAL_SCENE_MOTION_INITIAL_IMPORT actual SDL Browse Read Clips Stage and Bind, first pose exact.\n";
        }
        Need((from_import||(ui.Draw()&&ui.Draw()))&&ui.Key(SDL_SCANCODE_F10,SDLK_F10),"Actual actor camera.");
        Need(ui.Key(SDL_SCANCODE_F11,SDLK_F11)&&ui.Key(SDL_SCANCODE_F11,SDLK_F11)&&MotionChild(),
            "Actual SDL opens and pauses motion preview.");
        Need(MotionHit(ui,"Pose cadence"),"Actual cadence combo.");
        auto& pop=ImGui::GetCurrentContext()->OpenPopupStack;
        auto* motion_child=MotionChild();
        Need(motion_child&&!pop.empty()&&pop.back().Window&&
            pop.back().PopupId==ImHashStr("##ComboPopup",0,motion_child->GetID("Pose cadence")),
            "Actual Pose cadence combo popup identity.");
        // The pinned ImGui legacy Combo helper PushID(i) wraps every
        // Selectable. Its real row ID is not the popup's plain label ID.
        constexpr int pose_12_index=2;
        static_assert(CharacterPoseExposure::Rates[pose_12_index]==12);
        auto* cadence_popup=pop.back().Window;
        const auto pose_12_id=ImHashStr("12 fps",0,cadence_popup->GetID(pose_12_index));
        Need(ui.Hit(cadence_popup,"12 fps",false,false,false,pose_12_id),
            "Actual SDL selects 12 fps.");
        Need(edit->Project().character_pose_hz==0&&ReadNativeSourceFile(project)==bound_descriptor,"Unsaved cadence only preview.");
        Need(MotionHit(ui,"Save cadence to Project")&&ui.Draw(),"Actual SDL saves cadence.");
        SceneClipIdentity(edit->Project(),12,std::nullopt,digest);
        // Project adoption may reset the preview; open through the existing shortcut.
        if(!MotionChild())Need(ui.Key(SDL_SCANCODE_F11,SDLK_F11)&&ui.Key(SDL_SCANCODE_F11,SDLK_F11),"Reopen actual motion controls.");
        Need(MotionHit(ui,"Hitstop action marker")&&MotionSlider(ui,"Time in clip (%)","25","Hitstop action marker"),
            "Actual SDL hitstop marker .25s (25 percent of 1s).");
        // The existing editor default is six ticks; the cold descriptor proves
        // it rather than pretending a drag adjusted a field that is unchanged.
        Need(MotionHit(ui,"Save hitstop marker","Hitstop action marker")&&ui.Draw(),"Actual SDL Save hitstop marker.");
        SceneClipIdentity(edit->Project(),12,marker,digest);
        saved=ReadNativeSourceFile(project);
        auto expected=j;expected["character"]["presentation_pose_hz"]=12;
        expected["character"]["clip_hitstop"]={{"at_seconds",.25},{"duration_ticks",6}};
        Need(nlohmann::json::parse(saved)==expected&&ReadNativeSourceFile(recipe)==recipe_bytes&&
            edit->Project().character_material_sha256==material,"Only authored cadence and marker descriptor changed.");
        auto cold=NativeEditSession::Open(project.string().c_str(),error);
        Need(bool(cold)&&!cold->IsDirty(),"Independent cold saved motion descriptor.");SceneClipIdentity(cold->Project(),12,marker,digest);
        if(from_import){
            ExactImportedTrack(*prior,*cold->Project().character_motion);
            NativeCharacterMotion a,b;
            Need(a.Initialize(*cold->Project().character,*prior)&&b.Initialize(*cold->Project().character,*cold->Project().character_motion),
                "Actual cold prior/SDL-bound independent native samplers.");
            for(float t:{0.F,.25F,.5F,.75F,1.F})
                Need(a.SampleLoop(t)&&b.SampleLoop(t)&&std::ranges::equal(a.WorldPose(),b.WorldPose()),
                    "Actual cold old exact prior clip vs imported bound full native world pose.");
        }
        if(!MotionChild())Need(ui.Key(SDL_SCANCODE_F11,SDLK_F11)&&ui.Key(SDL_SCANCODE_F11,SDLK_F11),"Reopen saved motion preview.");
        NativeCharacterMotion independent;
        Need(independent.Initialize(*cold->Project().character,from_import?*prior:*cold->Project().character_motion),"Independent existing native clip sampling.");
        std::optional<std::vector<CharacterMatrix>> middle;
        for(float t:{.125F,.5F,.125F,.5F}){
            Need(MotionSlider(ui,"Seconds",t==.125F?"0.125":"0.5")&&ui.workspace.MotionPreviewTime()==t&&
                independent.SampleLoop(t)&&ui.workspace.PresentedCharacterPose().has_value()&&
                std::ranges::equal(*ui.workspace.PresentedCharacterPose(),independent.WorldPose()),
                "Actual signed scrub uses exact base sample, not cadence-quantized or held marker playback.");
            const auto pose=ui.workspace.PresentedCharacterPose();
            if(t==.125F&&middle)Need(pose!=middle,"Actual scrub changes authored arm pose.");
            if(t==.5F){if(middle)Need(pose==middle,"Repeated same exact scrub pose across saved marker.");middle=pose;}
            Need(ReadNativeSourceFile(project)==saved&&!edit->IsDirty(),"Scrub cannot rewrite cue or descriptor.");
        }
        Need(ui.Menu("Run","Play Project")&&ui.workspace.PlayRequested(),"Actual SDL Play request, not live window.");
    }
    NativeSmokeEvidence ev;
    Need(RunEditorPlay(*edit,true,&ev)==EXIT_SUCCESS&&ev.backend=="Vulkan"&&ev.frames==132,
        "Actual finite production Editor Play 132 frames.");
    std::cout<<"SceneMotionOperatorFinitePlay,"<<ev.backend<<','<<ev.frames<<'\n';
    Need(ReadNativeSourceFile(project)==saved&&ReadNativeSourceFile(recipe)==recipe_bytes&&!edit->IsDirty(),
        "Finite Play leaves exact author descriptor and Recipe unchanged.");
    SceneClipIdentity(edit->Project(),12,marker,digest);
    {
        Backend backend;GuiContext context;Ui ui(*edit);
        Need(ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&!ui.workspace.PlayRequested(),"Actual reopened Editor after finite return.");
        Need(ui.Menu("File","Export Standalone..."),"Actual saved motion export menu.");
        auto* modal=ImGui::FindWindowByName("Standalone Export");
        Need(ui.Field(modal,"Project root",root.string().c_str())&&ui.Field(modal,"New output folder",output.string().c_str())&&
            ui.Hit(modal,"Build Standalone"),"Actual SDL standalone Build.");
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(125);bool finished=false;
        do{Need(ui.Draw(true),"Actual export wait frames.");if(ui.logged.find("Verified standalone bundle exported.")!=std::string::npos){finished=true;break;}
            std::this_thread::sleep_for(std::chrono::milliseconds(10));}while(std::chrono::steady_clock::now()<end);
        Need(finished&&fs::is_regular_file(output/"bundle.json")&&ui.Hit(modal,"Close")&&ui.Draw(),
            "Actual verified same saved descriptor export.");
    }
    Need(ReadNativeSourceFile(project)==saved&&ReadNativeSourceFile(recipe)==recipe_bytes,"Source remains saved marker lineage.");
    std::cout<<"ACTUAL_SCENE_MOTION_OPERATOR signed scrub, 12Hz UI cadence, .25/6 UI hitstop, cold, finite Play and export; no live Stop or art.\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
