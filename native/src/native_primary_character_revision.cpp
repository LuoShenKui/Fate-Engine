#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <cerrno>
#include <fstream>
#include <initializer_list>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>
#if defined(__linux__)
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <sys/stat.h>
#include <linux/fs.h>
#elif defined(__APPLE__)
#include <stdio.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
namespace fs=std::filesystem;
using J=nlohmann::ordered_json;
using Revision=NativeEditSession::PrimaryCharacterRevision;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
std::string Hash(std::string_view x){return picosha2::hash256_hex_string(x.begin(),x.end());}
std::string Text(const fs::path& p){const auto x=p.generic_u8string();return {x.begin(),x.end()};}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
fs::path Local(const fs::path& root,const fs::path& input){
    Need(!input.empty()&&!input.has_root_path(),"Use a Project-relative regular CharacterAsset file.");
    const auto str=Text(input);Need(std::ranges::none_of(str,[](unsigned char c){return c<32||c==127||std::string_view("\\:\"<>|?*").find(c)!=std::string_view::npos;}),
         "Use a portable Project-relative CharacterAsset path.");
    Need(std::ranges::all_of(input,[](const auto& p){return p!=".."&&p!="."&&!p.empty();}),"Project dependency must not traverse directories.");
    const auto file=(root/input).lexically_normal();const auto rel=file.lexically_relative(root);
    Need(!rel.empty()&&*rel.begin()!=".."&&fs::is_regular_file(fs::symlink_status(file))&&fs::canonical(file)==file,
         "Project dependency must be a regular local file without symlinks.");
    return file;
}
struct Stamp {std::string sha; std::uintmax_t bytes; bool operator==(const Stamp&)const=default;};
Stamp FileStamp(const fs::path& f,std::uintmax_t limit){
    const auto size=fs::file_size(f);Need(size>0&&size<=limit,"Character revision dependency exceeds bounded read budget.");
    std::ifstream in(f,std::ios::binary);Need(bool(in),"Cannot read CharacterAsset dependency.");
    std::array<char,8192> block{};picosha2::hash256_one_by_one h;std::uintmax_t count=0;
    while(in){in.read(block.data(),static_cast<std::streamsize>(block.size()));const auto n=static_cast<std::uintmax_t>(in.gcount());
        Need(n<=limit-count,"Dependency exceeded review budget while hashing.");count+=n;h.process(block.begin(),block.begin()+static_cast<std::ptrdiff_t>(n));}
    Need(in.eof()&&!in.bad()&&count==size&&fs::file_size(f)==size,"Character revision dependency changed while reading.");
    h.finish();return {picosha2::get_hash_hex_string(h),count};
}
// Captures actual dependencies consumed by the existing loader, not a
// guessed list of manifest paths. Both old and proposed full closures are
// sealed and rechecked while the cooperating descriptor write slot is held.
struct Closure final:NativeProjectFileAccess{
    fs::path root;
    std::map<std::string,Stamp> files;
    // Opt-in resource admission for inactive catalog exploration. Existing
    // ordinary revision/fork observers retain their prior behavior.
    bool bounded=false;
    std::map<std::string,std::uintmax_t> reserved;
    std::uintmax_t reserved_total{};
    explicit Closure(fs::path p,bool bound=false):root(std::move(p)),bounded(bound){}
    std::string Name(const fs::path& p)const{
        auto file=fs::absolute(p).lexically_normal();auto rel=file.lexically_relative(root);
        Need(Local(root,rel)==file,"Nonlocal project dependency.");return Text(rel);
    }
    void BeforeRead(const fs::path& p)override{
        const auto name=Name(p);
        if(!bounded)return;
        const auto size=fs::file_size(Local(root,fs::u8path(name)));
        constexpr std::uintmax_t max_file=128U*1024U*1024U,max_total=512U*1024U*1024U;
        Need(size>0&&size<=max_file,"Hair catalog dependency exceeds bounded pre-read file size.");
        if(const auto it=reserved.find(name);it!=reserved.end()){
            Need(it->second==size,"Hair catalog dependency changed before another read.");
            return;
        }
        Need(reserved.size()<4096&&size<=max_total-reserved_total,
             "Hair catalog dependency exceeds bounded pre-read closure budget.");
        reserved.emplace(name,size);reserved_total+=size;
    }
    void AfterRead(const fs::path& p,std::string_view b)override{
        auto k=Name(p);
        if(bounded){
            const auto it=reserved.find(k);
            Need(it!=reserved.end()&&it->second==b.size()&&fs::file_size(Local(root,fs::u8path(k)))==it->second,
                 "Hair catalog dependency changed while reading or was not pre-read admitted.");
        }
        Stamp s{Hash(b),b.size()};auto [it,added]=files.try_emplace(k,s);
        Need(added||it->second==s,"Project dependency changed during load.");
    }
    void Check()const{
        if(bounded)Need(files.size()==reserved.size(),"Reviewed hair catalog contains unconsumed pre-read references.");
        for(const auto& [path,s]:files)Need(FileStamp(Local(root,fs::u8path(path)),s.bytes)==s,
            "Reviewed Project dependency changed; reopen and re-review.");
    }
};
// Passive open observer does not impose new path restrictions on ordinary
// editor loading. Only model replacement requires a portable complete seal.
struct OpenObserver final:NativeProjectFileAccess {
    std::map<fs::path,Stamp> files;
    bool consistent=true;
    void BeforeRead(const fs::path&)override{}
    void AfterRead(const fs::path& p,std::string_view b)override{
        auto f=fs::absolute(p).lexically_normal();Stamp stamp{Hash(b),b.size()};
        auto [i,added]=files.try_emplace(f,stamp);
        if(!added&&i->second!=stamp)consistent=false;
    }
};
struct Asset {Revision revision;fs::path runtime;J metadata;};
Asset ReadAsset(const fs::path& root,const fs::path& relative){
    const auto manifest=Local(root,relative);const auto size=fs::file_size(manifest);
    Need(size>0&&size<=1024U*1024U,"CharacterAsset manifest exceeds review budget.");
    std::ifstream input(manifest,std::ios::binary);std::string bytes(static_cast<std::size_t>(size),'\0');
    Need(bool(input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())))&&input.peek()==std::char_traits<char>::eof()&&!input.bad(),
         "CharacterAsset manifest changed while reading.");
    auto j=J::parse(bytes);
    Need(j.at("asset").at("type")=="CharacterAsset"&&j.at("license").at("id")=="Fate-Internal-Original"&&
         j.at("runtime").at("format")=="glb"&&j.at("dependencies").is_array()&&j.at("dependencies").empty(),
         "Reviewed primary revision requires an existing original cooked embedded CharacterAsset, no undeclared external dependencies.");
    const auto rel=fs::u8path(j.at("runtime").at("entry").get<std::string>());
    Need(!rel.has_root_path()&&!rel.empty()&&std::ranges::all_of(rel,[](const auto& q){return q!="."&&q!=".."&&!q.empty();}),"CharacterAsset payload must be relative without traversal.");
    auto payload=Local(root,(manifest.parent_path().lexically_relative(root)/rel).lexically_normal());
    const auto runtime=j.at("runtime").at("sha256").get<std::string>();
    Need(Digest(runtime)&&FileStamp(payload,128U*1024U*1024U).sha==runtime,"CharacterAsset payload does not match its existing manifest digest.");
    return {{manifest.lexically_relative(root),Hash(bytes),runtime},payload.lexically_relative(root),std::move(j)};
}
struct StaticReviewedAsset {NativeEditSession::StaticAssetRevision revision;fs::path payload;J metadata;};
StaticReviewedAsset ReadStaticAsset(const fs::path& root,const fs::path& relative){
    const auto manifest=Local(root,relative);const auto size=fs::file_size(manifest);
    Need(size>0&&size<=1024U*1024U,"Static asset manifest exceeds review budget.");
    std::ifstream input(manifest,std::ios::binary);std::string bytes(static_cast<std::size_t>(size),'\0');
    Need(bool(input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())))&&input.peek()==std::char_traits<char>::eof()&&!input.bad(),"Static asset manifest changed while reading.");
    auto j=J::parse(bytes);
    Need(j.at("asset").at("type")=="SceneAsset"&&j.at("runtime").at("format")=="glb"&&j.at("dependencies").is_array()&&j.at("dependencies").empty(),"Reviewed replacement requires an embedded cooked SceneAsset.");
    const auto rel=fs::u8path(j.at("runtime").at("entry").get<std::string>());
    Need(!rel.has_root_path()&&!rel.empty()&&std::ranges::all_of(rel,[](const auto& q){return q!="."&&q!=".."&&!q.empty();}),"Static payload must be local and relative without traversal.");
    auto payload=Local(root,(manifest.parent_path().lexically_relative(root)/rel).lexically_normal());
    const auto runtime=j.at("runtime").at("sha256").get<std::string>();
    Need(Digest(runtime)&&FileStamp(payload,64U*1024U*1024U).sha==runtime,"Static GLB checksum differs from its manifest.");
    return {{manifest.lexically_relative(root),Hash(bytes),runtime},payload.lexically_relative(root),std::move(j)};
}
using EnvironmentRevision=NativeEditSession::EnvironmentRevision;
EnvironmentRevision AsEnvironment(const StaticReviewedAsset& a){
    return {a.revision.manifest,a.revision.manifest_sha256,a.revision.runtime_sha256};
}
void EnvironmentRevisionPair(const StaticReviewedAsset& old,const StaticReviewedAsset& newer){
    Need(old.revision.manifest!=newer.revision.manifest&&old.payload!=newer.payload&&
        old.revision.runtime_sha256!=newer.revision.runtime_sha256,"Choose a distinct immutable environment manifest and payload.");
    auto a=old.metadata,b=newer.metadata;
    Need(a.at("asset").at("version").is_string()&&b.at("asset").at("version").is_string()&&
        a.at("asset").at("version")!=b.at("asset").at("version"),"Environment revision requires a distinct existing asset version.");
    // No license, provenance, stable asset ID, category, compatibility or
    // unknown metadata substitution is admitted in this visual-only path.
    a.at("asset").erase("version");b.at("asset").erase("version");
    for(auto key:{"entry","sha256"}){a.at("runtime").erase(key);b.at("runtime").erase(key);}
    Need(a==b,"Environment asset ID, license, provenance or compatibility metadata differs.");
}
std::string EnvironmentDescriptor(const NativeProjectSource& source,const EnvironmentRevision& candidate){
    auto doc=J::parse(source.project_bytes);doc.at("asset_manifest")=Text(candidate.manifest);
    return doc.dump(2)+'\n';
}
bool SameBackground(const SceneGeometry& a,const SceneGeometry& b){
    if(bool(a.background)!=bool(b.background))return false;
    if(!a.background)return true;
    const auto& x=*a.background;const auto& y=*b.background;
    return x.first_index==y.first_index&&x.end_index==y.end_index&&
        x.first_component==y.first_component&&x.end_component==y.end_component;
}
void VisualEnvironmentOnly(const NativeProject& old,const NativeProject& next){
    const auto& a=old.geometry;const auto& b=next.geometry;
    Need(!next.empty_scene&&old.asset_id==next.asset_id&&old.recipe_id==next.recipe_id&&old.recipe_sha256==next.recipe_sha256&&
        old.static_instances==next.static_instances&&old.player_spawn==next.player_spawn&&
        old.player_spawn_facing_degrees==next.player_spawn_facing_degrees&&old.scene_wind_acceleration==next.scene_wind_acceleration&&
        old.active_fidelity==next.active_fidelity&&old.bricks.size()==next.bricks.size(),
        "Reviewed environment must retain the existing Recipe, authored instances and world identity.");
    Need(std::ranges::equal(a.CollisionPositions(),b.CollisionPositions())&&
         std::ranges::equal(a.CollisionTriangles(),b.CollisionTriangles())&&
         std::ranges::equal(a.CollisionPartitions(),b.CollisionPartitions()),
         "Visual-only environment revision requires exact complete composed collision positions, triangles and partitions.");
    // Initial scope also keeps indexed render geometry exact: change only
    // existing appearance, not the visible world layout or picking.
    Need(a.positions==b.positions&&a.triangles==b.triangles&&SameBackground(a,b)&&
         a.no_scene_shadow==b.no_scene_shadow&&old.static_triangle_starts==next.static_triangle_starts&&old.static_box_fits==next.static_box_fits,
         "Visual-only environment revision requires the same indexed render geometry, partitions and picking ranges.");
    const auto actor=[](const NativeActorBinding& x,const NativeActorBinding& y){
        return bool(x.character)==bool(y.character)&&x.character_runtime_sha256==y.character_runtime_sha256&&
            x.character_material_sha256==y.character_material_sha256&&x.character_identity_sha256==y.character_identity_sha256&&
            x.character_motion_sha256==y.character_motion_sha256&&x.character_scene_feature_sha256==y.character_scene_feature_sha256&&x.character_binds_player==y.character_binds_player&&
            x.character_position==y.character_position&&x.character_route_goal==y.character_route_goal;
    };
    Need(actor(old,next)&&old.additional_actors.size()==next.additional_actors.size(),"Environment revision changed an actor binding.");
    for(std::size_t i=0;i<old.additional_actors.size();++i){
        const auto& x=old.additional_actors[i];const auto& y=next.additional_actors[i];
        Need(x.id==y.id&&x.yaw_degrees==y.yaw_degrees&&x.support_sole_material==y.support_sole_material&&actor(x.binding,y.binding),
             "Environment revision changed a routed or placed actor binding.");
    }
}
void ExactEnvironmentClosure(std::map<std::string,Stamp> prior,const Closure& candidate,
    const std::string& project_name,const StaticReviewedAsset& old,const StaticReviewedAsset& newer)
{
    auto next=candidate.files;Need(prior.erase(project_name)==1,"Original Project dependency not captured.");
    const auto om=Text(old.revision.manifest),op=Text(old.payload),nm=Text(newer.revision.manifest),np=Text(newer.payload);
    Need(prior.contains(om)&&prior.contains(op)&&next.contains(nm)&&next.contains(np)&&
        prior.at(om).sha==old.revision.manifest_sha256&&prior.at(op).sha==old.revision.runtime_sha256&&
        next.at(nm).sha==newer.revision.manifest_sha256&&next.at(np).sha==newer.revision.runtime_sha256,
        "Exact reviewed source and candidate manifest/payload must be actually consumed.");
    for(const auto& [k,v]:prior)if(auto it=next.find(k);it!=next.end())
        Need(it->second==v,"Shared consumed dependency changed during environment review.");
    // Existing shared uses (e.g. same GLB also used as a prop) are retained
    // automatically; only these explicit old/new paths may enter/leave.
    for(const auto& k:{om,op,nm,np}){prior.erase(k);next.erase(k);}
    Need(prior==next,"Unexpected consumed dependency change in environment revision.");
}
// This review only binds locally installed, explicitly pinned v1 documents.
// The native loader remains the sole decoder of the lighting values.
using PairedMoodRevision=NativeEditSession::PairedMoodFidelityRevision;
constexpr std::uintmax_t mood_document_limit=1024U*1024U;
J StrictMoodJson(const std::string& bytes){
    std::vector<std::set<std::string>> keys;
    return J::parse(bytes,[&](int depth, J::parse_event_t event,J& value){
        Need(depth<=32,"Reviewed JSON nesting exceeds budget.");
        if(event==J::parse_event_t::object_start)keys.emplace_back();
        if(event==J::parse_event_t::key)
            Need(!keys.empty()&&keys.back().insert(value.get<std::string>()).second,"Duplicate reviewed JSON key.");
        if(event==J::parse_event_t::object_end)keys.pop_back();
        return true;
    });
}
void MoodKeys(const J& j,std::initializer_list<std::string_view> required,
    std::initializer_list<std::string_view> optional={}){
    Need(j.is_object(),"Reviewed Fidelity object required.");
    for(const auto key:required)Need(j.contains(std::string(key)),"Missing reviewed Fidelity field.");
    for(auto it=j.begin();it!=j.end();++it)
        Need(std::ranges::find(required,std::string_view(it.key()))!=required.end()||std::ranges::find(optional,std::string_view(it.key()))!=optional.end(),
            "Unknown reviewed Fidelity field.");
}
std::string ReadMoodDocument(const fs::path& file,std::string_view pin){
    Need(Digest(pin),"Explicit lowercase SHA256 required for reviewed Fidelity.");
    const auto size=fs::file_size(file);
    Need(size>0&&size<=mood_document_limit,"Reviewed Fidelity document exceeds bounded read budget.");
    std::ifstream in(file,std::ios::binary);std::string bytes(static_cast<std::size_t>(size),'\0');
    Need(bool(in.read(bytes.data(),static_cast<std::streamsize>(size)))&&in.peek()==std::char_traits<char>::eof()&&!in.bad()&&
        fs::file_size(file)==size&&Hash(bytes)==pin,"Reviewed Fidelity document digest or size mismatch.");
    return bytes;
}
bool MoodId(std::string_view id){
    return !id.empty()&&id.size()<=32&&id!="base"&&std::ranges::all_of(id,[](char c){
        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-';
    });
}
void MoodVector(const J& vec){
    Need(vec.is_array()&&vec.size()==3&&std::ranges::all_of(vec,[](const auto& v){return v.is_number();}),
        "Reviewed Fidelity vectors require exactly three numeric values.");
}
void MoodLabel(const J& field){
    const auto label=field.get<std::string>();
    Need(!label.empty()&&label.size()<=100&&std::ranges::none_of(label,[](unsigned char c){return c<32||c==127;}),
        "Reviewed Fidelity label must be nonempty bounded text.");
}
const std::set<std::string> paired_mood_ids{"sunny-afternoon","sunset-backlight","oppressive-overcast","extreme-dramatic"};
void MoodRampShape(const J& j){
    MoodKeys(j,{"schemaVersion","id","version","track","style","defaultRamp","materialOverrides"});
    Need(j.at("schemaVersion").is_number_integer()&&j.at("schemaVersion")==1,"Only exact existing integer ramp schemaVersion 1 is reviewable.");
    const auto ramp=[](const J& r){
        MoodKeys(r,{"colors","thresholds","softness","antialias"});
        Need(r.at("colors").is_array(),"Reviewed ramp colors must be an array.");
        for(const auto& c:r.at("colors")){
            MoodKeys(c,{"r","g","b"});
            Need(c.at("r").is_number()&&c.at("g").is_number()&&c.at("b").is_number(),"Reviewed ramp colors require numbers.");
        }
        for(const auto* key:{"thresholds","softness"})
            Need(r.at(key).is_array()&&std::ranges::all_of(r.at(key),[](const auto& v){return v.is_number();}),"Reviewed ramp stops require numbers.");
    };
    ramp(j.at("defaultRamp"));
    Need(j.at("materialOverrides").is_array(),"Reviewed ramp overrides must be an array.");
    for(const auto& m:j.at("materialOverrides")){MoodKeys(m,{"semantic","region","ramp"});ramp(m.at("ramp"));}
}
struct ReviewedMoodDocuments{
    PairedMoodRevision revision;
    Stamp preset,ramp;
};
ReviewedMoodDocuments ReadMoodDocuments(const fs::path& root,const fs::path& relative,std::string_view pin){
    const auto path=Local(root,relative);
    const auto bytes=ReadMoodDocument(path,pin);const auto j=StrictMoodJson(bytes);
    MoodKeys(j,{"version","id","label","ramp","ramp_sha256","key_light","features","actor_moods","scene_moods"},
        {"face_key","actor_key_light","actor_key_space","actor_shadow_tint_linear","actor_exposure_linear",
         "viewport_samples","runtime_supersample","scene_shadows","actor_outline"});
    Need(j.at("version").is_number_integer()&&j.at("version")==1,"Only exact existing Fidelity v1 is reviewable.");
    const auto id=j.at("id").get<std::string>();Need(MoodId(id),"New Fidelity requires a stable lowercase ID.");
    MoodLabel(j.at("label"));MoodVector(j.at("key_light"));
    for(const auto* key:{"actor_key_light","actor_shadow_tint_linear","actor_exposure_linear"})
        if(j.contains(key))MoodVector(j.at(key));
    MoodKeys(j.at("features"),{"outline","eye","hair","face"});
    if(j.contains("actor_outline")){
        const auto& o=j.at("actor_outline");MoodKeys(o,{"shadow_pixels","lit_pixels","linear_ink"});
        Need(o.at("shadow_pixels").is_number()&&o.at("lit_pixels").is_number(),"Reviewed outline widths require numbers.");
        MoodVector(o.at("linear_ink"));
    }
    const auto& actors=j.at("actor_moods");const auto& scenes=j.at("scene_moods");
    Need(actors.is_array()&&actors.size()==4&&scenes.is_object()&&scenes.size()==4,
        "Exactly four complete paired actor and scene moods are required.");
    std::set<std::string> actor_ids,scene_ids;
    for(const auto& a:actors){
        MoodKeys(a,{"id","label","key","key_space","shadow_tint_linear"},{"face_key","exposure_linear"});
        MoodLabel(a.at("label"));MoodVector(a.at("key"));MoodVector(a.at("shadow_tint_linear"));
        if(a.contains("exposure_linear"))MoodVector(a.at("exposure_linear"));
        Need(actor_ids.insert(a.at("id").get<std::string>()).second,"Duplicate paired actor mood.");
    }
    for(const auto& [id,s]:scenes.items()){
        scene_ids.insert(id);
        MoodKeys(s,{"key","environment_tint_linear","sky_tint_linear","shadows"});
    }
    Need(actor_ids==paired_mood_ids&&scene_ids==paired_mood_ids,"Four specific matching actor and scene mood IDs are required.");
    const auto ramp_ref=fs::u8path(j.at("ramp").get<std::string>());
    Need(!ramp_ref.empty()&&!ramp_ref.has_root_path()&&
        std::ranges::all_of(ramp_ref,[](const auto& p){return p!="."&&p!=".."&&!p.empty();}),
        "Reviewed ramp path must be relative without traversal.");
    const auto ramp=Local(root,path.parent_path()==root?ramp_ref:path.parent_path().lexically_relative(root)/ramp_ref);
    Need(path!=ramp,"Reviewed preset and ramp must be separate documents.");
    const auto ramp_pin=j.at("ramp_sha256").get<std::string>();
    const auto ramp_bytes=ReadMoodDocument(ramp,ramp_pin);MoodRampShape(StrictMoodJson(ramp_bytes));
    return {{path.lexically_relative(root),ramp.lexically_relative(root),std::string(pin),ramp_pin,id,{},{}},
        {Hash(bytes),bytes.size()},{Hash(ramp_bytes),ramp_bytes.size()}};
}
std::string MoodDescriptor(const NativeProjectSource& source,const NativeProject& old,const ReviewedMoodDocuments& docs){
    auto doc=StrictMoodJson(source.project_bytes);
    auto& fidelity=doc.at("fidelity");MoodKeys(fidelity,{"default","presets"});
    auto& presets=fidelity.at("presets");
    Need(presets.is_array()&&presets.size()==old.fidelity_profiles.size()&&presets.size()<16,
         "Expected existing Fidelity roster with room for a new unique preset.");
    for(const auto& ref:presets){
        MoodKeys(ref,{"path","sha256"});
        Need(ref.at("path").get<std::string>()!=Text(docs.revision.preset),"Reviewed preset is already linked.");
    }
    Need(std::ranges::find(old.fidelity_profiles,docs.revision.id,&NativeFidelityProfile::id)==old.fidelity_profiles.end(),
        "Reviewed Fidelity ID is already installed; use a new unique ID.");
    presets.push_back({{"path",Text(docs.revision.preset)},{"sha256",docs.revision.preset_sha256}});
    fidelity.at("default")=docs.revision.id;
    return doc.dump(2)+'\n';
}
void ExactMoodClosure(std::map<std::string,Stamp> prior,const Closure& candidate,const std::string& project_name,
    const ReviewedMoodDocuments& docs){
    Need(prior.erase(project_name)==1,"Original Project dependency was not captured.");
    const auto preset=Text(docs.revision.preset),ramp=Text(docs.revision.ramp);
    Need(prior.emplace(preset,docs.preset).second,"Reviewed preset already consumed by the Project.");
    auto [it,added]=prior.emplace(ramp,docs.ramp);
    Need(added||it->second==docs.ramp,"Reviewed shared ramp differs from saved source.");
    Need(prior==candidate.files,"Unexpected consumed dependency change in reviewed Fidelity.");
}
void ExactMoodDecode(const NativeProject& old,const NativeProject& next,const ReviewedMoodDocuments& docs){
    // Exact source/Recipe and complete consumed bytes independently protect
    // every non-Fidelity binding. Check selected and prior decoded identities.
    Need(next.recipe_sha256==old.recipe_sha256&&next.scene_runtime_sha256==old.scene_runtime_sha256&&
        next.geometry.positions==old.geometry.positions&&next.geometry.triangles==old.geometry.triangles&&
        next.geometry.color_ranges==old.geometry.color_ranges&&
        std::ranges::equal(next.geometry.CollisionPositions(),old.geometry.CollisionPositions())&&
        std::ranges::equal(next.geometry.CollisionTriangles(),old.geometry.CollisionTriangles())&&
        std::ranges::equal(next.geometry.CollisionPartitions(),old.geometry.CollisionPartitions())&&
        next.fidelity_profiles.size()==old.fidelity_profiles.size()+1&&
        next.active_fidelity==std::optional<std::size_t>(old.fidelity_profiles.size()),
        "Reviewed Fidelity must retain exact composed scene and select only the appended preset.");
    for(std::size_t i=0;i<old.fidelity_profiles.size();++i){
        const auto& a=old.fidelity_profiles[i];const auto& b=next.fidelity_profiles[i];
        Need(a.id==b.id&&a.signed_preset_sha256==b.signed_preset_sha256&&a.signed_ramp_sha256==b.signed_ramp_sha256,
             "An existing Fidelity profile changed.");
    }
    const auto* p=next.SelectedFidelity();
    Need(p&&p->id==docs.revision.id&&p->signed_preset_sha256==docs.revision.preset_sha256&&
        p->signed_ramp_sha256==docs.revision.ramp_sha256&&p->actor_moods.size()==4&&p->scene_moods.size()==4,
        "Actual decoder did not select the exact complete paired Fidelity.");
    std::set<std::string> actor,scene;
    for(const auto& m:p->actor_moods)actor.insert(m.id);
    for(const auto& m:p->scene_moods)scene.insert(m.id);
    Need(actor==paired_mood_ids&&scene==paired_mood_ids,"Actual decoded paired channel IDs differ.");
}
void RequireUncatalogued(const NativeProject& p,const J& doc){
    Need(p.character&&!p.empty_scene&&p.character_identity_sha256.empty()&&
         !doc.at("character").contains("identity_profile"),"An active signed identity requires a separately reviewed identity rebind.");
    for(auto k:{"editor_hair_modules","editor_original_base_families","editor_original_height_families",
                "editor_original_motion","editor_original_motion_catalog","editor_character_cook_template"})
        Need(!doc.contains(k),"Active Creator/Cook catalog requires a separately reviewed catalog revision.");
}
bool Rig(const SkinnedCharacter& a,const SkinnedCharacter& b){
    if(a.skins.size()!=b.skins.size()||a.faces_negative_z!=b.faces_negative_z)return false;
    for(std::size_t i=0;i<a.skins.size();++i){
        if(a.skins[i].size()!=b.skins[i].size())return false;
        for(std::size_t j=0;j<a.skins[i].size();++j){
            const auto x=a.skins[i][j],y=b.skins[i][j];
            if(x.inverse_bind!=y.inverse_bind)return false;
            for(std::optional<std::uint32_t> u=x.node,v=y.node;u||v;){
                if(!u||!v||a.node_names.at(*u)!=b.node_names.at(*v)||a.bind_local.at(*u)!=b.bind_local.at(*v)||
                   a.bind_world.at(*u)!=b.bind_world.at(*v))return false;
                u=a.node_parents.at(*u);v=b.node_parents.at(*v);
            }
        }
    }
    return true;
}
using ExpressionKey=std::tuple<std::string,bool,std::string,std::string,float>;
std::multiset<ExpressionKey> Expressions(const SkinnedCharacter& c){
    std::multiset<ExpressionKey> result;
    for(const auto& e:c.expressions)for(const auto& b:e.binds){
        const auto p=std::ranges::find_if(c.primitives,[&](const auto& q){return q.mesh==b.mesh;});
        Need(p!=c.primitives.end()&&b.target<p->morph_targets.size(),"Expression owner or target missing.");
        result.emplace(e.id,e.binary,c.node_names.at(p->node),p->morph_targets.at(b.target).name,b.weight);
    }
    return result;
}
using Owner=std::tuple<std::string,std::string,std::string,std::string>;
std::pair<std::set<std::string>,std::multiset<Owner>> Owners(const SkinnedCharacter& c){
    std::set<std::string> roles;std::multiset<Owner> stable;
    for(const auto& p:c.primitives){
        Need(p.material.has_value(),"Original character primitive lacks a named material role.");
        const auto& m=c.materials.at(*p.material);roles.insert(m.name);
        if(m.semantic!="Hair")stable.emplace(c.node_names.at(p.node),m.name,m.semantic,m.region);
    }
    return {roles,stable};
}
using CameraKey=std::tuple<std::string,std::string,std::string,float,float,float,float,float,float,float>;
std::multiset<CameraKey> CameraMorphs(const SkinnedCharacter& c){
    std::multiset<CameraKey> result;
    for(const auto& p:c.primitives)for(const auto& m:p.camera_morphs){
        Need(m.target<p.morph_targets.size(),"Camera expression target missing.");
        result.emplace(c.node_names.at(p.node),c.node_names.at(m.head),p.morph_targets.at(m.target).name,
            m.yaw_degrees,m.pitch_degrees,m.yaw_radius_degrees,m.pitch_radius_degrees,m.peak_weight,m.yaw_core_degrees,m.pitch_core_degrees);
    }
    return result;
}
bool SameRamp(const std::optional<AnimeRampProfile>& a,const std::optional<AnimeRampProfile>& b){
    if(bool(a)!=bool(b))return false;
    if(!a)return true;
    auto eq=[](const AnimeRamp& x,const AnimeRamp& y){return x.colors==y.colors&&x.stops==y.stops&&x.count==y.count&&x.antialias==y.antialias;};
    if(a->id!=b->id||!eq(a->default_ramp,b->default_ramp)||a->overrides.size()!=b->overrides.size())return false;
    for(std::size_t i=0;i<a->overrides.size();++i){const auto& x=a->overrides[i];const auto& y=b->overrides[i];
        if(x.semantic!=y.semantic||x.region!=y.region||!eq(x.ramp,y.ramp))return false;}
    return true;
}
void StableSceneAndFidelity(const NativeProject& a,const NativeProject& b){
    Need(a.asset_id==b.asset_id&&a.scene_runtime_sha256==b.scene_runtime_sha256&&a.recipe_id==b.recipe_id&&a.recipe_sha256==b.recipe_sha256&&
         a.static_instances==b.static_instances&&a.player_spawn==b.player_spawn&&a.player_spawn_facing_degrees==b.player_spawn_facing_degrees&&
         a.scene_wind_acceleration==b.scene_wind_acceleration&&a.active_fidelity==b.active_fidelity&&
         a.fidelity_profiles.size()==b.fidelity_profiles.size()&&SameRamp(a.anime_ramp,b.anime_ramp)&&
         a.actor_key_light_overrides==b.actor_key_light_overrides&&a.face_key_overrides==b.face_key_overrides&&
         a.scene_key_light_overrides==b.scene_key_light_overrides&&a.scene_shadow_overrides==b.scene_shadow_overrides&&
         a.bricks.size()==b.bricks.size(),"Opened scene, Recipe, Brick, static actor or Fidelity changed; reopen first.");
    for(std::size_t i=0;i<a.fidelity_profiles.size();++i){const auto& x=a.fidelity_profiles[i];const auto& y=b.fidelity_profiles[i];
        Need(x.id==y.id&&x.signed_preset_sha256==y.signed_preset_sha256&&x.signed_ramp_sha256==y.signed_ramp_sha256,
             "Opened Fidelity dependency changed; reopen first.");}
    for(std::size_t i=0;i<a.bricks.size();++i){
        const auto& x=a.bricks[i];const auto& y=b.bricks[i];
        Need(x.id==y.id&&x.version==y.version&&x.locked==y.locked&&x.position==y.position&&x.door_instance_id==y.door_instance_id&&
             bool(x.trigger_zone)==bool(y.trigger_zone),"Opened Brick dependency changed; reopen first.");
        if(x.trigger_zone){const auto& l=*x.trigger_zone;const auto& r=*y.trigger_zone;
            Need(l.instance_id==r.instance_id&&l.half_extents==r.half_extents&&l.enabled==r.enabled&&
                 l.enter_door==r.enter_door&&l.leave_door==r.leave_door,"Opened TriggerZone dependency changed; reopen first.");}
    }
}
void Compatibility(const NativeProject& old,const NativeProject& next){
    StableSceneAndFidelity(old,next);
    Need(old.character&&next.character&&old.character_material_sha256==next.character_material_sha256&&
         old.character_identity_sha256==next.character_identity_sha256&&old.character_motion_sha256==next.character_motion_sha256&&
         old.character_binds_player==next.character_binds_player&&old.character_position==next.character_position&&
         old.character_pose_hz==next.character_pose_hz&&old.character_pose_hz_by_state==next.character_pose_hz_by_state&&
         bool(old.character_locomotion)==bool(next.character_locomotion)&&bool(old.character_walk_support)==bool(next.character_walk_support)&&
         old.character_route_goal==next.character_route_goal&&old.scene_runtime_sha256==next.scene_runtime_sha256&&
         old.recipe_sha256==next.recipe_sha256&&old.additional_actors.size()==next.additional_actors.size(),
         "Primary binding, scene, pose clock, motion or dependency role changed.");
    for(std::size_t i=0;i<old.additional_actors.size();++i){
        const auto& a=old.additional_actors[i];const auto& b=next.additional_actors[i];
        Need(a.id==b.id&&a.yaw_degrees==b.yaw_degrees&&a.binding.character_runtime_sha256==b.binding.character_runtime_sha256&&
             a.binding.character_material_sha256==b.binding.character_material_sha256&&a.binding.character_identity_sha256==b.binding.character_identity_sha256&&
             a.binding.character_motion_sha256==b.binding.character_motion_sha256&&a.binding.character_scene_feature_sha256==b.binding.character_scene_feature_sha256&&a.binding.character_position==b.binding.character_position&&
             a.binding.character_binds_player==b.binding.character_binds_player&&a.binding.character_pose_hz==b.binding.character_pose_hz&&
             a.binding.character_pose_hz_by_state==b.binding.character_pose_hz_by_state&&a.binding.character_route_goal==b.binding.character_route_goal&&
             a.support_sole_material==b.support_sole_material,
             "Unrelated scene actor changed.");
    }
    const auto& a=*old.character;const auto& b=*next.character;
    Need(Rig(a,b)&&!a.authored_vrm0_springs&&!b.authored_vrm0_springs&&old.character_spring_roots.empty()&&next.character_spring_roots.empty(),
         "New rig/skin hierarchy, rest inverse binds or unsupported original spring mapping differs.");
    Need(Expressions(a)==Expressions(b)&&a.expressions.size()==b.expressions.size()&&CameraMorphs(a)==CameraMorphs(b),
         "Original expression/camera-morph semantic owner or target changed.");
    Need(Owners(a)==Owners(b),"Original used material roles or non-hair semantic mesh owner inventory changed.");
    Need(a.materials.size()==b.materials.size(),"Original signed material role inventory changed.");
    for(const auto& x:a.materials){
        const auto y=std::ranges::find(b.materials,x.name,&CharacterMaterial::name);
        Need(y!=b.materials.end()&&std::ranges::count(b.materials,x.name,&CharacterMaterial::name)==1&&x.semantic==y->semantic&&x.region==y->region&&
             x.alpha==y->alpha&&x.alpha_cutoff==y->alpha_cutoff&&x.base_color==y->base_color&&x.base_texcoord==y->base_texcoord&&
             x.base_texture.has_value()==y->base_texture.has_value(),"Original signed material role or imported base-color contract changed.");
        if(x.base_texture){
            const auto& u=a.textures.at(*x.base_texture);const auto& v=b.textures.at(*y->base_texture);
            Need(a.images.at(u.image).encoded==b.images.at(v.image).encoded&&u.wrap_s==v.wrap_s&&u.wrap_t==v.wrap_t&&
                 u.min_filter==v.min_filter&&u.mag_filter==v.mag_filter,"Original existing material image/sampler changed; use separately reviewed material revision.");
        }
    }
    Need(a.garment_contacts.size()==b.garment_contacts.size(),"Original physical garment role inventory changed.");
    for(const auto& x:a.garment_contacts){
        const auto& slot=a.materials.at(x.material_slot).name;
        const auto y=std::ranges::find_if(b.garment_contacts,[&](const auto& q){return b.materials.at(q.material_slot).name==slot;});
        Need(y!=b.garment_contacts.end()&&!x.jolt_authored_cage&&!y->jolt_authored_cage&&!x.under_layer&&!y->under_layer&&
             x.jolt_cloth==y->jolt_cloth&&x.settings.waist_height==y->settings.waist_height&&
             x.settings.waist_taper==y->settings.waist_taper&&x.settings.step_metres==y->settings.step_metres&&
             x.settings.max_displacement==y->settings.max_displacement&&x.settings.max_iterations==y->settings.max_iterations&&
             x.hem_max_drop_metres==y->hem_max_drop_metres&&x.jolt_follow_presented_pose==y->jolt_follow_presented_pose&&
             x.jolt_vertex_radius_metres==y->jolt_vertex_radius_metres&&x.jolt_max_skin_distance_metres==y->jolt_max_skin_distance_metres&&
             x.jolt_fabric_material==y->jolt_fabric_material&&a.materials.at(x.body_slot).name==b.materials.at(y->body_slot).name&&
             a.images.at(x.mask_image).encoded==b.images.at(y->mask_image).encoded&&x.mask_cutoff==y->mask_cutoff&&
             !y->body_indices.empty()&&!y->garment_indices.empty(),"Physical garment needs separate authored-cage or material/contact rebinding.");
        auto names=[](const auto& c,const auto& g){std::vector<std::string> n{c.node_names.at(g.pelvis)};
            for(const auto& pair:g.thighs)for(auto id:pair)n.push_back(c.node_names.at(id));
            for(auto id:g.jolt_waist_follow_nodes)n.push_back(c.node_names.at(id));return n;};
        Need(names(a,x)==names(b,*y),"Original physical contact named rig guides changed.");
    }
    Need(std::ranges::all_of(b.vertex_streams,[](const auto& stream){return std::ranges::all_of(stream,[](const auto& v){
        return v.normal&&std::ranges::any_of(*v.normal,[](float n){return n!=0.F;});});}),"New original source lacks valid vertex normals.");
}
}
std::optional<NativeProject> NativeEditSession::LoadOpenedProjectForRevision(const char* path,std::string& error,
    NativeProjectSource& source,std::optional<OpenedRevisionSeal>& seal)
{
    OpenObserver observer;
    auto project=LoadNativeProjectForEdit(path,error,source,&observer);
    seal.reset();if(!project)return std::nullopt;
    try{
        Need(observer.consistent&&!observer.files.empty(),"Incomplete opened dependency closure.");
        const auto root=fs::canonical(source.project_path.parent_path());
        OpenedRevisionSeal captured;
        for(const auto& [file,stamp]:observer.files){
            const auto rel=file.lexically_relative(root);
            Need(Local(root,rel)==file,"Nonlocal opened dependency.");
            captured.emplace(Text(rel),std::pair{stamp.sha,stamp.bytes});
        }
        Need(captured.at(Text(source.project_path.lexically_relative(root))).first==Hash(source.project_bytes)&&
             captured.at(Text(source.recipe_path.lexically_relative(root))).first==Hash(source.recipe_bytes),
             "Opened Project/Recipe seal differs.");
        seal=std::move(captured);
    }catch(const std::exception&){seal.reset();} // ordinary legacy/nonlocal open remains available
    return project;
}
namespace {
// A destination precheck plus filesystem::rename is not a no-replace
// operation on POSIX. Never replace even an empty existing directory.
void PublishForkNoReplace(const fs::path& staging,const fs::path& destination)
{
#if defined(__linux__) && defined(SYS_renameat2) && defined(RENAME_NOREPLACE)
    Need(::syscall(SYS_renameat2,AT_FDCWD,staging.c_str(),AT_FDCWD,destination.c_str(),RENAME_NOREPLACE)==0,
        "Cannot publish fresh Project fork (occupied destination or no atomic no-replace support).");
#elif defined(__APPLE__) && defined(RENAME_EXCL)
    Need(::renamex_np(staging.c_str(),destination.c_str(),RENAME_EXCL)==0,
        "Cannot publish fresh Project fork (occupied destination or no atomic no-replace support).");
#elif defined(_WIN32)
    Need(::MoveFileW(staging.c_str(),destination.c_str())!=0,
        "Cannot publish fresh Project fork (occupied destination or no atomic no-replace support).");
#else
    Need(false,"Atomic no-replace Project fork is unsupported on this platform.");
#endif
}
struct OwnedForkStaging {
    fs::path path;
    bool owned=false;
    ~OwnedForkStaging(){
        if(owned){std::error_code ignored;fs::remove_all(path,ignored);}
    }
};
}
std::optional<NativeEditSession> NativeEditSession::ForkSavedProjectRevision(
    const fs::path& new_directory,std::string& error)const
{return ForkSavedProjectRevisionImpl(new_directory,nullptr,error);}
std::optional<NativeEditSession> NativeEditSession::ForkSavedProjectRevisionWithReviewedHairCatalog(
    const fs::path& new_directory,const SavedHairCatalogReview& reviewed,std::string& error)const
{return ForkSavedProjectRevisionImpl(new_directory,&reviewed,error);}
std::optional<NativeEditSession> NativeEditSession::ForkSavedProjectRevisionImpl(
    const fs::path& new_directory,const SavedHairCatalogReview* reviewed,std::string& error)const
{
    try {
        Need(source_&&opened_revision_seal_&&!IsDirty()&&project_.active_fidelity==saved_fidelity_,
             "Reopen a saved local Project before forking its bound revision.");
        // Default route remains bound dependencies only. A caller must
        // explicitly supply the exact direct-hair review to include that one
        // editor catalog; no other editor catalogs or arbitrary folder copy.
        const auto doc=J::parse(source_->project_bytes);
        Need(doc.is_object()&&doc.at("version")==1,"Only saved Project v1 bound revisions can be forked.");
        if(!reviewed){
            for(auto it=doc.begin();it!=doc.end();++it)
                Need(!it.key().starts_with("editor_"),"An editor-only asset catalog or template needs a separate full catalog fork.");
        }else {
            Need(Digest(reviewed->review_sha256),"Explicit complete reviewed hair catalog token required.");
            Need(doc.contains("editor_hair_modules"),"Choose a saved direct v1 hair catalog Project.");
            for(auto it=doc.begin();it!=doc.end();++it)
                Need(!it.key().starts_with("editor_")||it.key()=="editor_hair_modules",
                     "Unsupported sibling editor catalog or template requires separate review.");
        }
        const auto root=fs::canonical(source_->project_path.parent_path());
        Need(source_->project_path.parent_path()==root,
             "Open the Project through its canonical local directory before forking.");
        Need(new_directory.is_absolute()&&new_directory==new_directory.lexically_normal()&&
             !new_directory.filename().empty()&&new_directory.filename()!="."&&new_directory.filename()!=".."&&
             new_directory.parent_path()==root.parent_path()&&fs::canonical(new_directory.parent_path())==new_directory.parent_path(),
             "Choose a new absolute sibling directory outside the source Project.");
        Need(!fs::exists(fs::symlink_status(new_directory)),"Project fork destination already exists.");
        const auto project_rel=source_->project_path.lexically_relative(root);
        const auto project_text=source_->project_path.u8string();
        const auto verify_opened=[&](){
            NativeProjectSource fresh_source;
            std::optional<OpenedRevisionSeal> observed;
            auto current=LoadOpenedProjectForRevision(reinterpret_cast<const char*>(project_text.c_str()),error,fresh_source,observed);
            Need(current&&observed&&*observed==*opened_revision_seal_&&
                 fresh_source.project_bytes==source_->project_bytes&&fresh_source.recipe_bytes==source_->recipe_bytes,
                 "Opened dependency closure changed or is nonlocal; reopen before forking.");
        };
        const auto verify_reviewed=[&](const NativeEditSession& session){
            auto current=session.ReviewSavedHairCatalogClosure(error,reviewed->review_sha256);
            if(!current)throw std::runtime_error(error);
            Need(*current==*reviewed,"Complete typed reviewed hair catalog closure differs; review again.");
        };
        OpenedRevisionSeal fork_dependencies=*opened_revision_seal_;
        if(reviewed){
            verify_reviewed(*this);
            fork_dependencies.clear();
            for(const auto& dependency:reviewed->dependencies)
                Need(fork_dependencies.emplace(dependency.relative_path,std::pair{dependency.sha256,dependency.bytes}).second,
                     "Duplicate reviewed hair catalog dependency path.");
            for(const auto& [name,stamp]:*opened_revision_seal_)
                Need(fork_dependencies.contains(name)&&fork_dependencies.at(name)==stamp,
                     "Reviewed hair catalog omitted the exact active dependency closure.");
        }else verify_opened();
        // Bounded actual loader closure, no arbitrary file enumeration.
        constexpr std::uintmax_t max_total=512U*1024U*1024U;
        constexpr std::size_t max_files=4096;
        Need(!fork_dependencies.empty()&&fork_dependencies.size()<=max_files,
             "Project fork exceeds dependency count budget.");
        std::uintmax_t total=0;
        for(const auto& [name,stamp]:fork_dependencies){
            Need(stamp.second>0&&stamp.second<=128U*1024U*1024U&&stamp.second<=max_total-total,
                 "Project fork exceeds dependency byte budget.");
            total+=stamp.second;
        }
        OwnedForkStaging pending{fs::path(new_directory).concat(".fate-fork-pending")};
        Need(fs::create_directory(pending.path),"Project fork staging directory occupied.");
        pending.owned=true;
        for(const auto& [name,stamp]:fork_dependencies){
            const auto rel=fs::u8path(name);const auto file=Local(root,rel);
            const auto before=FileStamp(file,stamp.second);
            Need(before.sha==stamp.first&&before.bytes==stamp.second,"Opened dependency changed during fork.");
            const auto output=pending.path/rel;
            fs::create_directories(output.parent_path());
            Need(fs::copy_file(file,output,fs::copy_options::none),"Cannot copy a bound Project dependency.");
            const auto copied=FileStamp(Local(pending.path,rel),stamp.second);
            Need(copied.sha==stamp.first&&copied.bytes==stamp.second,"Fork dependency differs from exact opened bytes.");
        }
        const auto open_fork=[&](const fs::path& folder){
            const auto p=(folder/project_rel).u8string();
            auto next=Open(reinterpret_cast<const char*>(p.c_str()),error);
            Need(next&&next->opened_revision_seal_&&*next->opened_revision_seal_==*opened_revision_seal_&&
                 next->source_->project_bytes==source_->project_bytes&&next->source_->recipe_bytes==source_->recipe_bytes&&
                 !next->IsDirty(),"Fork failed independent cold editor dependency validation.");
            if(reviewed)verify_reviewed(*next);
            return next;
        };
        // Verify in staging, re-observe source, then publish atomically
        // without replacing a competing writer's destination.
        {const auto staged=open_fork(pending.path);(void)staged;}
        if(reviewed)verify_reviewed(*this);else verify_opened();
        PublishForkNoReplace(pending.path,new_directory);
        // A published directory is now visible to the user/other editors.
        // Never allow staging rollback to remove it, even if final validation
        // fails. Relinquish staging ownership immediately, without allocation.
        pending.owned=false;
        try {
            auto result=open_fork(new_directory);
            error.clear();return result;
        }catch(const std::exception& e){
            error=std::string("Fork published but final cold validation failed; destination retained, do not treat as editable success: ")+e.what();
            return std::nullopt;
        }
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeBoundedActorDraft> NativeEditSession::CreateBoundedActorProjectDraft(
    const fs::path& destination,const std::vector<NativeBoundedActorDraftPeer>& peers,std::string& error)const
{
#ifndef FATE_NATIVE_PROJECT_V2_AUDIT
    (void)destination;(void)peers;error="Bounded actor draft authoring requires the optional V2 audit capability.";return {};
#else
    try{
        Need(source_&&opened_revision_seal_&&!IsDirty()&&project_.active_fidelity==saved_fidelity_&&
            !ActorOutlinePreview()&&PresentationMoodPreview().empty()&&!SceneKeyLightPreview()&&!SceneWindPreview()&&
            !SceneShadowPreview()&&!ActorKeyLightPreview()&&!ActorKeySpacePreview()&&!FaceKeyPreview(),
            "Save and reopen a local Project, with no presentation previews, before creating a draft.");
        Need(project_.character&&project_.character_binds_player&&project_.player_spawn&&
            !project_.empty_scene&&project_.bricks.empty()&&project_.additional_actors.empty(),
            "Draft requires one compatible player actor, no extra actors or Bricks.");
        Need(peers.size()<=3,"Draft permits at most three routed peers.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        Need(source_->project_path.parent_path()==root,"Open the canonical local source Project before drafting.");
        Need(destination.is_absolute()&&destination==destination.lexically_normal()&&
            !destination.filename().empty()&&destination.filename()!="."&&destination.filename()!=".."&&
            destination.parent_path()==root.parent_path()&&fs::canonical(destination.parent_path())==destination.parent_path(),
            "Choose a fresh absolute sibling directory outside the source Project.");
        Need(!fs::exists(fs::symlink_status(destination)),"Draft destination already exists.");
        const auto project_name=Text(source_->project_path.lexically_relative(root));
        const auto recipe_name=Text(source_->recipe_path.lexically_relative(root));
        constexpr std::string_view draft_name="bounded.draft.project.json";
        const auto& seal=*opened_revision_seal_;
        Need(seal.size()>1&&seal.size()<=513&&seal.at(project_name).first==Hash(source_->project_bytes)&&
            seal.at(recipe_name).first==Hash(source_->recipe_bytes),"Opened Project/Recipe closure or count differs.");
        constexpr std::uintmax_t max_file=128U*1024U*1024U,max_total=512U*1024U*1024U;
        std::uintmax_t total=0;
        std::map<std::string,std::string> deps;
        for(const auto& [name,stamp]:seal){
            Need(stamp.second>0&&stamp.second<=max_file&&Digest(stamp.first),"Draft dependency exceeds byte budget.");
            if(name==project_name)continue;
            Need(name!=draft_name&&stamp.second<=max_total-total,"Draft dependency collides with descriptor or exceeds closure budget.");
            total+=stamp.second;deps.emplace(name,stamp.first);
        }
        Need(source_->project_bytes.size()<=1024U*1024U&&source_->recipe_bytes.size()<=max_file,
            "Saved source exceeds draft byte budget.");
        // Trusted quiescent local filesystem, as with saved revision forks;
        // verify exact consumed bytes, not arbitrary neighboring files.
        const auto check=[&](const fs::path& folder,bool staged){
            for(const auto& [name,stamp]:seal){
                if(staged&&name==project_name)continue;
                const auto file=Local(folder,fs::u8path(name));
                const auto now=FileStamp(file,stamp.second);
                Need(now.sha==stamp.first&&now.bytes==stamp.second,"Opened dependency changed; reopen before drafting.");
            }
        };
        check(root,false);
        auto bytes=fate::bounded_actor_draft_detail::Descriptor(source_->project_bytes,source_->recipe_bytes,deps,peers,error);
        if(!bytes)return {};
        const auto candidate_sha=Hash(*bytes);
        OwnedForkStaging pending{fs::path(destination).concat(".fate-bounded-draft-pending")};
        Need(fs::create_directory(pending.path),"Draft staging directory occupied.");pending.owned=true;
        for(const auto& [name,stamp]:seal){
            if(name==project_name)continue;
            const auto rel=fs::u8path(name);const auto output=pending.path/rel;
            fs::create_directories(output.parent_path());
            Need(fs::copy_file(Local(root,rel),output,fs::copy_options::none),"Cannot copy exact draft dependency.");
        }
        const auto desc=pending.path/fs::u8path(draft_name);
        {std::ofstream out(desc,std::ios::binary);out.write(bytes->data(),static_cast<std::streamsize>(bytes->size()));
            out.close();Need(bool(out),"Cannot write staged draft descriptor.");}
        const auto validate=[&](const fs::path& folder){
            const auto file=Local(folder,fs::u8path(draft_name));
            const auto path=file.u8string();
            if(!fate::bounded_actor_draft_detail::Validate(reinterpret_cast<const char*>(path.c_str()),candidate_sha,error))throw std::runtime_error(error);
            Need(FileStamp(file,bytes->size()).sha==candidate_sha,"Draft descriptor changed during validation.");
            check(folder,true);
        };
        validate(pending.path);check(root,false);
        PublishForkNoReplace(pending.path,destination);pending.owned=false;
        // Do not remove a visible published folder on an external drift.
        try{validate(destination);}catch(const std::exception& e){
            error=std::string("Draft published but final cold validation failed; destination retained, not a successful candidate: ")+e.what();return {};
        }
        NativeBoundedActorDraft result{destination/fs::u8path(draft_name),candidate_sha,Hash(source_->project_bytes),{"primary"},deps.size()};
        for(const auto& peer:peers)result.actor_ids.push_back(peer.id);
        error.clear();return result;
    }catch(const std::exception& e){error=e.what();return {};}
#endif
}
std::optional<NativeBoundedActorDraftSession> NativeBoundedActorDraftSession::Open(
    const fs::path& file,std::string& error)
{
#ifndef FATE_NATIVE_PROJECT_V2_AUDIT
    (void)file;error="Bounded draft editing requires the optional V2 audit capability.";return {};
#else
    try{
        Need(file.is_absolute()&&file==file.lexically_normal()&&file.filename()=="bounded.draft.project.json"&&
             fs::is_regular_file(fs::symlink_status(file))&&fs::canonical(file)==file,
             "Choose a canonical local bounded.draft.project.json to open as UNREVIEWED.");
        const auto path=file.u8string();
        auto opened=fate::bounded_actor_draft_detail::InspectDraft(reinterpret_cast<const char*>(path.c_str()),error);
        if(!opened)return {};
        NativeBoundedActorDraftSession result;
        result.project_=file;result.candidate_sha_=std::move(opened->sha);result.descriptor_=std::move(opened->bytes);
        result.rows_=std::move(opened->rows);result.templates_=std::move(opened->templates);result.dependency_count_=opened->dependencies.size();
        const auto root=file.parent_path();
        const auto desc=FileStamp(file,1024U*1024U);
        Need(desc.sha==result.candidate_sha_&&desc.bytes==result.descriptor_.size(),"Draft descriptor changed during open.");
        result.seal_.emplace(Text(file.filename()),std::pair{desc.sha,desc.bytes});
        std::uintmax_t total=0;constexpr std::uintmax_t max_file=128U*1024U*1024U,max_total=512U*1024U*1024U;
        for(const auto& [name,sha]:opened->dependencies){
            const auto stamp=FileStamp(Local(root,fs::u8path(name)),max_file);
            Need(stamp.sha==sha&&stamp.bytes<=max_total-total,"Draft opened dependency changed or exceeds review budget.");
            total+=stamp.bytes;
            Need(result.seal_.emplace(name,std::pair{sha,stamp.bytes}).second,"Duplicate draft closure member.");
        }
        Need(FileStamp(file,desc.bytes)==desc,"Draft descriptor changed during closure seal.");
        error.clear();return result;
    }catch(const std::exception& e){error=e.what();return {};}
#endif
}
NativeLocalDraftPreviewSource::Ptr NativeBoundedActorDraftSession::PrepareLocalPreview(
    std::string_view expected,std::string& error)const
{
#ifndef FATE_NATIVE_PROJECT_V2_AUDIT
    (void)expected;error="Local draft preview requires the optional V2 audit capability.";return {};
#else
    if(project_.empty()||expected!=candidate_sha_||!Digest(expected)||descriptor_.empty()||seal_.empty()){
        error="Explicit current local draft fingerprint required for preview.";return {};
    }
    // Private issuer checks actual current byte seal before/after strict
    // decoder, never supplies the locally computed hash to a reviewed opener.
    return NativeLocalDraftPreviewSource::Decode(project_,expected,seal_,error);
#endif
}
std::optional<NativeBoundedActorDraftRevision> NativeBoundedActorDraftSession::SaveAs(
    const fs::path& destination,const std::vector<NativeBoundedActorDraftEditPeer>& rows,std::string& error)const
{
#ifndef FATE_NATIVE_PROJECT_V2_AUDIT
    (void)destination;(void)rows;error="Bounded draft editing requires the optional V2 audit capability.";return {};
#else
    try{
        Need(!project_.empty()&&!descriptor_.empty()&&Digest(candidate_sha_)&&!seal_.empty(),"Open an exact local UNREVIEWED draft first.");
        const auto root=project_.parent_path();const auto name=Text(project_.filename());
        Need(destination.is_absolute()&&destination==destination.lexically_normal()&&!destination.filename().empty()&&
             destination.filename()!="."&&destination.filename()!=".."&&destination.parent_path()==root.parent_path()&&
             fs::canonical(destination.parent_path())==destination.parent_path(),"Choose a fresh absolute sibling directory outside the draft.");
        Need(!fs::exists(fs::symlink_status(destination)),"Draft destination already exists.");
        Need(rows.size()<=3,"Draft permits at most three routed peers.");
        for(const auto& row:rows){
            const auto t=std::ranges::find(templates_,row.template_id,&NativeBoundedActorDraftTemplate::id);
            Need(t!=templates_.end(),"Draft source template ID not found.");
            Need(std::ranges::find(t->sole_choices,row.support_sole_material)!=t->sole_choices.end(),
                 "Draft sole material is not an inspected surface for this exact source template.");
        }
        const auto check_source=[&]{
            for(const auto& [rel,stamp]:seal_){
                const auto now=FileStamp(Local(root,fs::u8path(rel)),stamp.second);
                Need(now.sha==stamp.first&&now.bytes==stamp.second,"Opened draft dependency changed; reopen before Save As.");
            }
        };
        check_source();
        const auto p=project_.u8string();
        auto proposed=fate::bounded_actor_draft_detail::EditDescriptor(reinterpret_cast<const char*>(p.c_str()),descriptor_,rows,error);
        if(!proposed)return {};
        const auto sha=Hash(proposed->bytes);
        Need(!proposed->dependencies.empty()&&proposed->dependencies.size()<=dependency_count_,"Draft candidate closure exceeded opened source.");
        // Every discovered byte must be in the immutable source seal, no
        // arbitrary paths, new payloads or template library imports.
        for(const auto& [rel,digest]:proposed->dependencies)
            Need(rel!=name&&seal_.contains(rel)&&seal_.at(rel).first==digest,"Draft candidate dependency not in opened exact source.");
        OwnedForkStaging pending{fs::path(destination).concat(".fate-bounded-draft-pending")};
        Need(fs::create_directory(pending.path),"Draft staging directory occupied.");pending.owned=true;
        for(const auto& [rel,digest]:proposed->dependencies){
            (void)digest;const auto path=fs::u8path(rel);const auto output=pending.path/path;
            fs::create_directories(output.parent_path());
            Need(fs::copy_file(Local(root,path),output,fs::copy_options::none),"Cannot copy exact draft dependency.");
        }
        const auto output=pending.path/project_.filename();
        {std::ofstream out(output,std::ios::binary);out.write(proposed->bytes.data(),static_cast<std::streamsize>(proposed->bytes.size()));
            out.close();Need(bool(out),"Cannot write staged draft descriptor.");}
        const auto validate=[&](const fs::path& folder){
            const auto file=Local(folder,project_.filename());const auto local=file.u8string();
            // Strict ordinary V2 consumed-set equality and actual physical
            // diagnostics, not the discovery superset and not a reviewed owner.
            if(!fate::bounded_actor_draft_detail::Validate(reinterpret_cast<const char*>(local.c_str()),sha,error))
                throw std::runtime_error(error);
            Need(FileStamp(file,proposed->bytes.size()).sha==sha,"Draft descriptor changed during validation.");
            for(const auto& [rel,digest]:proposed->dependencies){
                const auto& stamp=seal_.at(rel);const auto now=FileStamp(Local(folder,fs::u8path(rel)),stamp.second);
                Need(now.sha==digest&&now.bytes==stamp.second,"Copied draft dependency differs from opened source.");
            }
        };
        NativeBoundedActorDraftRevision result{destination/project_.filename(),sha,candidate_sha_,{"primary"},proposed->dependencies.size()};
        for(const auto& row:rows)result.actor_ids.push_back(row.id);
        validate(pending.path);check_source();
        PublishForkNoReplace(pending.path,destination);pending.owned=false;
        try{validate(destination);}catch(const std::exception& e){
            error=std::string("Draft published but final cold validation failed; destination retained, not a successful candidate: ")+e.what();return {};
        }
        error.clear();return result;
    }catch(const std::exception& e){error=e.what();return {};}
#endif
}
std::optional<NativeEditSession::SavedHairCatalogReview> NativeEditSession::ReviewSavedHairCatalogClosure(
    std::string& error,std::string_view expected_review_sha256)const
{
    try {
        Need(source_&&opened_revision_seal_&&!IsDirty()&&project_.active_fidelity==saved_fidelity_,
             "Reopen a saved local Project before reviewing the hair catalog.");
        Need(project_.character&&!project_.empty_scene&&!project_.character_binds_player&&project_.additional_actors.empty(),
             "Hair catalog review requires one editable original scene actor.");
        const auto doc=J::parse(source_->project_bytes);
        Need(doc.is_object()&&doc.at("version")==1&&doc.contains("editor_hair_modules"),
             "Choose a saved direct v1 hair catalog Project.");
        for(auto it=doc.begin();it!=doc.end();++it)
            Need(!it.key().starts_with("editor_")||it.key()=="editor_hair_modules",
                 "Unsupported sibling editor catalog or template requires separate review.");
        Need(expected_review_sha256.empty()||Digest(expected_review_sha256),"Invalid expected hair catalog review digest.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        Need(source_->project_path.parent_path()==root,"Open the Project through its canonical local directory.");
        Closure full(root,true);
        {
            const auto path=source_->project_path.u8string();
            NativeProjectSource fresh_source;
            auto current=LoadNativeProjectForEdit(reinterpret_cast<const char*>(path.c_str()),error,fresh_source,&full);
            if(!current)return std::nullopt;
            OpenedRevisionSeal observed;
            for(const auto& [name,stamp]:full.files)observed.emplace(name,std::pair{stamp.sha,stamp.bytes});
            Need(observed==*opened_revision_seal_&&fresh_source.project_bytes==source_->project_bytes&&
                 fresh_source.recipe_bytes==source_->recipe_bytes,
                 "Actual opened dependency closure changed; reopen before catalog review.");
        }
        auto members=CaptureReviewedHairCatalogMembers(full,error);
        if(!members)return std::nullopt;
        constexpr std::uintmax_t max_total=512U*1024U*1024U;
        Need(full.files.size()<=4096,"Hair catalog review dependency count budget exceeded.");
        SavedHairCatalogReview result;
        result.project_sha256=Hash(source_->project_bytes);
        result.catalog_sha256=doc.at("editor_hair_modules").at("sha256").get<std::string>();
        result.members=std::move(*members);
        J token={{"schema",1},{"kind","fate.saved-direct-hair-catalog-review.v1"},
                 {"project_sha256",result.project_sha256},{"catalog_sha256",result.catalog_sha256},
                 {"members",J::array()},{"dependencies",J::array()}};
        for(const auto& m:result.members)token["members"].push_back({{"id",m.id},{"asset_sha256",m.asset_sha256},
            {"material_sha256",m.material_sha256},{"active",m.active}});
        std::uintmax_t total=0;
        for(const auto& [name,stamp]:full.files){
            Need(stamp.bytes>0&&stamp.bytes<=128U*1024U*1024U&&stamp.bytes<=max_total-total,
                 "Hair catalog review dependency byte budget exceeded.");
            total+=stamp.bytes;
            result.dependencies.push_back({name,stamp.sha,stamp.bytes});
            token["dependencies"].push_back({{"relative_path",name},{"sha256",stamp.sha},{"bytes",stamp.bytes}});
        }
        full.Check();
        result.review_sha256=Hash(token.dump());
        Need(expected_review_sha256.empty()||expected_review_sha256==result.review_sha256,
             "Hair catalog review closure changed; review the exact complete closure again.");
        error.clear();return result;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::PublishReviewedDependencyDescriptor(
    const std::string& proposed,std::string& error,const DescriptorPreflight& prepare,
    const std::vector<std::filesystem::path>& allowed_removed,
    const std::vector<std::filesystem::path>& allowed_added) const
{
    try{
        Need(source_&&opened_revision_seal_&&!IsDirty(),"Reopen a saved local Project to establish a complete consumed dependency seal.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        Closure prior(root),candidate(root);
        const auto path=source_->project_path.u8string();
        auto current=LoadNativeProjectWithFileAccess(reinterpret_cast<const char*>(path.c_str()),error,prior);
        if(!current)return std::nullopt;
        OpenedRevisionSeal observed,prepared;
        for(const auto& [k,v]:prior.files)observed.emplace(k,std::pair{v.sha,v.bytes});
        Need(observed==*opened_revision_seal_,"Actual opened dependency closure changed; reopen before editing.");
        const auto project_name=Text(source_->project_path.lexically_relative(root));
        return PublishVerifiedDescriptor(proposed,error,[&](const NativeProject& next,std::string& diagnostic){
            try{
                auto a=prior.files,b=candidate.files;
                Need(a.erase(project_name)==1,"Original Project dependency not captured.");
                // Shared paths, including an old profile still used by a
                // peer, must always retain their exact bytes.
                for(const auto& [name,stamp]:a)if(auto i=b.find(name);i!=b.end())
                    Need(i->second==stamp,"Shared consumed dependency changed during validation.");
                for(const auto& removed:allowed_removed){
                    const auto k=prior.Name(removed);
                    Need(a.contains(k),"Expected prior reviewed dependency was not actually consumed.");
                    if(!b.contains(k))a.erase(k);
                }
                for(const auto& added:allowed_added){
                    const auto k=candidate.Name(added);
                    Need(b.contains(k),"Expected proposed dependency was not actually consumed.");
                    if(!a.contains(k))b.erase(k);
                }
                Need(a==b,"Unexpected consumed dependency change in descriptor revision.");
                if(prepare&&!prepare(next,diagnostic))return false;
                for(const auto& [k,v]:candidate.files)prepared.emplace(k,std::pair{v.sha,v.bytes});
                prepared.emplace(project_name,std::pair{Hash(proposed),static_cast<std::uintmax_t>(proposed.size())});
                return true;
            }catch(const std::exception& e){diagnostic=e.what();return false;}
        },&candidate,[&](std::string& diagnostic){
            try{prior.Check();candidate.Check();return true;}
            catch(const std::exception& e){diagnostic=e.what();return false;}
        },&prepared);
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

void NativeEditSession::RequireEnvironmentRevisionReady() const
{
    Need(source_&&!project_.empty_scene&&!IsDirty()&&project_.active_fidelity==saved_fidelity_&&
         !actor_outline_preview_&&presentation_mood_preview_.empty()&&!actor_light_preview_&&!scene_light_preview_&&
         !actor_key_space_preview_&&!face_key_preview_&&!scene_shadow_preview_&&!scene_wind_preview_&&
         undo_.empty()&&redo_.empty(),
         "Environment revision requires a freshly reopened saved Project, no unsaved Recipe, preview or editing history.");
    Need(opened_revision_seal_.has_value(),"Reopen a saved local Project with a complete dependency seal.");
    const auto doc=J::parse(source_->project_bytes);
    for(auto it=doc.begin();it!=doc.end();++it)
        Need(!it.key().starts_with("editor_"),"Environment revision does not admit unconsumed editor-only catalogs.");
    Need(doc.at("version")==1,"Environment revision requires an ordinary Project v1.");
    VerifySavedStaticReviewSeal();
}
std::optional<NativeEditSession::EnvironmentRevision> NativeEditSession::CurrentEnvironmentRevision(std::string& error)const
{
    try{
        RequireEnvironmentRevisionReady();
        const auto root=fs::canonical(source_->project_path.parent_path());
        auto old=ReadStaticAsset(root,fs::u8path(J::parse(source_->project_bytes).at("asset_manifest").get<std::string>()));
        Need(old.revision.runtime_sha256==project_.scene_runtime_sha256&&
            opened_revision_seal_->at(Text(old.revision.manifest)).first==old.revision.manifest_sha256&&
            opened_revision_seal_->at(Text(old.payload)).first==old.revision.runtime_sha256,
            "Current environment differs from the opened dependency seal.");
        error.clear();return AsEnvironment(old);
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession::EnvironmentRevision> NativeEditSession::ReviewEnvironmentRevision(
    const fs::path& manifest,std::string& error)const
{
    try{
        auto current=CurrentEnvironmentRevision(error);if(!current)return std::nullopt;
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto old=ReadStaticAsset(root,current->manifest),newer=ReadStaticAsset(root,manifest);
        Need(AsEnvironment(old)==*current,"Current environment changed during review.");
        EnvironmentRevisionPair(old,newer);
        const auto reviewed=AsEnvironment(newer);
        const auto proposed=EnvironmentDescriptor(*source_,reviewed);
        const auto text=source_->project_path.u8string();
        Closure candidate(root,true);
        NativeProjectSource next_source;
        auto next=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(text.c_str()),proposed,error,next_source,&candidate);
        if(!next)return std::nullopt;
        Need(next_source.recipe_bytes==source_->recipe_bytes&&next->scene_runtime_sha256==reviewed.runtime_sha256,
            "Actual decoder did not retain the exact Recipe and reviewed environment.");
        VisualEnvironmentOnly(project_,*next);
        std::map<std::string,Stamp> prior;
        for(const auto& [k,v]:*opened_revision_seal_)prior.emplace(k,Stamp{v.first,v.second});
        ExactEnvironmentClosure(std::move(prior),candidate,Text(source_->project_path.lexically_relative(root)),old,newer);
        candidate.Check();VerifySavedStaticReviewSeal();
        error.clear();return reviewed;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::ReplaceReviewedEnvironment(
    const EnvironmentRevision& expected,const EnvironmentRevision& reviewed,std::string& error,
    const DescriptorPreflight& prepare)const
{
    try{
        auto current=CurrentEnvironmentRevision(error);if(!current)return std::nullopt;
        Need(*current==expected,"Current environment revision is stale; reopen and review.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto old=ReadStaticAsset(root,expected.manifest),newer=ReadStaticAsset(root,reviewed.manifest);
        Need(AsEnvironment(old)==expected&&AsEnvironment(newer)==reviewed,"Reviewed environment manifest/runtime is stale.");
        EnvironmentRevisionPair(old,newer);
        Closure prior(root,true),candidate(root,true);
        const auto text=source_->project_path.u8string();
        const auto project_name=Text(source_->project_path.lexically_relative(root));
        auto existing=LoadNativeProjectWithFileAccess(reinterpret_cast<const char*>(text.c_str()),error,prior);
        if(!existing)return std::nullopt;
        OpenedRevisionSeal observed,prepared;
        for(const auto& [k,v]:prior.files)observed.emplace(k,std::pair{v.sha,v.bytes});
        Need(observed==*opened_revision_seal_&&existing->scene_runtime_sha256==expected.runtime_sha256,
            "Actual opened dependency closure changed before environment apply.");
        VisualEnvironmentOnly(project_,*existing);
        const auto proposed=EnvironmentDescriptor(*source_,reviewed);
        auto next=PublishVerifiedDescriptor(proposed,error,[&](const NativeProject& decoded,std::string& diagnostic){
            try{
                VisualEnvironmentOnly(*existing,decoded);
                ExactEnvironmentClosure(prior.files,candidate,project_name,old,newer);
                if(prepare&&!prepare(decoded,diagnostic))return false;
                for(const auto& [k,v]:candidate.files)prepared.emplace(k,std::pair{v.sha,v.bytes});
                prepared.emplace(project_name,std::pair{Hash(proposed),static_cast<std::uintmax_t>(proposed.size())});
                return true;
            }catch(const std::exception& e){diagnostic=e.what();return false;}
        },&candidate,[&](std::string& diagnostic){
            try{prior.Check();candidate.Check();return true;}
            catch(const std::exception& e){diagnostic=e.what();return false;}
        },&prepared,&reviewed);
        if(next)next->selected_=selected_;
        return next;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<NativeEditSession::PairedMoodFidelityRevision> NativeEditSession::ReviewPairedMoodFidelity(
    const fs::path& preset,std::string_view sha256,std::string& error,NativeFidelityProfile* decoded_profile) const
{
    try{
        RequireEnvironmentRevisionReady(); // same saved, clean, local, uncatalogued transaction scope
        const auto root=fs::canonical(source_->project_path.parent_path());
        auto docs=ReadMoodDocuments(root,preset,sha256);
        docs.revision.project=source_->project_path;
        J pins=J::object();
        for(const auto& [name,stamp]:*opened_revision_seal_)pins[name]={stamp.first,stamp.second};
        docs.revision.source_closure_sha256=Hash(pins.dump());
        const auto proposed=MoodDescriptor(*source_,project_,docs);
        const auto text=source_->project_path.u8string();Closure candidate(root,true);
        NativeProjectSource proposed_source;
        auto decoded=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(text.c_str()),proposed,error,proposed_source,&candidate);
        if(!decoded)return std::nullopt;
        Need(proposed_source.recipe_bytes==source_->recipe_bytes,"Reviewed Fidelity changed the Recipe.");
        ExactMoodDecode(project_,*decoded,docs);
        std::map<std::string,Stamp> prior;
        for(const auto& [k,v]:*opened_revision_seal_)prior.emplace(k,Stamp{v.first,v.second});
        ExactMoodClosure(std::move(prior),candidate,Text(source_->project_path.lexically_relative(root)),docs);
        candidate.Check();VerifySavedStaticReviewSeal();
        if(decoded_profile)*decoded_profile=*decoded->SelectedFidelity();
        error.clear();return docs.revision;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::InstallReviewedPairedMoodFidelity(
    const PairedMoodFidelityRevision& reviewed,std::string& error,const DescriptorPreflight& prepare)const
{
    try{
        auto current=ReviewPairedMoodFidelity(reviewed.preset,reviewed.preset_sha256,error);
        if(!current)return std::nullopt;
        Need(*current==reviewed,"Reviewed Fidelity token is stale or belongs to another Project.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto docs=ReadMoodDocuments(root,reviewed.preset,reviewed.preset_sha256);
        Need(docs.revision.ramp==reviewed.ramp&&docs.revision.ramp_sha256==reviewed.ramp_sha256&&
            docs.revision.id==reviewed.id,"Reviewed Fidelity changed after review.");
        const auto proposed=MoodDescriptor(*source_,project_,docs);
        const auto text=source_->project_path.u8string();const auto project_name=Text(source_->project_path.lexically_relative(root));
        Closure prior(root,true),candidate(root,true);OpenedRevisionSeal observed,prepared;
        auto existing=LoadNativeProjectWithFileAccess(reinterpret_cast<const char*>(text.c_str()),error,prior);
        if(!existing)return std::nullopt;
        for(const auto& [k,v]:prior.files)observed.emplace(k,std::pair{v.sha,v.bytes});
        Need(observed==*opened_revision_seal_,"Saved source closure changed before installing Fidelity.");
        auto next=PublishVerifiedDescriptor(proposed,error,[&](const NativeProject& decoded,std::string& diagnostic){
            try{
                ExactMoodDecode(*existing,decoded,docs);
                ExactMoodClosure(prior.files,candidate,project_name,docs);
                if(prepare&&!prepare(decoded,diagnostic))return false;
                for(const auto& [k,v]:candidate.files)prepared.emplace(k,std::pair{v.sha,v.bytes});
                prepared.emplace(project_name,std::pair{Hash(proposed),static_cast<std::uintmax_t>(proposed.size())});
                return true;
            }catch(const std::exception& e){diagnostic=e.what();return false;}
        },&candidate,[&](std::string& diagnostic){
            try{prior.Check();candidate.Check();return true;}
            catch(const std::exception& e){diagnostic=e.what();return false;}
        },&prepared);
        if(next)next->selected_=selected_;
        return next;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

namespace {
using CelReview=NativeEditSession::CelRampReview;
bool CelSame(const AnimeRamp& a,const AnimeRamp& b){
    if(a.count!=b.count||a.antialias!=b.antialias||a.count<1||a.count>8)return false;
    for(int k=0;k<a.count;++k)if(a.colors[k]!=b.colors[k])return false;
    for(int k=0;k<a.count-1;++k)if(a.stops[k]!=b.stops[k])return false;
    return true;
}
bool CelSameReview(const CelReview& a,const CelReview& b){
    return a.semantic==b.semantic&&a.region==b.region&&a.preset_sha256==b.preset_sha256&&
        a.ramp_sha256==b.ramp_sha256&&a.project_sha256==b.project_sha256&&
        a.source_closure_sha256==b.source_closure_sha256&&a.material_slots==b.material_slots&&CelSame(a.original,b.original);
}
J CelRampJson(const AnimeRamp& draft){
    Need(draft.count>=1&&draft.count<=8,"Cel Ramp needs one to eight bands.");
    auto colors=J::array(),thresholds=J::array(),softness=J::array();
    float last=0;
    for(int k=0;k<draft.count;++k){
        const auto& c=draft.colors[k];
        Need(c[3]==1.F&&std::ranges::all_of(c.begin(),c.begin()+3,[](float v){return std::isfinite(v)&&v>=0.F&&v<=4.F;}),
            "Cel Ramp needs finite linear RGB in [0,4] and unchanged alpha.");
        colors.push_back({{"r",c[0]},{"g",c[1]},{"b",c[2]}});
        if(k+1==draft.count)continue;
        const auto& t=draft.stops[k];
        Need(std::isfinite(t[0])&&t[0]>last&&t[0]<1.F&&std::isfinite(t[1])&&t[1]>=0.F&&t[1]<=.5F&&
            t[2]==0.F&&t[3]==0.F,"Cel Ramp thresholds must increase inside (0,1), softness [0,.5].");
        last=t[0];thresholds.push_back(t[0]);softness.push_back(t[1]);
    }
    return {{"colors",colors},{"thresholds",thresholds},{"softness",softness},{"antialias",draft.antialias}};
}
const AnimeRampProfile::Override* CelOverride(const AnimeRampProfile& ramp,std::string_view semantic,std::string_view region){
    auto it=std::ranges::find_if(ramp.overrides,[&](const auto& r){return r.semantic==semantic&&r.region==region;});
    return it==ramp.overrides.end()?nullptr:&*it;
}
std::vector<std::string> CelSlots(const NativeProject& project,const AnimeRampProfile& ramp,
    const AnimeRampProfile::Override& target){
    // The ordinary world also shares the Ramp profile. Limit this first
    // operation to actor-only material semantics, never Generic/Cloth/Stone.
    if(target.semantic!="Skin"&&target.semantic!="Hair"&&target.semantic!="Eye")return {};
    std::set<std::string> slots;
    bool implicit_other_region=false;
    const auto add=[&](std::string_view id,const NativeActorBinding& actor){
        if(!actor.character||actor.character_material_sha256.empty())return;
        for(const auto& primitive:actor.character->primitives){
            if(!primitive.material||primitive.indices.empty())continue;
            const auto& m=actor.character->materials.at(*primitive.material);
            if(m.semantic!=target.semantic)continue;
            if(&ramp.ForMaterial(m.semantic.c_str(),m.region.c_str())!=&target.ramp)continue;
            // A semantic fallback may affect other regions. Refuse this
            // initial single exact-region edit rather than hide consumers.
            if(m.region!=target.region){implicit_other_region=true;continue;}
            slots.insert(std::string(id)+" / "+m.name);
        }
    };
    add("primary",project);
    for(const auto& actor:project.additional_actors)add(actor.id,actor.binding);
    if(implicit_other_region)return {};
    return {slots.begin(),slots.end()};
}
bool CelProfileMatches(const AnimeRampProfile& a,const AnimeRampProfile& b){
    if(a.id!=b.id||!CelSame(a.default_ramp,b.default_ramp)||a.overrides.size()!=b.overrides.size())return false;
    for(std::size_t k=0;k<a.overrides.size();++k){
        const auto& x=a.overrides[k];const auto& y=b.overrides[k];
        if(x.semantic!=y.semantic||x.region!=y.region||!CelSame(x.ramp,y.ramp))return false;
    }
    return true;
}
#if defined(__linux__)
// Trusted quiescent local Project only, exact operation-owned directory and
// files. Failed validation never removes the prior source or foreign inode.
struct CelFiles {
    fs::path dir;
    struct stat folder{};
    std::map<fs::path,struct stat> files;
    bool owned=false,keep=false;
    static bool Same(const fs::path& p,const struct stat& id)noexcept{
        struct stat x{};
        return ::lstat(p.c_str(),&x)==0&&x.st_dev==id.st_dev&&x.st_ino==id.st_ino&&
            x.st_mode==id.st_mode&&x.st_uid==id.st_uid&&x.st_uid==::geteuid()&&x.st_gid==id.st_gid&&
            (S_ISDIR(x.st_mode)||x.st_nlink==1);
    }
    void Create(const fs::path& path){
        dir=path;
        Need(::mkdir(dir.c_str(),0700)==0,"New Cel Ramp revision directory already exists or unavailable.");
        Need(::lstat(dir.c_str(),&folder)==0&&S_ISDIR(folder.st_mode)&&folder.st_uid==::geteuid()&&
            (folder.st_mode&0777)==0700,"Cannot establish private Cel Ramp revision custody.");
        owned=true;
    }
    void Write(std::string_view name,std::string_view bytes){
        Need(owned&&Same(dir,folder),"Cel Ramp revision directory changed.");
        const auto path=dir/fs::u8path(name);const int fd=::open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        Need(fd>=0,"Cannot exclusively create Cel Ramp revision document.");
        struct Close{int fd;~Close(){if(fd>=0)::close(fd);}} close{fd};
        struct stat identity{};
        Need(::fstat(fd,&identity)==0&&S_ISREG(identity.st_mode)&&identity.st_uid==::geteuid()&&
            identity.st_nlink==1&&(identity.st_mode&0777)==0600,"Cannot establish private Cel Ramp file custody.");
        files.emplace(path,identity);
        std::size_t pos=0;
        while(pos<bytes.size()){
            const auto n=::write(fd,bytes.data()+pos,bytes.size()-pos);
            if(n<0&&errno==EINTR)continue;
            Need(n>0,"Cannot write complete Cel Ramp revision.");pos+=static_cast<std::size_t>(n);
        }
        Need(::fsync(fd)==0,"Cannot flush Cel Ramp revision.");
        const auto rc=::close(fd);close.fd=-1;
        Need(rc==0&&Same(dir,folder)&&Same(path,identity)&&FileStamp(path,bytes.size())==Stamp{Hash(bytes),bytes.size()},
            "Cel Ramp revision changed after exclusive write.");
    }
    bool Owned()const{
        return owned&&Same(dir,folder)&&files.size()==2&&std::ranges::all_of(files,[](const auto& p){return Same(p.first,p.second);});
    }
    ~CelFiles(){
        if(keep||!owned||!Same(dir,folder))return;
        for(const auto& [path,identity]:files)if(Same(path,identity))(void)::unlink(path.c_str());
        if(Same(dir,folder))(void)::rmdir(dir.c_str());
    }
};
#endif
}
std::vector<NativeEditSession::CelRampReview> NativeEditSession::ReviewCelRampTargets(std::string& error)const{
    try{
        RequireEnvironmentRevisionReady();
        const auto doc=StrictMoodJson(source_->project_bytes);
        RequireUncatalogued(project_,doc);
        const auto* p=project_.SelectedFidelity();
        Need(p&&p==SavedFidelity()&&p->viewport_samples==1&&!p->runtime_supersample&&
            !project_.actor_key_light_overrides.contains(p->id)&&!project_.face_key_overrides.contains(p->id)&&
            !project_.scene_key_light_overrides.contains(p->id)&&!project_.scene_shadow_overrides.contains(p->id),
            "Use a saved ordinary Base 1x Fidelity without per-profile Recipe overrides.");
        Need(project_.fidelity_profiles.size()<16&&std::ranges::all_of(project_.additional_actors,[](const auto& a){
            return a.binding.character_identity_sha256.empty();}),"Cel Ramp requires local uncatalogued actor sources and room for a new preset.");
        J pins=J::object();for(const auto& [name,stamp]:*opened_revision_seal_)pins[name]={stamp.first,stamp.second};
        const auto closure=Hash(pins.dump()),descriptor=Hash(source_->project_bytes);
        std::vector<CelRampReview> rows;
        for(const auto& r:p->ramp.overrides){
            auto slots=CelSlots(project_,p->ramp,r);
            if(!slots.empty())rows.push_back({r.semantic,r.region,p->signed_preset_sha256,p->signed_ramp_sha256,descriptor,closure,std::move(slots),r.ramp});
        }
        error.clear();return rows;
    }catch(const std::exception& e){error=e.what();return {};}
}
std::optional<AnimeRampProfile> NativeEditSession::PreviewCelRamp(const CelRampReview& reviewed,
    const AnimeRamp& draft,std::string& error)const{
    try{
        // Pure in-memory candidate. The UI must retain its owner until it
        // resets the ordinary SceneRenderer's borrowed profile pointer.
        const auto* p=project_.SelectedFidelity();
        Need(source_&&opened_revision_seal_&&!IsDirty()&&p&&p==SavedFidelity()&&
            reviewed.project_sha256==Hash(source_->project_bytes)&&p->signed_preset_sha256==reviewed.preset_sha256&&
            p->signed_ramp_sha256==reviewed.ramp_sha256,"Cel Ramp preview source changed.");
        J pins=J::object();for(const auto& [name,stamp]:*opened_revision_seal_)pins[name]={stamp.first,stamp.second};
        Need(Hash(pins.dump())==reviewed.source_closure_sha256,"Cel Ramp source closure changed.");
        const auto* r=CelOverride(p->ramp,reviewed.semantic,reviewed.region);
        Need(r&&CelSame(r->ramp,reviewed.original)&&!reviewed.material_slots.empty()&&
            CelSlots(project_,p->ramp,*r)==reviewed.material_slots,"Cel Ramp requires the exact used actor material override.");
        // Canonicalize unused rows and run the ordinary parser on the same
        // numeric representation that will be saved.
        const auto body=CelRampJson(draft);
        J j={{"schemaVersion",1},{"id","cel-preview"},{"version","1"},{"track","NPR_ARTISTIC"},{"style","ANIME"},
            {"defaultRamp",body},{"materialOverrides",J::array()}};
        auto normalized=ParseAnimeRampProfile(j.dump(),"cel-preview.ramp.json").default_ramp;
        auto next=p->ramp;
        for(auto& row:next.overrides)if(row.semantic==reviewed.semantic&&row.region==reviewed.region)row.ramp=normalized;
        error.clear();return next;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::SaveCelRamp(const CelRampReview& reviewed,
    const AnimeRamp& draft,std::string_view id,std::string_view label,std::string& error,const DescriptorPreflight& prepare)const{
#if !defined(__linux__)
    (void)reviewed;(void)draft;(void)id;(void)label;(void)prepare;
    error="Exclusive local Cel Ramp publication currently requires Linux.";return std::nullopt;
#else
    try{
        Need(bool(prepare),"Cel Ramp Save requires a prepared ordinary renderer preflight.");
        const auto rows=ReviewCelRampTargets(error);
        Need(error.empty()&&std::ranges::any_of(rows,[&](const auto& r){return CelSameReview(r,reviewed);}),
            error.empty()?"Cel Ramp review is stale or belongs to another source.":error);
        auto expected=PreviewCelRamp(reviewed,draft,error);
        if(!expected)return std::nullopt;
        const auto* changed=CelOverride(*expected,reviewed.semantic,reviewed.region);
        Need(changed&&!CelSame(changed->ramp,reviewed.original),"Cel Ramp edit is a no-op.");
        Need(MoodId(id)&&std::ranges::none_of(project_.fidelity_profiles,[&](const auto& p){return p.id==id;}),
            "Choose a distinct bounded local Fidelity ID.");
        MoodLabel(J(std::string(label)));
        const auto root=fs::canonical(source_->project_path.parent_path());
        auto descriptor=StrictMoodJson(source_->project_bytes);
        auto& group=descriptor.at("fidelity");MoodKeys(group,{"default","presets"});
        auto& presets=group.at("presets");
        Need(presets.is_array()&&presets.size()==project_.fidelity_profiles.size()&&presets.size()<16&&
            group.at("default")==project_.SelectedFidelity()->id,"Saved Fidelity roster changed.");
        const auto& ref=presets.at(*project_.active_fidelity);MoodKeys(ref,{"path","sha256"});
        Need(ref.at("sha256")==reviewed.preset_sha256,"Saved exact preset pin changed.");
        const auto old_preset=Local(root,fs::u8path(ref.at("path").get<std::string>()));
        auto preset=StrictMoodJson(ReadMoodDocument(old_preset,reviewed.preset_sha256));
        Need(preset.at("version").is_number_integer()&&preset.at("version")==1&&preset.at("id")==project_.SelectedFidelity()->id&&
            preset.at("ramp_sha256")==reviewed.ramp_sha256,"Saved exact v1 preset identity changed.");
        const auto old_ramp=Local(root,old_preset.parent_path().lexically_relative(root)/fs::u8path(preset.at("ramp").get<std::string>()));
        auto ramp=StrictMoodJson(ReadMoodDocument(old_ramp,reviewed.ramp_sha256));MoodRampShape(ramp);
        Need(CelProfileMatches(ParseAnimeRampProfile(ramp.dump(),old_ramp),project_.SelectedFidelity()->ramp),
            "Saved exact Ramp source differs from loaded profile.");
        unsigned replaced=0;
        for(auto& row:ramp.at("materialOverrides"))if(row.at("semantic")==reviewed.semantic&&row.at("region")==reviewed.region){
            row.at("ramp")=CelRampJson(changed->ramp);++replaced;
        }
        Need(replaced==1,"Exactly one existing Ramp override must change.");
        ramp.at("id")="fate.anime.local."+std::string(id);expected->id=ramp.at("id").get<std::string>();
        const auto ramp_bytes=ramp.dump(2)+'\n',ramp_sha=Hash(ramp_bytes);
        Need(CelProfileMatches(ParseAnimeRampProfile(ramp_bytes,"local.ramp.json"),*expected),"New Ramp round-trip differs.");
        preset.at("id")=std::string(id);preset.at("label")=std::string(label);
        preset.at("ramp")="ramp.json";preset.at("ramp_sha256")=ramp_sha;
        const auto preset_bytes=preset.dump(2)+'\n',preset_sha=Hash(preset_bytes);
        Need(preset_bytes.size()<=mood_document_limit&&ramp_bytes.size()<=mood_document_limit,"New Cel Ramp documents exceed bounded size.");
        const auto parent=root/"fidelity";struct stat dir{};
        Need(fs::canonical(parent)==parent&&::lstat(parent.c_str(),&dir)==0&&S_ISDIR(dir.st_mode)&&
            dir.st_uid==::geteuid()&&(dir.st_mode&0022)==0,"Cel Ramp needs existing owner-local Fidelity directory.");
        const auto relative=fs::path("fidelity")/("cel-"+std::string(id));
        const auto preset_rel=relative/"preset.json",ramp_rel=relative/"ramp.json";
        presets.push_back({{"path",Text(preset_rel)},{"sha256",preset_sha}});group.at("default")=std::string(id);
        const auto proposed=descriptor.dump(2)+'\n';
        Closure prior(root,true),candidate(root,true);
        const auto path=source_->project_path.u8string();const auto project_name=Text(source_->project_path.lexically_relative(root));
        auto existing=LoadNativeProjectWithFileAccess(reinterpret_cast<const char*>(path.c_str()),error,prior);
        if(!existing)return std::nullopt;
        OpenedRevisionSeal observed,prepared;for(const auto& [k,v]:prior.files)observed.emplace(k,std::pair{v.sha,v.bytes});
        Need(observed==*opened_revision_seal_,"Saved source closure changed before creating Cel Ramp revision.");
        CelFiles owned;owned.Create(root/relative);owned.Write("ramp.json",ramp_bytes);owned.Write("preset.json",preset_bytes);
        auto next=PublishVerifiedDescriptor(proposed,error,[&](const NativeProject& decoded,std::string& diagnostic){
            try{
                auto closure=prior.files;Need(closure.erase(project_name)==1,"Original Project dependency not captured.");
                Need(closure.emplace(Text(preset_rel),Stamp{preset_sha,preset_bytes.size()}).second&&
                    closure.emplace(Text(ramp_rel),Stamp{ramp_sha,ramp_bytes.size()}).second&&closure==candidate.files,
                    "Cel Ramp revision must append exactly two consumed documents.");
                Need(decoded.fidelity_profiles.size()==existing->fidelity_profiles.size()+1&&
                    decoded.active_fidelity==std::optional<std::size_t>(existing->fidelity_profiles.size()),"Cel Ramp revision must select only the appended preset.");
                for(std::size_t k=0;k<existing->fidelity_profiles.size();++k){
                    const auto& a=existing->fidelity_profiles[k];const auto& b=decoded.fidelity_profiles[k];
                    Need(a.id==b.id&&a.signed_preset_sha256==b.signed_preset_sha256&&a.signed_ramp_sha256==b.signed_ramp_sha256,
                        "An existing Fidelity changed.");
                }
                const auto* f=decoded.SelectedFidelity();
                Need(f&&f->id==id&&f->label==label&&f->signed_preset_sha256==preset_sha&&f->signed_ramp_sha256==ramp_sha&&
                    CelProfileMatches(f->ramp,*expected)&&CelSlots(decoded,f->ramp,*CelOverride(f->ramp,reviewed.semantic,reviewed.region))==reviewed.material_slots,
                    "Native decoded Cel Ramp or used material roster differs.");
                if(!prepare(decoded,diagnostic))return false;
                for(const auto& [k,v]:candidate.files)prepared.emplace(k,std::pair{v.sha,v.bytes});
                prepared.emplace(project_name,std::pair{Hash(proposed),static_cast<std::uintmax_t>(proposed.size())});
                return true;
            }catch(const std::exception& e){diagnostic=e.what();return false;}
        },&candidate,[&](std::string& diagnostic){
            try{Need(owned.Owned(),"New Cel Ramp file custody changed.");prior.Check();candidate.Check();return true;}
            catch(const std::exception& e){diagnostic=e.what();return false;}
        },&prepared);
        if(next){owned.keep=true;next->selected_=selected_;}
        return next;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
#endif
}

std::optional<NativeEditSession::PrimaryCharacterRevision> NativeEditSession::ReviewPrimaryCharacterRevision(
    const fs::path& manifest,std::string& error)const
{
    try{
        Need(source_&&!IsDirty()&&project_.active_fidelity==saved_fidelity_,"Save current Project/Recipe before reviewing a model revision.");
        const auto doc=J::parse(source_->project_bytes);RequireUncatalogued(project_,doc);
        Need(opened_revision_seal_.has_value(),"Reopen the saved local Project to establish a complete dependency review after other edits.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        for(const auto& [path,stamp]:*opened_revision_seal_){
            auto current=FileStamp(Local(root,fs::u8path(path)),stamp.second);
            Need(current.sha==stamp.first&&current.bytes==stamp.second,"An opened dependency changed; reopen and review explicitly.");
        }
        auto reviewed=ReadAsset(root,manifest);
        error.clear();return reviewed.revision;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession::PrimaryCharacterRevision> NativeEditSession::CurrentPrimaryCharacterRevision(std::string& error)const
{
    try{
        Need(source_&&project_.character,"Open a saved original primary CharacterAsset.");
        const auto doc=J::parse(source_->project_bytes);
        auto current=ReviewPrimaryCharacterRevision(fs::u8path(doc.at("character").at("asset_manifest").get<std::string>()),error);
        if(!current)return std::nullopt;
        Need(current->runtime_sha256==project_.character_runtime_sha256,"Current primary revision changed on disk; reopen.");
        return current;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::ReplaceReviewedPrimaryCharacter(
    const PrimaryCharacterRevision& expected,const PrimaryCharacterRevision& reviewed,
    std::string& error,const DescriptorPreflight& prepare)const
{
    try{
        auto current=CurrentPrimaryCharacterRevision(error);if(!current)return std::nullopt;
        Need(*current==expected&&reviewed.runtime_sha256!=expected.runtime_sha256&&reviewed.manifest!=expected.manifest,
             "Current reviewed primary revision is stale or the replacement is unchanged.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto old=ReadAsset(root,current->manifest),replacement=ReadAsset(root,reviewed.manifest);
        Need(replacement.revision==reviewed&&old.revision==expected&&old.runtime!=replacement.runtime&&
             old.metadata.at("license")==replacement.metadata.at("license")&&old.metadata.at("compatibility")==replacement.metadata.at("compatibility"),
             "Reviewed candidate manifest/runtime/license or compatibility changed.");
        Closure prior(root),candidate(root);
        const auto path=source_->project_path.u8string();
        auto existing=LoadNativeProjectWithFileAccess(reinterpret_cast<const char*>(path.c_str()),error,prior);
        if(!existing)return std::nullopt;
        Need(existing->character_runtime_sha256==expected.runtime_sha256&&
             prior.files.at(Text(source_->project_path.lexically_relative(root))).sha==Hash(source_->project_bytes)&&
             prior.files.at(Text(source_->recipe_path.lexically_relative(root))).sha==Hash(source_->recipe_bytes),
             "Current native Project or Recipe changed; reopen before replacement.");
        // Compare fresh disk state to the actual opened editor snapshot.
        // Two fresh candidate loads alone could silently adopt a separately
        // hash-consistent peer/scene dependency changed after the editor opened.
        Compatibility(project_,*existing);
        OpenedRevisionSeal observed;
        for(const auto& [k,v]:prior.files)observed.emplace(k,std::pair{v.sha,v.bytes});
        Need(opened_revision_seal_&&observed==*opened_revision_seal_,"Actual opened dependency closure changed; reopen and review explicitly.");
        auto doc=J::parse(source_->project_bytes);
        doc.at("character")["asset_manifest"]=Text(reviewed.manifest);
        const auto proposed=doc.dump(2)+'\n';OpenedRevisionSeal prepared_seal;
        return PublishVerifiedDescriptor(proposed,error,[&](const NativeProject& next,std::string& diagnostic){
            try{
                Need(next.character_runtime_sha256==reviewed.runtime_sha256,"Native loader did not bind exact reviewed model.");
                Compatibility(*existing,next);
                auto a=prior.files,b=candidate.files;
                const auto project_name=Text(source_->project_path.lexically_relative(root));
                Need(a.erase(project_name)==1,"Original Project dependency not captured.");
                // Candidate uses the proposed in-memory descriptor, no new
                // on-disk Project file is created during validation.
                const auto old_manifest=Text(old.revision.manifest),old_payload=Text(old.runtime),
                           new_manifest=Text(replacement.revision.manifest),new_payload=Text(replacement.runtime);
                Need(a.contains(old_manifest)&&a.contains(old_payload)&&b.contains(new_manifest)&&b.contains(new_payload)&&
                     a.at(old_manifest).sha==expected.manifest_sha256&&b.at(new_manifest).sha==reviewed.manifest_sha256&&
                     a.at(old_payload).sha==expected.runtime_sha256&&b.at(new_payload).sha==reviewed.runtime_sha256,
                     "Reviewed original/candidate manifest or runtime changed during actual validation.");
                // A peer may still consume the old model, or already consume
                // the selected new model. Shared dependencies must still
                // agree byte-for-byte; only these explicit path additions or
                // removals are allowed, never any other closure change.
                for(const auto& [k,v]:a)if(auto it=b.find(k);it!=b.end())
                    Need(it->second==v,"Shared consumed dependency changed during validation.");
                for(const auto& k:{old_manifest,old_payload,new_manifest,new_payload}){a.erase(k);b.erase(k);}
                Need(a==b,"Replacement changes another consumed Project dependency; use separate reviewed revision.");
                if(prepare&&!prepare(next,diagnostic))return false;
                for(const auto& [k,v]:candidate.files)prepared_seal.emplace(k,std::pair{v.sha,v.bytes});
                prepared_seal.emplace(project_name,std::pair{Hash(proposed),static_cast<std::uintmax_t>(proposed.size())});
                return true;
            }catch(const std::exception& e){diagnostic=e.what();return false;}
        },&candidate,[&](std::string& diagnostic){
            try{prior.Check();candidate.Check();return true;}
            catch(const std::exception& e){diagnostic=e.what();return false;}
        },&prepared_seal);
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

// Existing Recipe edit lifecycle, with exact review seals carried through
// Apply, Undo, Redo and Save. The runtime descriptor and asset bytes stay untouched.
void NativeEditSession::VerifySavedStaticReviewSeal() const
{
    Need(source_&&opened_revision_seal_,"Reopen the saved local Project before reviewing a static revision.");
    const auto root=fs::canonical(source_->project_path.parent_path());
    for(const auto& [name,stamp]:*opened_revision_seal_){auto actual=FileStamp(Local(root,fs::u8path(name)),stamp.second);Need(actual.sha==stamp.first&&actual.bytes==stamp.second,"Saved source dependency changed; reopen and review explicitly.");}
}
void NativeEditSession::VerifyReviewedStaticRevision(const StaticAssetRevision& revision) const
{
    const auto root=fs::canonical(source_->project_path.parent_path());
    Need(ReadStaticAsset(root,revision.manifest).revision==revision,"Reviewed static manifest/runtime revision changed; review again.");
}
bool NativeEditSession::HasReviewedStaticHistory() const
{
    const auto contains=[](const auto& history){return std::ranges::any_of(history,[](const auto& item){const auto* e=std::get_if<StaticEdit>(&item);return (e&&e->reviewed_revision.has_value())||std::holds_alternative<StaticGroupEdit>(item);});};
    return contains(undo_)||contains(redo_);
}
void NativeEditSession::VerifyReviewedStaticHistory() const
{
    VerifySavedStaticReviewSeal();
    for(const auto* history:{&undo_,&redo_})for(const auto& item:*history){
        if(const auto* e=std::get_if<StaticEdit>(&item);e&&e->reviewed_revision){
            VerifyReviewedStaticRevision(e->reviewed_revision->first);VerifyReviewedStaticRevision(e->reviewed_revision->second);
        }
        if(const auto* group=std::get_if<StaticGroupEdit>(&item))
            for(const auto& pin:group->asset_pins)VerifyReviewedStaticRevision(pin);
    }
}
std::optional<NativeEditSession::StaticAssetRevision> NativeEditSession::ReviewStaticAssetRevision(const fs::path& manifest,std::string& error) const
{
    try{
        Need(source_&&!IsDirty(),"Save and reopen the Project before reviewing static replacement.");VerifySavedStaticReviewSeal();
        auto r=ReadStaticAsset(fs::canonical(source_->project_path.parent_path()),manifest);error.clear();return r.revision;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession::StaticAssetRevision> NativeEditSession::CurrentStaticAssetRevision(std::string_view id,std::string& error) const
{
    try{
        const auto found=std::ranges::find(project_.static_instances,id,&NativeStaticInstance::id);
        Need(found!=project_.static_instances.end()&&!found->collision_box&&!found->collision_partition&&!found->presentation_background,"Select an ordinary static instance without a manually authored collision box, partition or background.");
        auto r=ReviewStaticAssetRevision(fs::u8path(found->manifest),error);if(!r)return std::nullopt;
        Need(r->runtime_sha256==found->runtime_sha256,"Current static revision changed; reopen.");return r;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
bool NativeEditSession::ReplaceReviewedStaticAsset(std::string_view id,const StaticAssetRevision& expected,const StaticAssetRevision& reviewed,std::string& error)
{
    try{
        auto current=CurrentStaticAssetRevision(id,error);if(!current)return false;
        Need(*current==expected&&expected.manifest!=reviewed.manifest&&expected.runtime_sha256!=reviewed.runtime_sha256,"Current revision is stale or the replacement is unchanged.");
        const auto root=fs::canonical(source_->project_path.parent_path());const auto old=ReadStaticAsset(root,expected.manifest),newer=ReadStaticAsset(root,reviewed.manifest);
        Need(old.revision==expected&&newer.revision==reviewed&&old.payload!=newer.payload&&old.metadata.at("license")==newer.metadata.at("license")&&old.metadata.at("compatibility")==newer.metadata.at("compatibility"),"Reviewed replacement manifest/runtime/license or compatibility changed.");
        const auto found=std::ranges::find(project_.static_instances,id,&NativeStaticInstance::id);auto next=*found;
        next.manifest=Text(reviewed.manifest);next.runtime_sha256=reviewed.runtime_sha256;
        return RecordStaticEdit({static_cast<std::size_t>(found-project_.static_instances.begin()),*found,std::move(next),std::pair{expected,reviewed}},error);
    }catch(const std::exception& e){error=e.what();return false;}
}
void NativeEditSession::VerifyPreparedStaticRecipeSeal(const OpenedRevisionSeal& prepared) const
{
    const auto root=fs::canonical(source_->project_path.parent_path());const auto recipe=Text(source_->recipe_path.lexically_relative(root));
    for(const auto& [name,stamp]:prepared)if(name!=recipe){auto actual=FileStamp(Local(root,fs::u8path(name)),stamp.second);Need(actual.sha==stamp.first&&actual.bytes==stamp.second,"Prepared static scene dependency changed before publication.");}
}
std::optional<NativeProject> NativeEditSession::ValidateReviewedStaticRecipe(const std::string& recipe,std::string& error,OpenedRevisionSeal& prepared,bool bounded) const
{
    try{
        VerifySavedStaticReviewSeal();const auto root=fs::canonical(source_->project_path.parent_path());Closure gate(root,bounded);
        auto next=ValidateNativeProjectRecipe(*source_,recipe,error,&gate);if(!next)return std::nullopt;
        gate.Check();VerifySavedStaticReviewSeal();
        // In-memory descriptor/Recipe overrides are intentionally not observed
        // by the loader; retain their exact separately checked bytes.
        const auto key=[&](const fs::path& p){return Text(p.lexically_relative(root));};
        prepared.clear();for(const auto& [name,s]:gate.files)prepared.emplace(name,std::pair{s.sha,s.bytes});
        prepared.emplace(key(source_->project_path),std::pair{Hash(source_->project_bytes),source_->project_bytes.size()});
        prepared.emplace(key(source_->recipe_path),std::pair{Hash(recipe),recipe.size()});
        return next;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

namespace {
constexpr std::uintmax_t prop_layout_bytes=64U*1024U;
bool PropLayoutPath(const fs::path& p){
    return p.is_absolute()&&p==p.lexically_normal()&&!p.filename().empty()&&
        Text(p.filename()).ends_with(".fate-prop-layout.json")&&
        fs::is_directory(fs::symlink_status(p.parent_path()))&&fs::canonical(p.parent_path())==p.parent_path();
}
bool OutsidePropProject(const fs::path& path,const fs::path& root){
    const auto rel=path.lexically_relative(root);
    return !rel.empty()&&*rel.begin()=="..";
}
#if defined(__linux__)
bool PropLayoutIdentity(const struct stat& a,const struct stat& b){
    return a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&a.st_mode==b.st_mode&&a.st_uid==b.st_uid&&
        a.st_gid==b.st_gid&&a.st_nlink==b.st_nlink&&a.st_size==b.st_size&&
        a.st_mtim.tv_sec==b.st_mtim.tv_sec&&a.st_mtim.tv_nsec==b.st_mtim.tv_nsec&&
        a.st_ctim.tv_sec==b.st_ctim.tv_sec&&a.st_ctim.tv_nsec==b.st_ctim.tv_nsec;
}
bool PropLayoutOwner(const struct stat& st){
    return S_ISREG(st.st_mode)&&st.st_uid==::geteuid()&&st.st_nlink==1&&(st.st_mode&0022)==0;
}
#endif
std::string ReadPropLayout(const fs::path& path){
#if !defined(__linux__)
    throw std::runtime_error("Owner-local static prop layout reading currently requires Linux.");
#else
    // Trusted quiescent local paths, actual opened descriptor identity;
    // no claim of a hardened OS sandbox against hostile concurrent rename.
    struct stat before{},opened{},after{},named{};
    Need(PropLayoutPath(path)&&fs::canonical(path)==path&&::lstat(path.c_str(),&before)==0&&PropLayoutOwner(before)&&
         before.st_size>0&&static_cast<std::uintmax_t>(before.st_size)<=prop_layout_bytes,
         "Choose an owner-local canonical regular single-link .fate-prop-layout.json within 64KiB.");
    const int fd=::open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    Need(fd>=0,"Cannot open exact static prop layout marker.");
    struct Close{int fd;~Close(){::close(fd);}} close{fd};
    Need(::fstat(fd,&opened)==0&&PropLayoutOwner(opened)&&PropLayoutIdentity(before,opened),
         "Static prop layout marker identity changed on open.");
    std::string bytes(static_cast<std::size_t>(opened.st_size),'\0');
    std::size_t offset=0;
    while(offset<bytes.size()){
        const auto n=::read(fd,bytes.data()+offset,bytes.size()-offset);
        if(n<0&&errno==EINTR)continue;
        Need(n>0,"Static prop layout changed while reading.");offset+=static_cast<std::size_t>(n);
    }
    char extra{};ssize_t tail;do{tail=::read(fd,&extra,1);}while(tail<0&&errno==EINTR);
    Need(tail==0&&::fstat(fd,&after)==0&&PropLayoutIdentity(opened,after)&&PropLayoutOwner(after)&&
         PropLayoutPath(path)&&fs::canonical(path)==path&&::lstat(path.c_str(),&named)==0&&
         PropLayoutOwner(named)&&PropLayoutIdentity(opened,named),"Static prop layout marker changed while reading.");
    return bytes;
#endif
}

bool LayoutAssetId(std::string_view id){
    return !id.empty()&&id.size()<=128&&std::ranges::all_of(id,[](unsigned char c){
        return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_';
    });
}
bool LayoutCoordinate(float x){return std::isfinite(x)&&std::abs(x)<=1000.F;}
#if defined(__linux__)
// Trusted quiescent local destination only. Exclusive private stage,
// exact inode-checked one-file cleanup, no removal of published result.
struct PropLayoutSlot{
    fs::path dir,file;
    struct stat di{},fi{};
    bool owned_dir=false,owned_file=false;
    static bool Same(const fs::path& p,const struct stat& id)noexcept{
        struct stat now{};
        return ::lstat(p.c_str(),&now)==0&&now.st_dev==id.st_dev&&now.st_ino==id.st_ino&&
            now.st_mode==id.st_mode&&now.st_uid==id.st_uid&&now.st_uid==::geteuid()&&now.st_gid==id.st_gid;
    }
    void Create(const fs::path& path,std::string_view bytes){
        dir=path;file=dir/"layout.fate-prop-layout.json";
        Need(::mkdir(dir.c_str(),0700)==0,"Static layout staging slot occupied or unavailable.");
        Need(::lstat(dir.c_str(),&di)==0&&S_ISDIR(di.st_mode)&&di.st_uid==::geteuid()&&(di.st_mode&0777)==0700,
             "Cannot identify private owner static layout stage.");
        owned_dir=true;
        const int fd=::open(file.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        Need(fd>=0,"Cannot exclusively create static layout marker.");
        struct Close{int fd;~Close(){if(fd>=0)::close(fd);}} close{fd};
        Need(::fstat(fd,&fi)==0&&PropLayoutOwner(fi)&&(fi.st_mode&0777)==0600,"Cannot identify staged owner static layout marker.");
        owned_file=true;
        std::size_t written=0;
        while(written<bytes.size()){
            const auto n=::write(fd,bytes.data()+written,bytes.size()-written);
            if(n<0&&errno==EINTR)continue;
            Need(n>0,"Cannot write complete static layout marker.");
            written+=static_cast<std::size_t>(n);
        }
        Need(::fsync(fd)==0,"Cannot flush static layout marker.");
        const auto result=::close(fd);close.fd=-1;
        Need(result==0&&OwnsFile(),"Staged static layout marker changed.");
    }
    bool OwnsFile()const noexcept{return owned_dir&&owned_file&&Same(dir,di)&&Same(file,fi);}
    bool UnlinkFile()noexcept{
        if(!OwnsFile()||::unlink(file.c_str())!=0)return false;
        owned_file=false;return true;
    }
    ~PropLayoutSlot(){
        if(owned_file)(void)UnlinkFile();
        if(owned_dir&&Same(dir,di))(void)::rmdir(dir.c_str());
    }
};
#endif
}

void NativeEditSession::RequireStaticPropLayoutReady()const
{
    Need(source_&&!project_.empty_scene&&!IsDirty()&&opened_revision_seal_&&project_.active_fidelity==saved_fidelity_&&
        !actor_outline_preview_&&presentation_mood_preview_.empty()&&!actor_light_preview_&&!scene_light_preview_&&
        !actor_key_space_preview_&&!face_key_preview_&&!scene_shadow_preview_&&!scene_wind_preview_,
        "Use a saved local Project with no active preview or unsaved Recipe; reopen if needed.");
    VerifyReviewedStaticHistory();
}
std::optional<NativeEditSession::ResolvedStaticLayoutAsset> NativeEditSession::ResolveStaticLayoutAsset(
    const fs::path& manifest,std::string& error)const
{
    try{
        Need(source_&&opened_revision_seal_,"A saved local Project dependency seal is required.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto asset=ReadStaticAsset(root,manifest);
        const auto id=asset.metadata.at("asset").at("id").get<std::string>();
        Need(LayoutAssetId(id),"Static prop layout requires a portable asset ID.");
        const auto m=FileStamp(Local(root,asset.revision.manifest),1024U*1024U);
        const auto b=FileStamp(Local(root,asset.payload),64U*1024U*1024U);
        Need(m.sha==asset.revision.manifest_sha256&&b.sha==asset.revision.runtime_sha256,
             "Exact installed static asset changed during layout review.");
        OpenedRevisionSeal pins;
        pins.emplace(Text(asset.revision.manifest),std::pair{m.sha,m.bytes});
        Need(pins.emplace(Text(asset.payload),std::pair{b.sha,b.bytes}).second,"Static layout asset manifest and payload overlap.");
        error.clear();
        return ResolvedStaticLayoutAsset{{id,m.sha,b.sha,m.bytes,b.bytes},asset.revision,std::move(pins)};
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::string NativeEditSession::EncodeStaticPropLayout(const StaticPropLayout& layout)
{
    auto slots=J::array(),rows=J::array();
    for(const auto& s:layout.slots_)slots.push_back({{"asset_id",s.asset_id},{"manifest_sha256",s.manifest_sha256},
        {"runtime_sha256",s.runtime_sha256},{"manifest_bytes",s.manifest_bytes},{"runtime_bytes",s.runtime_bytes}});
    for(const auto& r:layout.rows_)rows.push_back({{"slot",r.slot},{"offset_meters",r.offset},{"yaw_degrees",r.yaw},
        {"uniform_scale",r.scale},{"base_color_linear",r.color?J(*r.color):J(nullptr)},
        {"mesh_collision",r.mesh_collision},{"casts_scene_shadow",r.casts_scene_shadow}});
    return J{{"schema","fate.local.static-prop-layout.v1"},{"unsigned",true},{"stageable",false},
        {"asset_slots",std::move(slots)},{"rows",std::move(rows)}}.dump(2)+'\n';
}
std::optional<NativeEditSession::StaticPropLayout> NativeEditSession::OpenStaticPropLayout(
    const fs::path& path,std::string_view expected_sha,std::string& error)
{
    try{
        const auto bytes=ReadPropLayout(path);
        Need(Digest(expected_sha)&&Hash(bytes)==expected_sha,"Exact static prop layout digest mismatch.");
        const auto j=J::parse(bytes);
        const auto& slots=j.at("asset_slots");const auto& rows=j.at("rows");
        Need(slots.is_array()&&slots.size()>=1&&slots.size()<=8&&rows.is_array()&&rows.size()>=2&&rows.size()<=8,
             "Static prop layout requires 2..8 rows and 1..8 asset slots.");
        StaticPropLayout out;
        std::uintmax_t total=0;
        std::set<std::pair<std::string,std::string>> unique;
        for(const auto& s:slots){
            Need(s.at("manifest_bytes").is_number_unsigned()&&s.at("runtime_bytes").is_number_unsigned(),
                 "Static prop layout requires exact unsigned asset byte counts.");
            StaticPropLayout::AssetSlot slot{s.at("asset_id").get<std::string>(),s.at("manifest_sha256").get<std::string>(),
                s.at("runtime_sha256").get<std::string>(),s.at("manifest_bytes").get<std::uintmax_t>(),s.at("runtime_bytes").get<std::uintmax_t>()};
            Need(LayoutAssetId(slot.asset_id)&&Digest(slot.manifest_sha256)&&Digest(slot.runtime_sha256)&&
                 unique.emplace(slot.manifest_sha256,slot.runtime_sha256).second&&slot.manifest_bytes>0&&slot.manifest_bytes<=1024U*1024U&&
                 slot.runtime_bytes>0&&slot.runtime_bytes<=64U*1024U*1024U&&
                 slot.manifest_bytes+slot.runtime_bytes<=512U*1024U*1024U-total,"Invalid or duplicate static prop asset slot.");
            total+=slot.manifest_bytes+slot.runtime_bytes;out.slots_.push_back(std::move(slot));
        }
        std::set<std::size_t> used;
        for(const auto& r:rows){
            Need(r.at("slot").is_number_unsigned()&&r.at("offset_meters").is_array()&&r.at("offset_meters").size()==3&&
                 std::ranges::all_of(r.at("offset_meters"),[](const auto& x){return x.is_number();})&&
                 r.at("yaw_degrees").is_number()&&r.at("uniform_scale").is_number()&&r.at("mesh_collision").is_boolean()&&r.at("casts_scene_shadow").is_boolean(),
                 "Invalid typed static prop layout row.");
            StaticPropLayout::Row row{r.at("slot").get<std::size_t>(),r.at("offset_meters").get<std::array<float,3>>(),
                r.at("yaw_degrees").get<float>(),r.at("uniform_scale").get<float>(),std::nullopt,
                r.at("mesh_collision").get<bool>(),r.at("casts_scene_shadow").get<bool>()};
            const auto& color=r.at("base_color_linear");
            if(!color.is_null()){
                Need(color.is_array()&&color.size()==3&&std::ranges::all_of(color,[](const auto& x){return x.is_number();}),"Invalid typed layout color.");
                row.color=color.get<std::array<float,3>>();
            }
            Need(row.slot<out.slots_.size()&&
                 (used.contains(row.slot)||row.slot==used.size())&&
                 std::ranges::all_of(row.offset,LayoutCoordinate)&&IsStaticTransformValid(row.offset,row.yaw,row.scale)&&
                 (!row.color||IsStaticLinearColorValid(*row.color)),"Invalid layout asset index or relative transform.");
            used.insert(row.slot);out.rows_.push_back(std::move(row));
        }
        Need(used.size()==out.slots_.size()&&out.rows_.front().offset==std::array<float,3>{}&&
             EncodeStaticPropLayout(out)==bytes,"Static layout must be canonical, unsigned, exact fields and all slots used.");
        out.sha_=std::string(expected_sha);out.path_=path;error.clear();return out;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<std::string> NativeEditSession::PublishStaticPropLayout(const StaticPropLayout& layout,
    const fs::path& path,std::string& error)const
{
    try{
        RequireStaticPropLayoutReady();
        const auto root=fs::canonical(source_->project_path.parent_path());
        Need(PropLayoutPath(path)&&OutsidePropProject(path,root)&&fs::symlink_status(path).type()==fs::file_type::not_found,
             "Choose a fresh canonical .fate-prop-layout.json outside the source Project.");
        const auto bytes=EncodeStaticPropLayout(layout);const auto sha=Hash(bytes);
        Need(bytes.size()<=prop_layout_bytes,"Static prop layout marker exceeds byte budget.");
#if !defined(__linux__)
        error="Exclusive local static layout publication currently requires Linux.";return std::nullopt;
#else
        auto pending=path;pending+=".pending";PropLayoutSlot slot;slot.Create(pending,bytes);
        Need(OpenStaticPropLayout(slot.file,sha,error).has_value()&&slot.OwnsFile(),"Staged static prop layout did not validate.");
        RequireStaticPropLayoutReady();
        Need(PropLayoutPath(path)&&OutsidePropProject(path,root)&&slot.OwnsFile(),"Static layout destination or stage changed.");
        fs::create_hard_link(slot.file,path); // atomic no replace
        try{
            Need(slot.UnlinkFile(),"Could not release owned staging link.");
            Need(OpenStaticPropLayout(path,sha,error).has_value(),"Published static prop layout cold validation failed.");
            RequireStaticPropLayoutReady();
        }catch(const std::exception& e){
            error="Static prop layout published but final validation failed; destination retained. "+std::string(e.what());return std::nullopt;
        }
        error.clear();return sha;
#endif
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
