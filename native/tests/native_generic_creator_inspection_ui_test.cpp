#include "editor_workspace.h"
#include "editor_generic_creator_inspection.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "native_project_files.h"
#include <imgui_internal.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <tuple>
#include <bit>
#include <iomanip>
#include <limits>
#include <stdexcept>
#ifdef FATE_TEST_GENERIC_FEATURE_PREVIEW
#include "native_generic_feature_composition.h"
#include <json.hpp>
#endif
#ifdef FATE_TEST_GENERIC_SCALE_PANEL
#include <picosha2.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "native_generic_display_scale_draft.h"
#endif

namespace {
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
using Pixels=std::vector<std::uint32_t>;
struct AcceptedCapture
{
    int key{};
    float seconds{};
    unsigned width{},height{},covered{},matched{},foreground{};
    bool origin_bottom_left{};
    std::array<float,3> eye{},target{};
    std::array<float,4> panel_rect{};
    std::vector<CharacterMatrix> actual_pose;
    Pixels stage,composite;
};
// Test-only destination is a fresh isolated staging directory owned by this
// invocation. Never emit pixels before Test completes all its SDL gates.
void WriteAcceptedCapture(const std::filesystem::path& output,const std::vector<AcceptedCapture>& frames)
{
    Need(std::endian::native==std::endian::little,"capture requires little-endian RGBA8 readback");
    Need(frames.size()==2&&frames[0].key==-1&&frames[1].key==0,"exact approved capture inventory");
    Need(output.is_absolute()&&std::filesystem::canonical(output.parent_path())==output.parent_path()&&
         output.filename()!="."&&output.filename()!=".."&&std::filesystem::create_directory(output),
         "capture needs a fresh absolute staging directory");
    const auto bytes=[](const auto& file,const void* data,std::size_t size){
        std::ofstream out(file,std::ios::binary|std::ios::out);
        out.write(static_cast<const char*>(data),static_cast<std::streamsize>(size));out.close();
        Need(bool(out),"capture raw write failed");
    };
    std::ofstream info(output/"frames.tsv");
    info<<std::setprecision(std::numeric_limits<float>::max_digits10);
    for(unsigned i=0;i<frames.size();++i){
        const auto& f=frames[i];const std::string name=i==0?"bind-front":"key1-oblique";
        Need(f.stage.size()==std::size_t(f.width)*f.height&&f.composite.size()==1440U*900U&&f.actual_pose.size()==20,
             "capture actual stage/composite/pose size mismatch");
        bytes(output/(name+"-stage.rgba"),f.stage.data(),f.stage.size()*4);
        bytes(output/(name+"-gui.rgba"),f.composite.data(),f.composite.size()*4);
        bytes(output/(name+"-pose.f32le"),f.actual_pose.data(),f.actual_pose.size()*sizeof(CharacterMatrix));
        info<<name<<'\t'<<f.key<<'\t'<<f.seconds<<'\t'<<f.width<<'\t'<<f.height
            <<'\t'<<f.origin_bottom_left<<'\t'<<f.covered<<'\t'<<f.matched<<'\t'<<f.foreground;
        for(float x:f.eye)info<<'\t'<<x;
        for(float x:f.target)info<<'\t'<<x;
        for(float x:f.panel_rect)info<<'\t'<<x;
        info<<'\n';
    }
    info.close();Need(bool(info),"capture metadata write failed");
}
bool Test(const char* ordinary,const char* reviewed,const char* sha,const char* relocated,const char* foreign,const char* foreign_sha,std::vector<AcceptedCapture>* capture,bool scale_panel=false,bool scale_review=false,const char* const* feature=nullptr)
{
    std::string error;auto edit=NativeEditSession::Open(ordinary,error);Need(bool(edit),error);
    auto reference=OpenReviewedGenericCreatorV2(reviewed,sha,error);Need(bool(reference),error);
    const auto original=ReadNativeSourceFile(ordinary);const auto revision=edit->GeometryRevision();
    const auto descriptor_time=std::filesystem::last_write_time(std::filesystem::u8path(ordinary));
    const auto recipe_path=std::filesystem::u8path(ordinary).parent_path()/"navigation.recipe.json";
    const auto recipe_time=std::filesystem::last_write_time(recipe_path);const auto recipe_bytes=ReadNativeSourceFile(recipe_path);
    const auto selected_step=edit->SelectedStep();
    const auto recipe=edit->Project().recipe_sha256;const auto scene=edit->Project().scene_runtime_sha256;
    ImGui::CreateContext();
    struct Cleanup {~Cleanup(){ImGui::DestroyContext();}} cleanup;
    auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1440,900};
    EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;
    Need(gui.Initialize()&&workspace.Initialize()&&composite.Resize(1440,900),"actual Vulkan workspace initialize");
    std::string logged;bool panel_present=false;ImVec2 panel_center{},panel_lo{},panel_hi{};
    const auto draw=[&](bool log=false){
        ImGui::NewFrame();if(log)ImGui::LogToBuffer(0);workspace.Draw();
        if(log){logged=ImGui::GetCurrentContext()->LogBuffer.c_str();ImGui::LogFinish();}
        ImGui::Render();panel_present=false;
        const auto* state=workspace.GenericCreatorInspection();
        if(state&&state->Submitted()){
            const auto id=EditorImguiRenderer::TextureId(state->Target().Color(),true);
            unsigned scene_images=0;
            for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& cmd:list->CmdBuffer)if(cmd.ElemCount){
                // Same linear scene texture tag used by the ordinary
                // workspace; no second scene texture producer is visible.
                if((cmd.GetTexID()&(ImTextureID{1}<<16))!=0)++scene_images;
                if(cmd.GetTexID()!=id)continue;
                float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
                for(unsigned k=0;k<cmd.ElemCount;++k){const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                    x0=std::min(x0,v.pos.x);y0=std::min(y0,v.pos.y);x1=std::max(x1,v.pos.x);y1=std::max(y1,v.pos.y);}
                panel_present=x1>x0&&y1>y0;panel_center={(x0+x1)/2,(y0+y1)/2};panel_lo={x0,y0};panel_hi={x1,y1};
                const bool flip=bgfx::getCaps()->originBottomLeft;
                for(unsigned k=0;k<cmd.ElemCount;++k){const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+k]];
                    Need(std::abs(v.uv.x-(v.pos.x==x0?0.F:1.F))<1e-5F&&
                         std::abs(v.uv.y-(v.pos.y==y0?(flip?1.F:0.F):(flip?0.F:1.F)))<1e-5F,
                         "actual ImGui image UV orientation mismatch");}

            }
            Need(scene_images==1&&panel_present,"exactly one active generic inspection scene texture");
        }
        bgfx::setViewFrameBuffer(4,composite.Framebuffer());
        const bool result=gui.Submit(*ImGui::GetDrawData(),4,1440,900);const auto completed=bgfx::frame();
        if(result&&(scale_review||feature))workspace.ProcessEnvironmentRevisionAfterFrame(completed);return result;
    };
    const auto mouse=[&](SDL_EventType t,ImVec2 p,Uint8 button=SDL_BUTTON_LEFT){
        SDL_Event e{};e.type=t;
        if(t==SDL_EVENT_MOUSE_MOTION){e.motion.windowID=1;e.motion.x=p.x;e.motion.y=p.y;}
        else {e.button.windowID=1;e.button.button=button;e.button.x=p.x;e.button.y=p.y;}
        return QueueEditorInput(e,1)&&draw();
    };
    const auto click=[&](ImVec2 p){return mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();};
    const auto click_item=[&](ImGuiWindow* window,const char* label,bool menu_bar=false){
        if(!window||!window->Active)return false;
        const auto old=io.MousePos;
        const auto id=menu_bar?ImHashStr(label,0,ImHashStr("##MenuBar",0,window->ID)):window->GetID(label);
        ImGui::DebugLocateItem(id);
        if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){std::cerr<<"Cannot locate "<<label<<'\n';return false;}
        float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
        const auto p=window->Pos,q=ImVec2{p.x+window->Size.x,p.y+window->Size.y};
        for(const auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer){
            if((v.col&0xffffffU)!=0xff00U||v.pos.x<p.x-4||v.pos.y<p.y-4||v.pos.x>q.x+4||v.pos.y>q.y+4||
                (std::abs(v.pos.x-old.x)<4&&std::abs(v.pos.y-old.y)<4))continue;
            x0=std::min(x0,v.pos.x);y0=std::min(y0,v.pos.y);x1=std::max(x1,v.pos.x);y1=std::max(y1,v.pos.y);
        }
        return x1>x0&&y1>y0&&click({(x0+x1)*.5F,(y0+y1)*.5F});
    };
    const auto modal=[](){return ImGui::FindWindowByName("Reviewed Generic Rig");};
    const auto top=[](){return ImGui::FindWindowByName("Fate Creator - Reviewed Generic Rig");};
    const auto stage=[]()->ImGuiWindow*{
        for(auto* w:ImGui::GetCurrentContext()->Windows)if(w->Active&&std::string_view(w->Name).find("Generic inspection stage")!=std::string_view::npos)return w;return nullptr;
    };
    const auto enter=[&](const char* label,const char* text){
        if(!click_item(modal(),label))return false;
        SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=text;
        return QueueEditorInput(e,1)&&draw()&&draw();
    };
    const auto request=[&](const char* source,const char* digest){
        if(!click_item(ImGui::FindWindowByName("##MainMenuBar"),"View",true))return false;
        const auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
        return !stack.empty()&&click_item(stack.back().Window,"Inspect Reviewed Generic Rig...")&&draw()&&modal()&&
            enter("##ReviewedGenericPath",source)&&enter("##ReviewedGenericSHA",digest)&&click_item(modal(),"Verify and inspect");
    };
    const auto unchanged=[&]{
        return ReadNativeSourceFile(ordinary)==original&&ReadNativeSourceFile(recipe_path)==recipe_bytes&&
            std::filesystem::last_write_time(std::filesystem::u8path(ordinary))==descriptor_time&&
            std::filesystem::last_write_time(recipe_path)==recipe_time&&edit->GeometryRevision()==revision&&edit->SelectedStep()==selected_step&&
            edit->Project().recipe_sha256==recipe&&edit->Project().scene_runtime_sha256==scene&&!edit->IsDirty()&&!workspace.PlayRequested();
    };
    const auto state=[&]()->const EditorGenericCreatorInspection&{
        auto* s=workspace.GenericCreatorInspection();Need(s&&s->Active()&&s->Submitted()&&panel_present,"actual reviewed stage texture present in ImGui");
        Need(s->Owner()->Source().project_sha256==sha&&s->Owner()->Source().dependency_sha256.size()==10,"exact retained owner");
        Need(!workspace.CanPlay()&&unchanged(),"ordinary mutation or play while inspecting");
        return *s;
    };
    const auto selected=[&](int k){
        const auto& s=state();const auto& f=k<0?reference->Bind():reference->Keys()[static_cast<std::size_t>(k)];
        const auto actual=s.Renderer()->SnapshotCharacterPublishedPose();
        Need(s.SelectedKey()==k&&actual&&*actual==f.pose,"actual rendered published pose differs from independently reopened typed witness");
        const auto w=s.Target().Width(),h=s.Target().Height();
        for(const auto& r:f.skin)for(const auto& p:r.positions){
            const auto uv=s.Renderer()->ProjectViewport(w,h,p);
            Need(uv&&(*uv)[0]>0&&(*uv)[0]<1&&(*uv)[1]>0&&(*uv)[1]<1,"actual matrix fit clipped a skin vertex");
        }
    };
    const auto read=[&](bool verify_composite=false,bool retain=false,const SceneViewportTarget* override_target=nullptr){
        const auto& s=state();const auto& stage_target=override_target?*override_target:s.Target();
        const auto w=stage_target.Width(),h=stage_target.Height();
        auto tex=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
        Need(bgfx::isValid(tex),"actual stage readback allocation");
        bgfx::blit(5,{.handle=tex},{.handle=stage_target.Color()});bgfx::frame();
        Pixels out(std::size_t(w)*h);const auto ready=bgfx::read({.handle=tex},out.data());
        if(ready!=UINT32_MAX){unsigned n=0;while(bgfx::frame()<ready&&++n<32){}Need(n<32,"bounded readback completion");}
        bgfx::destroy(tex);Need(ready!=UINT32_MAX,"actual stage readback");
        const auto clear=out.front();unsigned count=0;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)if(out[std::size_t(y)*w+x]!=clear){
            ++count;Need(x>0&&x+1<w&&y>0&&y+1<h,"fit stage foreground clipped border");
        }
        Need(count>100,"actual rendered stage non-background silhouette");
        if(verify_composite){
            // Verify actual rendered stage texels are visible inside the real
            // GUI composite, not only a matching texture handle. Initial
            // panel dimensions match the 1440x900 native test target.
            Need(io.DisplaySize.x==1440&&io.DisplaySize.y==900,"matched composite fixture dimensions");
            auto panel=bgfx::createTexture2D(1440,900,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_READ_BACK|BGFX_TEXTURE_BLIT_DST);
            Need(bgfx::isValid(panel),"composite readback allocation");
            bgfx::blit(5,{.handle=panel},{.handle=composite.Color()});bgfx::frame();
            Pixels composed(1440*900);const auto done=bgfx::read({.handle=panel},composed.data());
            if(done!=UINT32_MAX){unsigned n=0;while(bgfx::frame()<done&&++n<32){}Need(n<32,"bounded composite readback completion");}
            bgfx::destroy(panel);Need(done!=UINT32_MAX,"actual GUI composite readback");
            const auto encode=[](unsigned byte){const float v=byte/255.F;return int(std::lround(255.F*(v<=.0031308F?12.92F*v:1.055F*std::pow(v,1.F/2.4F)-.055F)));};
            unsigned covered=0,matched=0;
            // Sample only homogeneous interior texels to avoid integer
            // pixel-center rounding at triangle/texture edges.
            for(int y=int(std::ceil(panel_lo.y))+2;y<int(panel_hi.y)-2;++y)
                for(int x=int(std::ceil(panel_lo.x))+2;x<int(panel_hi.x)-2;++x){
                    const float u=(x+.5F-panel_lo.x)/(panel_hi.x-panel_lo.x),v=(y+.5F-panel_lo.y)/(panel_hi.y-panel_lo.y);
                    const int sx=int(u*w),sy=int((bgfx::getCaps()->originBottomLeft?1.F-v:v)*h);
                    if(sx<1||sy<1||sx+1>=w||sy+1>=h||x<0||x>=1440||y<0||y>=900)continue;
                    const auto base=out[std::size_t(sy)*w+sx];if(base==clear||((base>>24)&255U)!=255U)continue;
                    bool homogeneous=true;for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i)
                        homogeneous&=out[std::size_t(sy+j)*w+sx+i]==base;
                    if(!homogeneous)continue;
                    ++covered;const auto actual=composed[std::size_t(y)*1440+x];bool same=true;
                    for(unsigned c=0;c<3;++c)same&=std::abs(int((actual>>(8*c))&255U)-encode((base>>(8*c))&255U))<=2;
                    matched+=same;
                }
            Need(covered>50&&matched*100U>=covered*95U,"actual GUI composite differs from stage transfer/orientation");
            if(retain&&capture){
                const auto& camera=s.Renderer()->CurrentCamera();const auto key=s.SelectedKey();
                const auto pose=s.Renderer()->SnapshotCharacterPublishedPose();Need(pose.has_value(),"capture actual pose not published");
                AcceptedCapture f;f.key=key;f.seconds=key<0?0.F:s.Owner()->Keys()[static_cast<std::size_t>(key)].seconds;
                f.width=w;f.height=h;f.covered=covered;f.matched=matched;f.foreground=count;
                f.origin_bottom_left=bgfx::getCaps()->originBottomLeft;f.eye=camera.eye;f.target=camera.target;
                f.panel_rect={panel_lo.x,panel_lo.y,panel_hi.x,panel_hi.y};f.actual_pose=*pose;
                f.stage=out;f.composite=std::move(composed);capture->push_back(std::move(f));
            }
        }
        return out;
    };
    const auto diff=[](const Pixels& a,const Pixels& b){Need(a.size()==b.size(),"matched viewport dimensions");
        std::size_t n=0;for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;};
    Need(draw()&&draw()&&draw()&&unchanged(),"initial ordinary workspace");
    const auto camera=workspace.ObservationCamera();
    const bool was_playable=workspace.CanPlay();
    Need(request(reviewed,std::string(64,'0').c_str())&&draw(true),"actual wrong reviewed digest interaction");
    Need(logged.find("Inspection refused")!=std::string::npos&&!workspace.GenericCreatorInspection()->Active()&&unchanged(),"wrong digest opened inspection");
    Need(click_item(modal(),"Cancel")&&draw(),"cancel refusal");
    if(!feature){
    Need(request(foreign,foreign_sha)&&draw(true),"actual rehashed foreign semantic plan interaction");
    Need(logged.find("unknown stable ID")!=std::string::npos&&!workspace.GenericCreatorInspection()->Active()&&unchanged(),"reviewed foreign plan unexpectedly admitted");
    Need(click_item(modal(),"Cancel")&&draw(),"cancel semantic refusal");
    }
    Need(request(reviewed,sha)&&draw()&&draw(true),"actual reviewed inspection action");
    Need(logged.find("Deform bones: 18 | Semantic groups: 7")!=std::string::npos&&logged.find("TailAccent")!=std::string::npos&&
        logged.find("wing-a | wing | root WingA")!=std::string::npos&&logged.find("No production admission")!=std::string::npos,"actual semantic hierarchy/read-only text");
    selected(-1);auto bind=read(true,capture!=nullptr);
    // Real SDL shortcuts used by the ordinary editor. The private
    // inspection Draw must never process them. Play is a menu/button,
    // not a keyboard shortcut in this baseline; assert no ordinary Run
    // menu/scene producer and blocked CanPlay/PlayRequested instead.
    const auto key=[&](SDL_Scancode scan,SDL_Keycode keycode,SDL_Keymod mod){
        SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.windowID=1;e.key.scancode=scan;e.key.key=keycode;e.key.mod=mod;
        if(!QueueEditorInput(e,1)||!draw())return false;
        e.type=SDL_EVENT_KEY_UP;e.key.mod=SDL_KMOD_NONE;return QueueEditorInput(e,1)&&draw();
    };
