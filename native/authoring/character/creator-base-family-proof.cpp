#include <algorithm>
#include <map>
#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include <imgui_internal.h>
#include <fstream>
#include <iostream>
#include <vector>
#include <filesystem>
#include <set>
namespace fs=std::filesystem;
std::string bytes(const fs::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
std::set<fs::path> files(const fs::path& p){std::set<fs::path> s;for(auto& e:fs::directory_iterator(p))s.insert(e.path().filename());return s;}
int main(int argc,char**argv){if(argc!=5&&argc!=8)return 1;const fs::path path=argv[1];const std::string stem=argv[2];const auto initial=bytes(path);const auto names=files(path.parent_path());std::string error;auto edit=NativeEditSession::Open(argv[1],error);if(!edit){std::cerr<<error;return 2;}const auto saved=edit->Project().character_identity_sha256;const auto original=edit->Project().character;
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;if(!bgfx::init(init))return 3;ImGui::CreateContext();
 bool ok=[&]{auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1280,800};EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;if(!gui.Initialize()||!workspace.Initialize()||!composite.Resize(1280,800))return false;
 auto draw=[&](bool open=false){ImGui::NewFrame();if(open){auto* w=ImGui::FindWindowByName("Inspector");if(w){ImGui::SetWindowFocus("Inspector");w->StateStorage.SetInt(w->GetID("Character Creator / Identity"),1);ImGui::SetScrollY(w,0);}}workspace.Draw();ImGui::Render();bgfx::setViewFrameBuffer(4,composite.Framebuffer());bool good=gui.Submit(*ImGui::GetDrawData(),4,1280,800);bgfx::frame();return good;};
 auto click=[&](float x,float y){SDL_Event e{};e.type=SDL_EVENT_MOUSE_MOTION;e.motion.windowID=1;e.motion.x=x;e.motion.y=y;if(!QueueEditorInput(e,1)||!draw())return false;e={};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;if(!QueueEditorInput(e,1)||!draw())return false;e.type=SDL_EVENT_MOUSE_BUTTON_UP;return QueueEditorInput(e,1)&&draw()&&draw();};
 auto shot=[&](std::string name){auto dst=bgfx::createTexture2D(1280,800,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);if(!bgfx::isValid(dst))return false;bgfx::blit(5,{.handle=dst},{.handle=composite.Color()});bgfx::frame();std::vector<unsigned char> pix(1280*800*4);auto ready=bgfx::read({.handle=dst},pix.data());if(ready==UINT32_MAX)return false;while(bgfx::frame()<ready){}bgfx::destroy(dst);std::ofstream out(stem+name+".ppm",std::ios::binary);out<<"P6\n1280 800\n255\n";for(size_t i=0;i<pix.size();i+=4)out.write(reinterpret_cast<char*>(pix.data()+i),3);return bool(out);};
 for(int i=0;i<3;++i)if(!draw())return false;for(int i=0;i<3;++i)if(!draw(true))return false;if(!shot("-inspector"))return false;
 if(!click(std::stof(argv[3]),std::stof(argv[4])))return false;for(int i=0;i<3;++i)if(!draw())return false;if(!ImGui::FindWindowByName("Fate Character Creator")||!shot("-before"))return false;
 if(bytes(path)!=initial||files(path.parent_path())!=names||edit->Project().character_identity_sha256!=saved){std::cerr<<"initial source mismatch: bytes="<<(bytes(path)==initial)<<" files="<<(files(path.parent_path())==names)<<" hash="<<(edit->Project().character_identity_sha256==saved)<<'\n';return false;}
 if(argc==8){
    const auto before_controls=edit->CharacterIdentityControls(error);
    const auto old_asset=edit->Project().character_runtime_sha256;
    if(!before_controls||!click(std::stof(argv[5]),std::stof(argv[6])))return false;
    for(int i=0;i<3;++i)if(!draw())return false;
    if(!shot("-family"))return false;
    auto cold=NativeEditSession::Open(argv[1],error);
    if(!cold||cold->Project().character_runtime_sha256==old_asset||bytes(path)==initial)return false;
    const auto after=cold->CharacterIdentityControls(error);if(!after||after->size()!=before_controls->size())return false;
    for(const auto& c:*before_controls){
       const auto next=std::ranges::find(*after,c.target,&NativeEditSession::CharacterIdentityControl::target);
       if(next==after->end()||next->weight!=c.weight)return false;
    }
    auto families=cold->CharacterOriginalBaseFamilies(error);auto hair=cold->CharacterHairModules(error);
    if(!families||!hair||std::ranges::count_if(*families,[&](const auto& f){return f.active&&f.id==argv[7];})!=1||
       std::ranges::count_if(*hair,[](const auto& h){return h.active&&h.id=="bob";})!=1)return false;
    const auto& mat=cold->Project().character->materials;auto eye=std::ranges::find(mat,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
    if(eye==mat.end()||eye->texture_palette!=CharacterIrisPalette{CharacterIrisPalette::Hue::OriginalViolet,1.F})return false;
    std::cout<<"Actual Creator original base family click changed authored face, retained hair, eye color and all eight shape weights; cold reload verified.\n";
 }
 return true;}();ImGui::DestroyContext();bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::resetView(5);bgfx::shutdown();return ok?0:4;}
