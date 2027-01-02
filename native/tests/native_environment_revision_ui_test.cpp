#include "native_environment_revision_fixture_guard.h"
#include "editor_workspace.h"
#include "editor_environment_revision_frame.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "native_npr_pass_schedule.h"
#include <SDL3/SDL.h>
#include <imgui_internal.h>
#include <cmath>
#include <vector>

using namespace fate::test::environment_revision;
namespace {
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
// Real BGFX resources, no simulated failure flags or edited engine limits.
// Previous accepted viewport is never a reservation or draw destination.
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
        std::cout<<"Actual environment texture exhaustion handles "<<handles.size()<<'\n';
    }
    ~OccupiedTextures(){for(auto h:handles)bgfx::destroy(h);}
};
void DrainReleasedTextures(){for(unsigned i=0;i<4;++i)bgfx::frame();}

void TestUi(const char* project_path,const char* inventory_pin)
{
    const auto fixture=VerifyFixture(project_path,inventory_pin);
    const auto& [p,root,recipe,descriptor,recipe_before]=fixture;
    const auto known_manifest=Hash(BoundedRead(root/"candidate/navigation.asset.json",max_file));
    const auto known_glb=Hash(BoundedRead(root/"candidate/navigation_ring.glb",max_file));
    std::string error;auto edit=NativeEditSession::Open(project_path,error);Need(bool(edit),error);
    const auto old=edit->CurrentEnvironmentRevision(error);Need(bool(old),error);
    const auto before_instances=edit->Project().static_instances;
    const auto colors=edit->Project().geometry.color_ranges;
    const auto cpos=std::vector<float>(edit->Project().geometry.CollisionPositions().begin(),edit->Project().geometry.CollisionPositions().end());
    const auto cidx=std::vector<int>(edit->Project().geometry.CollisionTriangles().begin(),edit->Project().geometry.CollisionTriangles().end());
    Need(before_instances.size()==1&&before_instances[0].id=="prop"&&before_instances[0].uniform_scale==1.F,
         "Actual composed fixture prop and saved transform.");
    Backend backend;GuiContext context;Ui ui(*edit);
    const auto modal=[](){return ImGui::FindWindowByName("Reviewed Environment Revision");};
    const auto open=[&](){return ui.Menu("File","Replace Reviewed Environment...")&&ui.Draw()&&modal()&&modal()->Active;};
    const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
    const auto field=[&](const char* value){return ui.Field(modal(),"##CookedAssetManifest",value);};
    const auto exact=[&](std::string_view digest){
        return edit->Project().scene_runtime_sha256==digest&&
            std::ranges::equal(edit->Project().geometry.CollisionPositions(),cpos)&&
            std::ranges::equal(edit->Project().geometry.CollisionTriangles(),cidx)&&
            edit->Project().static_instances==before_instances&&edit->Project().additional_actors.size()==1&&
            !edit->IsDirty()&&ReadNativeSourceFile(recipe)==recipe_before&&!ui.workspace.PlayRequested();
    };
    const auto unchanged=[&](){return exact(old->runtime_sha256)&&ReadNativeSourceFile(p)==descriptor;};
    const auto cold=[&](std::string_view digest){
        auto c=NativeEditSession::Open(project_path,error);
        return c&&c->Project().scene_runtime_sha256==digest&&c->Project().static_instances==before_instances&&
            std::ranges::equal(c->Project().geometry.CollisionPositions(),cpos)&&
            std::ranges::equal(c->Project().geometry.CollisionTriangles(),cidx)&&!c->IsDirty();
    };
    Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&unchanged()&&ui.workspace.CanPlay(),"Actual initial ordinary native scene.");
    auto* hierarchy=ImGui::FindWindowByName("Scene Hierarchy");
    Need(ui.Field(hierarchy,"##FilterInstances","prop")&&ui.Hit(hierarchy,"prop",false,true)&&ui.Draw()&&
         ui.workspace.SelectedStaticId()=="prop","Actual SDL prop selection.");
    // Unapplied workspace-only Inspector draft, not a dirty Recipe. The
    // environment operation must retain this value and actual selection.
    Need(ui.Field(ImGui::FindWindowByName("Inspector"),"Uniform scale","0.850")&&unchanged(),
         "Actual unapplied prop scale draft.");
    const auto camera=ui.workspace.ObservationCamera();
    const auto w=ui.workspace.OrdinaryViewportTarget().Width(),h=ui.workspace.OrdinaryViewportTarget().Height();
    const auto before=Read(ui.workspace.OrdinaryViewportTarget());
    const auto take=[&](){
        Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&
             ui.workspace.OrdinaryViewportTarget().Width()==w&&ui.workspace.OrdinaryViewportTarget().Height()==h&&
             ui.workspace.ObservationCamera().eye==camera.eye&&ui.workspace.ObservationCamera().target==camera.target&&
             ui.workspace.SelectedStaticId()=="prop","Actual same native ordinary viewport/camera/selection.");
        return Read(ui.workspace.OrdinaryViewportTarget());
    };
    // Actual rejected pair submission and readback allocation through the
    // same production frame helpers and actual core preflight transaction,
    // independently of GUI interaction. Neither may reach descriptor CAS.
    const auto reviewed=edit->ReviewEnvironmentRevision("candidate/navigation.asset.json",error);
    Need(bool(reviewed),error);
    for(bool read_failure:{false,true}){
        std::unique_ptr<SceneRenderer> candidate;
        SceneViewportTarget target;
        Need(!edit->ReplaceReviewedEnvironment(*old,*reviewed,error,[&](const NativeProject& decoded,std::string& why){
            candidate=std::make_unique<SceneRenderer>();
            Need(candidate->Initialize(decoded.geometry,false,false)&&candidate->SetCharacter(*decoded.character,decoded.character_position,false),
                 "Actual candidate renderer setup for failure proof.");
            const auto& peer=decoded.additional_actors.front();
            Need(candidate->SetAdditionalActor(peer.id,*peer.binding.character,peer.binding.character_position,
                peer.yaw_degrees*.017453292519943295F),"Actual candidate paired actor setup for failure proof.");
            candidate->ApplyFidelity(*decoded.SelectedFidelity());candidate->SetCamera(camera);
            std::uint32_t completed=bgfx::frame();
            if(!read_failure){
                // The real paired renderer deliberately refuses MSAA4,
                // irrespective of device support; no artificial fail flag.
                candidate->SetViewportSamples(4);
                return fate::editor_environment_frame::Submit(*candidate,target,w,h,completed,why);
            }
            Need(fate::editor_environment_frame::Submit(*candidate,target,w,h,completed,why),"Actual candidate frame before exhausted readback.");
            {
                OccupiedTextures resources;resources.Exhaust();
                const bool ok=fate::editor_environment_frame::Read(*candidate,target,completed,why);
                Need(!ok&&why.find("readback allocation refused")!=std::string::npos,"Actual backend readback allocation failure.");
            }
            DrainReleasedTextures();return false;
        })&&error.find(read_failure?"readback allocation refused":"viewport submission refused")!=std::string::npos&&unchanged(),
            "Actual failed candidate submission/readback prevented CAS.");
        candidate.reset();DrainReleasedTextures();
        Need(take()==before&&unchanged(),"Actual previous front and descriptor exact after failed candidate frame.");
    }

    Need(open()&&field("../outside.asset.json")&&hit("Review exact environment candidate")&&unchanged()&&
         ui.logged.find("traverse")!=std::string::npos,"Actual unsafe review refused.");
    Need(field("collision/navigation.asset.json")&&hit("Review exact environment candidate")&&unchanged()&&
         ui.logged.find("exact complete composed collision")!=std::string::npos,"Actual different collision refused.");
    Need(field("candidate/navigation.asset.json")&&hit("Review exact environment candidate")&&unchanged()&&
         ui.logged.find(known_manifest)!=std::string::npos&&ui.logged.find(known_glb)!=std::string::npos&&
         ui.logged.find("Verified complete collision and indexed render geometry are unchanged")!=std::string::npos&&
         ui.logged.find("No automatic world-checkpoint migration")!=std::string::npos,
         "Actual displayed independently verified candidate digests and scope.");
    Need(hit("Apply and Save Environment Revision",true)&&unchanged()&&!ui.workspace.CanPlay(),
         "Actual checkpoint acknowledgment gate disabled Apply.");
    Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&
         ui.Key(SDL_SCANCODE_F8,SDLK_F8)&&unchanged(),"Actual modal blocks ordinary Save, Undo and Reload.");
    Need(hit("Close")&&take()==before&&unchanged(),"Actual review cancel leaves old native pixels and source exact.");
    Need(open()&&field("candidate/navigation.asset.json")&&hit("Review exact environment candidate")&&
         hit("Acknowledge previous checkpoints are not migrated"),"Actual re-reviewed candidate and checkpoint acknowledgment.");
    // Actual real GUI Apply reaches the same host-frame hook while the
    // backend cannot allocate candidate textures. No injected UI/controller
    // state or fake result path; release the verified actual handles before retry.
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(hit("Apply and Save Environment Revision")&&unchanged()&&
             ui.logged.find("renderer")!=std::string::npos&&ui.logged.find("Project unchanged")!=std::string::npos,
             "Actual GUI Apply renderer/preflight failure leaves saved descriptor untouched.");
    }
    DrainReleasedTextures();
    Need(hit("Close")&&take()==before&&unchanged(),"Actual existing front and pending prop draft retained after failed Apply.");
    Need(open()&&field("candidate/navigation.asset.json")&&hit("Review exact environment candidate")&&
         hit("Acknowledge previous checkpoints are not migrated")&&hit("Apply and Save Environment Revision")&&
         exact(known_glb)&&ReadNativeSourceFile(p)!=descriptor&&cold(known_glb)&&
         ui.logged.find("Current accepted native candidate frame (verified before Save)")!=std::string::npos,
         "Actual reviewed environment Apply after real completed native candidate frame and cold open.");
    Need(hit("Close"),"Actual close applied review.");
    const auto after=take();
    Need(after.size()==before.size()&&edit->Project().geometry.color_ranges!=colors,"Actual changed decoded material.");
    unsigned changed=0,known=0;
    // Independent expected linear native RGB for the explicit authored
    // [.18,.48,.72] pigment times the pinned Classic lit/shadow ramps.
    const std::array<std::array<int,3>,2> expected{{{45,120,184},{17,49,105}}};
    for(std::size_t i=0;i<after.size();i+=4){
        if(std::equal(before.begin()+i,before.begin()+i+4,after.begin()+i))continue;
        ++changed;
        for(const auto& rgb:expected){
            if(std::abs(int(after[i])-rgb[0])<=1&&std::abs(int(after[i+1])-rgb[1])<=1&&std::abs(int(after[i+2])-rgb[2])<=1){
                ++known;break;}
        }
    }
    std::cout<<"Actual environment native pixel difference="<<changed<<", predicted new pigment="<<known<<'\n';
    Need(changed>100&&known>=16,"Actual new visual environment pigment, not arbitrary pixel changes.");
    const auto applied=ReadNativeSourceFile(p);
    Need(open()&&hit("Acknowledge checkpoint incompatibility for revision reversal")&&hit("Undo environment revision")&&
         exact(old->runtime_sha256)&&cold(old->runtime_sha256)&&hit("Close")&&take()==before,
         "Actual separate environment Undo restores exact original pixels and cold scene.");
    Need(open()&&hit("Acknowledge checkpoint incompatibility for revision reversal")&&hit("Redo environment revision")&&
         exact(known_glb)&&cold(known_glb)&&hit("Close")&&take()==after&&ReadNativeSourceFile(p)==applied,
         "Actual separate environment Redo restores exact changed pixels and saved bytes.");
    // The pending value-only Inspector draft must really survive, not
    // merely its selected ID. Apply now through the ordinary actual widget,
    // then undo without saving. No test-side controller state injection.
    Need(ui.Hit(ImGui::FindWindowByName("Inspector"),"Apply Transform")&&ui.Draw()&&
         edit->IsDirty()&&std::abs(edit->Project().static_instances[0].uniform_scale-.85F)<1e-6F&&
         ReadNativeSourceFile(recipe)==recipe_before,"Actual retained unapplied prop draft after both revisions.");
    Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&
         edit->Project().static_instances==before_instances&&ReadNativeSourceFile(p)==applied&&ReadNativeSourceFile(recipe)==recipe_before,
         "Actual ordinary separate Recipe Undo after environment changes.");
    std::cout<<"Actual environment revision SDL/Vulkan: review, refusal, checkpoint consent, Apply, exact pixels and separate Undo/Redo, cold and retained prop draft. No world migration or physical OS claim.\n";
}
void TestGroupUi(const char* project_path,const char* inventory_pin)
{
    const auto fixture=VerifyFixture(project_path,inventory_pin);
    const auto& [p,root,recipe,descriptor,recipe_before]=fixture;
    std::string error;auto edit=NativeEditSession::Open(project_path,error);Need(bool(edit),error);
    const auto before_rows=edit->Project().static_instances;
    const auto original_geometry=edit->Project().geometry.positions;
    const auto original_triangles=edit->Project().geometry.triangles;
    const auto cpos=std::vector<float>(edit->Project().geometry.CollisionPositions().begin(),edit->Project().geometry.CollisionPositions().end());
    const auto cidx=std::vector<int>(edit->Project().geometry.CollisionTriangles().begin(),edit->Project().geometry.CollisionTriangles().end());
    const auto rev=edit->GeometryRevision();
    Need(before_rows.size()==4&&before_rows[0].id=="prop"&&before_rows[1].id=="visual"&&
         before_rows[0].runtime_sha256!=before_rows[1].runtime_sha256&&before_rows[0].mesh_collision&&!before_rows[1].mesh_collision,
         "Actual group fixture roles and distinct source bytes.");
    Backend backend;GuiContext context;Ui ui(*edit);
    Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay(),"Actual ordinary editor initial views.");
    auto* hierarchy=ImGui::FindWindowByName("Scene Hierarchy");
    Need(ui.Field(hierarchy,"##FilterInstances","prop")&&ui.Hit(hierarchy,"prop",false,true)&&ui.Draw()&&
         ui.workspace.SelectedStaticId()=="prop","Actual SDL source prop selected.");
    Need(ui.Field(ImGui::FindWindowByName("Inspector"),"Uniform scale","0.375")&&!edit->IsDirty(),
         "Actual unrelated unapplied Inspector draft.");
    const auto camera=ui.workspace.ObservationCamera();
    const auto w=ui.workspace.OrdinaryViewportTarget().Width(),h=ui.workspace.OrdinaryViewportTarget().Height();
    const auto take=[&](){
        Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&
             ui.workspace.OrdinaryViewportTarget().Width()==w&&ui.workspace.OrdinaryViewportTarget().Height()==h&&
             ui.workspace.ObservationCamera().eye==camera.eye&&ui.workspace.ObservationCamera().target==camera.target&&
             ui.workspace.ObservationCamera().follow==camera.follow&&ui.workspace.SelectedStaticId()=="prop",
             "Actual retained native viewport dimensions, camera and source selection.");
        return Read(ui.workspace.OrdinaryViewportTarget());
    };
    const auto before=take();
    const auto unchanged=[&](){
        return edit->Project().static_instances==before_rows&&edit->Project().geometry.positions==original_geometry&&
            edit->Project().geometry.triangles==original_triangles&&
            std::ranges::equal(edit->Project().geometry.CollisionPositions(),cpos)&&
            std::ranges::equal(edit->Project().geometry.CollisionTriangles(),cidx)&&
            !edit->IsDirty()&&edit->GeometryRevision()==rev&&!edit->NextUndoIsStaticPropGroup()&&
            ReadNativeSourceFile(p)==descriptor&&ReadNativeSourceFile(recipe)==recipe_before;
    };
    const auto modal=[](){return ImGui::FindWindowByName("Duplicate Static Prop Group");};
    const auto child=[&]()->ImGuiWindow*{
        for(auto* win:ImGui::GetCurrentContext()->Windows)
            if(win->Active&&win->ParentWindow==modal()&&std::string_view(win->Name).find("##StaticGroupRows")!=std::string_view::npos)return win;
        return nullptr;
    };
    const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
    const auto open=[&](){return ui.Menu("Edit","Duplicate Static Prop Group...")&&ui.Draw()&&modal()&&modal()->Active;};
    const auto select=[&](){
        return ui.Hit(child(),"prop")&&ui.Hit(child(),"visual")&&ui.Draw(true)&&
             ui.logged.find("2 selected of 2 to 8")!=std::string::npos;
    };
    const auto fields=[&](){
        return ui.Field(modal(),"World Y (m)","0.5")&&ui.Field(modal(),"World Z (m)","4")&&ui.Draw();
    };
    Need(open()&&ui.Hit(child(),"box",false,false,true)&&ui.Hit(child(),"partition",false,false,true)&&
         hit("Duplicate selected props",true)&&unchanged(),"Actual unsupported checklist rows and empty apply disabled.");
    Need(select()&&fields()&&hit("Duplicate selected props",true)&&unchanged()&&!ui.workspace.CanPlay(),
         "Actual explicit confirmation gate with 2 props and world translation.");
    Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&
         unchanged(),"Actual group modal prevents ordinary Save/Undo.");
    Need(hit("Confirm exact selected props and world translation"),"Actual group confirmation.");
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(hit("Duplicate selected props")&&unchanged(),"Actual GPU exhaustion refuses group draft and history.");
    }
    DrainReleasedTextures();
    Need(hit("Close")&&take()==before&&unchanged(),"Actual failed group candidate retains exact old viewport and source.");
    Need(open()&&select()&&fields()&&hit("Confirm exact selected props and world translation")&&
         hit("Duplicate selected props")&&ui.logged.find("Static group draft accepted after actual native frame")!=std::string::npos&&
         hit("Close"),"Actual real group duplicate through completed native frame.");
    auto expected=before_rows;
    for(unsigned i=0;i<2;++i){
        auto row=before_rows[i];row.id="static-"+std::to_string(i+1);row.position[1]+=.5F;row.position[2]+=4.F;
        expected.push_back(std::move(row));
    }
    const auto after=take();
    const auto rendered_geometry=edit->Project().geometry.positions;
    const auto rendered_triangles=edit->Project().geometry.triangles;
    const auto new_cpos=std::vector<float>(edit->Project().geometry.CollisionPositions().begin(),edit->Project().geometry.CollisionPositions().end());
    const auto new_cidx=std::vector<int>(edit->Project().geometry.CollisionTriangles().begin(),edit->Project().geometry.CollisionTriangles().end());
    const auto accepted=[&](){return edit->Project().static_instances==expected&&
        edit->Project().geometry.positions==rendered_geometry&&edit->Project().geometry.triangles==rendered_triangles&&
        std::ranges::equal(edit->Project().geometry.CollisionPositions(),new_cpos)&&std::ranges::equal(edit->Project().geometry.CollisionTriangles(),new_cidx);};
    Need(accepted()&&edit->IsDirty()&&edit->NextUndoIsStaticPropGroup()&&edit->GeometryRevision()==rev+1&&
         ReadNativeSourceFile(recipe)==recipe_before&&ReadNativeSourceFile(p)==descriptor&&after.size()==before.size()&&
         rendered_geometry.size()==original_geometry.size()+192&&rendered_triangles.size()==original_triangles.size()+96&&
         new_cpos.size()==cpos.size()+96&&new_cidx.size()==cidx.size()+48,
         "Actual one group draft, 64 new render vertices, 32 new collision vertices, no disk write.");
    unsigned changed=0,known=0;
    constexpr std::array<std::array<float,3>,2> colors{{{.25F,.5F,.75F},{.75F,.25F,.5F}}};
    constexpr std::array<std::array<float,3>,2> ramp{{{.36F,.4F,.57F},{.98F,.98F,1.F}}};
    for(std::size_t i=0;i<after.size();i+=4){
        if(std::equal(after.begin()+i,after.begin()+i+4,before.begin()+i))continue;
        ++changed;
        bool match=false;
        for(const auto& color:colors)for(const auto& band:ramp){
            bool within=true;for(unsigned c=0;c<3;++c)
                within&=std::abs(int(after[i+c])-std::lround(255.F*color[c]*band[c]))<=2;
            match|=within;
        }
        if(match)++known;
    }
    Need(changed>100&&known>=16,"Actual changed group pixels include independently expected copied prop pigment.");
    // Verify actual mesh copy positions, not just the count. Existing mesh
    // collision tail is the independently copied first group's render corners.
    for(std::size_t i=0;i<48;++i){
        const auto a=3*static_cast<std::size_t>(rendered_triangles[original_triangles.size()+i]);
        const auto b=3*static_cast<std::size_t>(new_cidx[cidx.size()+i]);
        Need(std::equal(rendered_geometry.begin()+a,rendered_geometry.begin()+a+3,new_cpos.begin()+b),
             "Actual copied mesh collision corners agree with rendered prop.");
    }
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&accepted()&&
             edit->GeometryRevision()==rev+1&&edit->NextUndoIsStaticPropGroup()&&edit->IsDirty(),
             "Actual group Undo renderer failure does not consume history.");
    }
    DrainReleasedTextures();
    Need(take()==after,"Actual failed group Undo retains accepted target.");
    Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&edit->Project().static_instances==before_rows&&
         edit->GeometryRevision()==rev+2&&edit->NextRedoIsStaticPropGroup()&&take()==before,
         "Actual one SDL Undo restores exact old rows and pixels.");
    Need(ui.Key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&accepted()&&edit->IsDirty()&&
         edit->GeometryRevision()==rev+3&&take()==after,"Actual one SDL Redo restores exact group rows and pixels.");
    Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)!=recipe_before&&
         ReadNativeSourceFile(p)==descriptor,"Actual SDL Save persists only group draft.");
    const auto cold=NativeEditSession::Open(project_path,error);
    Need(cold&&cold->Project().static_instances==expected&&cold->Project().geometry.positions==rendered_geometry&&
         std::ranges::equal(cold->Project().geometry.CollisionPositions(),new_cpos),"Actual native cold group reopen.");
    Need(ui.Hit(ImGui::FindWindowByName("Inspector"),"Apply Transform")&&ui.Draw()&&
         edit->Project().static_instances[0].uniform_scale==.375F&&edit->IsDirty(),
         "Actual unrelated unapplied Inspector draft retained across group/Undo/Redo/Save.");
    Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&accepted(),
         "Actual separate ordinary Undo retains saved group.");
    std::cout<<"Actual static group SDL/Vulkan pixels changed="<<changed<<" known pigment="<<known
             <<"; renderer refusal, atomic group Undo/Redo, Save/cold, untouched unrelated draft.\n";
}
void TestLayoutUi(const char* source_path,const char* source_inventory,const char* target_path,const char* target_inventory)
{
    const auto a=VerifyFixture(source_path,source_inventory),b=VerifyFixture(target_path,target_inventory);
    Need(a.root!=b.root,"Distinct private source and target Projects.");
    const auto holder=a.root.parent_path()/(a.root.filename().string()+".layout-files");
    struct stat hs{};
    Need(::mkdir(holder.c_str(),0700)==0&&::lstat(holder.c_str(),&hs)==0&&S_ISDIR(hs.st_mode)&&hs.st_uid==::getuid()&&
         (hs.st_mode&0777)==0700&&fs::canonical(holder)==holder,"Fresh private exact layout destination directory.");
    const auto marker=holder/"arrangement.fate-prop-layout.json";
    std::string error;auto edit=NativeEditSession::Open(source_path,error);Need(bool(edit),error);
    const auto original=edit->Project().static_instances;
    Need(original.size()==4&&original[0].id=="prop"&&original[1].id=="visual"&&
         original[0].runtime_sha256!=original[1].runtime_sha256,"Exact two distinct authored source prop assets.");
    Backend backend;GuiContext context;Ui ui(*edit);
    Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay(),"Actual source ordinary native viewport.");
    const auto select_prop=[&](){
        auto* hierarchy=ImGui::FindWindowByName("Scene Hierarchy");
        return ui.Field(hierarchy,"##FilterInstances","prop")&&ui.Hit(hierarchy,"prop",false,true)&&ui.Draw()&&
            ui.workspace.SelectedStaticId()=="prop";
    };
    Need(select_prop()&&ui.Field(ImGui::FindWindowByName("Inspector"),"Uniform scale","0.375")&&!edit->IsDirty(),
         "Actual source independent unapplied Inspector draft.");
    const auto old_source_pixels=Read(ui.workspace.OrdinaryViewportTarget());
    const auto modal=[](){return ImGui::FindWindowByName("Static Prop Layout");};
    const auto child=[&](std::string_view name,ImGuiWindow* parent)->ImGuiWindow*{
        for(auto* win:ImGui::GetCurrentContext()->Windows)
            if(win->Active&&win->ParentWindow==parent&&std::string_view(win->Name).find(name)!=std::string_view::npos)return win;
        return nullptr;
    };
    const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
    const auto source_unchanged=[&](){
        return ReadNativeSourceFile(a.project)==a.descriptor&&ReadNativeSourceFile(a.recipe)==a.recipe_before;
    };
    Need(ui.Menu("Edit","Save Prop Layout...")&&ui.Draw()&&modal()&&modal()->Active&&
         ui.Hit(child("##LayoutSaveRows",modal()),"box",false,false,true)&&
         ui.Hit(child("##LayoutSaveRows",modal()),"prop")&&ui.Hit(child("##LayoutSaveRows",modal()),"visual")&&
         ui.Field(modal(),"New layout file",marker.string().c_str())&&ui.Draw(true)&&
         ui.logged.find("2 selected of 2 to 8")!=std::string::npos,
         "Actual eligible source selection and explicit marker destination.");
    Need(hit("Save selected prop layout",true)&&!fs::exists(marker)&&source_unchanged()&&!edit->IsDirty(),
         "Actual save acknowledgment required.");
    Need(hit("Confirm save selected props to new unsigned layout")&&hit("Save selected prop layout")&&
         ui.logged.find("Unsigned static prop layout saved. Source Project unchanged.")!=std::string::npos&&fs::is_regular_file(marker),
         "Actual native authored layout marker publication.");
    const auto marker_bytes=BoundedRead(marker,64*1024);const auto digest=Hash(marker_bytes);
    Need(ui.logged.find(digest)!=std::string::npos&&hit("Close")&&ui.Draw()&&ui.Draw()&&
         edit->Project().static_instances==original&&!edit->IsDirty()&&source_unchanged()&&
         Read(ui.workspace.OrdinaryViewportTarget())==old_source_pixels,
         "Actual exact exported marker digest, source scene and old pixels retained.");
    Need(ui.Hit(ImGui::FindWindowByName("Inspector"),"Apply Transform")&&ui.Draw()&&
         edit->Project().static_instances[0].uniform_scale==.375F&&edit->IsDirty()&&
         ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&edit->Project().static_instances==original&&source_unchanged(),
         "Source layout save retained actual independent Inspector form.");
    // Actual ordinary operator switches the clean source to independent B.
    Need(ui.Menu("File","Open Project...")&&ui.Draw(),"Actual File Open target Project.");
    auto* open_modal=ImGui::FindWindowByName("Open Existing Project");
    Need(ui.Field(open_modal,"Project path",b.project.string().c_str()),"Actual target descriptor text.");
    if(edit->ProjectFile()!=b.project)
        Need(ui.Hit(ImGui::FindWindowByName("Open Existing Project"),"Open")&&ui.Draw(),"Actual open target button.");
    Need(edit->ProjectFile()==b.project&&ui.Draw()&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&!edit->IsDirty(),
         "Actual independent target active after ordinary Open.");
    const auto before_rows=edit->Project().static_instances;
    const auto original_geometry=edit->Project().geometry.positions;
    const auto original_triangles=edit->Project().geometry.triangles;
    const auto cpos=std::vector<float>(edit->Project().geometry.CollisionPositions().begin(),edit->Project().geometry.CollisionPositions().end());
    const auto cidx=std::vector<int>(edit->Project().geometry.CollisionTriangles().begin(),edit->Project().geometry.CollisionTriangles().end());
    const auto rev=edit->GeometryRevision();
    Need(before_rows.size()==1&&before_rows[0].id=="prop"&&!before_rows[0].mesh_collision&&select_prop()&&
         ui.Field(ImGui::FindWindowByName("Inspector"),"Uniform scale","0.375")&&!edit->IsDirty(),
         "Actual target existing unrelated prop and independent unsaved Inspector form.");
    const auto camera=ui.workspace.ObservationCamera();
    const auto w=ui.workspace.OrdinaryViewportTarget().Width(),h=ui.workspace.OrdinaryViewportTarget().Height();
    const auto take=[&](){
        Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&
             ui.workspace.OrdinaryViewportTarget().Width()==w&&ui.workspace.OrdinaryViewportTarget().Height()==h&&
             ui.workspace.ObservationCamera().eye==camera.eye&&ui.workspace.ObservationCamera().target==camera.target&&
             ui.workspace.ObservationCamera().follow==camera.follow&&ui.workspace.SelectedStaticId()=="prop",
             "Actual retained target viewport dimensions, camera and independent selection.");
        return Read(ui.workspace.OrdinaryViewportTarget());
    };
    const auto before=take();
    const auto unchanged=[&](){
        return edit->Project().static_instances==before_rows&&edit->Project().geometry.positions==original_geometry&&
            edit->Project().geometry.triangles==original_triangles&&
            std::ranges::equal(edit->Project().geometry.CollisionPositions(),cpos)&&
            std::ranges::equal(edit->Project().geometry.CollisionTriangles(),cidx)&&
            edit->GeometryRevision()==rev&&!edit->IsDirty()&&!edit->NextUndoIsStaticPropGroup()&&
            ReadNativeSourceFile(b.project)==b.descriptor&&ReadNativeSourceFile(b.recipe)==b.recipe_before&&
            BoundedRead(marker,64*1024)==marker_bytes&&source_unchanged();
    };
    Need(ui.Menu("Edit","Place Prop Layout...")&&ui.Draw()&&modal()&&modal()->Active&&
         ui.Field(modal(),"Layout marker path",marker.string().c_str())&&hit("Browse layout file..."),
         "Actual explicit placement form and marker browser.");
    auto* browser=ImGui::FindWindowByName("Browse Prop Layout");
    auto* list=child("ImportFolderEntries",browser);
    Need(list,"Actual marker browser entries.");
    const int entry_index=0;const auto entry_id=ImHashStr("##entry",0,ImHashData(&entry_index,sizeof(entry_index),list->ID));
    Need(ui.Hit(list,"##entry",false,false,false,entry_id)&&ui.Hit(browser,"Use layout file")&&ui.Draw(),
         "Actual explicitly browsed sole marker in private directory.");
    Need(ui.Field(modal(),"Expected layout SHA-256",std::string(64,'0').c_str())&&hit("Review exact layout marker")&&unchanged()&&
         ui.logged.find("digest mismatch")!=std::string::npos,"Actual wrong marker digest refused.");
    Need(ui.Field(modal(),"Expected layout SHA-256",digest.c_str())&&hit("Review exact layout marker")&&
         ui.logged.find("Verified layout: 2 rows / 2 immutable asset slots")!=std::string::npos&&
         ui.logged.find(original[0].runtime_sha256)!=std::string::npos&&ui.logged.find(original[1].runtime_sha256)!=std::string::npos,
         "Actual pinned marker slot identities displayed.");
    const auto mappings=[&](){return child("##LayoutMappingRows",modal());};
    Need(ui.Field(mappings(),"Installed manifest slot 1","installed/alpha/navigation.asset.json")&&
         ui.Field(mappings(),"Installed manifest slot 2","installed/alpha/navigation.asset.json")&&
         hit("Verify installed mappings")&&ui.logged.find("Slot 2 must map to the exact installed asset bytes")!=std::string::npos&&
         hit("Place reviewed prop layout",true)&&unchanged(),"Actual wrong explicit installed mapping refuses placement.");
    Need(ui.Field(mappings(),"Installed manifest slot 2","installed/beta/navigation.asset.json")&&
         hit("Verify installed mappings")&&ui.logged.find("Exact installed asset mappings verified.")!=std::string::npos,
         "Actual exact distinct local-path mapping verified.");
    Need(ui.Field(modal(),"Anchor X (m)","1")&&ui.Field(modal(),"Anchor Y (m)","0.75")&&ui.Field(modal(),"Anchor Z (m)","4")&&
         ui.Draw(true),"Actual explicit anchor and visible reviewed row data.");
    auto* preview=child("##ReviewedLayoutRows",modal());
    Need(preview&&preview->ScrollMax.y<=1.F&&
         ui.logged.find("Row 1 | Slot 1 | fate.scene.navigation.ring")!=std::string::npos&&
         ui.logged.find("Row 2 | Slot 2 | fate.scene.navigation.ring")!=std::string::npos&&
         ui.logged.find("Mapped: installed/alpha/navigation.asset.json")!=std::string::npos&&
         ui.logged.find("Mapped: installed/beta/navigation.asset.json")!=std::string::npos&&
         ui.logged.find("Offset (m): 0.0000, 0.0000, 0.0000 | World (m): 1.0000, 0.7500, 4.0000")!=std::string::npos&&
         ui.logged.find("Offset (m): 4.0000, 0.0000, 0.0000 | World (m): 5.0000, 0.7500, 4.0000")!=std::string::npos&&
         ui.logged.find("Yaw 0.00 | Scale 0.2500 | mesh collision | no shadow cast")!=std::string::npos&&
         ui.logged.find("Yaw 0.00 | Scale 0.2500 | visual only | casts shadow")!=std::string::npos&&
         ui.logged.find("Linear RGB: 0.2500, 0.5000, 0.7500")!=std::string::npos&&
         ui.logged.find("Linear RGB: 0.7500, 0.2500, 0.5000")!=std::string::npos,
         "Actual both visible reviewed rows show independently known offsets, mapped slots, world transforms and flags.");
    Need(hit("Place reviewed prop layout",true)&&unchanged()&&!ui.workspace.CanPlay(),
         "Actual explicit acknowledgment gate.");
    Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&unchanged(),
         "Actual layout modal blocks ordinary Save/Undo.");
    Need(hit("Confirm exact layout, mappings and world anchor"),"Actual explicit placement confirmation.");
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(hit("Place reviewed prop layout")&&unchanged(),"Actual exhausted native candidate refuses layout before history.");
    }
    DrainReleasedTextures();
    Need(Read(ui.workspace.OrdinaryViewportTarget())==before&&unchanged(),"Actual failed candidate retained target raw pixels.");
    Need(hit("Verify installed mappings")&&hit("Confirm exact layout, mappings and world anchor")&&
         hit("Place reviewed prop layout")&&ui.logged.find("Static prop layout draft accepted after actual native frame")!=std::string::npos&&hit("Close"),
         "Actual retry uses retained explicit marker/mapping/anchor and accepted native frame.");
    auto expected=before_rows;
    for(unsigned i=0;i<2;++i){
        auto row=original[i];row.id="static-"+std::to_string(i+1);
        row.manifest=i==0?"installed/alpha/navigation.asset.json":"installed/beta/navigation.asset.json";
        constexpr std::array<float,3> anchor{1.F,.75F,4.F};
        for(unsigned axis=0;axis<3;++axis)row.position[axis]=row.position[axis]-original[0].position[axis]+anchor[axis];
        expected.push_back(std::move(row));
    }
    const auto after=take();
    const auto positions=edit->Project().geometry.positions;
    const auto triangles=edit->Project().geometry.triangles;
    const auto cp=std::vector<float>(edit->Project().geometry.CollisionPositions().begin(),edit->Project().geometry.CollisionPositions().end());
    const auto ci=std::vector<int>(edit->Project().geometry.CollisionTriangles().begin(),edit->Project().geometry.CollisionTriangles().end());
    const auto accepted=[&](){return edit->Project().static_instances==expected&&edit->Project().geometry.positions==positions&&
        edit->Project().geometry.triangles==triangles&&std::ranges::equal(edit->Project().geometry.CollisionPositions(),cp)&&
        std::ranges::equal(edit->Project().geometry.CollisionTriangles(),ci);};
    Need(accepted()&&edit->GeometryRevision()==rev+1&&edit->IsDirty()&&edit->NextUndoIsStaticPropGroup()&&
         ReadNativeSourceFile(b.recipe)==b.recipe_before&&ReadNativeSourceFile(b.project)==b.descriptor&&
         positions.size()==original_geometry.size()+192&&triangles.size()==original_triangles.size()+96&&
         cp.size()==cpos.size()+96&&ci.size()==cidx.size()+48&&after.size()==before.size(),
         "Actual cross-scene mapped render and mesh collision streams, one Recipe draft.");
    unsigned changed=0,known=0;
    constexpr std::array<std::array<float,3>,2> colors{{{.25F,.5F,.75F},{.75F,.25F,.5F}}};
    constexpr std::array<std::array<float,3>,2> ramp{{{.36F,.4F,.57F},{.98F,.98F,1.F}}};
    for(std::size_t i=0;i<after.size();i+=4){
        if(std::equal(after.begin()+i,after.begin()+i+4,before.begin()+i))continue;
        ++changed;bool match=false;
        for(const auto& color:colors)for(const auto& band:ramp){
            bool within=true;for(unsigned c=0;c<3;++c)within&=std::abs(int(after[i+c])-std::lround(255.F*color[c]*band[c]))<=2;
            match|=within;
        }
        if(match)++known;
    }
    Need(changed>100&&known>=16,"Actual changed native target pixels including independent layout pigment.");
    for(std::size_t i=0;i<48;++i){
        const auto x=3*static_cast<std::size_t>(triangles[original_triangles.size()+i]);
        const auto y=3*static_cast<std::size_t>(ci[cidx.size()+i]);
        Need(std::equal(positions.begin()+x,positions.begin()+x+3,cp.begin()+y),"Actual target mesh collision matches mapped rendered corners.");
    }
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&accepted()&&edit->GeometryRevision()==rev+1&&
             edit->NextUndoIsStaticPropGroup()&&edit->IsDirty(),"Actual exhausted layout Undo refuses before history.");
    }
    DrainReleasedTextures();
    Need(take()==after,"Actual failed layout Undo retains accepted pixels.");
    Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&!edit->IsDirty()&&edit->Project().static_instances==before_rows&&
         edit->GeometryRevision()==rev+2&&edit->NextRedoIsStaticPropGroup()&&take()==before,"Actual one layout Undo restores exact target pixels.");
    Need(ui.Key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&accepted()&&edit->IsDirty()&&
         edit->GeometryRevision()==rev+3&&take()==after,"Actual one layout Redo restores mapped pixels and geometry.");
    Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&!edit->IsDirty()&&ReadNativeSourceFile(b.recipe)!=b.recipe_before&&
         ReadNativeSourceFile(b.project)==b.descriptor&&source_unchanged()&&BoundedRead(marker,64*1024)==marker_bytes,
         "Actual explicit target Save only; source and external marker unchanged.");
    const auto cold=NativeEditSession::Open(target_path,error);
    Need(cold&&cold->Project().static_instances==expected&&cold->Project().geometry.positions==positions&&
         std::ranges::equal(cold->Project().geometry.CollisionPositions(),cp),"Actual independent cold mapped target.");
    Need(ui.Hit(ImGui::FindWindowByName("Inspector"),"Apply Transform")&&ui.Draw()&&edit->IsDirty()&&
         edit->Project().static_instances[0].uniform_scale==.375F&&ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&
         !edit->IsDirty()&&accepted(),"Actual unrelated target Inspector draft survives layout/history/Save.");
    std::cout<<"Actual static layout SDL/Vulkan marker "<<digest<<" changed pixels="<<changed<<" known pigment="<<known
             <<"; explicit A to B, native refusal, exact UndoRedo and Save/cold.\n";
}
void TestPairedMoodUi(const char* project_path,const char* inventory_pin)
{
    const auto fixture=VerifyFixture(project_path,inventory_pin);
    const auto& [p,root,recipe,descriptor,recipe_before]=fixture;
    const auto digest=Hash(BoundedRead(root/"fidelity/paired.json",max_file));
    const auto ramp=Hash(BoundedRead(root/"fidelity/paired.ramp.json",max_file));
    const auto unsupported=Hash(BoundedRead(root/"fidelity/unsupported-raster.json",max_file));
    const auto missing=Hash(BoundedRead(root/"fidelity/missing-pair.json",max_file));
    std::string error;auto edit=NativeEditSession::Open(project_path,error);Need(bool(edit),error);
    const auto old_rows=edit->Project().static_instances;
    const auto old_positions=edit->Project().geometry.positions,old_collision=std::vector<float>(edit->Project().geometry.CollisionPositions().begin(),edit->Project().geometry.CollisionPositions().end());
    const auto old_indices=edit->Project().geometry.triangles,old_ci=std::vector<int>(edit->Project().geometry.CollisionTriangles().begin(),edit->Project().geometry.CollisionTriangles().end());
    const auto actor=edit->Project().character_runtime_sha256;
    const auto unchanged=[&](){return edit->SavedFidelity()&&edit->SavedFidelity()->id=="classic-cel"&&!edit->IsDirty()&&
        edit->Project().fidelity_profiles.size()==3&&ReadNativeSourceFile(p)==descriptor&&ReadNativeSourceFile(recipe)==recipe_before;};
    Backend backend;GuiContext context;Ui ui(*edit);
    Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&unchanged()&&ui.workspace.CanPlay(),"Actual composed ordinary initial viewport.");
    auto* hierarchy=ImGui::FindWindowByName("Scene Hierarchy");
    Need(ui.Field(hierarchy,"##FilterInstances","prop")&&ui.Hit(hierarchy,"prop",false,true)&&ui.Draw()&&
        ui.workspace.SelectedStaticId()=="prop","Actual SDL selected prop.");
    Need(ui.Field(ImGui::FindWindowByName("Inspector"),"Uniform scale","0.850")&&unchanged(),"Actual independent unapplied Inspector draft.");
    const auto camera=ui.workspace.ObservationCamera();const auto pose=ui.workspace.PresentedCharacterPose();
    const auto w=ui.workspace.OrdinaryViewportTarget().Width(),h=ui.workspace.OrdinaryViewportTarget().Height();
    Need(w&&h&&pose.has_value(),"Native primary pose and actual viewport dimensions.");
    const auto before=Read(ui.workspace.OrdinaryViewportTarget());
    const auto modal=[](){return ImGui::FindWindowByName("Reviewed Paired Mood Fidelity");};
    const auto layout=[&](const char* phase){
        const auto* window=modal();const auto* main=ImGui::GetMainViewport();
        if(!window||!window->Active){std::cerr<<"Paired modal inactive: "<<phase<<'\n';return false;}
        const auto& rect=window->InnerClipRect;
        std::cout<<"Actual paired modal "<<phase<<" pos="<<window->Pos.x<<','<<window->Pos.y
                 <<" size="<<window->Size.x<<','<<window->Size.y<<" clip="<<rect.Min.x<<','<<rect.Min.y
                 <<':'<<rect.Max.x<<','<<rect.Max.y<<" scroll="<<window->Scroll.y<<'/'<<window->ScrollMax.y<<'\n';
        return window->Pos.x>=main->WorkPos.x&&window->Pos.y>=main->WorkPos.y&&
            window->Pos.x+window->Size.x<=main->WorkPos.x+main->WorkSize.x&&
            window->Pos.y+window->Size.y<=main->WorkPos.y+main->WorkSize.y;
    };
    const auto scroll_outer=[&](bool bottom){
        if(!layout(bottom?"footer":"header"))return false;
        for(unsigned i=0;i<20;++i){
            auto* window=modal();
            if(bottom?window->Scroll.y>=window->ScrollMax.y:window->Scroll.y<=0.F)return true;
            // The title is a real root-modal hover, outside the inner
            // channel child. Ordinary SDL wheel navigation only.
            const auto title=window->TitleBarRect();
            const ImVec2 point{(title.Min.x+title.Max.x)*.5F,(title.Min.y+title.Max.y)*.5F};
            if(!ui.Mouse(SDL_EVENT_MOUSE_MOTION,point)||ImGui::GetCurrentContext()->HoveredWindow!=window)return false;
            SDL_Event event{};event.type=SDL_EVENT_MOUSE_WHEEL;event.wheel.windowID=1;event.wheel.y=bottom?-3.F:3.F;
            if(!QueueEditorInput(event,1)||!ui.Draw())return false;
        }
        return false;
    };
    const auto hit=[&](const char* label,bool disabled=false){
        const bool footer=std::string_view(label)!="Review exact paired Mood Fidelity";
        if(!scroll_outer(footer))return false;
        const bool ok=ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);
        if(!ok)(void)layout(label);
        return ok;
    };
    const auto field=[&](const char* label,const std::string& value){
        return scroll_outer(false)&&ui.Field(modal(),label,value.c_str());
    };
    const auto review=[&](const std::string& path,const std::string& sha){
        return field("Project-relative Fidelity preset",path)&&field("Reviewed preset SHA-256",sha)&&hit("Review exact paired Mood Fidelity");
    };
    Need(ui.Menu("File","Install Reviewed Paired Mood Fidelity...")&&ui.Draw()&&modal()&&modal()->Active,
         "Actual File operator modal opened.");
    Need(review("fidelity/paired.json",std::string(64,'0'))&&unchanged()&&ui.logged.find("digest or size mismatch")!=std::string::npos,
         "Actual wrong explicit digest refused.");
    Need(review("fidelity/missing-pair.json",missing)&&unchanged()&&ui.logged.find("Exactly four complete paired")!=std::string::npos,
         "Actual missing pair refused.");
    Need(review("fidelity/unsupported-raster.json",unsupported)&&unchanged()&&
         ui.logged.find("no automatic downgrade")!=std::string::npos&&layout("unsupported reviewed"),
         "Actual decoded unsupported raster review warned without descriptor change.");
    Need(hit("Confirm exact paired channels and make this the Project default")&&unchanged(),
         "Actual unsupported raster candidate consent control visible and clicked.");
    Need(hit("Install and Save Paired Mood Fidelity",true)&&unchanged()&&ui.workspace.PairedMoodFrames().empty(),
         "Actual unsupported supersampling cannot be silently installed even after consent.");
    Need(review("fidelity/paired.json",digest)&&unchanged()&&ui.logged.find(digest)!=std::string::npos&&
         ui.logged.find(ramp)!=std::string::npos&&ui.logged.find("New Fidelity ID: paired-fixture")!=std::string::npos&&
         ui.logged.find("rounded to three decimals")!=std::string::npos,
         "Actual explicit native decoded paired token and both digests shown.");
    ImGuiWindow* channels=nullptr;
    for(auto* window:ImGui::GetCurrentContext()->Windows)
        if(window->Active&&std::string_view(window->Name).find("Exact reviewed paired channels")!=std::string_view::npos){
            channels=window;break;
        }
    Need(channels&&channels->ScrollMax.y>0,"Actual scrollable paired channel review.");
    std::string observed=ui.logged;
    // Scroll the actual visible child using SDL, not direct scroll state.
    const auto center=ImVec2{(channels->InnerClipRect.Min.x+channels->InnerClipRect.Max.x)*.5F,
        (channels->InnerClipRect.Min.y+channels->InnerClipRect.Max.y)*.5F};
    for(unsigned i=0;i<20&&channels->Scroll.y<channels->ScrollMax.y;++i){
        Need(ui.Mouse(SDL_EVENT_MOUSE_MOTION,center),"Actual paired channel child hover.");
        SDL_Event scroll{};scroll.type=SDL_EVENT_MOUSE_WHEEL;scroll.wheel.windowID=1;scroll.wheel.y=-3.F;
        Need(QueueEditorInput(scroll,1)&&ui.Draw(true),"Actual SDL reviewed channels scroll.");
        observed+=ui.logged;
    }
    Need(channels->Scroll.y>0&&observed.find("sunny-afternoon")!=std::string::npos&&observed.find("sunset-backlight")!=std::string::npos&&
         observed.find("oppressive-overcast")!=std::string::npos&&observed.find("extreme-dramatic")!=std::string::npos&&
         observed.find("Actor key: 0.420, 0.680, -0.620")!=std::string::npos&&
         observed.find("World key: -0.450, 0.830, -0.330")!=std::string::npos&&
         observed.find("World sky tint: 2.000, 0.550, 0.270")!=std::string::npos&&
         observed.find("Actor shadow tint: 0.670, 0.550, 1.190")!=std::string::npos,
         "Actual four reviewed channel rows and independently known actor/world values accessible.");
    Need(hit("Install and Save Paired Mood Fidelity",true)&&unchanged()&&!ui.workspace.CanPlay(),
        "Actual explicit acknowledgment gate.");
    Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&unchanged()&&
         ui.workspace.SelectedStaticId()=="prop","Actual modal blocks ordinary Save/Undo.");
    Need(hit("Confirm exact paired channels and make this the Project default"),"Actual explicit new default consent.");
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(hit("Install and Save Paired Mood Fidelity")&&unchanged()&&ui.workspace.PairedMoodFrames().empty(),
            "Actual native capacity refusal before paired descriptor CAS.");
    }
    DrainReleasedTextures();
    Need(Read(ui.workspace.OrdinaryViewportTarget())==before&&unchanged()&&ui.workspace.PresentedCharacterPose()==pose,
         "Actual old native owner/target/pose/descriptor retained after GPU refusal.");
    Need(hit("Install and Save Paired Mood Fidelity")&&ui.logged.find("Actual Base + four paired mood readbacks accepted")!=std::string::npos,
         "Actual same reviewed source candidate accepted after real resource recovery.");
    const auto receipt=ui.workspace.PairedMoodFrames();
    Need(receipt.size()==5&&receipt[0].id=="base"&&receipt[0].changed_pixels==0,"Five actual accepted pre-CAS native readback witnesses.");
    const auto bytes_sha=[](const Bytes& bytes){return Hash({reinterpret_cast<const char*>(bytes.data()),bytes.size()});};
    const auto accepted_base=Read(ui.workspace.OrdinaryViewportTarget());
    Need(bytes_sha(accepted_base)==receipt[0].rgba_sha256&&accepted_base!=before,
         "Exact retained candidate Base native pixels, different from old profile.");
    const auto committed=[&](){return edit->Project().fidelity_profiles.size()==4&&edit->SavedFidelity()&&
        edit->SavedFidelity()->id=="paired-fixture"&&edit->Project().SelectedFidelity()==edit->SavedFidelity()&&
        edit->Project().geometry.positions==old_positions&&edit->Project().geometry.triangles==old_indices&&
        std::ranges::equal(edit->Project().geometry.CollisionPositions(),old_collision)&&
        std::ranges::equal(edit->Project().geometry.CollisionTriangles(),old_ci)&&
        edit->Project().static_instances==old_rows&&edit->Project().character_runtime_sha256==actor&&
        ui.workspace.ObservationCamera().eye==camera.eye&&ui.workspace.ObservationCamera().target==camera.target&&
        ui.workspace.PresentedCharacterPose()==pose&&ui.workspace.SelectedStaticId()=="prop"&&
        ReadNativeSourceFile(recipe)==recipe_before&&!edit->IsDirty()&&!ui.workspace.PlayRequested();};
    Need(committed()&&ReadNativeSourceFile(p)!=descriptor&&hit("Close"),"Actual append/default only and retained saved scene.");
    Need(ui.Menu("View","Presentation")&&ui.Draw()&&ui.Draw(),"Actual ordinary Presentation dock.");
    const auto current=[&](){
        Need(ui.Draw()&&ui.Draw()&&committed()&&ui.workspace.OrdinaryViewportTarget().Width()==w&&
            ui.workspace.OrdinaryViewportTarget().Height()==h,"Actual unchanged camera, geometry, dimensions and source.");
        return Read(ui.workspace.OrdinaryViewportTarget());
    };
    Need(current()==accepted_base,"Actual normal viewport retains exact accepted Base.");
    const auto select_mood=[&](const char* label,const char* id){
        auto* panel_window=ImGui::FindWindowByName("Presentation");
        if(!panel_window||!panel_window->Active)return false;
        if(!ui.Hit(panel_window,"Emotion preview")&&!ui.Hit(panel_window,"##Emotion preview"))return false;
        auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
        return !popups.empty()&&ui.Hit(popups.back().Window,label)&&ui.Draw()&&edit->PresentationMoodPreview()==id;
    };
    const std::array<const char*,4> ids{"sunny-afternoon","sunset-backlight","oppressive-overcast","extreme-dramatic"};
    const std::array<const char*,4> labels{"Sunny Afternoon","Sunset Backlight","Oppressive Overcast","Extreme Dramatic"};
    for(std::size_t n=0;n<ids.size();++n){
        Need(select_mood(labels[n],ids[n]),"Actual ordinary existing Emotion preview choice.");
        const auto mood=current();
        Need(receipt[n+1].id==ids[n]&&receipt[n+1].rgba_sha256==bytes_sha(mood)&&receipt[n+1].changed_pixels>100,
             "Actual ordinary mood matches exact pre-CAS native readback.");
        // Fixture explicitly gives both actors disjoint magenta pigment. The
        // existing ring world uses green/teal floor. Only count homogeneous
        // interior pixels of these disjoint base masks and same-class mood
        // colors; edge, clear-background, or arbitrary pixel differences
        // cannot serve as independent actor/world visibility evidence.
        const auto same=[&](const Bytes& v,std::size_t a,std::size_t b){
            return std::equal(v.begin()+a,v.begin()+a+4,v.begin()+b);
        };
        const auto core=[&](const Bytes& v,std::size_t i){
            return same(v,i,i-4)&&same(v,i,i+4)&&same(v,i,i-4*w)&&same(v,i,i+4*w);
        };
        const auto magenta=[](const Bytes& v,std::size_t i){return v[i]>20&&v[i+2]>20&&v[i+1]<=3&&v[i+3]==255;};
        const auto world=[](const Bytes& v,std::size_t i){return v[i+1]>40&&int(v[i+1])>=int(v[i])+20&&v[i+2]>20&&v[i+1]>=v[i+2]&&v[i+3]==255;};
        std::size_t actor_changed=0,world_changed=0;
        for(unsigned y=1;y+1<h;++y)for(unsigned x=1;x+1<w;++x){
            const std::size_t i=4*(std::size_t(y)*w+x);
            if(std::equal(mood.begin()+i,mood.begin()+i+4,accepted_base.begin()+i))continue;
            if(!core(accepted_base,i)||!core(mood,i))continue;
            if(magenta(accepted_base,i)&&magenta(mood,i))++actor_changed;
            if(world(accepted_base,i)&&world(mood,i))++world_changed;
        }
        std::cout<<"Actual paired mood "<<ids[n]<<" actor-core="<<actor_changed<<" world-core="<<world_changed<<" changed="<<receipt[n+1].changed_pixels<<'\n';
        Need(actor_changed>=16&&world_changed>=16,"Actual distinct known actor and world homogeneous pixel changes.");
    }
    Need(select_mood("Base","")&&current()==accepted_base,"Actual ordinary existing Base return exact.");
    const auto cold=NativeEditSession::Open(project_path,error);
    Need(cold&&cold->SavedFidelity()&&cold->SavedFidelity()->id=="paired-fixture"&&cold->SavedFidelity()->actor_moods.size()==4&&
         cold->SavedFidelity()->scene_moods.size()==4&&cold->PresentationMoodPreview().empty()&&
         cold->Project().static_instances==old_rows&&cold->Project().geometry.positions==old_positions,
         "Actual independent cold paired descriptor/default, old bindings exact.");
    // The ordinary mood selector was explicitly opened in Presentation.
    // Both side panels occupy the same dock tab bar: return through the
    // real View menu BEFORE locating an Inspector widget. A hidden tab
    // submits no visible Apply button, even if its window remains Active.
    auto* inspector=ImGui::FindWindowByName("Inspector");
    const auto* presentation=ImGui::FindWindowByName("Presentation");
    Need(inspector&&presentation&&inspector->DockNode&&inspector->DockNode==presentation->DockNode&&
         presentation->DockNode->SelectedTabId==presentation->TabId,
         "Actual Presentation is the visible shared side-dock tab after mood gestures.");
    std::cout<<"Actual paired mood side dock before Inspector, selected="<<presentation->DockNode->SelectedTabId
             <<" Inspector="<<inspector->TabId<<" Presentation="<<presentation->TabId<<'\n';
    const auto installed_descriptor=ReadNativeSourceFile(p);
    Need(ui.Menu("View","Inspector")&&ui.Draw()&&ui.Draw(true)&&committed(),
         "Actual View Inspector menu returns to the retained ordinary selection.");
    inspector=ImGui::FindWindowByName("Inspector");
    Need(inspector&&inspector->Active&&!inspector->SkipItems&&inspector->DockNode&&
         inspector->DockNode->SelectedTabId==inspector->TabId,
         "Actual Inspector tab selected and submitting visible controls.");
    std::cout<<"Actual paired mood side dock after Inspector, selected="<<inspector->DockNode->SelectedTabId
             <<" Inspector="<<inspector->TabId<<" scroll="<<inspector->Scroll.y<<'/'<<inspector->ScrollMax.y<<'\n';
    Need(ui.Hit(inspector,"Apply Transform")&&ui.Draw(),
         "Actual retained Inspector Apply Transform is visible and enabled.");
    Need(edit->IsDirty()&&edit->Project().static_instances[0].uniform_scale==.85F&&
         ReadNativeSourceFile(p)==installed_descriptor&&ReadNativeSourceFile(recipe)==recipe_before,
         "Actual retained unapplied Inspector scale draft changes only the ordinary in-memory Recipe.");
    Need(ui.Key(SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL)&&committed()&&
         ReadNativeSourceFile(p)==installed_descriptor&&ReadNativeSourceFile(recipe)==recipe_before,
         "Actual unrelated Inspector draft retained through install and one ordinary Undo restores exact saved scene.");
    std::cout<<"Actual reviewed paired Mood Fidelity SDL/Vulkan,4 actor/scene pairs, exact Base and candidate pixels, source retained.\n";
}

