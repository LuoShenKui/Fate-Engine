#include "native_edit_session.h"
#include "native_project_files.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <picosha2.h>
#include <json.hpp>
#include <map>
#include <set>
#include <sys/stat.h>
#include <unistd.h>

namespace fs=std::filesystem;
namespace {
void Need(bool value,std::string_view message){if(!value)throw std::runtime_error(std::string(message));}
std::string Hash(std::string_view b){return picosha2::hash256_hex_string(b.begin(),b.end());}
constexpr std::string_view inventory_name=".environment-review-inventory.json";
constexpr std::string_view sentinel="Fate disposable environment review fixture v1\n";
constexpr std::uintmax_t max_file=8U*1024U*1024U,max_total=32U*1024U*1024U;
using J=nlohmann::json;
bool Regular(const fs::path& path){
    struct stat st{};
    return ::lstat(path.c_str(),&st)==0&&S_ISREG(st.st_mode)&&st.st_uid==::getuid()&&
        st.st_nlink==1&&fs::canonical(path)==path;
}
bool Hex(std::string_view s){
    return s.size()==64&&std::ranges::all_of(s,[](char x){return (x>='0'&&x<='9')||(x>='a'&&x<='f');});
}
std::string BoundedRead(const fs::path& p,std::uintmax_t cap){
    Need(Regular(p),"Generated input must be an owner regular canonical single-link file.");
    const auto size=fs::file_size(p);Need(size>0&&size<=cap,"Generated input exceeds bounded file budget.");
    auto b=ReadNativeSourceFile(p);Need(b.size()==size&&fs::file_size(p)==size,"Generated input size changed.");return b;
}
struct Pin{std::uintmax_t bytes;std::string sha;};
using Pins=std::map<fs::path,Pin>;
Pins PinInventory(const fs::path& root,std::string_view marker_sha){
    const auto marker=root/inventory_name;
    const auto bytes=BoundedRead(marker,128*1024);
    Need(Hex(marker_sha)&&Hash(bytes)==marker_sha,"Generated inventory digest mismatch.");
    const auto doc=J::parse(bytes);
    Need(doc.is_object()&&doc.size()==3&&doc.at("schema")=="fate.environment-review-fixture.v1"&&
         doc.at("files").is_array()&&!doc.at("files").empty()&&doc.at("files").size()<=256&&
         doc.at("candidate_symlink").is_boolean(),"Exact generated bounded inventory schema required.");
    Pins pins;std::uintmax_t total=0;
    for(const auto& row:doc.at("files")){
        Need(row.is_object()&&row.size()==3&&row.at("path").is_string()&&row.at("bytes").is_number_unsigned()&&row.at("sha256").is_string(),
            "Typed generated inventory row.");
        const auto spelling=row.at("path").get<std::string>();const auto rel=fs::u8path(spelling);
        Need(!spelling.empty()&&spelling.size()<=512&&spelling.find('\\')==std::string::npos&&
             !rel.is_absolute()&&rel.lexically_normal()==rel&&
             std::ranges::none_of(rel,[](const auto& part){return part.empty()||part=="."||part=="..";})&&
             rel!=inventory_name&&rel!="candidate-link.asset.json","Generated inventory path not confined.");
        const auto size=row.at("bytes").get<std::uintmax_t>();const auto digest=row.at("sha256").get<std::string>();
        Need(size>0&&size<=max_file&&size<=max_total-total&&Hex(digest),"Generated inventory byte/digest bound.");
        total+=size;Need(pins.emplace(root/rel,Pin{size,digest}).second,"Duplicate inventory path.");
    }
    std::set<fs::path> seen;std::size_t directories=0;bool linked=false;
    for(const auto& entry:fs::recursive_directory_iterator(root)){
        const auto path=entry.path();struct stat st{};
        Need(::lstat(path.c_str(),&st)==0&&st.st_uid==::getuid(),"Generated fixture contains an unowned path.");
        if(path==marker){Need(Regular(path),"Exact inventory marker must remain regular.");continue;}
        if(S_ISLNK(st.st_mode)){
            Need(!linked&&path==root/"candidate-link.asset.json"&&doc.at("candidate_symlink")==true&&
                 fs::read_symlink(path)==root/"candidate/navigation.asset.json","Unexpected generated symlink.");
            linked=true;continue; // only deliberately refused candidate, never open it
        }
        Need(fs::canonical(path)==path,"Generated path is not canonical.");
        if(S_ISDIR(st.st_mode)){Need(++directories<=256,"Generated directory budget.");continue;}
        const auto it=pins.find(path);
        Need(S_ISREG(st.st_mode)&&st.st_nlink==1&&it!=pins.end()&&seen.insert(path).second&&
             static_cast<std::uintmax_t>(st.st_size)==it->second.bytes&&Hash(BoundedRead(path,max_file))==it->second.sha,
             "Generated file differs from exact owned pinned inventory.");
    }
    Need(seen.size()==pins.size()&&linked==doc.at("candidate_symlink").get<bool>(),"Generated fixture inventory incomplete.");
    return pins;
}
class ConfinedRead final:public NativeProjectFileAccess {
public:
    explicit ConfinedRead(const Pins& pins):pins_(pins){}
    void BeforeRead(const fs::path& p)override{
        const auto path=p.lexically_normal();const auto it=pins_.find(path);
        Need(p.is_absolute()&&it!=pins_.end()&&Regular(path)&&fs::file_size(path)==it->second.bytes,
             "Generated decoder refused dependency outside pinned local closure.");
    }
    void AfterRead(const fs::path& p,std::string_view bytes)override{
        const auto& pin=pins_.at(p.lexically_normal());
        Need(bytes.size()==pin.bytes&&Hash(bytes)==pin.sha,"Generated decoder read different dependency bytes.");
    }
private:const Pins& pins_;
};
}
int main(int argc,char** argv){
 try {
    Need(argc==3||argc==4||argc==6,"Exact disposable fixture, inventory pin and optional review/stale mode.");
    const auto p=fs::u8path(argv[1]),root=p.parent_path(),recipe=root/"navigation.recipe.json";
    struct stat st{};
    Need(p.is_absolute()&&p.filename()=="navigation.project.json"&&fs::canonical(root)==root&&
         root.parent_path()==fs::canonical(fs::temp_directory_path())&&root.filename().string().starts_with("fate-env-review-")&&
         ::lstat(root.c_str(),&st)==0&&S_ISDIR(st.st_mode)&&st.st_uid==::getuid()&&(st.st_mode&0777)==0700,
         "Only an exact private generated temporary fixture is writable by this test.");
    const auto pins=PinInventory(root,argv[2]);
    Need(pins.contains(p)&&pins.contains(recipe)&&pins.contains(root/".environment-review-fixture")&&
         BoundedRead(root/".environment-review-fixture",128)==sentinel,"Exact generated fixture control marker and source/Recipe required.");
    const auto descriptor=BoundedRead(p,max_file),recipe_before=BoundedRead(recipe,max_file);
    const auto doc=J::parse(descriptor);
    Need(doc.at("version")==1&&doc.at("recipe")=="navigation.recipe.json"&&
         doc.at("brick_lockfile")=="navigation.brick.lock.json"&&doc.at("asset_manifest")=="navigation.asset.json"&&
         !doc.contains("anime_ramp_profile")&&doc.at("fidelity").at("default")=="classic-cel",
         "Generated Project must name exact local Recipe, environment, Brick lock and Fidelity.");
    const auto& presets=doc.at("fidelity").at("presets");
    Need(presets.is_array()&&presets.size()==3,"Exact generated Fidelity inventory.");
    const std::array<std::string_view,3> names{"classic-cel","bishoujo","volumetric-anime"};
    for(std::size_t i=0;i<names.size();++i){
        const auto rel="fidelity/"+std::string(names[i])+".json";
        Need(presets.at(i).at("path")==rel&&pins.contains(root/rel)&&
             presets.at(i).at("sha256")==pins.at(root/rel).sha,"Exact generated signed Fidelity paths.");
    }
    std::string error;NativeProjectSource source;ConfinedRead gate(pins);
    // This fixture is trusted/quiescent after its bounded exact preflight.
    // No arbitrary Project/Recipe/asset path is opened writable by the test.
    auto preflight=LoadNativeProjectForEdit(argv[1],error,source,&gate);
    Need(bool(preflight)&&source.project_path==p&&source.recipe_path==recipe&&
         source.project_bytes==descriptor&&source.recipe_bytes==recipe_before,
         "Exact confined generated dependency preflight refused.");
    auto edit=NativeEditSession::Open(argv[1],error);Need(bool(edit),error);
    const auto& old=edit->Project();
    Need(!edit->IsDirty()&&old.character&&old.additional_actors.size()==1&&old.static_instances.size()==1&&
         old.bricks.size()==2&&old.bricks[1].trigger_zone&&old.bricks[1].trigger_zone->enter_door=="door_ui"&&
         old.fidelity_profiles.size()==3,"Actual composed local source with primary/peer/prop/door/trigger/Fidelity.");
    auto current=edit->CurrentEnvironmentRevision(error);Need(bool(current),error);
    const auto same_disk=[&](){return ReadNativeSourceFile(p)==descriptor&&ReadNativeSourceFile(recipe)==recipe_before;};
    if(argc==4){
        Need(std::string_view(argv[3])=="review","Exact read-only review mode.");
        auto r=edit->ReviewEnvironmentRevision("candidate/navigation.asset.json",error);Need(bool(r)&&same_disk(),error);
        std::cout<<"EnvironmentReviewed,"<<r->manifest_sha256<<','<<r->runtime_sha256<<'\n';return 0;
    }
    if(argc==6){
        Need(std::string_view(argv[3])=="stale","Exact externally stale fixture mode.");
        NativeEditSession::EnvironmentRevision reviewed{"candidate/navigation.asset.json",argv[4],argv[5]};
        Need(!edit->ReplaceReviewedEnvironment(*current,reviewed,error)&&error.find("stale")!=std::string::npos&&same_disk(),
             "Exact prior reviewed token must refuse changed candidate bytes.");
        std::cout<<"EnvironmentStaleRefused\n";return 0;
    }
    const auto original_positions=old.geometry.positions;const auto original_triangles=old.geometry.triangles;
    const auto original_colors=old.geometry.color_ranges;
    const auto original_collision=std::vector<float>(old.geometry.CollisionPositions().begin(),old.geometry.CollisionPositions().end());
    const auto original_indices=std::vector<int>(old.geometry.CollisionTriangles().begin(),old.geometry.CollisionTriangles().end());
    const auto original_partitions=std::vector<std::size_t>(old.geometry.CollisionPartitions().begin(),old.geometry.CollisionPartitions().end());
    const auto exact_composed=[&](const NativeProject& q){
        return q.geometry.positions==original_positions&&q.geometry.triangles==original_triangles&&
            std::ranges::equal(q.geometry.CollisionPositions(),original_collision)&&
            std::ranges::equal(q.geometry.CollisionTriangles(),original_indices)&&
            std::ranges::equal(q.geometry.CollisionPartitions(),original_partitions)&&q.static_instances==old.static_instances&&
            q.character_runtime_sha256==old.character_runtime_sha256&&q.additional_actors.size()==1&&
            q.additional_actors[0].id==old.additional_actors[0].id&&
            q.additional_actors[0].binding.character_runtime_sha256==old.additional_actors[0].binding.character_runtime_sha256&&
            q.additional_actors[0].binding.character_position==old.additional_actors[0].binding.character_position&&
            q.bricks.size()==2&&q.bricks[1].trigger_zone&&q.bricks[1].trigger_zone->enter_door=="door_ui"&&
            q.recipe_sha256==old.recipe_sha256&&q.active_fidelity==old.active_fidelity;
    };
    auto reviewed=edit->ReviewEnvironmentRevision("candidate/navigation.asset.json",error);
    Need(bool(reviewed)&&same_disk(),error);
    Need(!edit->ReviewEnvironmentRevision("collision/navigation.asset.json",error)&&error.find("collision")!=std::string::npos&&same_disk(),"Actual collision-changing candidate refused.");
    Need(!edit->ReviewEnvironmentRevision("tamper/navigation.asset.json",error)&&same_disk(),"Actual wrong payload SHA refused.");
    Need(!edit->ReviewEnvironmentRevision("license/navigation.asset.json",error)&&same_disk(),"Actual metadata/rights change refused.");
    Need(!edit->ReviewEnvironmentRevision("actor/actor.asset.json",error)&&same_disk(),"CharacterAsset refused.");
    Need(!edit->ReviewEnvironmentRevision("../outside.asset.json",error)&&same_disk(),"Path escape refused.");
    if(fs::is_symlink(fs::symlink_status(root/"candidate-link.asset.json")))
        Need(!edit->ReviewEnvironmentRevision("candidate-link.asset.json",error)&&same_disk(),"Symlink refused.");
    auto stale=*reviewed;stale.manifest_sha256=std::string(64,'0');
    Need(!edit->ReplaceReviewedEnvironment(*current,stale,error)&&same_disk()&&exact_composed(edit->Project()),"False candidate receipt refused.");
    bool saw_preflight=false;
    Need(!edit->ReplaceReviewedEnvironment(*current,*reviewed,error,[&](const NativeProject& q,std::string& why){
        saw_preflight=exact_composed(q)&&q.geometry.color_ranges!=original_colors;
        why="Explicit renderer preflight refusal";return false;
    })&&saw_preflight&&error=="Explicit renderer preflight refusal"&&same_disk()&&exact_composed(edit->Project()),
       "Candidate actual decoder reached preflight; refusal left descriptor and active session exact.");
    Need(edit->PreviewFidelity(1)&&!edit->ReviewEnvironmentRevision(reviewed->manifest,error)&&same_disk(),"Unsaved Fidelity preview refused.");
    edit=NativeEditSession::Open(argv[1],error);Need(bool(edit),error);
    Need(edit->PreviewSceneWind({.1F,0.F,0.F})&&!edit->ReplaceReviewedEnvironment(*current,*reviewed,error)&&same_disk(),"Unsaved wind draft refused.");
    edit=NativeEditSession::Open(argv[1],error);Need(bool(edit),error);
    Need(edit->SetSceneWind(std::array<float,3>{.1F,0.F,0.F})&&edit->IsDirty()&&!edit->ReplaceReviewedEnvironment(*current,*reviewed,error)&&same_disk(),"Dirty Recipe refused.");
    Need(edit->Undo(&error)&&!edit->IsDirty()&&!edit->ReplaceReviewedEnvironment(*current,*reviewed,error)&&same_disk(),"Clean but nonempty redo history refused.");
    edit=NativeEditSession::Open(argv[1],error);Need(bool(edit)&&edit->SelectStep(1),error);
    const auto expect_actor=edit->Project().character_runtime_sha256;
    const auto selection=edit->SelectedStep();
    // Rebind in place, then reverse explicitly with the exact old token.
    auto next=edit->ReplaceReviewedEnvironment(*current,*reviewed,error);
    Need(bool(next)&&!next->IsDirty()&&next->SelectedStep()==selection&&next->Project().character_runtime_sha256==expect_actor&&
         next->Project().scene_runtime_sha256==reviewed->runtime_sha256&&next->Project().geometry.color_ranges!=original_colors&&
         ReadNativeSourceFile(p)!=descriptor&&ReadNativeSourceFile(recipe)==recipe_before, error);
    Need(std::ranges::equal(next->Project().geometry.CollisionPositions(),original_collision)&&
         std::ranges::equal(next->Project().geometry.CollisionTriangles(),original_indices)&&
         std::ranges::equal(next->Project().geometry.CollisionPartitions(),original_partitions),"Actual replacement collision unchanged.");
    auto cold=NativeEditSession::Open(argv[1],error);Need(bool(cold)&&cold->CurrentEnvironmentRevision(error)==reviewed&&
         cold->Project().geometry.color_ranges==next->Project().geometry.color_ranges,"Actual cold replacement.");
    auto reversed=cold->ReplaceReviewedEnvironment(*reviewed,*current,error);
    Need(bool(reversed)&&reversed->Project().geometry.color_ranges==original_colors&&reversed->Project().scene_runtime_sha256==current->runtime_sha256&&
        ReadNativeSourceFile(recipe)==recipe_before,"Actual exact old revision restored.");
    auto redo=reversed->ReplaceReviewedEnvironment(*current,*reviewed,error);
    Need(bool(redo)&&redo->Project().scene_runtime_sha256==reviewed->runtime_sha256&&
        redo->Project().geometry.color_ranges==next->Project().geometry.color_ranges&&
        ReadNativeSourceFile(recipe)==recipe_before,"Actual exact reviewed revision reapplied.");
    std::cout<<"EnvironmentVisualRevision,"<<current->runtime_sha256<<','<<reviewed->runtime_sha256
             <<",collision-positions="<<original_collision.size()<<",indices="<<original_indices.size()
             <<",partitions="<<original_partitions.size()<<"; exact collision and visual color change, review/restore/reapply/cold, no checkpoint migration\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
