#pragma once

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
namespace fate::test::environment_revision {
inline void Need(bool value,std::string_view message){if(!value)throw std::runtime_error(std::string(message));}
inline std::string Hash(std::string_view b){return picosha2::hash256_hex_string(b.begin(),b.end());}
constexpr std::string_view inventory_name=".environment-review-inventory.json";
constexpr std::string_view sentinel="Fate disposable environment review fixture v1\n";
constexpr std::uintmax_t max_file=8U*1024U*1024U,max_total=32U*1024U*1024U;
using J=nlohmann::json;
inline bool Regular(const fs::path& path){
    struct stat st{};
    return ::lstat(path.c_str(),&st)==0&&S_ISREG(st.st_mode)&&st.st_uid==::getuid()&&
        st.st_nlink==1&&fs::canonical(path)==path;
}
inline bool Hex(std::string_view s){
    return s.size()==64&&std::ranges::all_of(s,[](char x){return (x>='0'&&x<='9')||(x>='a'&&x<='f');});
}
inline std::string BoundedRead(const fs::path& p,std::uintmax_t cap){
    Need(Regular(p),"Generated input must be an owner regular canonical single-link file.");
    const auto size=fs::file_size(p);Need(size>0&&size<=cap,"Generated input exceeds bounded file budget.");
    auto b=ReadNativeSourceFile(p);Need(b.size()==size&&fs::file_size(p)==size,"Generated input size changed.");return b;
}
struct Pin{std::uintmax_t bytes;std::string sha;};
using Pins=std::map<fs::path,Pin>;
inline Pins PinInventory(const fs::path& root,std::string_view marker_sha){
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

// Shared exact generated source preflight for CPU and actual SDL fixture.
struct OpenedFixture {fs::path project,root,recipe;std::string descriptor,recipe_before;};
inline OpenedFixture VerifyFixture(const char* project_file,std::string_view inventory_pin)
{
    const auto p=fs::u8path(project_file),root=p.parent_path(),recipe=root/"navigation.recipe.json";
    struct stat st{};
    Need(p.is_absolute()&&p.filename()=="navigation.project.json"&&fs::canonical(root)==root&&
         root.parent_path()==fs::canonical(fs::temp_directory_path())&&root.filename().string().starts_with("fate-env-review-")&&
         ::lstat(root.c_str(),&st)==0&&S_ISDIR(st.st_mode)&&st.st_uid==::getuid()&&(st.st_mode&0777)==0700,
         "Only an exact private generated temporary fixture is writable by this test.");
    const auto pins=PinInventory(root,inventory_pin);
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
    auto preflight=LoadNativeProjectForEdit(project_file,error,source,&gate);
    Need(bool(preflight)&&source.project_path==p&&source.recipe_path==recipe&&
         source.project_bytes==descriptor&&source.recipe_bytes==recipe_before,
         "Exact confined generated dependency preflight refused.");
    return {p,root,recipe,descriptor,recipe_before};
}
} // namespace fate::test::environment_revision