void TestCelRampUi(const char* project_path,const char* inventory_pin)
{
    const auto fixture=VerifyFixture(project_path,inventory_pin);
    const auto& [p,root,recipe,descriptor,recipe_before]=fixture;
    std::string error;auto edit=NativeEditSession::Open(project_path,error);Need(bool(edit),error);
    const auto unchanged=[&](){return edit->SavedFidelity()&&edit->SavedFidelity()->id=="classic-cel"&&!edit->IsDirty()&&
        edit->Project().fidelity_profiles.size()==3&&ReadNativeSourceFile(p)==descriptor&&ReadNativeSourceFile(recipe)==recipe_before;};
    Backend backend;GuiContext context;Ui ui(*edit);
    Need(ui.Draw()&&ui.Draw()&&ui.Draw()&&unchanged()&&ui.workspace.CanPlay(),"Actual ordinary Base before Cel Ramp.");
    const auto camera=ui.workspace.ObservationCamera();const auto pose=ui.workspace.PresentedCharacterPose();
    const auto actual_camera=ui.workspace.CelRampPresentedCamera();
    const auto same_camera=[](const CameraPlacement& a,const CameraPlacement& b){
        return a.eye==b.eye&&a.target==b.target&&a.follow==b.follow&&a.stereo.has_value()==b.stereo.has_value()&&
            (!a.stereo||(a.stereo->horizontal_shift_tangent==b.stereo->horizontal_shift_tangent&&
                a.stereo->vertical_fov_degrees==b.stereo->vertical_fov_degrees&&a.stereo->observer_eye==b.stereo->observer_eye));
    };
    Need(actual_camera&&same_camera(*actual_camera,camera),"Actual initial full renderer camera.");
    const auto camera_retained=[&](){const auto c=ui.workspace.CelRampPresentedCamera();return c&&same_camera(*c,*actual_camera)&&same_camera(ui.workspace.ObservationCamera(),camera);};
    const auto w=ui.workspace.OrdinaryViewportTarget().Width(),h=ui.workspace.OrdinaryViewportTarget().Height();
    Need(w&&h&&pose,"Actual ordinary camera and pose.");
    const auto before=Read(ui.workspace.OrdinaryViewportTarget());
    const auto modal=[](){return ImGui::FindWindowByName("Native Cel Ramp Authoring");};
    const auto open=[&](){return ui.Menu("File","Author Cel Ramp...")&&ui.Draw(true)&&modal()&&modal()->Active;};
    const auto hit=[&](const char* label,bool disabled=false){return ui.Hit(modal(),label,false,false,disabled)&&ui.Draw(true);};
    const auto child=[](){
        for(auto* win:ImGui::GetCurrentContext()->Windows)
            if(win->Active&&std::string_view(win->Name).find("Cel band controls")!=std::string_view::npos)return win;
        return static_cast<ImGuiWindow*>(nullptr);
    };
    const auto child_field=[&](const char* label,const char* text){
        auto* win=child();if(!win)return false;
        // Scroll the real child, not a hidden item or programmatic state.
        auto point=ImVec2{(win->InnerClipRect.Min.x+win->InnerClipRect.Max.x)*.5F,(win->InnerClipRect.Min.y+win->InnerClipRect.Max.y)*.5F};
        if(!ui.Mouse(SDL_EVENT_MOUSE_MOTION,point))return false;
        SDL_Event scroll{};scroll.type=SDL_EVENT_MOUSE_WHEEL;scroll.wheel.windowID=1;scroll.wheel.y=std::string_view(label).starts_with("Band 2")?-5.F:5.F;
        if(!QueueEditorInput(scroll,1)||!ui.Draw())return false;
        return ui.Field(win,label,text)&&ui.Draw(true);
    };
    const auto edit_colors=[&](){return child_field("Band 1 R","0.20")&&child_field("Band 2 R","0.20");};
    Need(open()&&ui.logged.find("primary / AuthoredFace")!=std::string::npos&&!ui.workspace.CanPlay()&&unchanged(),"Actual used region and exclusive modal.");
    Need(child_field("Band 1 R","-1")&&hit("Preview Ramp")&&!ui.workspace.CelRampPreviewCurrent()&&unchanged()&&
        ui.logged.find("finite linear RGB")!=std::string::npos,"Actual invalid edited value refused.");
    Need(hit("Reset draft")&&edit_colors()&&hit("Preview Ramp")&&ui.workspace.CelRampPreviewCurrent()&&unchanged(),"Actual visible candidate preview from SDL band fields.");
    auto* target=ui.workspace.CelRampPreviewTarget();Need(target&&target->Width()==w&&target->Height()==h,"Actual separate completed preview target.");
    const auto first=Read(*target);
    Need(Read(ui.workspace.OrdinaryViewportTarget())==before&&ui.workspace.PresentedCharacterPose()==pose&&camera_retained(),"Actual ordinary retained unchanged during preview.");
    // Independently known role pigments: primary magenta, peer cyan
    // (blue > green), world green-teal (green > blue). Homogeneous
    // interior counts are independent of UI's total RGB change gate.
    const auto same=[&](const Bytes& v,std::size_t a,std::size_t b){return std::equal(v.begin()+a,v.begin()+a+4,v.begin()+b);};
    const auto core=[&](const Bytes& v,std::size_t i){return same(v,i,i-4)&&same(v,i,i+4)&&same(v,i,i-4*w)&&same(v,i,i+4*w);};
    const auto primary=[](const Bytes& v,std::size_t i){return v[i]>20&&v[i+1]<=3&&v[i+2]>20&&v[i+3]==255;};
    const auto peer=[](const Bytes& v,std::size_t i){return v[i]<=3&&v[i+1]>20&&v[i+2]>v[i+1]+10&&v[i+3]==255;};
    const auto world=[](const Bytes& v,std::size_t i){return v[i+1]>40&&v[i+1]>=int(v[i])+20&&v[i+2]>20&&v[i+1]>=v[i+2]&&v[i+3]==255;};
    std::size_t positive=0,peer_core=0,world_core=0,unrelated=0,alpha=0;
    Need(first.size()==before.size(),"Actual same raster size.");
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const auto i=4*(std::size_t(y)*w+x);alpha+=before[i+3]!=first[i+3];
        const bool diff=!std::equal(before.begin()+i,before.begin()+i+4,first.begin()+i);
        unrelated+=diff&&!primary(before,i);
        if(x==0||y==0||x+1==w||y+1==h||!core(before,i))continue;
        if(peer(before,i))++peer_core;
        if(world(before,i))++world_core;
        if(primary(before,i)&&diff&&core(first,i))++positive;
    }
    std::cout<<"Actual Cel Ramp target core "<<positive<<" peer core "<<peer_core<<" world core "<<world_core<<" unrelated "<<unrelated<<" alpha "<<alpha<<'\n';
    Need(positive>=16&&peer_core>=16&&world_core>=16&&unrelated==0&&alpha==0,"Exact selected actor only, peer/world and alpha unchanged.");
    Need(hit("Cancel")&&ui.Draw()&&ui.Draw()&&unchanged()&&!ui.workspace.CelRampPreviewTarget()&&
        Read(ui.workspace.OrdinaryViewportTarget())==before&&camera_retained(),"Actual Cancel retained exact Base pixels.");
    Need(open()&&edit_colors()&&hit("Preview Ramp")&&ui.workspace.CelRampPreviewCurrent()&&
        Read(*ui.workspace.CelRampPreviewTarget())==first,"Actual reopened same edit reproduces pixels.");
    Need(ui.Field(modal(),"New local preset ID","occupied")&&ui.Field(modal(),"New local preset label","Local test palette")&&
        hit("Save New Cel Ramp")&&unchanged()&&ui.workspace.CelRampPreviewCurrent()&&
        Read(*ui.workspace.CelRampPreviewTarget())==first,"Actual occupied revision refusal retains preview.");
    Need(ui.Field(modal(),"New local preset ID","local-test"),"Actual new local ID.");
    {
        OccupiedTextures resources;resources.Exhaust();
        Need(hit("Save New Cel Ramp")&&unchanged()&&ui.workspace.CelRampPreviewTarget()&&
            !fs::exists(root/"fidelity/cel-local-test")&&camera_retained()&&
            (ui.logged.find("GPU resource acquisition refused")!=std::string::npos||
             ui.logged.find("actual native viewport submission refused")!=std::string::npos||
             ui.logged.find("Actual candidate native viewport submission refused")!=std::string::npos||
             ui.logged.find("Actual candidate native readback allocation refused")!=std::string::npos),
             "Actual GPU capacity-specific refusal retains prior and preview, no staged revision.");
    }
    DrainReleasedTextures();
    Need(Read(ui.workspace.OrdinaryViewportTarget())==before&&Read(*ui.workspace.CelRampPreviewTarget())==first&&
        ui.workspace.CelRampPreviewCurrent()&&ui.workspace.PresentedCharacterPose()==pose&&camera_retained(),"Actual old and candidate targets exact after failure.");
    Need(ui.Key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&unchanged()&&hit("Save New Cel Ramp")&&
        ui.logged.find("New local preset saved")!=std::string::npos,"Actual explicit save after resource recovery.");
    Need(edit->SavedFidelity()&&edit->SavedFidelity()->id=="local-test"&&edit->Project().fidelity_profiles.size()==4&&
        ui.workspace.PresentedCharacterPose()==pose&&ui.workspace.ObservationCamera().eye==camera.eye&&
        ui.workspace.ObservationCamera().target==camera.target&&camera_retained()&&ReadNativeSourceFile(recipe)==recipe_before&&
        Read(ui.workspace.OrdinaryViewportTarget())==first,"Actual saved front reproduces visible candidate exactly.");
    Need(hit("Close")&&ui.Draw()&&ui.Draw()&&ui.workspace.CanPlay()&&Read(ui.workspace.OrdinaryViewportTarget())==first,
        "Actual ordinary renderer retains new default.");
    const auto cold=NativeEditSession::Open(project_path,error);
    Need(cold&&cold->SavedFidelity()&&cold->SavedFidelity()->id=="local-test"&&
        cold->SavedFidelity()->ramp.ForMaterial("Skin","Face").colors[0][0]==.2F&&
        cold->SavedFidelity()->ramp.ForMaterial("Skin","Face").colors[1][0]==.2F,"Actual independently cold decoded new Ramp.");
    Need(ui.Menu("File","Reload from Disk")&&ui.Draw()&&ui.Draw()&&
        ui.workspace.OrdinaryViewportTarget().Width()==w&&ui.workspace.OrdinaryViewportTarget().Height()==h&&
        Read(ui.workspace.OrdinaryViewportTarget())==first&&camera_retained(),"Actual cold-reloaded ordinary pixels and full camera exact.");
    std::cout<<"Actual Native Cel Ramp authoring SDL/Vulkan, visible target, Cancel, resource refusal, save and cold exact\n";
}

}
int main(int argc,char** argv)
{
    if(argc!=3&&!(argc==4&&(std::string_view(argv[3])=="--group-ui"||std::string_view(argv[3])=="--paired-mood-ui"||std::string_view(argv[3])=="--cel-ramp-ui"))&&
       !(argc==6&&std::string_view(argv[5])=="--layout-ui"))return 1;
    try{if(argc==6)TestLayoutUi(argv[1],argv[2],argv[3],argv[4]);else if(argc==4&&std::string_view(argv[3])=="--paired-mood-ui")TestPairedMoodUi(argv[1],argv[2]);else if(argc==4&&std::string_view(argv[3])=="--cel-ramp-ui")TestCelRampUi(argv[1],argv[2]);else if(argc==4)TestGroupUi(argv[1],argv[2]);else TestUi(argv[1],argv[2]);return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