#ifdef FATE_TEST_GENERIC_FEATURE_PREVIEW
    if(feature){
        namespace fs=std::filesystem;using J=nlohmann::json;
        const std::array<std::string,3> groups{"grasp-a","tail","wing-a"};
        const std::array<fs::path,3> paths{fs::u8path(feature[0]),fs::u8path(feature[2]),fs::u8path(reviewed)};
        const std::array<std::string,3> pins{feature[1],feature[3],sha};
        const auto popup=[](){return ImGui::FindWindowByName("Independent generic feature motion");};
        const auto button=[&](const char* label){return click_item(popup(),label)&&draw(true);};
        const auto field=[&](const char* name,const std::string& value){
            if(!click_item(popup(),name)||!key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_CTRL))return false;
            SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value.c_str();
            return QueueEditorInput(e,1)&&draw()&&key(SDL_SCANCODE_RETURN,SDLK_RETURN,SDL_KMOD_NONE)&&draw();
        };
        const auto fill=[&](unsigned i){
            const auto n=std::to_string(i+1);
            return field(("Group "+n).c_str(),groups[i])&&field(("Project "+n).c_str(),paths[i].string())&&
                field(("Reviewed SHA "+n).c_str(),pins[i]);
        };
        const auto elapsed=[&](unsigned i,const char* text){return field(("Elapsed seconds "+std::to_string(i+1)).c_str(),text);};
        Need(click_item(stage(),"45 degrees")&&draw(),"Actual known oblique feature camera.");
        // Explicit operator zoom out before private fixed-camera review.
        Need(mouse(SDL_EVENT_MOUSE_MOTION,panel_center),"Actual feature camera hover.");
        SDL_Event wheel{};wheel.type=SDL_EVENT_MOUSE_WHEEL;wheel.wheel.windowID=1;wheel.wheel.y=-1;
        Need(QueueEditorInput(wheel,1)&&draw()&&draw(),"Actual user-controlled zoom out.");
        const auto original_camera=state().Renderer()->CurrentCamera();
        const auto old_handle=state().UnscaledTarget().Color().idx;
        const auto old_pose=state().UnscaledRenderer()->SnapshotCharacterPublishedPose();
        const auto old_pixels=read();
        Need(click_item(stage(),"Review independent feature motion...")&&draw()&&popup()&&popup()->Active,
            "Actual independent feature modal.");
        const auto check=[&](std::string_view label,std::span<const float> times,bool record=true){
            std::vector<NativeGenericFeatureComposition::Selection> selection;
            std::vector<NativeGenericFeatureComposition::Clock> clocks;
            for(std::size_t i=0;i<times.size();++i){selection.push_back({groups[i],paths[i],pins[i]});clocks.push_back({groups[i],times[i]});}
            NativeGenericFeatureComposition oracle;
            Need(oracle.Configure(selection,error)&&oracle.MatchesInspectionSource(*reference)&&oracle.Sample(clocks,error),error);
            const auto& s=state();const auto pose=s.Renderer()->SnapshotCharacterPublishedPose();
            const auto& c=s.Renderer()->CurrentCamera();
            Need(s.FeatureReviewAccepted()&&s.FeatureReviewCount()==times.size()&&pose&&*pose==oracle.Current()->pose&&
                std::ranges::equal(s.FeatureReviewPublishedSkin(),oracle.Current()->skin[0].positions)&&
                c.eye==original_camera.eye&&c.target==original_camera.target&&c.follow==original_camera.follow&&!c.stereo&&!original_camera.stereo&&
                s.Target().Width()==s.UnscaledTarget().Width()&&s.Target().Height()==s.UnscaledTarget().Height()&&
                s.UnscaledTarget().Color().idx==old_handle&&s.UnscaledRenderer()->SnapshotCharacterPublishedPose()==old_pose&&
                diff(old_pixels,read(false,false,&s.UnscaledTarget()))==0&&unchanged(),"Actual feature pose, all indexed skin and fixed camera; old target retained.");
            for(std::size_t i=0;i<times.size();++i)Need(s.FeatureReviewElapsed(groups[i])==times[i],"Exact independent accepted elapsed clocks.");
            if(record){
                J j;j["label"]=std::string(label);j["clocks"]=J::object();
                for(std::size_t i=0;i<times.size();++i)j["clocks"][groups[i]]=times[i];
                j["pose"]=*pose;j["skin"]=std::vector<std::array<float,3>>(s.FeatureReviewPublishedSkin().begin(),s.FeatureReviewPublishedSkin().end());
                std::cout<<"GenericFeatureFrame,"<<j.dump()<<'\n';
            }
            return read();
        };
        Need(button("2 features")&&fill(0)&&fill(1)&&elapsed(0,"0")&&elapsed(1,"0")&&button("Apply feature preview"),
            "Actual independent two-feature neutral configuration.");
        (void)check("two-zero",std::array{0.F,0.F});
        Need(elapsed(0,"0.25")&&elapsed(1,"0.5")&&button("Apply feature preview"),
            "Actual two independently timed features.");
        (void)check("two",std::array{.25F,.5F});
        Need(button("3 features")&&fill(2)&&elapsed(2,"0.75")&&button("Apply feature preview"),
            "Actual three independently timed features.");
        const std::array mixed_times{.25F,.5F,.75F};
        const auto mixed=check("mixed",mixed_times);
        std::array<std::size_t,3> changed{};
        const std::array<const char*,3> values{"0.25","0.5","0.75"};
        for(unsigned i=0;i<3;++i){
            auto times=mixed_times;times[i]=0.F;
            Need(elapsed(i,"0")&&button("Apply feature preview"),"Actual reset one feature clock.");
            changed[i]=diff(mixed,check("reset-"+groups[i],times));
            Need(elapsed(i,values[i])&&button("Apply feature preview")&&diff(mixed,check("restored",mixed_times,false))==0,
                "Actual exact matched mixed return after independent reset.");
        }
        Need(std::ranges::count_if(changed,[](auto n){return n>=16;})>=2,"Actual independently visible feature deltas: at least two >=16 pixels.");
        std::cout<<"GenericFeaturePixels,"<<changed[0]<<','<<changed[1]<<','<<changed[2]<<'\n';
        Need(elapsed(0,"0")&&elapsed(1,"0")&&elapsed(2,"0")&&button("Apply feature preview"),"Actual all three zero clocks.");
        (void)check("zero",std::array{0.F,0.F,0.F});
        Need(elapsed(0,values[0])&&elapsed(1,values[1])&&elapsed(2,values[2])&&button("Apply feature preview")&&
            diff(mixed,check("restored",mixed_times,false))==0,"Actual restored mixed reference.");
        const auto retained=state().Target().Color().idx;
        const auto refused=[&](std::string_view reason){
            Need(button("Apply feature preview")&&logged.find(reason)!=std::string::npos&&state().Target().Color().idx==retained&&
                diff(mixed,check("retained",mixed_times,false))==0,"Actual refusal retains accepted independent feature preview.");
        };
        Need(field("Group 1","not-an-actual-feature"),"Actual invalid semantic group draft.");refused("exact reviewed semantic group");
        Need(field("Group 1",groups[0])&&field("Reviewed SHA 1",std::string(64,'0')),"Actual invalid reviewed SHA draft.");refused("digest");
        Need(field("Reviewed SHA 1",pins[0])&&elapsed(1,"-1"),"Actual negative elapsed draft.");refused("nonnegative");
        Need(elapsed(1,values[1])&&field("Project 3",foreign)&&field("Reviewed SHA 3",foreign_sha),"Actual foreign semantic source draft.");
        refused("exact reviewed asset/material/semantic rig");
        Need(button("1 feature")&&field("Group 1",groups[2])&&field("Project 1",foreign)&&
            field("Reviewed SHA 1",foreign_sha)&&elapsed(0,"0.75"),"Actual independently valid foreign rig alone.");
        refused("Feature source does not match the exact active reviewed rig");
        Need(button("3 features")&&fill(0)&&elapsed(0,values[0])&&
            field("Project 3",paths[2].string())&&field("Reviewed SHA 3",pins[2]),"Restore actual exact reviewed input fields.");
        std::vector<bgfx::TextureHandle> occupied;const auto cap=bgfx::getCaps()->limits.maxTextures;
        Need(cap>0&&cap<=8192,"Bounded actual backend texture capacity.");
        struct Release{std::vector<bgfx::TextureHandle>& h;~Release(){for(auto t:h)bgfx::destroy(t);}} release{occupied};
        for(unsigned i=0;i<cap;++i){auto tex=bgfx::createTexture2D(1,1,false,1,bgfx::TextureFormat::RGBA8);if(!bgfx::isValid(tex))break;occupied.push_back(tex);}
        Need(!occupied.empty()&&occupied.size()<cap,"Actual feature preview resource exhaustion.");
        Need(button("Apply feature preview")&&(logged.find("candidate renderer refused")!=std::string::npos||
            logged.find("candidate native viewport submission refused")!=std::string::npos||
            logged.find("candidate native readback allocation refused")!=std::string::npos)&&
            state().Target().Color().idx==retained&&unchanged(),"Actual candidate resource refusal retains accepted owner.");
        for(auto tex:occupied)bgfx::destroy(tex);occupied.clear();for(unsigned i=0;i<4;++i)bgfx::frame();
        Need(diff(mixed,check("retained",mixed_times,false))==0,"Actual post-drain retained exact feature pixels.");
        Need(button("Close feature preview")&&draw()&&draw()&&!state().FeatureReviewBusy()&&
            state().Target().Color().idx==old_handle&&diff(old_pixels,read())==0&&unchanged(),"Actual close returns retained original review viewport.");
        Need(click_item(top(),"Close inspection")&&draw()&&draw()&&workspace.CanPlay()==was_playable&&
            workspace.ObservationCamera().eye==camera.eye&&workspace.ObservationCamera().target==camera.target&&unchanged(),
            "Actual restored ordinary workspace.");
        bgfx::resetView(4);std::cout<<"ACTUAL_GENERIC_FEATURE_PREVIEW_UI no writes, actual selected native frames and distinct independent visible clocks.\\n";return true;
    }
