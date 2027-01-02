#include "editor_workspace.h"
#include "editor_static_character_inspection.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "native_project_files.h"
#include "native_npr_pass_schedule.h"

#include <SDL3/SDL.h>
#include <imgui_internal.h>
#include <bx/math.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
using Pixels=std::vector<std::uint8_t>;
constexpr auto panel_view=fate::npr::comparison_ui,copy_view=fate::npr::probe_copy;
constexpr auto pass_order=fate::npr::BuildNativePassOrder(256,false);
static_assert(fate::npr::Before(pass_order,fate::npr::viewport_color,fate::npr::viewport_resolve)&&
              fate::npr::Before(pass_order,fate::npr::viewport_resolve,panel_view)&&
              fate::npr::Before(pass_order,panel_view,copy_view));
struct ReadSource{bgfx::TextureHandle texture;unsigned w,h;};
std::vector<Pixels> ReadTogether(std::span<const ReadSource> sources)
{
    Need(!sources.empty()&&sources.size()<=3,"Actual bounded readback inventory.");
    const auto order=fate::npr::BuildNativePassOrder(bgfx::getCaps()->limits.maxViews,false);
    Need(fate::npr::Before(order,fate::npr::viewport_color,fate::npr::viewport_resolve)&&
         fate::npr::Before(order,fate::npr::viewport_resolve,panel_view)&&
         fate::npr::Before(order,panel_view,copy_view),"Actual backend distinct producer/resolve/UI/copy order.");
    std::vector<Pixels> bytes;bytes.reserve(sources.size());
    struct Targets {
        std::array<bgfx::TextureHandle,3> handles{bgfx::TextureHandle BGFX_INVALID_HANDLE,
            bgfx::TextureHandle BGFX_INVALID_HANDLE,bgfx::TextureHandle BGFX_INVALID_HANDLE};
        ~Targets(){for(auto handle:handles)if(bgfx::isValid(handle))bgfx::destroy(handle);}
    } targets;
    // Allocate every CPU array and staging texture before any queued copies
    // or reads. Each valid read returns submitFrame+2 modulo uint32.
    for(std::size_t i=0;i<sources.size();++i){
        const auto& s=sources[i];
        Need(bgfx::isValid(s.texture)&&s.w&&s.h&&s.w<=2560&&s.h<=1600,"Actual bounded readback source.");
        for(std::size_t j=0;j<i;++j)Need(s.texture.idx!=sources[j].texture.idx,"Actual distinct readback sources.");
        bytes.emplace_back(std::size_t(s.w)*s.h*4);
        targets.handles[i]=bgfx::createTexture2D(static_cast<std::uint16_t>(s.w),static_cast<std::uint16_t>(s.h),
            false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
        Need(bgfx::isValid(targets.handles[i]),"Actual readback allocation.");
        for(const auto& source:sources)Need(targets.handles[i].idx!=source.texture.idx,"Readback staging cannot alias renderer or GUI source.");
        for(std::size_t j=0;j<i;++j)Need(targets.handles[i].idx!=targets.handles[j].idx,"Distinct readback staging handles.");
    }
    bgfx::setViewOrder(0,order.count,order.ids.data());bgfx::setViewMode(copy_view,bgfx::ViewMode::Sequential);
    for(std::size_t i=0;i<sources.size();++i)bgfx::blit(copy_view,{.handle=targets.handles[i]},{.handle=sources[i].texture});
    auto frame=bgfx::frame();std::array<std::uint32_t,3> ready{};
    for(std::size_t i=0;i<sources.size();++i)ready[i]=bgfx::read({.handle=targets.handles[i]},bytes[i].data());
    // Drain every queued CPU destination before release, including legitimate
    // UINT32_MAX wrap. The expected frame bound is diagnostic only after drain.
    unsigned count=0;
    while(!std::all_of(ready.begin(),ready.begin()+sources.size(),[&](auto r){return fate::npr::TrioReadbackFrameReached(frame,r);})){
        frame=bgfx::frame();if(count<33)++count;
    }
    bgfx::resetView(copy_view);
    Need(count<=32,"Actual readback exceeded expected frame advance after complete safe drain.");
    return bytes;
}
Pixels Read(bgfx::TextureHandle source,unsigned w,unsigned h)
{
    const std::array requests{ReadSource{source,w,h}};
    auto images=ReadTogether(requests);return std::move(images.front());
}
bool Test(const char* ordinary,const char* source,const char* sha,std::string_view mode,std::span<char*> expected,std::span<char*> comparison)
{
    const bool sculpt=mode=="sculpt-real"||mode=="sculpt-real-visible";
    const bool manifest=sculpt||mode.starts_with("manifest")||mode=="compare"||mode=="compare-real"||mode.starts_with("companion-real");
    const bool enabled=mode!="off";
    std::string error;auto edit=NativeEditSession::Open(ordinary,error);Need(bool(edit),error);
    Need(edit->HasSource()&&!edit->IsDirty()&&!edit->Project().character&&edit->Project().additional_actors.empty(),
         "Actual saved character-free ordinary fixture.");
    // Establish real nonempty ordinary history before constructing the
    // editor. All static inspection interactions below are real SDL input.
    Need(edit->SetSceneWind(std::array<float,3>{1,0,0})&&edit->Undo(&error)&&!edit->IsDirty(),"Real ordinary redo history.");
    const auto project=edit->ProjectFile(),recipe_path=project.parent_path()/"navigation.recipe.json";
    const auto original=ReadNativeSourceFile(project),recipe=ReadNativeSourceFile(recipe_path);
    const auto source_bytes=manifest?ReadNativeSourceFile(std::filesystem::u8path(source)):
        fate::static_character_inspection::Read(std::filesystem::u8path(source));
    const auto selected=edit->SelectedStep();const auto revision=edit->GeometryRevision();
    const auto scene_sha=edit->Project().scene_runtime_sha256,recipe_sha=edit->Project().recipe_sha256;
    ImGui::CreateContext();struct Cleanup{~Cleanup(){ImGui::DestroyContext();}} cleanup;
    auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1440,900};
    EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
    Need(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1440,900),"Actual Vulkan editor init.");
    std::string logged;unsigned scene_images=0;ImTextureID scene_id{};ImVec2 image_lo{},image_hi{};
    const auto draw=[&](bool log=false){
        ImGui::NewFrame();if(log)ImGui::LogToBuffer(0);workspace.Draw();
        if(log){logged=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}
        ImGui::Render();scene_images=0;scene_id=0;image_lo={INFINITY,INFINITY};image_hi={-INFINITY,-INFINITY};
        for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& cmd:list->CmdBuffer)
            if(cmd.ElemCount&&(cmd.GetTexID()&(ImTextureID{1}<<16))){
                ++scene_images;scene_id=cmd.GetTexID();
                for(unsigned k=0;k<cmd.ElemCount;++k){
                    const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                    image_lo.x=std::min(image_lo.x,v.pos.x);image_lo.y=std::min(image_lo.y,v.pos.y);
                    image_hi.x=std::max(image_hi.x,v.pos.x);image_hi.y=std::max(image_hi.y,v.pos.y);
                }
                if(workspace.StaticInspectionPresented()){
                    const auto flip=bgfx::getCaps()->originBottomLeft;
                    for(unsigned k=0;k<cmd.ElemCount;++k){
                        const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                        Need(std::abs(v.uv.x-(v.pos.x==image_lo.x?0.F:1.F))<1e-5F&&
                             std::abs(v.uv.y-(v.pos.y==image_lo.y?(flip?1.F:0.F):(flip?0.F:1.F)))<1e-5F,
                             "Actual static GUI texture orientation.");
                    }
                }
            }
        if(const auto& frame=workspace.StaticInspectionPresented()){
            Need(scene_images==1&&scene_id==EditorImguiRenderer::TextureId(frame->color,true),
                 "Exactly one actual static logical texture displayed, no ordinary producer.");
            Need(!workspace.CanPlay()&&!workspace.PlayRequested(),"Static inspection cannot launch Play.");
            const auto order=fate::npr::BuildNativePassOrder(bgfx::getCaps()->limits.maxViews,false);
            Need(fate::npr::Before(order,fate::npr::viewport_color,fate::npr::viewport_resolve)&&
                 fate::npr::Before(order,fate::npr::viewport_resolve,panel_view),"Actual static native producer/resolve/UI order.");
            bgfx::setViewOrder(0,order.count,order.ids.data());
        }
        bgfx::setViewFrameBuffer(panel_view,composite.Framebuffer());
        const bool ok=gui.Submit(*ImGui::GetDrawData(),panel_view,1440,900);bgfx::frame();return ok;
    };
    const auto mouse=[&](SDL_EventType t,ImVec2 p){
        SDL_Event e{};e.type=t;
        if(t==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
        else{e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=p.x;e.button.y=p.y;}
        return QueueEditorInput(e,1)&&draw();
    };
    const auto hit=[&](ImGuiWindow* w,const char* label,bool menu_bar=false,bool disabled=false){
        if(!w||!w->Active){std::cerr<<"Inactive target "<<label<<'\n';return false;}
        const auto old=io.MousePos;
        const auto id=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,w->ID)):w->GetID(label);
        ImGui::DebugLocateItem(id);
        if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Unresolved widget "<<label<<'\n';return false;}
        float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
        const auto lo=w->Pos,hi=ImVec2{lo.x+w->Size.x,lo.y+w->Size.y};
        for(const auto* list:ImGui::GetDrawData()->CmdLists)if(list==ImGui::GetForegroundDrawList(w))
            for(const auto& v:list->VtxBuffer)if((v.col&0xffffffU)==0xff00U&&
                v.pos.x>=lo.x-8&&v.pos.x<=hi.x+8&&v.pos.y>=lo.y-8&&v.pos.y<=hi.y+8&&
                (std::abs(v.pos.x-old.x)>=4||std::abs(v.pos.y-old.y)>=4)){
                x0=std::min(x0,v.pos.x);y0=std::min(y0,v.pos.y);x1=std::max(x1,v.pos.x);y1=std::max(y1,v.pos.y);
            }
        if(!menu_bar){const auto clip=w->InnerClipRect;x0=std::max(x0+3,clip.Min.x+1);x1=std::min(x1-3,clip.Max.x-1);
            y0=std::max(y0+3,clip.Min.y+1);y1=std::min(y1-3,clip.Max.y-1);}
        if(!(x1>x0&&y1>y0)){std::cerr<<"No visible locator "<<label<<'\n';return false;}
        for(float x:{.2F,.5F,.8F}){
            const ImVec2 p{x0+x*(x1-x0),(y0+y1)*.5F};
            if(!mouse(SDL_EVENT_MOUSE_MOTION,p))return false;
            auto& g=*ImGui::GetCurrentContext();
            if(g.HoveredWindow!=w||g.HoveredId!=id||g.HoveredIdIsDisabled!=disabled)continue;
            if(!mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)||!mouse(SDL_EVENT_MOUSE_BUTTON_UP,p))return false;
            return true;
        }
        std::cerr<<"Actual hover/ID/disabled mismatch "<<label<<'\n';return false;
    };
    const auto key=[&](SDL_Scancode scan,SDL_Keycode code,SDL_Keymod mod){
        SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.scancode=scan;e.key.key=code;e.key.mod=mod;
        if(!QueueEditorInput(e,1)||!draw())return false;
        e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;return QueueEditorInput(e,1)&&draw();
    };
    const auto modal=[](){return ImGui::FindWindowByName("Local Static Character Inspection");};
    const auto top=[](){return ImGui::FindWindowByName("Fate Creator - Local Static Character");};
    const auto enter_field=[&](ImGuiWindow* window,const char* label,const char* value){
        if(!hit(window,label)||!key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_CTRL))return false;
        SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
        return QueueEditorInput(e,1)&&draw()&&key(SDL_SCANCODE_RETURN,SDLK_RETURN,SDL_KMOD_NONE)&&draw();
    };
    const auto field=[&](const char* label,const char* value){return enter_field(modal(),label,value);};
    const auto menu=[&](){
        return hit(ImGui::FindWindowByName("##MainMenuBar"),"View",true)&&draw(true);
    };
    const auto open=[&](){
        if(!menu())return false;
        auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
        return !stack.empty()&&hit(stack.back().Window,"Inspect Local Static Character...")&&draw()&&modal()&&modal()->Active;
    };
    const auto unchanged=[&](){
        return ReadNativeSourceFile(project)==original&&ReadNativeSourceFile(recipe_path)==recipe&&
            edit->ProjectFile()==project&&edit->GeometryRevision()==revision&&edit->SelectedStep()==selected&&
            edit->Project().scene_runtime_sha256==scene_sha&&edit->Project().recipe_sha256==recipe_sha&&!edit->IsDirty()&&!workspace.PlayRequested();
    };
    Need(draw()&&draw()&&draw()&&unchanged()&&scene_images==1,"Actual initial ordinary viewport.");
    const auto camera=workspace.ObservationCamera();const bool playable=workspace.CanPlay();
    const auto& ordinary_target=workspace.OrdinaryViewportTarget();
    const auto ow=ordinary_target.Width(),oh=ordinary_target.Height();
    Need(scene_id==EditorImguiRenderer::TextureId(ordinary_target.Color(),true),"Actual original ordinary image displayed.");
    const auto before=Read(ordinary_target.Color(),ow,oh);
    if(!enabled){
        Need(menu()&&logged.find("Inspect Local Static Character...")==std::string::npos&&
             !workspace.StaticCharacterInspection()&&unchanged(),"Default-off static inspection menu absence.");
        bgfx::resetView(panel_view);return true;
    }
    if(sculpt){
        const bool visible_required=mode=="sculpt-real-visible";
        using Phase=EditorStaticCharacterInspection::Phase;
        Need(comparison.size()==3,"Exact stale disposable pair + independently expected changed Skin source count.");
        const auto inactive=[&]{return !workspace.StaticCharacterInspection()||!workspace.StaticCharacterInspection()->Busy();};
        const auto open_pair=[&](const char* path,const char* pin){return open()&&hit(modal(),"Sculpt snapshot comparison")&&draw()&&
            enter_field(modal(),"Absolute artist-sculpt-comparison.json",path)&&enter_field(modal(),"Expected sculpt comparison SHA-256",pin)&&
            hit(modal(),"Read sculpt comparison metadata only")&&draw(true);};
        const auto consent=[&](){return hit(modal(),"Confirm displayed sculpt dependencies and exact marker");};
        const auto verify=[&](bool disabled=false){return hit(modal(),"Verify and inspect sculpt comparison",false,disabled);};
        Need(open_pair(source,std::string(64,'0').c_str())&&logged.find("marker digest mismatch")!=std::string::npos&&inactive()&&unchanged(),"Actual wrong sculpt marker pin refusal.");
        Need(enter_field(modal(),"Expected sculpt comparison SHA-256",sha)&&hit(modal(),"Read sculpt comparison metadata only")&&draw(true)&&logged.find("Pinned sculpt metadata only")!=std::string::npos&&inactive(),"Actual sculpt metadata only.");
        Need(verify(true)&&consent()&&enter_field(modal(),"Expected sculpt comparison SHA-256",std::string(64,'0').c_str())&&verify(true)&&inactive(),"Actual absent/edited explicit sculpt consent disabled.");
        Need(hit(modal(),"Cancel")&&draw()&&inactive()&&unchanged(),"Actual sculpt cancel retains ordinary Project.");
        Need(open_pair(comparison[0],comparison[1])&&consent()&&verify()&&workspace.StaticCharacterInspection()&&workspace.StaticCharacterInspection()->State()==Phase::PendingEnter,"Actual stale disposable sculpt pair pending exclusive entry.");
        std::cout<<"ARTIST_SCULPT_PENDING_ENTER\n"<<std::flush;std::string ack;
        Need(bool(std::getline(std::cin,ack))&&ack=="sculpt-source-changed","Actual disposable posed GLB stale signal.");
        Need(draw()&&draw()&&draw()&&inactive()&&unchanged()&&scene_images==1&&Read(ordinary_target.Color(),ow,oh)==before,"Actual complete pair recheck refuses stale posed source before retiring ordinary renderer.");
        Need(open_pair(source,sha)&&consent()&&verify()&&draw()&&draw()&&draw(true),"Actual genuine sculpture pair entry.");
        const auto* inspection=workspace.StaticCharacterInspection();
        Need(inspection&&inspection->State()==Phase::Active&&inspection->SculptComparison()&&!inspection->RevisionA()&&!inspection->RevisionB()&&!inspection->Companion()&&!inspection->ShowingSculptPosed()&&
            inspection->SculptComparison()->Metadata().MarkerSha256()==sha&&inspection->SculptComparison()->ChangedSkinSourceVertices()==std::stoul(comparison[2])&&
            logged.find("Review comparison B...")==std::string::npos&&logged.find("Review face companion...")==std::string::npos,"Actual separate immutable sculpt pair, no v1/companion route.");
        const auto* owner=inspection->SculptComparison();
        struct FramePixels {Pixels logical,raw;unsigned w,h;};
        const auto pixels=[&](){Need(draw()&&workspace.StaticInspectionPresented(),"Actual sole sculpt texture.");const auto f=*workspace.StaticInspectionPresented();
            Need(f.raster_scale==2&&f.raster_width==2*f.width&&f.raster_height==2*f.height,"Actual paired 2x raster.");
            const std::array requests{ReadSource{f.color,f.width,f.height},ReadSource{f.raster_color,f.raster_width,f.raster_height}};auto pair=ReadTogether(requests);
            unsigned max_error=0,mixed=0,not_point=0;for(unsigned y=0;y<f.height;++y)for(unsigned x=0;x<f.width;++x){
                const auto a=(std::size_t(2*y)*f.raster_width+2*x)*4,b=(std::size_t(y)*f.width+x)*4;bool varied=false,different=false;
                for(unsigned c=0;c<4;++c){const unsigned p=pair[1][a+c],q=pair[1][a+c+4],r=pair[1][a+c+std::size_t(f.raster_width)*4],t=pair[1][a+c+std::size_t(f.raster_width)*4+4];max_error=std::max(max_error,unsigned(std::abs(int((p+q+r+t+2)/4)-int(pair[0][b+c]))));
                    if(c<3){varied|=p!=q||p!=r||p!=t;different|=p!=pair[0][b+c];}else Need(p==255&&q==255&&r==255&&t==255&&pair[0][b+c]==255,"Actual opaque static sculpt alpha.");}mixed+=varied;not_point+=different;}
            Need(max_error<=1&&mixed>=16&&not_point>=16,"Actual independent 2x sculpt four-tap resolve.");return FramePixels{std::move(pair[0]),std::move(pair[1]),f.width,f.height};};
        const auto exact=[](const FramePixels& a,const FramePixels& b){return a.w==b.w&&a.h==b.h&&a.raw==b.raw&&a.logical==b.logical;};
        const auto show=[&](bool posed){return hit(top(),posed?"Show saved-weight sculpt":"Show neutral sculpt")&&inspection->State()==Phase::PendingCompareSwitch&&draw()&&draw()&&draw(true)&&
            inspection->State()==Phase::Active&&inspection->ShowingSculptPosed()==posed&&inspection->SculptComparison()==owner&&inspection->Asset()==(posed?&owner->Posed():&owner->Neutral());};
        Need(hit(top(),"2x native resolved raster")&&draw(),"Actual sculpt 2x setup.");
        const auto front_neutral=pixels();Need(show(true),"Actual exclusive saved-weight front switch.");const auto front_posed=pixels();
        Need(front_neutral.w==front_posed.w&&front_neutral.h==front_posed.h,"Actual fixed front pair raster.");
        // Independent homogeneous visible eye pigment cores on front view.
        // Sculpt source changes central Skin well away from either eye; do
        // not assert arbitrary eye edge/occlusion pixels in other views.
        const auto linear=[](std::array<unsigned,3> rgb){std::array<unsigned,3> out{};for(unsigned i=0;i<3;++i){const double x=rgb[i]/255.;out[i]=unsigned(std::lround((x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4))*255));}return out;};
        const auto l=linear({72,83,94}),r=linear({105,116,127});
        const unsigned rw=front_neutral.w*2,rh=front_neutral.h*2;
        const auto core=[&](const Pixels& p,unsigned x,unsigned y,std::array<unsigned,3> v){const auto i=(std::size_t(y)*rw+x)*4;
            for(unsigned c=0;c<3;++c)if(std::abs(int(p[i+c])-int(v[c]))>1)return false;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){const auto q=(std::size_t(int(y)+dy)*rw+int(x)+dx)*4;if(!std::equal(p.begin()+i,p.begin()+i+4,p.begin()+q))return false;}return true;};
        unsigned eye_l=0,eye_r=0;for(unsigned y=1;y+1<rh;++y)for(unsigned x=1;x+1<rw;++x){
            const bool a=core(front_neutral.raw,x,y,l),b=core(front_neutral.raw,x,y,r);
            if(a||b){const auto i=(std::size_t(y)*rw+x)*4;Need(std::equal(front_neutral.raw.begin()+i,front_neutral.raw.begin()+i+4,front_posed.raw.begin()+i),"Actual independent front eye pigment core unchanged.");}eye_l+=a;eye_r+=b;}
        Need(eye_l>=16&&eye_r>=16,"Actual independent front pigment core positives.");
        Need(show(false)&&exact(front_neutral,pixels())&&show(true)&&exact(front_posed,pixels()),"Actual deterministic exclusive neutral/posed front repeats.");
        const auto changed=[](const Pixels& a,const Pixels& b){Need(a.size()==b.size(),"Actual matched comparison byte counts.");unsigned n=0;for(std::size_t i=0;i<a.size();i+=4)n+=!std::equal(a.begin()+i,a.begin()+i+4,b.begin()+i);return n;};
        const auto support=[&](unsigned w,unsigned h,float azimuth){
            const auto& frame=owner->NeutralFrame();const auto d=fate::static_character_inspection::OrbitDirection(azimuth);const auto& p=frame.pivot;
            float view[16],projection[16],vp[16];bx::mtxLookAt(view,{p[0]+frame.radius*d[0],p[1],p[2]+frame.radius*frame.front*d[1]},{p[0],p[1],p[2]});
            bx::mtxProj(projection,55.F,float(w)/float(h),.05F,120.F,bgfx::getCaps()->homogeneousDepth);bx::mtxMul(vp,view,projection);
            const auto project=[&](const std::array<float,3>& v){float c[4];const float q[]{v[0],v[1],v[2],1.F};bx::vec4MulMtx(c,q,vp);Need(std::isfinite(c[3])&&c[3]>0.F,"Actual changed triangle projects inside camera depth.");
                return std::array<float,2>{w*(.5F+.5F*c[0]/c[3]),h*(.5F-.5F*c[1]/c[3])};};
            const auto& a=owner->Neutral().Surfaces()[0];const auto& b=owner->Posed().Surfaces()[0];Need(a.indices.size()==b.indices.size(),"Actual corresponding Skin triangle count.");
            // Conservative changed-triangle projected boxes, including 12
            // raw-pixel maximum outline extrusion at 2x plus two pixels.
            std::vector<bool> mask(std::size_t(w)*h);
            for(std::size_t i=0;i<a.indices.size();i+=3){
                bool differs=false;float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(unsigned k=0;k<3;++k){const auto& old=a.vertices[a.indices[i+k]];const auto& now=b.vertices[b.indices[i+k]];
                    differs|=old.position!=now.position||old.normal!=now.normal;
                    for(const auto& v:{old.position,now.position}){const auto q=project(v);x0=std::min(x0,q[0]);x1=std::max(x1,q[0]);y0=std::min(y0,q[1]);y1=std::max(y1,q[1]);}}
                if(!differs)continue;
                for(int y=std::max(0,int(std::floor(y0))-14);y<=std::min(int(h)-1,int(std::ceil(y1))+14);++y)
                    for(int x=std::max(0,int(std::floor(x0))-14);x<=std::min(int(w)-1,int(std::ceil(x1))+14);++x)mask[std::size_t(y)*w+x]=true;
            }
            Need(std::ranges::any_of(mask,[](bool x){return x;}),"Actual nonempty projected authored Skin deformation support.");return mask;
        };
        const auto compare_pixels=[&](const FramePixels& a,const FramePixels& b,float azimuth){
            Need(a.w==b.w&&a.h==b.h&&!bgfx::getCaps()->originBottomLeft,"Actual fixed Vulkan matched pixel frame.");
            const auto mask=support(a.w*2,a.h*2,azimuth);unsigned raw_delta=0,logical_delta=0;
            for(std::size_t i=0;i<mask.size();++i){const auto q=i*4;if(!std::equal(a.raw.begin()+q,a.raw.begin()+q+4,b.raw.begin()+q)){Need(mask[i],"Actual unrelated raw pixels outside conservative Skin deformation support unchanged.");++raw_delta;}}
            for(unsigned y=0;y<a.h;++y)for(unsigned x=0;x<a.w;++x){const auto q=(std::size_t(y)*a.w+x)*4;if(!std::equal(a.logical.begin()+q,a.logical.begin()+q+4,b.logical.begin()+q)){const auto u=std::size_t(2*y)*a.w*2+2*x;
                Need(mask[u]||mask[u+1]||mask[u+a.w*2]||mask[u+a.w*2+1],"Actual unrelated logical pixels outside Skin support unchanged.");++logical_delta;}}
            Need(raw_delta==changed(a.raw,b.raw)&&logical_delta==changed(a.logical,b.logical),"Actual complete changed-pixel inventory.");return std::array{raw_delta,logical_delta};
        };
        const auto front_delta=compare_pixels(front_neutral,front_posed,0.F);
        bool visible=front_delta[0]>=16&&front_delta[1]>=16;
        constexpr std::array<std::pair<const char*,float>,4> angles{{{"45 degrees",45.F},{"Right side",90.F},{"-45 degrees",-45.F},{"Left side",-90.F}}};
        unsigned side_raw=0,side_logical=0;
        for(const auto& [angle,azimuth]:angles){
            Need(hit(top(),angle)&&draw(),"Actual predetermined lateral sculpt observation.");
            const auto posed=pixels();Need(show(false),"Actual matched lateral neutral switch.");const auto neutral=pixels();
            Need(neutral.w==posed.w&&neutral.h==posed.h,"Actual same lateral frame.");
            const auto delta=compare_pixels(neutral,posed,azimuth);const auto raw_delta=delta[0],logical_delta=delta[1];visible|=raw_delta>=16&&logical_delta>=16;
            std::cerr<<"Sculpt actual "<<angle<<" raw changed="<<raw_delta<<" logical changed="<<logical_delta<<'\n';
            side_raw+=raw_delta;side_logical+=logical_delta;
            Need(show(true)&&exact(posed,pixels()),"Actual deterministic lateral posed replay.");
        }
        std::cerr<<"Sculpt actual front raw changed="<<changed(front_neutral.raw,front_posed.raw)<<" logical changed="<<changed(front_neutral.logical,front_posed.logical)<<" eye cores="<<eye_l<<'/'<<eye_r<<" lateral raw/logical="<<side_raw<<'/'<<side_logical<<'\n';
        if(visible_required)Need(visible,"Actual independent positive Skin contribution >=16 raw and logical pixels in one fixed observation.");
        Need(hit(top(),"Front")&&draw()&&show(false)&&exact(front_neutral,pixels()),"Actual retained neutral front restored.");
        Need(key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&key(SDL_SCANCODE_F8,SDLK_F8,SDL_KMOD_NONE)&&unchanged(),"Actual sculpt view blocks ordinary redo/save/reload.");
        Need(hit(top(),"Return to ordinary Project")&&draw()&&draw()&&draw()&&inactive()&&unchanged()&&scene_images==1&&
            scene_id==EditorImguiRenderer::TextureId(ordinary_target.Color(),true)&&Read(ordinary_target.Color(),ow,oh)==before&&
            workspace.CanPlay()==playable&&workspace.ObservationCamera().eye==camera.eye&&workspace.ObservationCamera().target==camera.target,
            "Actual sculpt inspection restores ordinary pixels/session/camera/Play.");
        Need(edit->Redo(&error)&&edit->IsDirty()&&edit->Undo(&error)&&!edit->IsDirty(),"Actual original ordinary undo history preserved.");
        Need(ReadNativeSourceFile(std::filesystem::u8path(source))==source_bytes,"Actual original sculpt marker unchanged.");
        bgfx::resetView(panel_view);std::cout<<"ACTUAL_STATIC_SCULPT_COMPARISON_UI "<<mode<<" real saved/cold local pair, acceptance="<<(visible_required?"visible-required":"authority-only")<<", observed_visible_support="<<(visible?"positive":"not-proven")<<"; no stage/rig/Play or art.\n";return true;
    }
    if(manifest){
        // The default exact portable writer fixture uses overlapping abstract
        // planar rows and an opaque source token, not actual Blender art.
        // Verify actual operator/typed closure/sole native texture and
        // exact ordinary restore. Existing manual 1x/2x test independently
        // proves visible geometry, eye pigments and native pixel resolve.
        Need(expected.size()==6,"Independent fixture GLB/path/frame/role expectations.");
        const auto inactive=[&]{return !workspace.StaticCharacterInspection()||!workspace.StaticCharacterInspection()->Busy();};
        const auto metadata=[&](){return hit(modal(),"Read pinned revision metadata")&&draw(true);};
        const auto verify=[&](bool disabled=false){return hit(modal(),"Verify and inspect artist revision",false,disabled);};
        const auto confirm_revision=[&](){return hit(modal(),"Confirm displayed local paths and exact revision closure");};
        const auto metadata_says=[&](std::string_view text){
            for(unsigned n=0;n<60;++n){
                if(!draw(true))return false;
                if(logged.find(text)!=std::string::npos)return true;
                ImGuiWindow* child=nullptr;
                for(auto* w:ImGui::GetCurrentContext()->Windows)if(w->Active&&
                    std::string_view(w->Name).find("Artist revision locked metadata")!=std::string_view::npos){child=w;break;}
                if(!child)return false;
                if(n!=0&&child->Scroll.y>=child->ScrollMax.y-1.F)return false;
                const auto r=child->InnerRect;
                if(!mouse(SDL_EVENT_MOUSE_MOTION,{r.Max.x-12.F,r.Min.y+20.F}))return false;
                SDL_Event e{};e.type=SDL_EVENT_MOUSE_WHEEL;e.wheel.windowID=1;e.wheel.y=n==0?40.F:-.5F;
                if(!QueueEditorInput(e,1)||!draw()||!draw())return false;
            }
            return false;
        };
        Need(open()&&hit(modal(),"Artist revision manifest")&&draw(),"Actual explicit manifest source mode.");
        Need(field("Absolute artist-revision.json",source)&&field("Expected revision SHA-256",std::string(64,'0').c_str())&&metadata()&&
             logged.find("marker digest mismatch")!=std::string::npos&&inactive()&&unchanged(),"Actual wrong marker SHA refusal before metadata.");
        Need(field("Expected revision SHA-256",sha)&&metadata(),"Actual separately pinned metadata read.");
        Need(logged.find("Pinned metadata only")!=std::string::npos&&logged.find("Absolute local GLB")==std::string::npos,
             "Actual metadata-only source mode, no manual fallback.");
        Need(metadata_says(expected[1]),"Actual displayed saved Blender source path.");
        Need(metadata_says(expected[2]),"Actual displayed explicit request path.");
        Need(metadata_says(expected[3])&&metadata_says(expected[4]),"Actual displayed locked metric frame.");
        Need(metadata_says(expected[5])&&inactive()&&unchanged(),"Actual displayed locked role and unchanged ordinary workspace.");
        Need(verify(true)&&inactive()&&unchanged(),"Actual external path consent absent, verify button disabled.");
        Need(confirm_revision()&&field("Expected revision SHA-256",std::string(64,'0').c_str())&&verify(true)&&
             inactive()&&unchanged(),"Actual pin edit clears prior metadata and external read consent.");
        Need(field("Expected revision SHA-256",sha)&&metadata()&&confirm_revision(),"Actual fresh metadata and renewed external path consent.");
        Need(verify(),"Actual explicitly confirmed native closure action.");
        if(mode=="manifest-stale"){
            Need(draw(true)&&logged.find("Stale saved Blender source digest")!=std::string::npos&&inactive()&&unchanged(),
                 "Actual stale source closure refused after metadata only; never enters renderer.");
            Need(hit(modal(),"Cancel")&&draw()&&draw()&&unchanged(),"Actual stale manifest cancel retains ordinary workspace.");
        }else{
            Need(workspace.StaticCharacterInspection()&&workspace.StaticCharacterInspection()->State()==EditorStaticCharacterInspection::Phase::PendingEnter,
                 "Actual typed manifest closure accepted pending exclusive entry.");
            if(mode=="manifest-late-stale"){
                // Python owns the fresh disposable fixture and changes only
                // its source token after this real pending-entry boundary.
                // The native test performs no file writes.
                std::cout<<"ARTIST_REVISION_PENDING_ENTER\n"<<std::flush;
                std::string ack;Need(bool(std::getline(std::cin,ack))&&ack=="source-changed","Actual late-stale fixture signal.");
                Need(draw()&&draw()&&draw()&&inactive()&&!workspace.StaticInspectionPresented()&&unchanged()&&
                     workspace.StaticInspectionDiagnostic().find("Stale saved Blender source digest")!=std::string::npos,
                     "Actual next-Draw complete closure recheck refuses stale source before renderer retirement.");
            }else{
                Need(draw()&&draw()&&draw(true)&&workspace.StaticInspectionPresented()&&
                     workspace.StaticCharacterInspection()->State()==EditorStaticCharacterInspection::Phase::Active,
                     "Actual exclusive native viewport from manifest.");
                const auto* owner=workspace.StaticCharacterInspection()->Revision();
                Need(owner&&owner->RequiresExternalReview()&&owner->Metadata().MarkerSha256()==sha&&
                     owner->Asset().SourceSha256()==expected[0]&&
                     workspace.StaticCharacterInspection()->Asset()==&owner->Asset()&&
                     logged.find("Artist revision closure verified at entry")!=std::string::npos&&logged.find(sha)!=std::string::npos,
                     "Actual retained typed revision and visible exact provenance, no manual GLB substitute.");
                const auto frame=*workspace.StaticInspectionPresented();
                Need(frame.raster_scale==1&&frame.width&&frame.height&&scene_images==1&&
                     scene_id==EditorImguiRenderer::TextureId(frame.color,true),"Actual sole native manifest texture displayed.");
                const auto snapshot=Read(frame.color,frame.width,frame.height);
                if(mode=="manifest-real"||mode.starts_with("companion-real")){
                    unsigned foreground=0;
                    for(std::size_t i=0;i<snapshot.size();i+=4)
                        foreground+=!std::equal(snapshot.begin()+i,snapshot.begin()+i+4,snapshot.begin());
                    Need(foreground>100,"Actual saved Blender abstract revision visible native surface.");
                }
                Need(draw()&&workspace.StaticInspectionPresented()&&
                     Read(workspace.StaticInspectionPresented()->color,frame.width,frame.height)==snapshot,
                     "Actual immutable revision repeat native texture.");
                if(mode=="compare"||mode=="compare-real"){
                    const bool real_pair=mode=="compare-real";
                    Need(comparison.size()==(real_pair?3:7),"Exact independent paired marker fixture paths/pins.");
                    using Phase=EditorStaticCharacterInspection::Phase;
                    const auto* inspection=workspace.StaticCharacterInspection();
                    const auto bmodal=[](){return ImGui::FindWindowByName("Compare Artist Revision B");};
                    const auto open_b=[&](const char* p,const char* pin){
                        return hit(top(),"Review comparison B...")&&draw()&&bmodal()&&bmodal()->Active&&
                            enter_field(bmodal(),"Absolute artist-revision.json",p)&&
                            enter_field(bmodal(),"Expected revision SHA-256",pin)&&
                            hit(bmodal(),"Read pinned revision metadata")&&draw(true);
                    };
                    const auto bconfirm=[&](){return hit(bmodal(),"Confirm displayed local paths and exact revision closure");};
                    const auto bverify=[&](bool disabled=false){return hit(bmodal(),"Verify and compare B",false,disabled);};
                    const auto finish_switch=[&](bool showing_b){
                        return draw()&&draw()&&draw(true)&&inspection->State()==Phase::Active&&
                            inspection->ShowingB()==showing_b&&workspace.StaticInspectionPresented().has_value();
                    };
                    struct PairFrame{Pixels pixels;unsigned w,h,scale;};
                    const auto capture=[&](unsigned scale){
                        Need(draw(true)&&workspace.StaticInspectionPresented(),"Actual paired native texture.");
                        const auto f=*workspace.StaticInspectionPresented();
                        Need(f.raster_scale==scale&&f.raster_width==f.width*scale&&f.raster_height==f.height*scale,
                             "Actual same requested paired raster dimensions.");
                        const std::array sources{ReadSource{f.color,f.width,f.height},ReadSource{f.raster_color,f.raster_width,f.raster_height}};
                        auto images=ReadTogether(std::span(sources).first(scale==2?2:1));
                        if(scale==2){
                            unsigned mixed=0,not_point=0,maximum=0;
                            for(unsigned y=0;y<f.height;++y)for(unsigned x=0;x<f.width;++x){
                                const auto a=(std::size_t(2*y)*f.raster_width+2*x)*4,b=(std::size_t(y)*f.width+x)*4;
                                bool varied=false,different=false;
                                for(unsigned c=0;c<4;++c){
                                    const unsigned p=images[1][a+c],q=images[1][a+c+4],
                                      r=images[1][a+c+std::size_t(f.raster_width)*4],t=images[1][a+c+std::size_t(f.raster_width)*4+4];
                                    maximum=std::max(maximum,unsigned(std::abs(int((p+q+r+t+2)/4)-int(images[0][b+c]))));
                                    if(c<3){varied|=p!=q||p!=r||p!=t;different|=p!=images[0][b+c];}
                                }mixed+=varied;not_point+=different;
                            }
                            std::cerr<<"Comparison actual 2x "<<f.raster_width<<'x'<<f.raster_height<<" -> "<<f.width<<'x'<<f.height
                                     <<" mixed="<<mixed<<" not-point="<<not_point<<" max="<<maximum<<'\n';
                            Need(maximum<=1&&mixed>=16&&not_point>=16,"Actual paired native 2x four-tap resolve.");
                        }
                        return PairFrame{std::move(images[0]),f.width,f.height,scale};
                    };
                    const auto exact=[&](const PairFrame& a,const PairFrame& b){return a.w==b.w&&a.h==b.h&&a.scale==b.scale&&a.pixels==b.pixels;};
                    const auto changed=[&](const PairFrame& a,const PairFrame& b){
                        Need(a.w==b.w&&a.h==b.h&&a.scale==b.scale,"Matched actual paired dimensions and scale.");
                        // Independently known explicit fixture PNG RGB, not
                        // inferred from the displayed texture or renderer.
                        // The fixed +Z front lit ramp is unit RGB; Eye always
                        // uses a unit ramp. Decode the sRGB PNG to linear
                        // RGBA8 independently of the GPU upload/render.
                        const auto linear=[](std::array<unsigned,3> rgb){
                            for(auto& c:rgb){const double v=c/255.;c=unsigned(std::lround(255.*(v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4))));}
                            return rgb;
                        };
                        const auto skin_a=linear(real_pair?std::array<unsigned,3>{21,32,43}:std::array<unsigned,3>{220,158,110});
                        const auto skin_b=linear(real_pair?std::array<unsigned,3>{210,90,55}:std::array<unsigned,3>{130,190,170});
                        const auto eye_l=linear(real_pair?std::array<unsigned,3>{72,83,94}:std::array<unsigned,3>{40,20,240});
                        const auto eye_r=linear(real_pair?std::array<unsigned,3>{105,116,127}:std::array<unsigned,3>{10,230,30});
                        const auto pixel_matches=[](const Pixels& p,std::size_t i,const std::array<unsigned,3>& rgb){
                            for(unsigned c=0;c<3;++c)if(std::abs(int(p[i+c])-int(rgb[c]))>1)return false;
                            return true;
                        };
                        const auto homogeneous=[&](const PairFrame& f,unsigned x,unsigned y,const std::array<unsigned,3>& rgb){
                            const auto i=(std::size_t(y)*f.w+x)*4;
                            if(!pixel_matches(f.pixels,i,rgb))return false;
                            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                                const auto j=(std::size_t(int(y)+dy)*f.w+int(x)+dx)*4;
                                if(!std::equal(f.pixels.begin()+i,f.pixels.begin()+i+4,f.pixels.begin()+j))return false;
                            }
                            return true;
                        };
                        unsigned different=0,skin=0,left=0,right=0;
                        for(unsigned y=1;y+1<a.h;++y)for(unsigned x=1;x+1<a.w;++x){
                            const auto i=(std::size_t(y)*a.w+x)*4;
                            const bool differs=!std::equal(a.pixels.begin()+i,a.pixels.begin()+i+4,b.pixels.begin()+i);
                            different+=differs;
                            // Observe both predicted pigment values at the
                            // same interior pixel, not arbitrary differences.
                            skin+=differs&&homogeneous(a,x,y,skin_a)&&homogeneous(b,x,y,skin_b);
                            const bool l=homogeneous(a,x,y,eye_l),r=homogeneous(a,x,y,eye_r);
                            if(l||r){
                                Need(!differs,"Actual unrelated eye core unchanged.");
                                left+=l;right+=r;
                            }
                        }
                        std::cerr<<"Comparison actual "<<a.scale<<"x difference="<<different<<" predicted changed skin cores="<<skin
                                 <<" independent left/right eye cores="<<left<<'/'<<right<<'\n';
                        Need(different>100&&skin>=16&&left>16&&right>16,
                             "Actual predicted Skin pigment change and distinct exact retained eye pigment cores.");
                    };
                    const auto a1=capture(1);
                    if(!real_pair){
                    Need(open_b(comparison[3],std::string(64,'0').c_str())&&logged.find("marker digest mismatch")!=std::string::npos,
                         "Actual B wrong marker SHA refuse.");
                    Need(enter_field(bmodal(),"Expected revision SHA-256",comparison[4])&&
                         hit(bmodal(),"Read pinned revision metadata")&&draw(true)&&bverify(true),
                         "Actual B metadata-only and explicit consent guard.");
                    Need(bconfirm()&&bverify()&&draw(true)&&logged.find("exactly the same native metric")!=std::string::npos&&
                         !inspection->ShowingB()&&inspection->State()==Phase::Active,
                         "Actual mismatched B frame refused while A still active.");
                    Need(hit(bmodal(),"Cancel comparison")&&draw()&&exact(a1,capture(1)),"Actual mismatched B leaves A exact.");
                    Need(open_b(comparison[5],comparison[6])&&bconfirm()&&bverify()&&inspection->State()==Phase::PendingCompareSwitch,
                         "Actual B accepted for next-Draw closure recheck.");
                    std::cout<<"ARTIST_COMPARE_PENDING_SWITCH\n"<<std::flush;
                    std::string ack;Need(bool(std::getline(std::cin,ack))&&ack=="comparison-source-changed","Actual B stale fixture signal.");
                    Need(draw()&&draw()&&draw(true)&&inspection->State()==Phase::Active&&!inspection->ShowingB()&&!inspection->RevisionB()&&
                         inspection->ComparisonStatus().find("Stale saved Blender source")!=std::string::npos&&exact(a1,capture(1)),
                         "Actual late-stale B refused before A retirement; exact prior A pixels.");
                    }
                    Need(open_b(comparison[0],comparison[1])&&bconfirm()&&bverify()&&finish_switch(true),
                         "Actual accepted B sequential native switch.");
                    Need(inspection->Revision()->Metadata().MarkerSha256()==comparison[1]&&inspection->Asset()->SourceSha256()==comparison[2],
                         "Actual current B exact typed source pins.");
                    changed(a1,capture(1));
                    Need(hit(top(),"Show A")&&finish_switch(false)&&exact(a1,capture(1)),"Actual exact A 1x return.");
                    Need(hit(top(),"2x native resolved raster")&&draw(),"Actual A 2x control.");
                    const auto a2=capture(2);
                    Need(hit(top(),"Show B")&&finish_switch(true),"Actual B 2x same-camera switch.");
                    changed(a2,capture(2));
                    Need(hit(top(),"Show A")&&finish_switch(false)&&exact(a2,capture(2)),"Actual exact A 2x return.");
                    Need(hit(top(),"1x native raster")&&draw()&&hit(top(),"Clear B")&&draw()&&
                         !inspection->RevisionB()&&exact(a1,capture(1))&&unchanged(),
                         "Actual clear B retains A and original workspace.");
                }
                Need(key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&
                     key(SDL_SCANCODE_F8,SDLK_F8,SDL_KMOD_NONE)&&unchanged(),"Manifest inspection blocks ordinary redo/save/reload.");
                if(mode.starts_with("companion-real")){
                    using Phase=EditorStaticCharacterInspection::Phase;using Display=EditorStaticCharacterInspection::CompanionDisplay;
                    const bool with_light=mode=="companion-real-light";
                    Need(comparison.size()==5,"Exact actual companion marker, stale disposable marker, and expected marked GLB pin.");
                    const auto* inspection=workspace.StaticCharacterInspection();
                    const auto* accepted_a=inspection->RevisionA();
                    const auto cmodal=[](){return ImGui::FindWindowByName("Review Face Companion");};
                    const auto open_companion=[&](const char* p,const char* pin){return hit(top(),"Review face companion...")&&draw()&&cmodal()&&cmodal()->Active&&
                        enter_field(cmodal(),"Absolute artist-face-companion.json",p)&&enter_field(cmodal(),"Expected companion SHA-256",pin)&&
                        hit(cmodal(),"Read companion metadata only")&&draw(true);};
                    const auto confirm_companion=[&](){return hit(cmodal(),"Confirm displayed companion dependencies and exact marker");};
                    const auto verify_companion=[&](bool disabled=false){return hit(cmodal(),"Verify and retain companion (keep showing A)",false,disabled);};
                    const auto finish=[&](Display target){return draw()&&draw()&&draw(true)&&inspection->State()==Phase::Active&&inspection->ShowingCompanion()==target&&workspace.StaticInspectionPresented().has_value();};
                    struct FramePixels{Pixels logical,raw;unsigned w,h;};
                    const auto pixels=[&](){Need(draw()&&workspace.StaticInspectionPresented(),"Actual sole companion native texture.");const auto f=*workspace.StaticInspectionPresented();Need(f.raster_scale==2&&f.raster_width==2*f.width&&f.raster_height==2*f.height,"Actual exact 2x companion raster.");
                        const std::array sources{ReadSource{f.color,f.width,f.height},ReadSource{f.raster_color,f.raster_width,f.raster_height}};auto pair=ReadTogether(sources);
                        unsigned mixed=0,not_point=0,maximum=0;for(unsigned y=0;y<f.height;++y)for(unsigned x=0;x<f.width;++x){const auto a=(std::size_t(2*y)*f.raster_width+2*x)*4,b=(std::size_t(y)*f.width+x)*4;bool varied=false,different=false;
                            for(unsigned c=0;c<4;++c){const unsigned p=pair[1][a+c],q=pair[1][a+c+4],r=pair[1][a+c+std::size_t(f.raster_width)*4],t=pair[1][a+c+std::size_t(f.raster_width)*4+4];maximum=std::max(maximum,unsigned(std::abs(int((p+q+r+t+2)/4)-int(pair[0][b+c]))));if(c<3){varied|=p!=q||p!=r||p!=t;different|=p!=pair[0][b+c];}else Need(p==255&&q==255&&r==255&&t==255&&pair[0][b+c]==255,"Actual companion opaque alpha.");}mixed+=varied;not_point+=different;}
                        Need(maximum<=1&&mixed>=16&&not_point>=16,"Actual companion independent 2x four-tap resolve.");return FramePixels{std::move(pair[0]),std::move(pair[1]),f.width,f.height};};
                    const auto exact=[](const FramePixels& a,const FramePixels& b){return a.w==b.w&&a.h==b.h&&a.raw==b.raw&&a.logical==b.logical;};
                    Need(hit(top(),"2x native resolved raster")&&draw(),"Actual companion 2x camera setup.");const auto base_pixels=pixels();
                    // Metadata only, wrong pin, no confirmation, and explicit
                    // confirmation reset on editing the pinned marker digest.
                    Need(open_companion(comparison[0],std::string(64,'0').c_str())&&logged.find("digest mismatch")!=std::string::npos&&!inspection->Companion(),"Actual wrong companion marker pin refusal while base remains.");
                    Need(enter_field(cmodal(),"Expected companion SHA-256",comparison[1])&&hit(cmodal(),"Read companion metadata only")&&draw(true)&&logged.find("Exact selected base marker SHA-256")!=std::string::npos&&!inspection->Companion(),"Actual metadata-only companion read; no owner adopted.");
                    Need(verify_companion(true)&&!inspection->Companion(),"Actual explicit dependency consent absent.");
                    Need(confirm_companion()&&enter_field(cmodal(),"Expected companion SHA-256",std::string(64,'0').c_str())&&verify_companion(true)&&!inspection->Companion(),"Actual edited companion pin invalidates prior consent.");
                    Need(hit(cmodal(),"Cancel face companion")&&draw()&&exact(base_pixels,pixels()),"Actual metadata cancel retains exact base texture.");
                    // Stale test uses only a separately generated disposable
                    // descriptor+copied marked GLB; Python owns the mutation.
                    Need(open_companion(comparison[2],comparison[3])&&confirm_companion()&&verify_companion()&&draw()&&inspection->Companion()&&inspection->ShowingCompanion()==Display::Base&&exact(base_pixels,pixels()),"Actual verified companion retained without implicit display/lighting.");
                    Need(hit(top(),"Review comparison B...",false,true)&&inspection->Companion(),"Actual retained companion excludes B comparison.");
                    Need(hit(top(),"Show marked off")&&inspection->State()==Phase::PendingCompareSwitch,"Actual explicit first marked switch pending next Draw recheck.");
                    std::cout<<"ARTIST_COMPANION_PENDING_SWITCH\n"<<std::flush;std::string ack;Need(bool(std::getline(std::cin,ack))&&ack=="companion-source-changed","Actual disposable companion stale signal.");
                    Need(draw()&&draw()&&draw(true)&&inspection->State()==Phase::Active&&!inspection->Companion()&&inspection->ShowingCompanion()==Display::Base&&inspection->RevisionA()==accepted_a&&inspection->CompanionStatus().find("refused before retiring")!=std::string::npos&&exact(base_pixels,pixels()),"Actual stale companion first-use closure refused before retire; exact original base texture/owner retained.");
                    Need(open_companion(comparison[0],comparison[1])&&confirm_companion()&&verify_companion()&&draw()&&inspection->Companion()&&inspection->Companion()->Metadata().MarkerSha256()==comparison[1]&&inspection->Companion()->MarkedAsset().SourceSha256()==comparison[4]&&inspection->ShowingCompanion()==Display::Base&&exact(base_pixels,pixels()),"Actual exact genuine companion retained base still unmarked.");
                    Need(bool(inspection->Companion()->FaceKey())==with_light,"Exact separately selected optional FaceLight authority.");
                    Need(hit(top(),"Apply authored FaceLight",false,true)&&inspection->ShowingCompanion()==Display::Base,"Actual key requires accepted marked-off frame first.");
                    Need(hit(top(),"Show marked off")&&finish(Display::MarkedOff)&&inspection->Asset()==&inspection->Companion()->MarkedAsset()&&exact(base_pixels,pixels()),"Actual exclusive marked-off source matches base raw/logical pixels exactly.");
                    Need(hit(top(),"Clear face companion",false,true)&&inspection->Companion(),"Actual marked display cannot clear its borrowed owner.");
                    if(with_light){
                        const auto& key=*inspection->Companion()->FaceKey();Need(key.space==ActorKeySpace::Actor&&key.direction==std::array<float,3>{0,0,1}&&key.tint_linear==std::optional{std::array<float,3>{.70F,1.F,.80F}},"Exact independent technical fixture frontal key/tint.");
                        Need(hit(top(),"Apply authored FaceLight")&&finish(Display::MarkedKey),"Actual explicit authored key native candidate accepted.");const auto light=pixels();
                        Need(light.w==base_pixels.w&&light.h==base_pixels.h,"Exact matched camera/raster dimension.");
                        const auto linear=[](std::array<unsigned,3> rgb){std::array<double,3> v{};for(unsigned i=0;i<3;++i){const double x=rgb[i]/255.;v[i]=x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);}return v;};
                        const auto sw=linear({110,120,130}),left=linear({72,83,94}),right=linear({105,116,127});
                        const auto bytes=[](std::array<double,3> x){return std::array<unsigned,3>{unsigned(std::lround(x[0]*255)),unsigned(std::lround(x[1]*255)),unsigned(std::lround(x[2]*255))};};
                        const auto old_skin=bytes(sw),lit_skin=bytes({sw[0]*.70,sw[1],sw[2]*.80}),eye_l=bytes(left),eye_r=bytes(right);
                        const auto match=[](const Pixels& p,std::size_t i,std::array<unsigned,3> v){for(unsigned c=0;c<3;++c)if(std::abs(int(p[i+c])-int(v[c]))>1)return false;return true;};
                        const unsigned rw=light.w*2,rh=light.h*2;
                        const auto core=[&](const Pixels& p,unsigned x,unsigned y,std::array<unsigned,3> v){const auto i=(std::size_t(y)*rw+x)*4;if(!match(p,i,v))return false;for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){const auto q=(std::size_t(int(y)+dy)*rw+int(x)+dx)*4;if(!std::equal(p.begin()+i,p.begin()+i+4,p.begin()+q))return false;}return true;};
                        unsigned skin=0,l=0,r=0,changed=0;for(unsigned y=1;y+1<rh;++y)for(unsigned x=1;x+1<rw;++x){const auto i=(std::size_t(y)*rw+x)*4;const bool diff=!std::equal(base_pixels.raw.begin()+i,base_pixels.raw.begin()+i+4,light.raw.begin()+i);changed+=diff;skin+=diff&&core(base_pixels.raw,x,y,old_skin)&&core(light.raw,x,y,lit_skin);const bool is_l=core(base_pixels.raw,x,y,eye_l),is_r=core(base_pixels.raw,x,y,eye_r);if(is_l||is_r)Need(!diff,"Actual independent eye pigment core unchanged.");l+=is_l;r+=is_r;}
                        std::cerr<<"Companion actual authored key known Skin="<<skin<<" eye cores="<<l<<'/'<<r<<" raw changed="<<changed<<'\n';Need(skin>=16&&l>=16&&r>=16&&changed>=16,"Actual independently predicted Skin light and both visible eye cores.");
                        Need(hit(top(),"Rear")&&draw(),"Actual companion rear camera.");const auto rear_key=pixels();
                        Need(!exact(light,rear_key),"Actual rear camera changes the front keyed pixels.");
                        Need(hit(top(),"Show marked off")&&finish(Display::MarkedOff),"Actual rear marked-off candidate accepted.");
                        const auto rear_off=pixels();
                        Need(rear_key.w==rear_off.w&&rear_key.h==rear_off.h,"Actual matched rear dimensions.");
                        const auto changed_pixels=[](const Pixels& a,const Pixels& b){Need(a.size()==b.size(),"Actual matched diagnostic byte counts.");unsigned n=0;for(std::size_t i=0;i<a.size();i+=4)n+=!std::equal(a.begin()+i,a.begin()+i+4,b.begin()+i);return n;};
                        std::cerr<<"Companion actual rear raw changed="<<changed_pixels(rear_key.raw,rear_off.raw)
                            <<" logical changed="<<changed_pixels(rear_key.logical,rear_off.logical)
                            <<" dimensions="<<rear_key.w<<'x'<<rear_key.h<<'\n';
                        Need(exact(rear_key,rear_off),"Actual key leaves rear excluded source exact.");
                        Need(hit(top(),"Front")&&draw()&&exact(base_pixels,pixels()),"Actual marked-off front camera exact original.");
                        Need(hit(top(),"Apply authored FaceLight")&&finish(Display::MarkedKey)&&exact(light,pixels()),"Actual retained independent artist key repeat exact.");
                    }else Need(hit(top(),"Apply authored FaceLight",false,true)&&inspection->ShowingCompanion()==Display::MarkedOff,"Actual absent profile has no key admission.");
                    Need(hit(top(),"Show unmarked A")&&finish(Display::Base)&&inspection->RevisionA()==accepted_a&&exact(base_pixels,pixels()),"Actual prior unmarked A retained and restored exact.");
                    Need(hit(top(),"Clear face companion")&&draw()&&!inspection->Companion()&&exact(base_pixels,pixels()),"Actual explicit companion release leaves accepted base exact.");
                }
                Need(hit(top(),"Return to ordinary Project")&&draw()&&draw()&&draw()&&inactive()&&unchanged(),
                     "Actual revision return, ordinary scene restored.");
            }
        }
        Need(scene_images==1&&scene_id==EditorImguiRenderer::TextureId(ordinary_target.Color(),true)&&
             ordinary_target.Width()==ow&&ordinary_target.Height()==oh&&Read(ordinary_target.Color(),ow,oh)==before&&
             workspace.CanPlay()==playable&&workspace.ObservationCamera().eye==camera.eye&&workspace.ObservationCamera().target==camera.target&&
             ReadNativeSourceFile(std::filesystem::u8path(source))==source_bytes,
             "Actual manifest path leaves original marker, ordinary viewport pixels, camera and Play state exact.");
        Need(edit->Redo(&error)&&edit->IsDirty()&&edit->Undo(&error)&&!edit->IsDirty(),"Original ordinary undo/redo history survived revision inspection.");
        bgfx::resetView(panel_view);
        std::cout<<"ACTUAL_STATIC_ARTIST_REVISION_UI "<<mode
            <<((mode=="manifest-real"||mode=="compare-real")?" real saved/cold Blender abstract revision":" portable abstract source token")
            <<"; no Blender execution in Editor, rig/sign/art.\n";return true;
    }
    const auto fill=[&](const char* digest,const char* right){
        return field("Absolute local GLB",source)&&field("Expected GLB SHA-256",digest)&&
            field("Skin material","SkinSource")&&field("Left eye material","LeftPigment")&&field("Right eye material",right);
    };
    const auto confirm=[&](){return hit(modal(),"Confirm exact metric pivot, radius and front direction");};
    const auto submit=[&](){return hit(modal(),"Verify and inspect unsigned static source");};
    const auto zero=std::string(64,'0');
    Need(open()&&fill(zero.c_str(),"RightPigment"),"Actual explicit unsigned source/digest/roles.");
    Need(hit(modal(),"Verify and inspect unsigned static source",false,true)&&
        (!workspace.StaticCharacterInspection()||!workspace.StaticCharacterInspection()->Busy()),"Actual unconfirmed metric button disabled.");
    Need(confirm()&&submit()&&draw(true)&&logged.find("exact embedded GLB content required")!=std::string::npos&&unchanged(),
        "Actual wrong source digest refusal.");
    Need(field("Expected GLB SHA-256",sha)&&field("Right eye material","LeftPigment")&&confirm()&&submit()&&draw(true)&&
        logged.find("three unique explicit material names")!=std::string::npos&&unchanged(),"Actual duplicate role refusal.");
    Need(hit(modal(),"Cancel")&&draw()&&draw()&&unchanged(),"Actual cancel keeps ordinary workspace.");
    Need(open()&&fill(sha,"RightPigment")&&confirm()&&submit()&&draw()&&draw()&&draw(),"Actual verified source enters exclusive static viewport.");
    Need(workspace.StaticCharacterInspection()&&workspace.StaticCharacterInspection()->State()==EditorStaticCharacterInspection::Phase::Active&&
         workspace.StaticCharacterInspection()->Asset()->SourceSha256()==sha,"Actual typed static source, no fallback project.");
    const auto frame_pixels=[&](unsigned scale){
        Need(draw(true)&&workspace.StaticInspectionPresented().has_value(),"Actual static viewport presented.");
        const auto f=*workspace.StaticInspectionPresented();
        Need(f.raster_scale==scale&&f.raster_width==f.width*scale&&f.raster_height==f.height*scale&&
             f.width*3U==f.height*4U,"Actual native 1x/2x raster and logical dimensions.");
        Need(logged.find("Actual raster ")!=std::string::npos&&logged.find("SkinSource")!=std::string::npos&&
             logged.find("LeftPigment")!=std::string::npos&&logged.find("RightPigment")!=std::string::npos,
             "Actual displayed source roles and raster state.");
        // Copy the actual logical image and GUI composite (and raw 2x
        // raster when selected) in one dedicated copy pass after the same
        // accepted Draw; no subsequent workspace Draw or resource resize.
        const std::array requests{ReadSource{f.color,f.width,f.height},ReadSource{composite.Color(),1440,900},
            ReadSource{f.raster_color,f.raster_width,f.raster_height}};
        const auto images=ReadTogether(std::span(requests).first(scale==2?3:2));
        const auto& pixels=images[0];
        unsigned foreground=0;for(std::size_t i=0;i<pixels.size();i+=4)
            foreground+=!std::equal(pixels.begin()+i,pixels.begin()+i+4,pixels.begin());
        Need(foreground>100,"Actual nonempty native static pixels.");
        // Read the actual GUI composite, matching homogeneous local stage
        // samples after exactly one linear->sRGB display transfer.
        const auto& gui_pixels=images[1];
        const auto encode=[](unsigned value){const float v=value/255.F;return int(std::lround(255.F*(v<=.0031308F?12.92F*v:1.055F*std::pow(v,1.F/2.4F)-.055F)));};
        unsigned covered=0,matched=0;
        for(int y=int(std::ceil(image_lo.y))+2;y<int(image_hi.y)-2;y+=3)for(int x=int(std::ceil(image_lo.x))+2;x<int(image_hi.x)-2;x+=3){
            if(x<0||y<0||x>=1440||y>=900)continue;
            const int sx=int((x+.5F-image_lo.x)/(image_hi.x-image_lo.x)*f.width);
            int sy=int((y+.5F-image_lo.y)/(image_hi.y-image_lo.y)*f.height);
            if(bgfx::getCaps()->originBottomLeft)sy=int(f.height)-1-sy;
            if(sx<1||sy<1||sx>=f.width-1||sy>=f.height-1)continue;
            const auto i=(std::size_t(sy)*f.width+sx)*4,j=(std::size_t(y)*1440+x)*4;
            if(pixels[i]==pixels[i+1]&&pixels[i]==pixels[i+2])continue;
            bool homogeneous=true,match=true;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
                for(unsigned c=0;c<4;++c)homogeneous&=pixels[(std::size_t(sy+dy)*f.width+sx+dx)*4+c]==pixels[i+c];
            if(!homogeneous)continue;
            ++covered;for(unsigned c=0;c<3;++c)match&=std::abs(int(gui_pixels[j+c])-encode(pixels[i+c]))<=2;matched+=match;
        }
        Need(covered>50&&matched*100U>=covered*95U,"Actual static logical pixels visible in GUI composite.");
        if(scale==2){
            Need(f.color.idx!=f.raster_color.idx,"Actual distinct raw/resolved textures.");
            const auto& raw=images[2];unsigned mixed=0,max_error=0,not_point=0,bad=0;
            for(unsigned y=0;y<f.height;++y)for(unsigned x=0;x<f.width;++x){
                const auto a=(std::size_t(2*y)*f.raster_width+2*x)*4,b=(std::size_t(y)*f.width+x)*4;
                bool varied=false,differs_from_point=false;
                for(unsigned c=0;c<4;++c){
                    const unsigned p=raw[a+c],q=raw[a+c+4],r=raw[a+c+std::size_t(f.raster_width)*4],s=raw[a+c+std::size_t(f.raster_width)*4+4];
                    const auto delta=unsigned(std::abs(int((p+q+r+s+2)/4)-int(pixels[b+c])));
                    max_error=std::max(max_error,delta);bad+=delta>1;
                    if(c<3){varied|=p!=q||p!=r||p!=s;differs_from_point|=p!=pixels[b+c];}
                }mixed+=varied;not_point+=differs_from_point;
            }
            std::cerr<<"Static GUI 2x actual "<<f.raster_width<<'x'<<f.raster_height<<" -> "<<f.width<<'x'<<f.height
                <<" raw="<<f.raster_color.idx<<" logical="<<f.color.idx<<" GUI="<<composite.Color().idx
                <<" mixed="<<mixed<<" not-point="<<not_point<<" max-RGBA-LSB="<<max_error<<" bad-channels="<<bad
                <<" GUI-match="<<matched<<'/'<<covered<<'\n';
            Need(max_error<=1&&mixed>=16&&not_point>=16,"Actual native 2x four-tap resolve, no point or 1x fallback.");
        }
        return pixels;
    };
    const auto front=frame_pixels(1);
    unsigned left_eye=0,right_eye=0;
    for(std::size_t i=0;i<front.size();i+=4){
        left_eye+=front[i+2]>2U*front[i]&&front[i+2]>2U*front[i+1];
        right_eye+=front[i+1]>2U*front[i]&&front[i+1]>2U*front[i+2];
    }
    Need(left_eye>16&&right_eye>16,"Actual independent embedded eye pigments present in front.");
    Need(hit(top(),"Right side")&&draw(),"Actual side camera click.");
    const auto side=frame_pixels(1);Need(front.size()==side.size()&&front!=side,"Actual independent side view.");
    Need(hit(top(),"Front")&&draw()&&frame_pixels(1)==front,"Actual exact front camera return.");
    Need(hit(top(),"2x native resolved raster")&&draw(),"Actual 2x control.");
    (void)frame_pixels(2);
    Need(hit(top(),"1x native raster")&&draw()&&frame_pixels(1)==front,"Actual explicit 1x return.");
    Need(key(SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL)&&key(SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL)&&
        key(SDL_SCANCODE_F8,SDLK_F8,SDL_KMOD_NONE)&&unchanged(),"Static inspection intercepts actual ordinary redo/save/reload chords.");
    Need(hit(top(),"Return to ordinary Project")&&draw()&&draw()&&draw(),"Actual return and ordinary renderer rebuild.");
    Need(!workspace.StaticCharacterInspection()->Busy()&&!workspace.StaticInspectionPresented()&&unchanged()&&
         workspace.CanPlay()==playable&&workspace.ObservationCamera().eye==camera.eye&&workspace.ObservationCamera().target==camera.target,
         "Actual unchanged ordinary Project, selection/camera/Play state after return.");
    Need(scene_images==1&&scene_id==EditorImguiRenderer::TextureId(ordinary_target.Color(),true)&&
         ordinary_target.Width()==ow&&ordinary_target.Height()==oh&&Read(ordinary_target.Color(),ow,oh)==before,
         "Actual restored ordinary viewport pixel equality.");
    Need(open()&&fill(sha,"RightPigment")&&confirm()&&submit()&&draw()&&draw()&&draw(),
        "Actual cold repeat static UI open.");
    Need(frame_pixels(1)==front&&!workspace.MayClose(),"Actual repeated source/pixels; host close must return first.");
    workspace.RequestClose();Need(draw()&&draw()&&draw()&&draw(),"Actual host-close request routes through static return.");
    Need(!workspace.StaticCharacterInspection()->Busy()&&workspace.MayClose()&&unchanged()&&
         Read(ordinary_target.Color(),ow,oh)==before,"Actual host-close restored ordinary unchanged.");
    Need(edit->Redo(&error)&&edit->IsDirty()&&edit->Undo(&error)&&!edit->IsDirty(),"Original real local history survived inspection.");
    Need(fate::static_character_inspection::Read(std::filesystem::u8path(source))==source_bytes,"Static source unchanged.");
    bgfx::resetView(panel_view);std::cout<<"Actual SDL/Vulkan static source modal, exact refusal/confirmation, native 1x/2x readback and GUI transfer, return/host-close ordinary restoration. No OS window, rig, art or production.\n";
    return true;
}
}
int main(int argc,char** argv)
{
    if(argc!=5&&argc!=8&&argc!=11&&argc!=14&&argc!=16&&argc!=18)return 1;
    const std::string_view mode=argv[4];
    const bool sculpt=mode=="sculpt-real"||mode=="sculpt-real-visible";
    const bool paired=mode=="compare"||mode=="compare-real"||mode=="companion-real"||mode=="companion-real-light";
    const int comparison_count=mode.starts_with("companion-real")?5:(mode=="compare-real"?3:7);
    const bool manifest=mode=="manifest"||mode=="manifest-stale"||mode=="manifest-late-stale"||mode=="manifest-real"||paired;
    if((sculpt&&argc!=8)||(!sculpt&&((paired&&argc!=11+comparison_count)||(manifest&&!paired&&argc!=11)||(!manifest&&(argc!=5||(mode!="on"&&mode!="off"))))))return 1;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&Test(argv[1],argv[2],argv[3],mode,manifest?std::span<char*>(argv+5,6):std::span<char*>{},sculpt?std::span<char*>(argv+5,3):paired?std::span<char*>(argv+11,comparison_count):std::span<char*>{});}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(panel_view);bgfx::shutdown();return ok?0:3;
}
