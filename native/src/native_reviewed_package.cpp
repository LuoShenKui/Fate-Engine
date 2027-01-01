#include "native_reviewed_package.h"
#include "native_reviewed_player.h"
#include "native_reviewed_classic_causal_result.h"
#include "native_verified_physical_cpu_session.h"
#include "native_project.h"
#include <SDL3/SDL.h>
#include <json.hpp>
#include <picosha2.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <vector>
#include <string>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <cstdlib>

namespace {
using Path=std::filesystem::path;
using Json=nlohmann::json;
using Inventory=std::map<std::string,std::string>;
constexpr std::size_t MiB=1024*1024,ProjectLimit=128*MiB,ClosureLimit=512*MiB,BinaryLimit=256*MiB;
void Need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
bool Portable(std::string_view s){
 if(s.empty()||s.size()>1024||s.front()=='/'||s.back()=='/'||s.find("//")!=s.npos)return false;
 if(std::ranges::any_of(s,[](unsigned char c){return c<32||c==127||std::string_view("\\:\"<>|?*").find(c)!=std::string_view::npos;}))return false;
 const auto p=std::filesystem::u8path(s);
 return !p.has_root_path()&&std::ranges::none_of(p,[](const Path& k){return k.empty()||k=="."||k=="..";});
}
std::string Text(const Path& p){const auto u=p.generic_u8string();return {u.begin(),u.end()};}
Path Regular(const Path& p){Need(std::filesystem::is_regular_file(std::filesystem::symlink_status(p))&&std::filesystem::canonical(p)==p&&std::filesystem::hard_link_count(p)==1,"reviewed package nonregular or linked file");return p;}
std::string Read(const Path& f,std::size_t limit){
 std::ifstream input(Regular(f),std::ios::binary);Need(bool(input),"reviewed package open failed");
 std::string result;std::array<char,8192> block{};
 do{input.read(block.data(),block.size());const auto n=std::size_t(input.gcount());Need(n<=limit-result.size(),"reviewed package byte budget");result.append(block.data(),n);}while(input);
 Need(input.eof()&&!input.bad()&&!result.empty(),"reviewed package read failed");return result;
}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
std::string HashFile(const Path& f,std::size_t limit,std::size_t& total){
 std::ifstream input(Regular(f),std::ios::binary);Need(bool(input),"reviewed package open failed");
 picosha2::hash256_one_by_one hash;std::array<unsigned char,8192> block{};std::size_t bytes=0;
 do{input.read(reinterpret_cast<char*>(block.data()),block.size());const auto n=std::size_t(input.gcount());Need(n<=limit-bytes,"reviewed package byte budget");bytes+=n;hash.process(block.begin(),block.begin()+n);}while(input);
 Need(input.eof()&&!input.bad()&&bytes>0,"reviewed package read failed");hash.finish();total+=bytes;return picosha2::get_hash_hex_string(hash);
}
Json Strict(std::string_view raw){
 std::vector<std::set<std::string>> keys;
 return Json::parse(raw.begin(),raw.end(),[&](int depth,Json::parse_event_t event,Json& v){
  Need(depth>=0&&depth<=64,"reviewed package JSON depth");
  if(event==Json::parse_event_t::object_start)keys.emplace_back();
  if(event==Json::parse_event_t::key)Need(keys.back().insert(v.get<std::string>()).second,"reviewed package duplicate member");
  if(event==Json::parse_event_t::object_end)keys.pop_back();return true;
 });
}
std::string String(const Json& j,const char* key){return j.at(key).get<std::string>();}
void ExactTree(const Path& root,const Inventory& expected){
 std::set<std::string> directories;
 for(const auto& [name,_]:expected)for(auto p=std::filesystem::u8path(name).parent_path();!p.empty();p=p.parent_path())directories.insert(Text(p));
 std::set<std::string> files;
 for(const auto& e:std::filesystem::recursive_directory_iterator(root)){
  const auto name=Text(e.path().lexically_relative(root));Need(Portable(name),"reviewed package nonportable entry");
  const auto status=e.symlink_status();
  if(std::filesystem::is_directory(status))Need(directories.contains(name),"reviewed package extra directory");
  else{Need(std::filesystem::is_regular_file(status)&&std::filesystem::hard_link_count(e.path())==1&&(name=="reviewed-package.json"||expected.contains(name)),"reviewed package extra or linked entry");files.insert(name);}
  Need(files.size()<=expected.size()+1,"reviewed package entry budget");
 }
 Need(files.size()==expected.size()+1&&files.contains("reviewed-package.json"),"reviewed package missing entry");
}
}
int CheckReviewedPackage(std::string_view manifest_sha,std::string_view project_sha,bool causal_graphics)
{
 try{
  Need(Digest(manifest_sha)&&Digest(project_sha),"reviewed package requires externally pinned manifest and Project SHA256");
  const auto* base=SDL_GetBasePath();Need(base,"reviewed package missing executable directory");
  const auto bin=std::filesystem::u8path(base).parent_path();
  Need(bin.filename()=="bin"&&std::filesystem::canonical(bin)==bin,"reviewed package must launch its own canonical bin/player");
  Need(std::filesystem::canonical("/proc/self/exe")==bin/"fate_native_player","reviewed package requires the actual packaged Player executable");
  const auto root=bin.parent_path();Need(std::filesystem::canonical(root)==root,"reviewed package root must be canonical");
  const auto raw=Read(root/"reviewed-package.json",MiB);
  Need(Hash(raw)==manifest_sha,"reviewed package manifest digest mismatch");
  const auto doc=Strict(raw);
  Need(doc.is_object()&&doc.size()==5&&doc.at("version").is_number_integer()&&doc.at("version")==1&&
       String(doc,"purpose")=="private-owner-reviewed-v2-not-for-redistribution"&&String(doc,"project_sha256")==project_sha,
       "reviewed package schema or reviewed Project mismatch");
  const auto project=String(doc,"project");Need(Portable(project)&&project.starts_with("project/")&&std::filesystem::u8path(project).parent_path()==Path("project"),"reviewed package Project entry");
  const auto& list=doc.at("files");Need(list.is_object()&&list.size()>=4&&list.size()<=515,"reviewed package inventory");
  Inventory expected;
  for(auto i=list.begin();i!=list.end();++i){
   const auto sha=i.value().get<std::string>();Need(Portable(i.key())&&Digest(sha)&&
    (i.key().starts_with("project/")||i.key()=="bin/fate_native_player"||i.key()=="bin/fate_world_kernel"),"reviewed package invalid inventory member");expected.emplace(i.key(),sha);
  }
  Need(expected.contains(project)&&expected.at(project)==project_sha&&expected.contains("bin/fate_native_player")&&expected.contains("bin/fate_world_kernel"),"reviewed package missing pinned Project or binary");
  // Trusted, quiescent owner-local filesystem and independently trusted
  // Player/kernel. Hash pins are byte identity, not publisher signatures,
  // sandboxing, or a lock against hostile concurrent writes. This is
  // package preflight before the immutable native owner/session opens.
  const auto verify_payload=[&]{
  ExactTree(root,expected);
  Need(Hash(Read(root/"reviewed-package.json",MiB))==manifest_sha,"reviewed package manifest digest mismatch");
  std::size_t total=0;
  for(const auto& [name,sha]:expected){
   const bool payload=name.starts_with("project/");std::size_t bytes=0;
   Need(HashFile(root/std::filesystem::u8path(name),payload?(name==project?MiB:ProjectLimit):BinaryLimit,bytes)==sha,"reviewed package file digest mismatch");
   if(payload){Need(bytes<=ClosureLimit+MiB-total,"reviewed package closure budget");total+=bytes;}
  }
  };verify_payload();
  const auto input=Text(root/std::filesystem::u8path(project));
  std::string error;const auto owner=OpenReviewedPhysicalSceneV2(input.c_str(),project_sha,error);
  if(!owner)throw std::runtime_error(error);
  const auto audit=Strict(owner->AuditReceipt());Need(!owner->RenderAdmissionAllowed()&&audit.at("closure_verified")==true&&audit.at("decoded_profile_valid")==true,"reviewed package immutable native owner");
  // CPU-only identity check on the actual immutable owner. The renderer's
  // private exact-alias compatibility gate remains separate and unchanged.
  const auto& classic=owner->SelectedFidelity();
  Need(classic.id=="classic-cel"&&
       classic.signed_preset_sha256=="a0adb9316d4c21aba81da38e289e1cc88968531e5dbb396dc33aaf01cb63af44"&&
       classic.signed_ramp_sha256=="05e072195d2aa222169f11073986995c8dafb342871ec421b4dfd0e35f019489"&&
       classic.runtime_supersample&&classic.viewport_samples==1,
       "reviewed package requires exact selected original Classic 2x source");
  Inventory consumed;consumed.emplace(project,std::string(project_sha));
  for(auto i=audit.at("dependency_sha256").begin();i!=audit.at("dependency_sha256").end();++i)consumed.emplace("project/"+i.key(),i.value().get<std::string>());
  auto packaged=expected;packaged.erase("bin/fate_native_player");packaged.erase("bin/fate_world_kernel");
  Need(consumed==packaged,"reviewed package unconsumed or missing input");
  if(causal_graphics){
   Need(owner->ReviewedProjectSha256()==fate::npr::reviewed_classic::project_sha,"reviewed package causal mode requires exact known reviewed B4 source");
   const NativeReviewedPackageOrigin origin(owner,std::string(manifest_sha),expected.at("bin/fate_native_player"),expected.at("bin/fate_world_kernel"),expected.size(),consumed.size());
   // Same actual owner enters the shared host directly, no second decode,
   // alternate source path or CPU pre-smoke. Keep all GPU admission false.
   const auto result=RunReviewedNativePlayerCausalPackage(origin);
   if(result!=EXIT_SUCCESS)return result;
   verify_payload(); // exact same manifest/closure/binary bytes after actual host
   std::cout<<"ReviewedPackageCausalCompleted "<<Json{{"kind","fate.reviewed.package.causal-completed"},
      {"purpose","private-owner-reviewed-v2-not-for-redistribution"},{"manifest_sha256",origin.ManifestSha()},
      {"project_sha256",owner->ReviewedProjectSha256()},{"player_sha256",origin.PlayerSha()},{"kernel_sha256",origin.KernelSha()},
      {"files",origin.Files()},{"consumed_project_files",origin.ConsumedProjectFiles()},
      {"package_bytes_unchanged",true},{"production_admitted",false},{"render_admitted",owner->RenderAdmissionAllowed()}}.dump()<<'\n';
   return EXIT_SUCCESS;
  }
  const auto session=NativeVerifiedPhysicalCpuSession::OpenInteractiveBasicDoor(owner,error);
  if(!session)throw std::runtime_error(error);
  const auto first=session->Advance(PhysicsWorld::fixed_step,0,0,false,error);
  const auto scene=session->LastCompleteScene();
  Need(first.ok&&first.completed.size()==1&&scene&&scene->tick==1&&scene->verified_owner==owner&&scene->actors&&scene->actors->actors.size()==3&&session->BasicDoorCollidersMatch(),"reviewed package actual relocated B4 first CPU tick");
  std::cout<<Json{{"kind","fate.reviewed.package.cpu-check"},{"purpose","private-owner-reviewed-v2-not-for-redistribution"},{"manifest_sha256",std::string(manifest_sha)},{"project_sha256",std::string(project_sha)},
    {"files",expected.size()},{"consumed_project_files",consumed.size()},{"actual_tick",scene->tick},{"actors",scene->actors->actors.size()},
    {"selected_fidelity",classic.id},{"preset_sha256",classic.signed_preset_sha256},{"ramp_sha256",classic.signed_ramp_sha256},{"source_requested_2x",classic.runtime_supersample},{"source_requested_samples",classic.viewport_samples},
    {"render_executed",false},{"render_admitted",false},{"production_admitted",false}}.dump()<<'\n';
  return EXIT_SUCCESS;
 }catch(const std::exception& e){std::cerr<<"Reviewed package: "<<e.what()<<'\n';return EXIT_FAILURE;}
}