#endif
#ifdef FATE_TEST_GENERIC_SCALE_PANEL
    if(scale_panel){
        namespace fs=std::filesystem;
        const auto project=fs::u8path(reviewed),root=project.parent_path(),base=root.parent_path();
        const auto output=base/"scale-ui.fate-display-scale.json",stale_output=base/"stale-ui.fate-display-scale.json";
        const auto wrapper=root/"semantics/rig-semantics.json";
        const auto sentinel=base/"scale-ui-disposable.txt";
        constexpr std::string_view sentinel_bytes="Fate generic scale UI disposable fixture v1";
        constexpr std::string_view project_pin="20d1478dc6b02222ec92deb09b7eec08ea94d37654858660916eddad6c770032";
        constexpr std::string_view wrapper_pin="c773b3ae1c0de0bf4e8c35d8eb2e1d2dc3e815573013842e498acf0726d75242";
        const auto hash=[](std::string_view bytes){return picosha2::hash256_hex_string(bytes.begin(),bytes.end());};
        const auto canonical_single=[&](const fs::path& p){return fs::is_regular_file(fs::symlink_status(p))&&fs::canonical(p)==p&&fs::hard_link_count(p)==1;};
        Need(base.filename().string().starts_with("fate-v2-generic-semantic-")&&base.parent_path()==fs::canonical(fs::temp_directory_path())&&
             root==base/"source"&&project==root/"project.json"&&fs::canonical(base)==base&&
             canonical_single(project)&&canonical_single(wrapper)&&canonical_single(sentinel)&&
             ReadNativeSourceFile(sentinel)==sentinel_bytes&&std::string_view(sha)==project_pin&&hash(ReadNativeSourceFile(project))==project_pin&&
             reference->Source().dependency_sha256.at("semantics/rig-semantics.json")==wrapper_pin&&hash(ReadNativeSourceFile(wrapper))==wrapper_pin&&
             !fs::exists(fs::symlink_status(output))&&!fs::exists(fs::symlink_status(stale_output)),
             "Scale UI requires exact canonical disposable generated source and fresh outputs.");
        const auto info=[]()->ImGuiWindow*{
            for(auto* w:ImGui::GetCurrentContext()->Windows)if(w->Active&&std::string_view(w->Name).find("Generic rig information")!=std::string_view::npos)return w;
            return nullptr;
        };
        const auto hit=[&](ImGuiWindow* w,ImGuiID id,bool diagnostic=false){
            if(!w||!w->Active){if(diagnostic)std::cerr<<"Scale target window inactive: "<<id<<'\n';return false;}
            const auto previous=io.MousePos;
            ImGui::DebugLocateItem(id);
            if(!draw()||ImGui::GetCurrentContext()->DebugLocateId!=0){
                if(diagnostic)std::cerr<<"Scale target debug locator unresolved: "<<w->Name<<" id="<<id<<'\n';
                return false;
            }
            // ImGui Selectable spans WorkRect plus half spacing, and the
            // actual debug locator expands the item's rectangle 3 px.
            // Its border may be outside InnerClipRect; collect the real
            // enclosing rectangle first, then intersect the clickable area.
            float x0=INFINITY,y0=INFINITY,x1=-INFINITY,y1=-INFINITY;
            const auto lo=w->Pos,hi=ImVec2{lo.x+w->Size.x,lo.y+w->Size.y};
            for(const auto* list:ImGui::GetDrawData()->CmdLists)if(list==ImGui::GetForegroundDrawList(w))
                for(const auto& v:list->VtxBuffer)if((v.col&0xffffffU)==0xff00U&&
                    v.pos.x>=lo.x-8.F&&v.pos.x<=hi.x+8.F&&v.pos.y>=lo.y-8.F&&v.pos.y<=hi.y+8.F&&
                    (std::abs(v.pos.x-previous.x)>=4||std::abs(v.pos.y-previous.y)>=4)){
                    x0=std::min(x0,v.pos.x);y0=std::min(y0,v.pos.y);x1=std::max(x1,v.pos.x);y1=std::max(y1,v.pos.y);}
            const auto clip=w->InnerClipRect;
            const float left=std::max(x0+3.F,clip.Min.x+1.F),right=std::min(x1-3.F,clip.Max.x-1.F);
            const float upper=std::max(y0+3.F,clip.Min.y+1.F),lower=std::min(y1-3.F,clip.Max.y-1.F);
            if(!(right>left&&lower>upper)){
                if(diagnostic)std::cerr<<"Scale target no visible locator intersection: "<<w->Name<<" id="<<id
                    <<" rect="<<x0<<','<<y0<<','<<x1<<','<<y1<<" clip="<<clip.Min.x<<','<<clip.Min.y<<','<<clip.Max.x<<','<<clip.Max.y<<'\n';
                return false;
            }
            const auto mid=(upper+lower)*.5F;
            const ImVec2 pts[]={{left+.2F*(right-left),mid},{(left+right)*.5F,mid},{left+.8F*(right-left),mid},
                {left+.2F*(right-left),upper+.25F*(lower-upper)},{left+.2F*(right-left),lower-.25F*(lower-upper)}};
            for(auto p:pts){
                if(!mouse(SDL_EVENT_MOUSE_MOTION,p))return false;
                auto& g=*ImGui::GetCurrentContext();
                if(diagnostic)std::cerr<<"Scale option probe window="<<(g.HoveredWindow?g.HoveredWindow->Name:"none")
                    <<" expected="<<w->Name<<" hovered="<<g.HoveredId<<" target="<<id<<" disabled="<<g.HoveredIdIsDisabled<<'\n';
                if(g.HoveredWindow!=w||g.HoveredId!=id||g.HoveredIdIsDisabled)continue;
                return mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,p)&&draw();
            }
            return false;
        };
        const auto scroll=[&](float delta){
            auto* w=info();if(!w)return false;const auto r=w->InnerRect;
            if(!mouse(SDL_EVENT_MOUSE_MOTION,{r.Max.x-12.F,r.Min.y+20.F}))return false;
            SDL_Event e{};e.type=SDL_EVENT_MOUSE_WHEEL;e.wheel.windowID=1;e.wheel.y=delta;
            return QueueEditorInput(e,1)&&draw()&&draw();
        };
        const auto locate=[&](auto id){
            for(int i=0;i<80;++i){auto* w=info();if(!w)return false;if(hit(w,id(w)))return true;
                if(i==0){if(!scroll(40))return false;}
                else if(w->Scroll.y>=w->ScrollMax.y-1.F||!scroll(-.5F))return false;}
            return false;
        };
        const auto button=[&](const char* label){return locate([&](ImGuiWindow* w){return w->GetID(label);});};
        const auto text=[&](const char* value){
            if(!key(SDL_SCANCODE_A,SDLK_A,SDL_KMOD_CTRL))return false;
            SDL_Event e{};e.type=SDL_EVENT_TEXT_INPUT;e.text.windowID=1;e.text.text=value;
            return QueueEditorInput(e,1)&&draw()&&key(SDL_SCANCODE_RETURN,SDLK_RETURN,SDL_KMOD_NONE)&&draw();
        };
        const auto field=[&](const char* label,const std::string& value){return button(label)&&text(value.c_str());};
        const auto component=[&](int row,int axis,const char* value){
            return locate([&](ImGuiWindow* w){
                auto id=ImHashData(&row,sizeof(row),w->ID);id=ImHashStr("XYZ scale",0,id);
                id=ImHashData(&axis,sizeof(axis),id);return ImHashStr("",0,id);
            })&&text(value);
        };
        const auto says=[&](std::string_view needle){
            for(int i=0;i<80;++i){
                if(!draw(true))return false;
                if(logged.find(needle)!=std::string::npos)return true;
                auto* w=info();if(!w)return false;
                if(i==0){if(!scroll(40.F))return false;}
                else if(w->Scroll.y>=w->ScrollMax.y-1.F||!scroll(-.5F))return false;
            }
            return false;
        };
        Need(click_item(stage(),"Key 3")&&draw(), "Actual unscaled reviewed midpoint key.");selected(2);
        const auto pixels=read();
        const auto exact_stage=[&](){selected(2);return diff(pixels,read())==0&&unchanged();};
        Need(button("Local unsigned display-scale authoring")&&button("Create local unsigned scale layer")&&
             button("Reviewed semantic branch"),"Actual scale panel/branch combo.");
        Need(draw(true),"Actual semantic branch popup log.");
        const auto& stack=ImGui::GetCurrentContext()->OpenPopupStack;
        Need(!stack.empty()&&stack.back().Window&&stack.back().Window->Active,
             "Actual semantic branch popup not active.");
        auto* popup=stack.back().Window;const auto option=popup->GetID("wing-a");
        Need(logged.find("wing-a")!=std::string::npos,"Actual eligible wing-a option not drawn.");
        std::cerr<<"Scale branch popup="<<popup->Name<<" id="<<option<<" visible="<<popup->InnerClipRect.GetWidth()<<'x'<<popup->InnerClipRect.GetHeight()<<'\n';
        Need(hit(popup,option,true)&&draw(true),"Actual enabled wing-a option did not receive click.");
        Need(ImGui::GetCurrentContext()->OpenPopupStack.empty(),"Actual semantic branch popup did not close after selection.");
        std::string compact;for(unsigned char ch:logged)if(!std::isspace(ch))compact.push_back(static_cast<char>(ch));
        if(compact.find("{wing-a}Reviewedsemanticbranch")==std::string::npos)std::cerr<<"Scale actual selected preview log: "<<logged<<'\n';
        Need(compact.find("{wing-a}Reviewedsemanticbranch")!=std::string::npos,"Actual wing-a selected branch preview not drawn.");
        Need(button("Validate all five keys")&&exact_stage(),"Actual neutral CPU validation retains unscaled stage.");
        Need(component(2,0,"1.1")&&component(2,1,"0.9")&&component(2,2,"1.05")&&
             button("Validate all five keys")&&says("Changed keys: 1")&&exact_stage(),"Actual independent XYZ key and CPU validation.");
        Need(button("Local Undo")&&says("Changed keys: 0")&&exact_stage()&&button("Local Redo")&&
             says("Changed keys: 1")&&exact_stage(),"Actual nonempty local Undo/Redo; unscaled stage exact.");
        if(scale_review){
            // Independent CPU oracle using the actual source owner and exact
            // authored local XYZ values, not a workspace preview getter.
            auto local=NativeGenericDisplayScaleDraft::OpenSource(project,sha,error);Need(bool(local),error);
            NativeGenericDisplayScaleDraft::Scales scales;scales.fill({1.F,1.F,1.F});scales[2]={1.1F,.9F,1.05F};
            const auto evaluation=local->Evaluate("wing-a",scales,error);Need(bool(evaluation),error);
            Need(evaluation->affected_vertices==9&&evaluation->unaffected_vertices==45&&evaluation->changed_frames==1,
                "Exact existing independent generic branch ownership.");
            const auto actual_pair=[&](int k,bool visible){
                const auto old_handle=state().UnscaledTarget().Color().idx;
                const auto old_pose=state().UnscaledRenderer()->SnapshotCharacterPublishedPose();
                const auto old_pixels=read();
                Need(click_item(stage(),"Review validated branch deformation")&&draw()&&state().ScaleReviewActive()&&
                    !state().ShowingScaledReview(),"Actual completed independent A/B review.");
                const auto check=[&](const NativeReviewedGenericFrame& f,bool scaled){
                    const auto& s=state();const auto pose=s.Renderer()->SnapshotCharacterPublishedPose();
                    Need(s.ShowingScaledReview()==scaled&&s.SelectedKey()==k&&pose&&*pose==f.pose&&
                        std::ranges::equal(s.ScaleReviewPublishedSkin(),f.skin.front().positions)&&
                        s.UnscaledTarget().Color().idx==old_handle&&s.UnscaledRenderer()->SnapshotCharacterPublishedPose()==old_pose&&
                        diff(old_pixels,read(false,false,&s.UnscaledTarget()))==0&&unchanged(),
                        "Exact actual renderer pose and all 54 base-stream points; original accepted owner/pixels retained.");
                };
                check(reference->Keys()[k],false);
                const auto aw=state().Target().Width(),ah=state().Target().Height();
                const auto a_handle=state().Target().Color().idx;const auto cam_a=state().Renderer()->CurrentCamera();
                const auto a_pixels=read();
                Need(click_item(stage(),"B: validated scaled")&&draw(),"Actual explicit B selection.");
                check(evaluation->frames[k],true);
                const auto& camera=state().Renderer()->CurrentCamera();
                Need(state().Target().Color().idx!=a_handle&&state().Target().Width()==aw&&state().Target().Height()==ah&&
                    camera.eye==cam_a.eye&&camera.target==cam_a.target&&camera.follow==cam_a.follow&&!camera.stereo&&!cam_a.stereo,
                    "Actual independent matched A/B native camera and raster.");
                const auto delta=diff(a_pixels,read());
                Need(visible?delta>=16:delta==0,"Actual nontrivial scale pixels or exact neutral endpoint.");
                std::cout<<"GenericScaleReviewPixels,"<<k<<','<<delta<<'\n';
                Need(click_item(stage(),"A: reviewed unscaled")&&draw(),"Actual explicit A return.");
                check(reference->Keys()[k],false);
                Need(state().Target().Color().idx==a_handle&&diff(a_pixels,read())==0,"Actual exact retained A pixels.");
                Need(click_item(stage(),"Close scale review")&&draw()&&draw()&&!state().ScaleReviewActive()&&
                    state().UnscaledTarget().Color().idx==old_handle&&diff(old_pixels,read())==0&&unchanged(),
                    "Actual close retains exact old unscaled viewport and source.");
            };
            actual_pair(2,true);
            Need(click_item(stage(),"Key 1")&&draw(),"Actual reviewed neutral endpoint selection.");selected(0);
            actual_pair(0,false);
            Need(click_item(stage(),"Key 3")&&draw()&&exact_stage(),"Return to original unscaled midpoint.");
            // Invalid pending inputs cannot render or silently reuse the last
            // valid evaluation; no file written.
            Need(component(2,0,"1.9")&&button("Validate all five keys")&&says("Last valid CPU keys (not current input)")&&
                !state().CanReviewScale()&&!state().ScaleReviewActive()&&exact_stage(),"Actual stale unvalidated local input refusal.");
            Need(button("Discard unvalidated inputs")&&state().CanReviewScale()&&exact_stage(),"Explicit discard restores current validated draft.");
            // Real resource exhaustion, not an injected renderer failure.
            std::vector<bgfx::TextureHandle> occupied;
            const auto cap=bgfx::getCaps()->limits.maxTextures;Need(cap>0&&cap<=8192,"Bounded actual resource capacity.");
            struct Release{std::vector<bgfx::TextureHandle>& h;~Release(){for(auto t:h)bgfx::destroy(t);}} release{occupied};
            for(unsigned i=0;i<cap;++i){auto tex=bgfx::createTexture2D(1,1,false,1,bgfx::TextureFormat::RGBA8);
                if(!bgfx::isValid(tex))break;occupied.push_back(tex);}
            Need(!occupied.empty()&&occupied.size()<cap,"Actual texture handle exhaustion.");
            Need(click_item(stage(),"Review validated branch deformation")&&draw(true)&&!state().ScaleReviewActive()&&
                (logged.find("candidate renderer refused")!=std::string::npos||
                    logged.find("candidate native viewport submission refused")!=std::string::npos||
                    logged.find("candidate native readback allocation refused")!=std::string::npos)&&unchanged(),
                "Actual resource refusal preserves previous unscaled owner.");
            for(auto tex:occupied)bgfx::destroy(tex);occupied.clear();for(unsigned i=0;i<4;++i)bgfx::frame();
            Need(exact_stage()&&!fs::exists(output)&&!fs::exists(stale_output),"Actual drain retains old pixels and no saved layer.");
            // Outer close while a fresh A/B pair is active and the local
            // unsigned draft is dirty: keep editing first, then explicitly
            // discard and defer retirement at the completed host boundary.
            Need(click_item(stage(),"Review validated branch deformation")&&draw()&&state().ScaleReviewActive(),
                "Actual active scale review before dirty outer Close.");
            const auto active_handle=state().Target().Color().idx;const auto active_pixels=read();
            Need(click_item(top(),"Close inspection")&&draw(),"Actual dirty active scale review close confirmation.");
            auto* keep=ImGui::FindWindowByName("Discard unsaved scale layer and close inspection");
            Need(keep&&hit(keep,keep->GetID("Keep editing scale layer"))&&draw()&&state().ScaleReviewActive()&&
                state().Target().Color().idx==active_handle&&diff(active_pixels,read())==0&&unchanged(),
                "Actual Keep Editing retains the active borrowed-source pair.");
            Need(click_item(top(),"Close inspection")&&draw(),"Actual explicit outer close again while review active.");
            auto* discard=ImGui::FindWindowByName("Discard unsaved scale layer and close inspection");
            Need(discard&&hit(discard,discard->GetID("Discard and close inspection"))&&draw()&&draw()&&
                (!workspace.GenericCreatorInspection()||!workspace.GenericCreatorInspection()->Active())&&
                workspace.CanPlay()==was_playable&&workspace.ObservationCamera().eye==camera.eye&&
                workspace.ObservationCamera().target==camera.target&&unchanged(),
                "Actual discard local unsigned inputs and return to unchanged ordinary project.");
            bgfx::resetView(4);std::cout<<"ACTUAL_GENERIC_SCALE_REVIEW_UI no Save As, exact independently validated branch pose/skin and fixed matched A/B pixels.\\n";
            return true;
        }
        Need(!workspace.MayClose(),"Dirty local scale must refuse direct host close.");
        workspace.RequestClose();Need(draw()&&draw(),"Actual host close request routed to dirty scale modal.");
        auto* close_modal=ImGui::FindWindowByName("Discard unsaved scale layer and close inspection");
        Need(close_modal&&close_modal->Active&&hit(close_modal,close_modal->GetID("Keep editing scale layer"))&&draw()&&
             !workspace.MayClose()&&!workspace.DiscardRequested()&&exact_stage(),"Keep editing consumes real close request and retains unsaved layer.");
        Need(field("Fresh absolute layer path",output.string())&&button("Save As unsigned scale layer")&&
             says("Last saved unsigned SHA-256:")&&fs::is_regular_file(output)&&workspace.MayClose()&&exact_stage(),"Actual exclusive first unsigned layer Save As.");
        const auto layer=ReadNativeSourceFile(output),digest=hash(layer);
        Need(says(digest)&&button("Save As unsigned scale layer")&&says("Choose a fresh canonical standalone")&&
             ReadNativeSourceFile(output)==layer&&exact_stage(),"Actual occupied Save As refused; original layer retained.");
        Need(field("Saved unsigned layer path",output.string())&&field("Expected unsigned layer SHA-256",std::string(64,'0'))&&
             button("Open saved unsigned layer")&&says("Unsigned scale layer digest mismatch")&&exact_stage(),"Actual wrong layer digest refused.");
        Need(field("Expected unsigned layer SHA-256",digest)&&button("Open saved unsigned layer")&&says("Changed keys: 1")&&exact_stage(),"Actual saved layer reopened by explicit digest.");
        // Exact stale mutable challenge only on the independently generated
        // private fixture, with actual inode and byte ownership, same-size
        // whitespace. No path supplied for an arbitrary mutation.
        const auto raw=ReadNativeSourceFile(wrapper);const auto wrapper_stamp=fs::last_write_time(wrapper);auto changed=raw;
        const auto space=changed.find(' ');Need(space!=std::string::npos,"Exact stale wrapper whitespace.");changed[space]='\t';
        struct OwnedRestore{
            fs::path file;std::string raw,changed;struct stat identity{};fs::file_time_type stamp;bool modified=false;
            bool write(std::string_view expected,std::string_view next,bool arm=false){
                struct stat now{};if(::lstat(file.c_str(),&now)!=0||!S_ISREG(now.st_mode)||now.st_nlink!=1||
                    now.st_dev!=identity.st_dev||now.st_ino!=identity.st_ino||expected.size()!=next.size())return false;
                const int fd=::open(file.c_str(),O_RDWR|O_NOFOLLOW|O_CLOEXEC);if(fd<0)return false;
                struct stat f{};std::string bytes(expected.size(),'\0');
                const bool exact=::fstat(fd,&f)==0&&S_ISREG(f.st_mode)&&f.st_dev==identity.st_dev&&f.st_ino==identity.st_ino&&f.st_nlink==1&&
                    f.st_size==static_cast<off_t>(expected.size())&&::pread(fd,bytes.data(),bytes.size(),0)==static_cast<ssize_t>(bytes.size())&&bytes==expected;
                const bool written=exact&&::pwrite(fd,next.data(),next.size(),0)==static_cast<ssize_t>(next.size());
                // Arm after the full actual write, even if flush/readback
                // later fails. Rollback still requires exact owned bytes.
                if(written&&arm)modified=true;
                const bool ok=written&&::fsync(fd)==0&&::pread(fd,bytes.data(),bytes.size(),0)==static_cast<ssize_t>(bytes.size())&&bytes==next;
                ::close(fd);return ok;
            }
            ~OwnedRestore(){if(modified&&write(changed,raw)){std::error_code ec;fs::last_write_time(file,stamp,ec);}}
        };
        {
            Need(canonical_single(wrapper)&&canonical_single(project)&&canonical_single(sentinel)&&
                 ReadNativeSourceFile(sentinel)==sentinel_bytes&&hash(ReadNativeSourceFile(project))==project_pin&&
                 hash(raw)==wrapper_pin&&ReadNativeSourceFile(wrapper)==raw,"Exact stale source fixture before mutation.");
            OwnedRestore restore{wrapper,raw,changed,{},wrapper_stamp};
            Need(::lstat(wrapper.c_str(),&restore.identity)==0&&restore.write(raw,changed,true),"Owned stale fixture write.");
            Need(field("Fresh absolute layer path",stale_output.string()),"Actual stale Save As fresh path input.");
            Need(button("Save As unsigned scale layer"),"Actual stale Save As enabled button click.");
            // The wrapper has both a direct signed SHA and a closure SHA.
            // ReadVerified checks the direct SHA before AfterRead receives
            // the bytes, so this exact mutation must trigger the wrapper
            // checksum refusal, not the subsequent closure diagnostic.
            const bool refused=says("V2 generic rig wrapper checksum mismatch:");
            if(!refused)std::cerr<<"Scale stale expected wrapper refusal; last actual UI log: "<<logged<<'\n';
            Need(refused,"Actual stale reviewed wrapper checksum refusal displayed.");
            Need(logged.find(wrapper.string())!=std::string::npos,"Actual stale refusal names the mutated wrapper.");
            Need(!fs::exists(fs::symlink_status(stale_output)),"Actual stale Save As published no output.");
            Need(workspace.MayClose(),"Actual stale refusal keeps previously saved local layer clean.");
            Need(exact_stage(),"Actual stale refusal retains exact unscaled stage and ordinary workspace.");
        }
        Need(canonical_single(wrapper)&&ReadNativeSourceFile(wrapper)==raw&&fs::last_write_time(wrapper)==wrapper_stamp&&
             ReadNativeSourceFile(output)==layer,"Owned stale restore bytes/mtime and saved layer immutable.");
        Need(click_item(top(),"Close inspection")&&draw()&&draw()&&unchanged()&&workspace.CanPlay()==was_playable,"Close clean scale inspection; ordinary editor unchanged.");
        Need(request(relocated,sha)&&draw()&&draw(),"Actual cold relocated reviewed generic owner.");
        selected(-1);const auto cold_pixels=read();
        // The real inspection/controller is newly created, but the same
        // ImGui context retains its child-window tree header state across
        // close/reopen. Do not blindly click an already expanded header.
        constexpr const char* scale_header="Local unsigned display-scale authoring";
        const auto header_open=[&](){
            auto* w=info();Need(w&&w->Active,"Actual cold generic information panel active.");
            return w->StateStorage.GetInt(w->GetID(scale_header),0)!=0;
        };
        const bool retained_header=header_open();
        std::cerr<<"Scale cold header initially "<<(retained_header?"expanded":"collapsed")<<'\n';
        if(!retained_header)Need(button(scale_header),"Actual cold scale header expansion click.");
        Need(header_open(),"Actual cold scale header expanded.");
        Need(button("Create local unsigned scale layer"),"Actual cold fresh scale controller creation click.");
        Need(field("Saved unsigned layer path",output.string()),"Actual cold saved unsigned layer path input.");
        Need(field("Expected unsigned layer SHA-256",digest),"Actual cold expected unsigned layer digest input.");
        Need(button("Open saved unsigned layer"),"Actual cold saved unsigned layer open click.");
        const bool cold_changed=says("Changed keys: 1");
        if(!cold_changed)std::cerr<<"Scale cold expected validated one changed key; last actual UI log: "<<logged<<'\n';
        Need(cold_changed,"Actual cold relocated layer displays one changed key.");
        Need(says("Last saved unsigned SHA-256:")&&says(digest),"Actual cold relocated layer displays exact saved digest.");
        selected(-1);
        Need(diff(cold_pixels,read())==0&&unchanged()&&workspace.MayClose()&&hash(ReadNativeSourceFile(output))==digest,
             "Actual cold relocated layer retains unscaled stage, clean state, original layer and ordinary workspace.");
        Need(click_item(top(),"Close inspection")&&draw()&&unchanged(),"Close cold inspection.");
        bgfx::resetView(4);std::cout<<"SCALE_UI_UNSIGNED "<<digest<<'\n';return true;
    }
