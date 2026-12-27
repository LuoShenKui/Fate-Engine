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
int main(int argc,char**argv){if(argc!=5&&argc!=6&&argc!=8&&argc!=10)return 1;const fs::path path=argv[1];const std::string stem=argv[2];const auto initial=bytes(path);const auto names=files(path.parent_path());std::string error;auto edit=NativeEditSession::Open(argv[1],error);if(!edit){std::cerr<<error;return 2;}const auto saved=edit->Project().character_identity_sha256;const auto original=edit->Project().character;
 bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;if(!bgfx::init(init))return 3;ImGui::CreateContext();
 bool ok=[&]{auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.IniFilename=nullptr;io.DisplaySize={1280,800};EditorImguiRenderer gui;EditorWorkspace workspace(*edit);SceneViewportTarget composite;if(!gui.Initialize()||!workspace.Initialize()||!composite.Resize(1280,800))return false;
 auto draw=[&](bool open=false){ImGui::NewFrame();if(open){auto* w=ImGui::FindWindowByName("Inspector");if(w){ImGui::SetWindowFocus("Inspector");w->StateStorage.SetInt(w->GetID("Character Creator / Identity"),1);ImGui::SetScrollY(w,0);}}workspace.Draw();ImGui::Render();bgfx::setViewFrameBuffer(4,composite.Framebuffer());bool good=gui.Submit(*ImGui::GetDrawData(),4,1280,800);bgfx::frame();return good;};
 auto click=[&](float x,float y){SDL_Event e{};e.type=SDL_EVENT_MOUSE_MOTION;e.motion.windowID=1;e.motion.x=x;e.motion.y=y;if(!QueueEditorInput(e,1)||!draw())return false;e={};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.windowID=1;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;if(!QueueEditorInput(e,1)||!draw())return false;e.type=SDL_EVENT_MOUSE_BUTTON_UP;return QueueEditorInput(e,1)&&draw()&&draw();};
 auto shot=[&](std::string name){auto dst=bgfx::createTexture2D(1280,800,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);if(!bgfx::isValid(dst))return false;bgfx::blit(5,{.handle=dst},{.handle=composite.Color()});bgfx::frame();std::vector<unsigned char> pix(1280*800*4);auto ready=bgfx::read({.handle=dst},pix.data());if(ready==UINT32_MAX)return false;while(bgfx::frame()<ready){}bgfx::destroy(dst);std::ofstream out(stem+name+".ppm",std::ios::binary);out<<"P6\n1280 800\n255\n";for(size_t i=0;i<pix.size();i+=4)out.write(reinterpret_cast<char*>(pix.data()+i),3);return bool(out);};
 for(int i=0;i<3;++i)if(!draw())return false;for(int i=0;i<3;++i)if(!draw(true))return false;if(!shot("-inspector"))return false;
 if(!click(std::stof(argv[3]),std::stof(argv[4])))return false;for(int i=0;i<3;++i)if(!draw())return false;if(!ImGui::FindWindowByName("Fate Character Creator")||!shot("-before"))return false;
 if(bytes(path)!=initial||files(path.parent_path())!=names||edit->Project().character_identity_sha256!=saved){std::cerr<<"initial source mismatch: bytes="<<(bytes(path)==initial)<<" files="<<(files(path.parent_path())==names)<<" hash="<<(edit->Project().character_identity_sha256==saved)<<'\n';return false;}
 if(argc==8){
  auto values=[&](const NativeEditSession& e){std::map<std::string,float> m;auto c=e.CharacterIdentityControls(error);if(c)for(const auto& x:*c)m[x.target]=x.weight;return m;};
  const auto initial_values=values(*edit);const auto initial_hash=edit->Project().character_runtime_sha256;
  if(!click(std::stof(argv[5]),std::stof(argv[6])))return false;for(int i=0;i<6;++i)if(!draw())return false;
  if(!shot("-module-after"))return false;
  auto cold=NativeEditSession::Open(argv[1],error);
  auto options=edit->CharacterHairModules(error);
  if(!cold||!options||values(*edit)!=initial_values||values(*cold)!=initial_values||bytes(path)==initial||
    edit->Project().character_runtime_sha256==initial_hash||
    cold->Project().character_runtime_sha256!=edit->Project().character_runtime_sha256||
    std::ranges::count_if(*options,[&](const auto& o){return o.active&&o.id==argv[7];})!=1){
      std::cerr<<"Hair module UI transaction failed: "<<error<<"\n";return false;}
  std::cout<<"Native Creator selected "<<argv[7]<<" and preserved all saved identity weights on cold reopen.\n";return true;
 }
 if(argc==6){if(std::string(argv[5])=="fullbody"){if(!click(270,54)||!shot("-fullbody"))return false;return bytes(path)==initial&&files(path.parent_path())==names;}if(std::string(argv[5])!="views")return false;for(const auto& item:std::vector<std::pair<float,std::string>>{{82,"-threequarter"},{121,"-side"},{166,"-rear"},{36,"-front"}}){if(!click(item.first,54)||!shot(item.second))return false;}
 SDL_Event e{};e.type=SDL_EVENT_MOUSE_MOTION;e.motion.windowID=1;e.motion.x=450;e.motion.y=400;if(!QueueEditorInput(e,1)||!draw())return false;e={};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;e.button.windowID=1;e.button.button=SDL_BUTTON_RIGHT;e.button.x=450;e.button.y=400;if(!QueueEditorInput(e,1)||!draw())return false;e={};e.type=SDL_EVENT_MOUSE_MOTION;e.motion.windowID=1;e.motion.x=560;e.motion.y=430;if(!QueueEditorInput(e,1)||!draw())return false;e={};e.type=SDL_EVENT_MOUSE_BUTTON_UP;e.button.windowID=1;e.button.button=SDL_BUTTON_RIGHT;e.button.x=560;e.button.y=430;if(!QueueEditorInput(e,1)||!draw()||!draw()||!shot("-free"))return false;
 if(bytes(path)!=initial||files(path.parent_path())!=names)return false;std::cout<<"Creator native 3/4, side, rear, front and free orbit input did not change source.\n";}
 if(argc==10){if(!click(std::stof(argv[5]),std::stof(argv[6])))return false;for(int i=0;i<12;++i)if(!draw())return false;if(!shot("-draft"))return false;
 if(bytes(path)!=initial||files(path.parent_path())!=names||edit->Project().character_identity_sha256!=saved||edit->CreatePlayProject().character_identity_sha256!=saved){std::cerr<<"Draft wrote to saved source or Play state\n";return false;}
 const std::string action=argv[9];if(!click(std::stof(argv[7]),std::stof(argv[8])))return false;for(int i=0;i<3;++i)if(!draw())return false;if(!shot("-after"))return false;
 if(action=="cancel"){if(bytes(path)!=initial||files(path.parent_path())!=names||edit->Project().character_identity_sha256!=saved){std::cerr<<"Cancel wrote to saved source\n";return false;}}
 else if(action=="commit"){
 const auto changed=edit->Project().character;std::size_t changed_roles=0;
 for(const auto& p:original->primitives){if(!p.material||!original->materials[*p.material].region.starts_with("Fate.BodyFit."))continue;const auto& a=original->vertex_streams[p.vertex_stream];const auto& b=changed->vertex_streams[p.vertex_stream];std::size_t count=0;for(std::size_t i=0;i<a.size();++i)if(a[i].position!=b[i].position)++count;std::cout<<original->materials[*p.material].region<<" changed vertices "<<count<<'\n';if(count)++changed_roles;}if(changed_roles!=3)return false;
 auto controls=edit->CharacterIdentityControls(error);auto cold=NativeEditSession::Open(argv[1],error);if(!controls||controls->size()!=6||std::ranges::count_if(*controls,[](const auto& c){return c.weight>0.F&&c.weight<1.F&&c.target=="FATE_ID_BodyWaist";})!=1||std::ranges::count_if(*controls,[](const auto& c){return c.weight==0.F;})!=5||!cold||cold->CharacterIdentityControls(error)!=controls||edit->Project().character_identity_sha256.empty()||bytes(path)==initial){std::cerr<<"Commit didn't persist preview identity "<<error<<" controls="<<(controls?controls->size():0)<<" cold="<<bool(cold)<<" hash="<<edit->Project().character_identity_sha256<<" same="<<(bytes(path)==initial)<<'\n';if(controls)for(auto& c:*controls)std::cerr<<c.mesh<<" "<<c.target<<" "<<c.weight<<'\n';if(cold){auto cc=cold->CharacterIdentityControls(error);if(cc)for(auto& c:*cc)std::cerr<<"cold "<<c.mesh<<" "<<c.target<<" "<<c.weight<<'\n';}return false;}}
 else return false;std::cout<<"Native Creator draft interaction did not change source or Play; "<<action<<" verified.\n";}
 return true;}();ImGui::DestroyContext();bgfx::resetView(SceneRenderer::viewport_view);bgfx::resetView(4);bgfx::resetView(5);bgfx::shutdown();return ok?0:4;}
