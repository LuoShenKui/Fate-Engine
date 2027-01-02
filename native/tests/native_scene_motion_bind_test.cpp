#include "native_edit_session.h"
#include "native_glb_motion.h"
#include "native_project_files.h"
#include "native_character_motion.h"
#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
void Need(bool ok,std::string_view what,const std::string& detail={}){
    if(!ok)throw std::runtime_error(std::string(what)+": "+detail);
}
std::string Read(const fs::path& p){return ReadNativeSourceFile(p);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
// A size-growing mutation is rejected at the old-size read cap before the
// dependency digest comparison. For a distinct stale-digest witness use a
// known unique, same-size semantic mutation of our disposable JSON only.
std::string SameSizeReplacement(std::string_view bytes,std::string_view from,std::string_view to){
    Need(from.size()==to.size()&&!from.empty()&&from!=to,"Same-size distinct test tokens.");
    const auto at=bytes.find(from);
    Need(at!=std::string_view::npos&&bytes.find(from,at+from.size())==std::string_view::npos,
        "Exactly one known disposable JSON token.");
    std::string result(bytes);result.replace(at,from.size(),to);
    Need(result.size()==bytes.size()&&Hash(result)!=Hash(bytes),"Same-size actual byte drift.");
    return result;
}
fs::path fixture_base;
constexpr std::string_view sentinel="FATE_SCENE_MOTION_BIND_CPU_DISPOSABLE_V1\n";
constexpr std::size_t max_file=8*1024*1024,max_total=32*1024*1024;
bool OwnedRegular(const fs::path& p,struct stat& st,bool single=true){
    return p.is_absolute()&&fs::canonical(p)==p&&::lstat(p.c_str(),&st)==0&&
        S_ISREG(st.st_mode)&&st.st_uid==::getuid()&&(!single||st.st_nlink==1);
}
bool SameInode(const struct stat& a,const struct stat& b){return a.st_dev==b.st_dev&&a.st_ino==b.st_ino;}
void ConfinedParent(const fs::path& p){
    const auto rel=p.lexically_relative(fixture_base);
    Need(!fixture_base.empty()&&p.is_absolute()&&!rel.empty()&&*rel.begin()!=".."&&
        p.lexically_normal()==p&&fs::canonical(p.parent_path())==p.parent_path(),"Generated test mutation confined to owned fixture.");
}
std::string BoundedRead(const fs::path& p,std::size_t limit=max_file){
    struct stat st{};Need(OwnedRegular(p,st)&&st.st_size>0&&static_cast<std::size_t>(st.st_size)<=limit,
        "Bounded canonical owner-local single-link test input.");
    const auto b=Read(p);struct stat after{};
    Need(b.size()==static_cast<std::size_t>(st.st_size)&&OwnedRegular(p,after)&&
        SameInode(st,after)&&after.st_size==st.st_size,"Test input changed while reading.");
    return b;
}
struct Pin{std::size_t size;std::string sha;};
using Pins=std::map<fs::path,Pin>;
Pins VerifyInventory(const fs::path& base,const fs::path& marker,std::string_view expected){
    const auto bytes=BoundedRead(marker,128*1024);
    Need(expected.size()==64&&Hash(bytes)==expected,"Exact generated scene motion inventory SHA.");
    const auto j=J::parse(bytes);
    Need(j.is_object()&&j.size()==2&&j.at("schema")=="fate.scene-motion-bind-cpu-fixture.v1"&&
        j.at("files").is_array()&&!j.at("files").empty()&&j.at("files").size()<=256,"Exact bounded inventory schema.");
    Pins pins;std::size_t total=0;
    for(const auto& row:j.at("files")){
        Need(row.is_object()&&row.size()==3&&row.at("path").is_string()&&row.at("sha256").is_string()&&
            row.at("size").is_number_unsigned(),"Typed generated inventory row.");
        const auto name=row.at("path").get<std::string>(),digest=row.at("sha256").get<std::string>();
        const auto size=row.at("size").get<std::size_t>();const fs::path rel(name);
        Need(!name.empty()&&name.size()<=512&&name.find('\\')==std::string::npos&&!rel.has_root_path()&&rel.lexically_normal()==rel&&
            std::ranges::none_of(rel,[](const auto& q){return q.empty()||q=="."||q=="..";})&&
            digest.size()==64&&std::ranges::all_of(digest,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');})&&
            size>0&&size<=max_file&&total<=max_total-size,"Generated inventory member path, SHA or size outside scope.");
        total+=size;Need(pins.emplace(base/rel,Pin{size,digest}).second,"Duplicate generated inventory member.");
    }
    std::set<fs::path> seen;std::size_t dirs=0;
    for(const auto& row:fs::recursive_directory_iterator(base)){
        const auto file=row.path();struct stat st{};
        Need(::lstat(file.c_str(),&st)==0&&st.st_uid==::getuid()&&fs::canonical(file)==file,"Owner canonical input inventory.");
        if(S_ISDIR(st.st_mode)){Need(++dirs<=256,"Bounded input directories.");continue;}
        Need(S_ISREG(st.st_mode)&&st.st_nlink==1,"No special, linked or symlink input.");
        if(file==marker)continue;
        const auto found=pins.find(file);
        Need(found!=pins.end()&&seen.insert(file).second&&static_cast<std::size_t>(st.st_size)==found->second.size&&
            Hash(BoundedRead(file))==found->second.sha,"Exact generated member bytes before authoring.");
    }
    Need(seen.size()==pins.size()&&!pins.contains(marker),"Complete exact generated source+clip inventory.");
    return pins;
}
class ConfinedRead final:public NativeProjectFileAccess{
public:
    explicit ConfinedRead(const Pins& pins):pins_(pins){}
    void BeforeRead(const fs::path& file)override{
        const auto i=pins_.find(file.lexically_normal());struct stat st{};
        Need(file.is_absolute()&&i!=pins_.end()&&OwnedRegular(file,st)&&
            static_cast<std::size_t>(st.st_size)==i->second.size,"Generated native decoder read outside exact inventory.");
    }
    void AfterRead(const fs::path& file,std::string_view bytes)override{
        const auto& i=pins_.at(file.lexically_normal());
        Need(bytes.size()==i.size&&Hash(bytes)==i.sha,"Generated native decoder consumed different bytes.");
    }
private:const Pins& pins_;
};
// Mutate only the exact expected inode and bytes of our disposable fixture.
// O_NOFOLLOW/O_EXCL prevent accidental linked/occupied target writes. This is
// a trusted quiescent test directory, not a hostile-filesystem sandbox.
void WriteOwned(const fs::path& p,std::optional<std::string_view> before,std::string_view after){
    ConfinedParent(p);
    struct stat old{};
    if(before)Need(OwnedRegular(p,old)&&BoundedRead(p)==*before,"Exact owned fixture bytes required before mutation.");
    else Need(!fs::exists(fs::symlink_status(p)),"Fresh generated descriptor path required.");
    struct Fd{int fd;~Fd(){if(fd>=0)::close(fd);}} f{::open(p.c_str(),O_RDWR|O_NOFOLLOW|O_CLOEXEC|(before?0:O_CREAT|O_EXCL),0600)};
    struct stat opened{};
    Need(f.fd>=0&&::fstat(f.fd,&opened)==0&&S_ISREG(opened.st_mode)&&opened.st_uid==::getuid()&&opened.st_nlink==1&&
         (!before||SameInode(old,opened)),"Exact owned fixture inode before write.");
    if(before){
        std::string actual(before->size(),'\0');std::size_t got=0;char extra;
        while(got<actual.size()){
            const auto r=::read(f.fd,actual.data()+got,actual.size()-got);
            if(r<0&&errno==EINTR)continue;
            Need(r>0,"Read owned original inode before write.");got+=static_cast<std::size_t>(r);
        }
        Need(actual==*before&&::read(f.fd,&extra,1)==0,"Opened owned inode bytes before mutation.");
    }
    Need(::lseek(f.fd,0,SEEK_SET)==0&&::ftruncate(f.fd,0)==0,"Truncate only exact owned test inode.");
    std::size_t count=0;
    while(count<after.size()){
        const auto n=::write(f.fd,after.data()+count,after.size()-count);
        if(n<0&&errno==EINTR)continue;
        Need(n>0,"Write complete owned test bytes.");count+=static_cast<std::size_t>(n);
    }
    struct stat finished{};Need(OwnedRegular(p,finished)&&SameInode(opened,finished)&&BoundedRead(p)==after,
        "Exact owned inode and bytes after test mutation.");
}
void RetainOwned(const fs::path& p,const fs::path& dest,std::string_view bytes){
    ConfinedParent(p);ConfinedParent(dest);struct stat old{},now{};
    Need(OwnedRegular(p,old)&&BoundedRead(p)==bytes&&!fs::exists(fs::symlink_status(dest)),"Exact generated negative for retention.");
    fs::rename(p,dest);
    Need(OwnedRegular(dest,now)&&SameInode(old,now)&&BoundedRead(dest)==bytes&&!fs::exists(p),"Retained exact negative inode and bytes.");
}
auto Inventory(const fs::path& root){
    std::map<fs::path,std::string> result;
    for(const auto& row:fs::recursive_directory_iterator(root)){
        Need(!row.is_symlink(),"Test fixture no symlinks.");
        if(row.is_regular_file())result.emplace(row.path().lexically_relative(root),Hash(Read(row.path())));
    }
    return result;
}
auto Open(const fs::path& p){
    std::string error;auto session=NativeEditSession::Open(p.string().c_str(),error);
    Need(bool(session),"Actual independent saved Project open",error);
    return std::move(*session);
}
void Refused(std::string_view label,bool refused,const std::string& error,std::string_view expected){
    Need(refused&&error.find(expected)!=std::string::npos,label,error);
    std::cout<<"SceneMotionRefusal,"<<label<<'\n';
}
}

#ifdef FATE_NATIVE_SCENE_MOTION_AUDITION_UI_TEST
void RunSceneMotionAuditionUi(NativeEditSession&,const fs::path&,const fs::path&,const fs::path&,
    const CharacterMotionClip&,const CharacterMotionClip&);
#endif
#ifdef FATE_NATIVE_SCENE_MOTION_BIND_UI_TEST
void RunSceneMotionBindUi(NativeEditSession&,const fs::path&,const fs::path&,
    const CharacterMotionClip&,const CharacterMotionClip&);
#endif

int main(int argc,char** argv){
 try{
    Need(argc==3,"Expected exact generated owned fixture directory and inventory SHA.");
    const auto base=fs::path(argv[1]);struct stat st{};
    Need(base.is_absolute()&&fs::canonical(base)==base&&base.parent_path()==fs::canonical(fs::temp_directory_path())&&
        base.filename().string().starts_with("fate-scene-bind-")&&::lstat(base.c_str(),&st)==0&&
        S_ISDIR(st.st_mode)&&st.st_uid==::getuid()&&(st.st_mode&0777)==0700,"Exact owned generated temp root required.");
    fixture_base=base;
    const auto pins=VerifyInventory(base,base/".inventory.json",argv[2]);
    Need(BoundedRead(base/".fixture-marker",128)==sentinel,"Exact generated fixture marker.");
    const auto root=base/"project",project=root/"navigation.project.json",recipe=root/"navigation.recipe.json",
        clip=base/"two-clips.glb",bad_clip=base/"wrong-parent.glb";
    constexpr std::string_view relative_manifest="characters/scene-rig.asset.json";
    const auto manifest_file=root/fs::path(relative_manifest),rig_file=root/"characters/scene-rig.glb";
    for(const auto& p:{project,recipe,clip,bad_clip,manifest_file,rig_file,root/"navigation.asset.json",
                       root/"navigation.brick.lock.json",root/"navigation_ring.glb"})
        Need(pins.contains(p),"Required exact generated input member.");
    const auto initial=BoundedRead(project);const auto descriptor=J::parse(initial);
    Need(descriptor.is_object()&&descriptor.size()==6&&descriptor.at("version")==1&&
        descriptor.at("recipe")=="navigation.recipe.json"&&descriptor.at("asset_manifest")=="navigation.asset.json"&&
        descriptor.at("brick_lockfile")=="navigation.brick.lock.json"&&
        descriptor.at("anime_ramp_profile")=="style/profiles/anime/programmable-cel-v1.json",
        "Generated scene motion Project requires exact local Recipe/environment/lock/ramp descriptor.");
    const auto& fidelity=descriptor.at("fidelity");const auto& presets=fidelity.at("presets");
    Need(fidelity.is_object()&&fidelity.size()==2&&fidelity.at("default")=="classic-cel"&&
        presets.is_array()&&presets.size()==3,"Fixed generated Fidelity catalog.");
    const std::array<std::string,3> names{"bishoujo","classic-cel","volumetric-anime"};
    for(std::size_t i=0;i<names.size();++i){
        const auto rel="style/profiles/anime/native-fidelity/"+names[i]+".json";
        Need(presets[i].is_object()&&presets[i].size()==2&&presets[i].at("path")==rel&&
            pins.contains(root/rel)&&presets[i].at("sha256")==pins.at(root/rel).sha,"Fixed generated Fidelity path/pin.");
    }
    const auto rig_doc=J::parse(BoundedRead(manifest_file)),env_doc=J::parse(BoundedRead(root/"navigation.asset.json"));
    Need(rig_doc.at("runtime").at("entry")=="scene-rig.glb"&&
        rig_doc.at("runtime").at("sha256")==pins.at(rig_file).sha&&
        env_doc.at("runtime").at("entry")=="navigation_ring.glb"&&
        env_doc.at("runtime").at("sha256")==pins.at(root/"navigation_ring.glb").sha,
        "Exact generated rig/environment manifest payloads.");
    Need(J::parse(BoundedRead(recipe)).at("steps").empty()&&
        J::parse(BoundedRead(root/"navigation.brick.lock.json")).at("packages").empty(),
        "Generated ordinary no-Brick fixture.");
    std::string error;NativeProjectSource preflight;ConfinedRead gate(pins);
    const auto verified=LoadNativeProjectForEdit(project.string().c_str(),error,preflight,&gate);
    Need(bool(verified)&&!verified->character&&preflight.project_path==project&&
        preflight.recipe_path==recipe&&preflight.project_bytes==initial&&preflight.recipe_bytes==BoundedRead(recipe),
        "Independent confined native preflight before any mutable open.",error);
    const auto evidence=base/"generated-negative-descriptors";
    Need(fs::create_directory(evidence),"Fresh generated negative evidence directory.");
    const auto original_recipe=Read(recipe),valid=Read(clip),invalid=Read(bad_clip);
    auto edit=Open(project);
    Need(!edit.Project().character,"Existing ordinary environment without a character.");
    auto bound=edit.BindFirstCharacter(fs::path(relative_manifest),{2.125F,1.F,.25F},error);
    Need(bool(bound),"Existing actual scene character binding API",error);
    edit=Open(project); // ordinary existing binding is independently reopened for the exact local seal
    Need(edit.Project().character&&!edit.Project().character_motion&&!edit.Project().character_binds_player,
         "Actual scene actor initially unanimated.");
    const auto seed=Read(project),material=edit.Project().character_material_sha256,
        rig=edit.Project().character_runtime_sha256;
    auto expected=J::parse(initial);expected["character"]={{"asset_manifest",std::string(relative_manifest)},
        {"position_meters",{2.125F,1.F,.25F}},{"binding","scene"}};
    Need(J::parse(seed)==expected,"Only existing ordinary character binding changed.");
    const auto frozen=Inventory(root);
    const auto inspected=NativeGlbMotionSource::Open(clip,error);
    const auto bad=NativeGlbMotionSource::Open(bad_clip,error);
    Need(inspected&&bad&&inspected->ClipNames()==std::vector<std::string>{"Idle","Run"},
         "Actual existing immutable two-clip catalog.");
    const auto expect_a=ReadSameRigGlbMotion(valid,0,*edit.Project().character,error);
    const auto expect_b=ReadSameRigGlbMotion(valid,1,*edit.Project().character,error);
    Need(expect_a&&expect_b,"Actual source GLB independent same-rig oracle.");
#ifdef FATE_NATIVE_SCENE_MOTION_AUDITION_UI_TEST
    RunSceneMotionAuditionUi(edit,project,clip,bad_clip,*expect_a,*expect_b);
    return EXIT_SUCCESS;
#endif
#ifdef FATE_NATIVE_SCENE_MOTION_BIND_UI_TEST
    RunSceneMotionBindUi(edit,project,clip,*expect_a,*expect_b);
    return EXIT_SUCCESS;
#endif

    const auto snapshot_refuse=[&](std::string_view what,auto&& call,std::string_view reason){
        const auto before=Inventory(root);error.clear();const bool ok=!call();
        Refused(what,ok,error,reason);Need(Inventory(root)==before,"Refusal leaves project file inventory unchanged.");
    };
    snapshot_refuse("wrong-rig-hierarchy",[&]{return edit.StageSceneGlbMotion(*bad,0,error);},"hierarchy");
    snapshot_refuse("unknown-clip",[&]{return edit.StageSceneGlbMotion(*inspected,2,error);},"listed motion clip");
    const auto a=edit.StageSceneGlbMotion(*inspected,0,error),b=edit.StageSceneGlbMotion(*inspected,1,error);
    Need(a&&b&&a->RelativePath()!=b->RelativePath(),"Two actual same-rig clips staged separately.",error);
    const auto ap=root/a->RelativePath(),bp=root/b->RelativePath();
    const auto ab=Read(ap),bb=Read(bp);
    Need(Hash(ab)==a->Sha256()&&Hash(bb)==b->Sha256()&&Read(project)==seed&&Read(recipe)==original_recipe,
        "Stage does not publish descriptor; exact digest paths.");
    auto staged_inventory=frozen;staged_inventory.emplace(a->RelativePath(),a->Sha256());staged_inventory.emplace(b->RelativePath(),b->Sha256());
    Need(Inventory(root)==staged_inventory,"Stage adds only the two complete digest files.");
    const auto repeated=edit.StageSceneGlbMotion(*inspected,0,error);
    Need(repeated&&repeated->RelativePath()==a->RelativePath()&&Inventory(root)==staged_inventory,"Deterministic existing stage reuse.");

    // Real dirty and preview controls on independent saved opens. No UI claim.
    auto dirty=Open(project);
    Need(dirty.SetSceneWind(std::array{.1F,0.F,0.F})&&dirty.IsDirty(),"Actual unsaved Recipe edit.");
    snapshot_refuse("dirty-stage",[&]{return dirty.StageSceneGlbMotion(*inspected,0,error);},"saved ordinary Project");
    snapshot_refuse("dirty-bind",[&]{return dirty.ConfigureSceneClip(*a,error);},"saved ordinary Project");
    auto redo=Open(project);
    Need(redo.SetSceneWind(std::array{.1F,0.F,0.F})&&redo.Undo(&error)&&!redo.IsDirty(),"Actual clean nonempty Redo history.");
    snapshot_refuse("clean-redo-stage",[&]{return redo.StageSceneGlbMotion(*inspected,0,error);},"Undo/Redo history");
    snapshot_refuse("clean-redo-bind",[&]{return redo.ConfigureSceneClip(*a,error);},"Undo/Redo history");
    auto undo=Open(project);
    Need(undo.SetSceneWind(std::array{.1F,0.F,0.F})&&undo.SetSceneWind(std::nullopt)&&!undo.IsDirty(),"Actual clean nonempty Undo history.");
    snapshot_refuse("clean-undo-stage",[&]{return undo.StageSceneGlbMotion(*inspected,0,error);},"Undo/Redo history");
    snapshot_refuse("clean-undo-bind",[&]{return undo.ConfigureSceneClip(*a,error);},"Undo/Redo history");
    auto preview=Open(project);Need(preview.PreviewSceneWind({.1F,0.F,0.F})&&!preview.IsDirty(),"Actual unsaved preview.");
    snapshot_refuse("preview-stage",[&]{return preview.StageSceneGlbMotion(*inspected,0,error);},"presentation preview");
    snapshot_refuse("preview-bind",[&]{return preview.ConfigureSceneClip(*a,error);},"presentation preview");
    auto fidelity_preview=Open(project);Need(fidelity_preview.PreviewFidelity(0),"Actual alternate Fidelity preview.");
    snapshot_refuse("fidelity-stage",[&]{return fidelity_preview.StageSceneGlbMotion(*inspected,0,error);},"presentation preview");
    snapshot_refuse("fidelity-bind",[&]{return fidelity_preview.ConfigureSceneClip(*a,error);},"presentation preview");
    // Separate ordinary loader-compatible role negatives.
    for(const auto name:{"player","route"}){
        auto doc=J::parse(seed);auto& c=doc.at("character");
        if(std::string_view(name)=="player"){c["binding"]="player";c["position_meters"]={0,0,0};}
        else c["route_goal_meters"]={3.F,0.F,0.F};
        const auto p=root/(std::string(name)+".project.json");Need(!fs::exists(p),"Fresh generated role fixture.");
        const auto role_bytes=doc.dump();WriteOwned(p,std::nullopt,role_bytes);auto role=Open(p);
        Need(std::string_view(name)=="player"?role.Project().character_binds_player:
            role.Project().character_route_goal.has_value(),"Actual loaded role negative.");
        snapshot_refuse(std::string(name)+"-stage",[&]{return role.StageSceneGlbMotion(*inspected,0,error);},"stationary scene character");
        snapshot_refuse(std::string(name)+"-bind",[&]{return role.ConfigureSceneClip(*a,error);},"stationary scene character");
        RetainOwned(p,evidence/p.filename(),role_bytes);
    }
    // Same ordinary bytes at a different Project path do not authorize
    // use of a prior Stage token; no ad hoc digest-file binding.
    const auto other=root/"other.project.json";Need(!fs::exists(other),"Fresh second generated Project.");
    WriteOwned(other,std::nullopt,seed);auto other_edit=Open(other);
    snapshot_refuse("different-project-token",[&]{return other_edit.ConfigureSceneClip(*a,error);},"different saved Project revision");
    RetainOwned(other,evidence/other.filename(),seed);
    WriteOwned(recipe,original_recipe,original_recipe+"\n");
    snapshot_refuse("grown-recipe-stage",[&]{return edit.StageSceneGlbMotion(*inspected,0,error);},"exceeds bounded read budget");
    snapshot_refuse("grown-recipe-bind",[&]{return edit.ConfigureSceneClip(*a,error);},"exceeds bounded read budget");
    WriteOwned(recipe,original_recipe+"\n",original_recipe);
    const auto stale_recipe=SameSizeReplacement(original_recipe,"5.25","5.35");
    auto expected_recipe=J::parse(original_recipe);expected_recipe["player_spawn_meters"][0]=5.35;
    Need(J::parse(stale_recipe)==expected_recipe,"Same-size semantic Recipe change, no unrelated field.");
    WriteOwned(recipe,original_recipe,stale_recipe);
    snapshot_refuse("stale-recipe-stage",[&]{return edit.StageSceneGlbMotion(*inspected,0,error);},"dependency changed");
    snapshot_refuse("stale-recipe-bind",[&]{return edit.ConfigureSceneClip(*a,error);},"dependency changed");
    WriteOwned(recipe,stale_recipe,original_recipe);
    WriteOwned(project,seed,seed+"\n");
    snapshot_refuse("grown-project-bind",[&]{return edit.ConfigureSceneClip(*a,error);},"exceeds bounded read budget");
    WriteOwned(project,seed+"\n",seed);
    const auto stale_project=SameSizeReplacement(seed,"2.125","2.225");
    auto expected_project=J::parse(seed);expected_project["character"]["position_meters"][0]=2.225;
    Need(J::parse(stale_project)==expected_project,"Same-size semantic Project change, no unrelated field.");
    WriteOwned(project,seed,stale_project);
    snapshot_refuse("stale-project-bind",[&]{return edit.ConfigureSceneClip(*a,error);},"dependency changed");
    WriteOwned(project,stale_project,seed);
    // The input file may change after Read Clips; the immutable snapshot must
    // still stage the original selected bytes, not reinterpret the new file.
    WriteOwned(clip,valid,invalid);
    const auto same=edit.StageSceneGlbMotion(*inspected,1,error);
    Need(same&&same->Sha256()==b->Sha256()&&Read(bp)==bb,"Inspected immutable GLB snapshot retained.");
    WriteOwned(clip,invalid,valid);
    const auto linked=root/"linked-stage-test.json";
    struct stat staged_inode{},alias_inode{};
    Need(OwnedRegular(ap,staged_inode)&&BoundedRead(ap)==ab&&!fs::exists(fs::symlink_status(linked)),"Exact owned stage for intentional hardlink negative.");
    fs::create_hard_link(ap,linked);
    snapshot_refuse("staged-hardlink",[&]{return edit.ConfigureSceneClip(*a,error);},"must not be a linked file");
    struct stat now{};Need(OwnedRegular(linked,alias_inode,false)&&OwnedRegular(ap,now,false)&&SameInode(staged_inode,alias_inode)&&SameInode(alias_inode,now)&&alias_inode.st_nlink==2&&Read(linked)==ab&&fs::remove(linked),"Remove only the known intentional hardlink alias.");
    Need(OwnedRegular(ap,now)&&SameInode(staged_inode,now)&&BoundedRead(ap)==ab,"Exact staged inode restored after alias negative.");
    WriteOwned(ap,ab,ab+" ");
    snapshot_refuse("tampered-stage-bytes",[&]{return edit.ConfigureSceneClip(*a,error);},"bytes changed");
    WriteOwned(ap,ab+" ",ab);
    bool invoked=false;
    snapshot_refuse("candidate-preflight",[&]{return edit.ConfigureSceneClip(*a,error,[&](const NativeProject& c,std::string& e){
        invoked=c.character_motion_sha256==a->Sha256();e="intentional renderer preflight refusal";return false;});},
        "intentional renderer preflight refusal");
    Need(invoked,"Actual verified candidate reaches renderer callback.");
    // An actual cooperator changes staged bytes in the callback; transaction
    // must refuse, not publish stale descriptor. Restore only own generated file.
    error.clear();
    Need(!edit.ConfigureSceneClip(*a,error,[&](const NativeProject&,std::string&){WriteOwned(ap,ab,ab+" ");return true;})&&
         error.find("bytes changed")!=std::string::npos&&Read(project)==seed&&Read(ap)==ab+" ",
         "Post-preflight staged-byte drift refused.",error);
    std::cout<<"SceneMotionRefusal,post-preflight-drift\n";WriteOwned(ap,ab+" ",ab);
    Need(Inventory(root)==staged_inventory,"Only disposable mutated file restored.");
    const auto manifest=root/fs::path(relative_manifest);const auto manifest_bytes=Read(manifest);
    error.clear();
    Need(!edit.ConfigureSceneClip(*a,error,[&](const NativeProject&,std::string&){WriteOwned(manifest,manifest_bytes,manifest_bytes+" ");return true;})&&
         error.find("exceeds bounded read budget")!=std::string::npos&&Read(project)==seed&&Read(manifest)==manifest_bytes+" ",
         "Reviewed full consumed closure rejects grown dependency after candidate callback.",error);
    std::cout<<"SceneMotionRefusal,post-preflight-dependency-growth\n";WriteOwned(manifest,manifest_bytes+" ",manifest_bytes);
    Need(Inventory(root)==staged_inventory,"Only disposable grown dependency restored.");
    const auto stale_manifest=SameSizeReplacement(manifest_bytes,"fate.fixture.scene-rig","fate.fixture.scene-xig");
    auto expected_manifest=J::parse(manifest_bytes);expected_manifest["asset"]["id"]="fate.fixture.scene-xig";
    Need(J::parse(stale_manifest)==expected_manifest,"Same-size semantic manifest change, no unrelated field.");
    error.clear();
    Need(!edit.ConfigureSceneClip(*a,error,[&](const NativeProject&,std::string&){WriteOwned(manifest,manifest_bytes,stale_manifest);return true;})&&
         error.find("dependency changed")!=std::string::npos&&Read(project)==seed&&Read(manifest)==stale_manifest,
         "Reviewed full consumed closure rechecked same-size dependency after candidate callback.",error);
    std::cout<<"SceneMotionRefusal,post-preflight-dependency-drift\n";WriteOwned(manifest,stale_manifest,manifest_bytes);
    Need(Inventory(root)==staged_inventory,"Only disposable dependency test mutation restored.");

    const auto actual_a=edit.ConfigureSceneClip(*a,error);
    Need(bool(actual_a),"Actual explicit first scene clip bind.",error);
    auto current=Open(project);
    const auto verify=[&](const NativeEditSession& session,const auto& receipt,const CharacterMotionClip& reference){
        const auto& p=session.Project();
        Need(p.character&&p.character_motion&&p.character_runtime_sha256==rig&&
             p.character_material_sha256==material&&p.character_motion_sha256==receipt.Sha256()&&
             p.character_motion->duration_seconds==reference.duration_seconds&&
             p.character_motion->tracks.size()==reference.tracks.size(),"Independent cold clip identity.");
        NativeCharacterMotion loaded,source;
        Need(loaded.Initialize(*p.character,*p.character_motion)&&source.Initialize(*p.character,reference),"Actual native clip samplers.");
        std::vector<CharacterMatrix> held;
        for(float fraction:{0.F,.25F,.5F,.75F}){
            const auto t=fraction*reference.duration_seconds;
            Need(loaded.SampleLoop(t)&&source.SampleLoop(t)&&std::ranges::equal(loaded.WorldPose(),source.WorldPose()),
                 "Exact CPU native source vs persisted clip sampled poses.");
            if(fraction==0.F)held.assign(loaded.WorldPose().begin(),loaded.WorldPose().end());
            if(fraction==.25F)Need(!std::ranges::equal(loaded.WorldPose(),held),"Real selected clip moves a branch.");
        }
    };
    verify(current,*a,*expect_a);
    auto first_json=J::parse(seed);
    first_json["character"]["motion"]={{"path",a->RelativePath().generic_string()},{"sha256",a->Sha256()}};
    Need(J::parse(Read(project))==first_json&&Read(recipe)==original_recipe,"First bind changes only motion.");
    snapshot_refuse("stale-stage-token",[&]{return current.ConfigureSceneClip(*b,error);},"different saved Project revision");
    const auto a_current=current.StageSceneGlbMotion(*inspected,0,error);Need(bool(a_current),"Stage on current saved revision.");
    snapshot_refuse("unchanged-clip",[&]{return current.ConfigureSceneClip(*a_current,error);},"has not changed");

    const auto hit=current.ConfigureClipHitstop(NativeClipHitstop{.25,6},error);
    Need(bool(hit),"Actual existing hitstop authoring.",error);current=Open(project);
    const auto with_hit=current.StageSceneGlbMotion(*inspected,1,error);Need(bool(with_hit),"Restage current hitstop revision.");
    snapshot_refuse("hitstop-marker",[&]{return current.ConfigureSceneClip(*with_hit,error);},"Clear saved hitstop and smear");
    const auto smear=current.ConfigureClipSmear(NativeClipSmear{"Child",{0,0,0},.3,{.2F,.05F,.03F,.16F,1.5F}},error);
    Need(bool(smear),"Actual existing smear authoring.",error);current=Open(project);
    const auto with_both=current.StageSceneGlbMotion(*inspected,1,error);Need(bool(with_both),"Can stage without rebinding when old cues exist.");
    snapshot_refuse("both-markers",[&]{return current.ConfigureSceneClip(*with_both,error);},"Clear saved hitstop and smear");
    const auto clear_hit=current.ConfigureClipHitstop(std::nullopt,error);Need(bool(clear_hit),"Explicit separate hitstop clear.");current=Open(project);
    const auto with_smear=current.StageSceneGlbMotion(*inspected,1,error);Need(bool(with_smear),"Restage exact current revision.");
    snapshot_refuse("smear-marker",[&]{return current.ConfigureSceneClip(*with_smear,error);},"Clear saved hitstop and smear");
    const auto clear_smear=current.ConfigureClipSmear(std::nullopt,error);Need(bool(clear_smear),"Explicit separate smear clear.");current=Open(project);
    snapshot_refuse("stale-after-clear",[&]{return current.ConfigureSceneClip(*with_smear,error);},"different saved Project revision");
    const auto b_current=current.StageSceneGlbMotion(*inspected,1,error);Need(bool(b_current),"Restage after explicit marker clear.");
    const auto actual_b=current.ConfigureSceneClip(*b_current,error);
    Need(bool(actual_b),"Actual explicit replacement scene clip after clear.",error);
    current=Open(project);verify(current,*b_current,*expect_b);
    first_json["character"]["motion"]={{"path",b_current->RelativePath().generic_string()},{"sha256",b_current->Sha256()}};
    Need(J::parse(Read(project))==first_json&&Read(recipe)==original_recipe&&Read(ap)==ab&&Read(bp)==bb&&
         Read(clip)==valid&&Read(bad_clip)==invalid,"Replacement keeps source and old clip, only motion binding changes.");
    std::cout<<"SceneMotionBinding,"<<a->RelativePath().generic_string()<<','<<b_current->RelativePath().generic_string()<<'\n';
    std::cout<<"ACTUAL_SCENE_MOTION_BIND_CPU explicit stage, first bind, marker refusal/clear, replacement, independent cold native pose. No UI/GPU/Play/art.\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