#endif
    const std::array<std::tuple<SDL_Scancode,SDL_Keycode,SDL_Keymod>,6> shortcuts{{
        {SDL_SCANCODE_S,SDLK_S,SDL_KMOD_CTRL},{SDL_SCANCODE_Z,SDLK_Z,SDL_KMOD_CTRL},
        {SDL_SCANCODE_Y,SDLK_Y,SDL_KMOD_CTRL},{SDL_SCANCODE_F8,SDLK_F8,SDL_KMOD_NONE},
        {SDL_SCANCODE_DELETE,SDLK_DELETE,SDL_KMOD_CTRL},
        {SDL_SCANCODE_N,SDLK_N,static_cast<SDL_Keymod>(SDL_KMOD_CTRL|SDL_KMOD_SHIFT)}}};
    for(const auto& [scan,code,mod]:shortcuts){
        Need(key(scan,code,mod)&&unchanged(),"active inspection leaked ordinary SDL shortcut");
        selected(-1);
    }
    const auto* ordinary_menu=ImGui::FindWindowByName("##MainMenuBar");
    Need((!ordinary_menu||!ordinary_menu->Active)&&!workspace.CanPlay()&&!workspace.PlayRequested(),"ordinary play controls present while inspecting");

    Need(click_item(stage(),"Key 3")&&draw(),"actual authored midpoint-key click");selected(2);auto mid=read();Need(diff(bind,mid)>20,"actual authored motion did not change stage pixels");
    Need(click_item(stage(),"Key 5")&&draw(),"actual loop key click");selected(4);auto end=read();
    Need(click_item(stage(),"Key 1")&&draw(),"actual first key click");selected(0);Need(diff(end,read())==0,"exact authored loop return in matched render");
    Need(click_item(stage(),"45 degrees")&&draw(),"actual 45 degree view");auto oblique=read(true,capture!=nullptr);Need(diff(end,oblique)>20,"actual camera view unchanged");
    Need(click_item(stage(),"+X")&&draw(),"actual side view");Need(diff(oblique,read())>20,"actual side view unchanged");
    Need(click_item(stage(),"-Z")&&draw(),"actual rear view");selected(0);(void)read();
    const auto eye=state().Renderer()->CurrentCamera().eye;
    auto p=panel_center;Need(mouse(SDL_EVENT_MOUSE_MOTION,p)&&mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,p,SDL_BUTTON_RIGHT)&&
        mouse(SDL_EVENT_MOUSE_MOTION,{p.x+25,p.y+12})&&mouse(SDL_EVENT_MOUSE_BUTTON_UP,{p.x+25,p.y+12},SDL_BUTTON_RIGHT)&&draw(),"actual right-drag orbit");
    Need(state().Renderer()->CurrentCamera().eye!=eye,"right drag did not change actual camera");
    const auto eye2=state().Renderer()->CurrentCamera().eye;
    SDL_Event wheel{};wheel.type=SDL_EVENT_MOUSE_WHEEL;wheel.wheel.windowID=1;wheel.wheel.y=-1;
    Need(QueueEditorInput(wheel,1)&&draw()&&draw()&&state().Renderer()->CurrentCamera().eye!=eye2,"actual wheel zoom");
    Need(click_item(stage(),"Fit all poses")&&draw(),"actual fit button");selected(0);
    // One actual resized panel, with full native matrix guard on all poses.
    io.DisplaySize={1000,740};Need(draw()&&draw(),"resized viewport");selected(0);(void)read();
    io.DisplaySize={1440,900};Need(draw()&&draw(),"restore panel size");
    // Exact retained source remains immutable even when the disposable
    // fixture bytes change. A new open, not the retained preview, must fail.
    const auto wrapper=std::filesystem::u8path(reviewed).parent_path()/"semantics/rig-semantics.json";
    const auto raw=ReadNativeSourceFile(wrapper);
    struct Restore {std::filesystem::path p;std::string bytes;~Restore(){std::ofstream f(p,std::ios::binary|std::ios::trunc);f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));}} restore{wrapper,raw};
    {std::ofstream f(wrapper,std::ios::binary|std::ios::app);f.put(' ');Need(bool(f),"disposable stale fixture write");}
    Need(draw(),"retained preview redraw after source change");selected(0);
    Need(click_item(top(),"Close inspection")&&draw()&&draw()&&unchanged(),"return to unchanged ordinary editor");
    Need(request(reviewed,sha)&&draw(true)&&logged.find("Inspection refused")!=std::string::npos&&
        !workspace.GenericCreatorInspection()->Active(),"stale changed dependency accepted through UI");
    Need(click_item(modal(),"Cancel")&&draw(),"close stale source refusal");
    {std::ofstream f(wrapper,std::ios::binary|std::ios::trunc);f.write(raw.data(),static_cast<std::streamsize>(raw.size()));Need(bool(f),"restore disposable fixture");}
    Need(workspace.CanPlay()==was_playable&&workspace.ObservationCamera().eye==camera.eye&&workspace.ObservationCamera().target==camera.target,
        "ordinary workspace camera or play state changed");
    Need(request(relocated,sha)&&draw()&&draw(),"exact relocated reviewed owner reopened through UI");selected(-1);
    Need(click_item(top(),"Close inspection")&&draw()&&unchanged(),"close relocated inspection");
    bgfx::resetView(4);
    std::cout<<"Actual SDL/Vulkan generic Creator: explicit digest refusal, 18 bones/7 branches, exact Bind and reviewed key poses, actual silhouette/motion and orbit pixels, resized matrix fit, relocated reopen, unchanged ordinary Project. No production admission.\n";
    return true;
}
}
int main(int argc,char** argv)
{
    const bool feature=argc==12&&std::string_view(argv[7])=="--feature-preview";
    if(argc!=7&&argc!=8&&!feature)return 1;
#ifndef FATE_TEST_GENERIC_FEATURE_PREVIEW
    if(feature)return 1;
#endif
    std::vector<AcceptedCapture> capture;
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 2;bool ok=false;
    const bool scale_review=argc==8&&std::string_view(argv[7])=="--scale-review-panel";
    const bool scale_panel=scale_review||(argc==8&&std::string_view(argv[7])=="--scale-panel");
#ifndef FATE_TEST_GENERIC_SCALE_PANEL
    if(scale_panel){bgfx::shutdown();return 1;}
#endif
    try{ok=bgfx::getRendererType()==init.type&&Test(argv[1],argv[2],argv[3],argv[4],argv[5],argv[6],argc==8&&!scale_panel?&capture:nullptr,scale_panel,scale_review,feature?argv+8:nullptr);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::shutdown();
    if(ok&&argc==8&&!scale_panel){
        try{
            const auto output=std::filesystem::u8path(argv[7]);
            const auto review=std::filesystem::canonical(std::filesystem::u8path(argv[2]));
            Need(output.parent_path()==review.parent_path().parent_path()&&output.filename()=="accepted-capture",
                "capture staging must be the fixture's fresh sibling");
            WriteAcceptedCapture(output,capture);
        }
        catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 4;}
    }
    return ok?0:3;
}
