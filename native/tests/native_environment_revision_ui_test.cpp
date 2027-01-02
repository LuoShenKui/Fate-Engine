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
}
int main(int argc,char** argv)
{
    if(argc!=3&&!(argc==4&&std::string_view(argv[3])=="--group-ui"))return 1;
    try{if(argc==4)TestGroupUi(argv[1],argv[2]);else TestUi(argv[1],argv[2]);return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
