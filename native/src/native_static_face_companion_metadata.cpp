#include "native_static_face_companion_metadata.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <fstream>
#include <set>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
using M=NativeStaticFaceCompanionMetadata;
constexpr std::uintmax_t MiB=1024U*1024U, MarkerLimit=65536, TotalLimit=640*MiB;
struct Spec {std::string_view role,ext;std::uintmax_t limit;};
// No inferred dependency paths and no original/atlas/rig replacement.
constexpr std::array<Spec,12> Specs{{
    {"authored_source",".blend",256*MiB},
    {"raw_inventory",".json",16*MiB}, {"raw_proposal",".json",MiB},
    {"declaration",".json",MiB}, {"raw_point",".json",16*MiB},
    {"evaluated_values",".json",16*MiB}, {"evaluated_parent_rows",".json",64*MiB},
    {"author_receipt",".json",MarkerLimit}, {"cold_receipt",".json",MarkerLimit},
    {"selected_table",".json",16*MiB}, {"derivative_receipt",".json",MarkerLimit}, {"marked_glb",".glb",128*MiB},
}};
void Need(bool value,std::string_view why){if(!value)throw std::runtime_error(std::string(why));}
bool Pin(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');});}
std::string Text(const J& j,std::size_t limit)
{
    Need(j.is_string(),"Expected companion literal text.");const auto s=j.get<std::string>();
    Need(!s.empty()&&s.size()<=limit&&std::ranges::none_of(s,[](unsigned char c){return c<32||c==127;}),"Unsupported companion literal text.");return s;
}
std::string Digest(const J& j){auto s=Text(j,64);Need(Pin(s),"Exact lowercase companion digest required.");return s;}
void Keys(const J& j,std::initializer_list<std::string_view> keys)
{
    Need(j.is_object()&&j.size()==keys.size(),"Unexpected or missing companion fields.");
    for(const auto key:keys)Need(j.contains(std::string(key)),"Missing required companion field.");
}
J Strict(std::string_view bytes)
{
    std::vector<std::set<std::string>> stack;
    return J::parse(bytes.begin(),bytes.end(),[&](int depth,J::parse_event_t event,J& value){
        Need(depth>=0&&depth<=16,"Companion JSON nesting budget.");
        if(event==J::parse_event_t::object_start)stack.emplace_back();
        if(event==J::parse_event_t::key)Need(!stack.empty()&&stack.back().insert(value.get<std::string>()).second,"Duplicate companion JSON member.");
        if(event==J::parse_event_t::object_end)stack.pop_back();
        return true;
    });
}
bool Within(const fs::path& child,const fs::path& root)
{
    if(child==root)return true;const auto rel=child.lexically_relative(root);
    return !rel.empty()&&!rel.has_root_path()&&*rel.begin()!="..";
}
fs::path LiteralPath(const J& j,std::string_view extension)
{
    // Intentionally no canonical(), status(), exists(), file_size(), open()
    // or equivalent on dependency paths. Actual alias/bytes checks are the
    // responsibility of the future explicit Verify phase, after review.
    const auto p=fs::u8path(Text(j,4096));
    Need(p.is_absolute()&&p==p.lexically_normal()&&p.has_filename()&&p.extension()==fs::u8path(extension),"Companion dependency must be explicit absolute canonical-form file name.");return p;
}
std::uintmax_t Positive(const J& j,std::uintmax_t limit)
{
    Need(j.is_number_unsigned()||(j.is_number_integer()&&j.get<std::int64_t>()>0),"Expected positive declared companion size.");
    const auto v=j.get<std::uint64_t>();Need(v>0&&v<=limit,"Companion declared dependency byte budget.");return v;
}
M::Dependency Dependency(const J& j,const Spec& spec)
{
    Keys(j,{"path","sha256","size_bytes"});return {std::string(spec.role),LiteralPath(j.at("path"),spec.ext),Digest(j.at("sha256")),Positive(j.at("size_bytes"),spec.limit)};
}
std::string ReadMarker(const fs::path& path,std::string_view expected)
{
    Need(Pin(expected)&&path.filename()=="artist-face-companion.json"&&path.is_absolute()&&path==path.lexically_normal(),"Exact artist-face-companion.json and separate SHA required.");
    // This is the one explicitly selected file that metadata may read.
    const auto valid=[&](){return fs::is_regular_file(fs::symlink_status(path))&&fs::canonical(path)==path&&fs::hard_link_count(path)==1;};
    Need(valid(),"Canonical regular single-link companion marker required.");const auto n=fs::file_size(path);
    Need(n>0&&n<=MarkerLimit,"Companion marker byte budget.");
    std::string bytes(static_cast<std::size_t>(n),'\0');std::ifstream in(path,std::ios::binary);
    Need(bool(in.read(bytes.data(),static_cast<std::streamsize>(n)))&&in.peek()==std::char_traits<char>::eof()&&valid()&&fs::file_size(path)==n,"Companion marker changed while reading.");
    Need(picosha2::hash256_hex_string(bytes.begin(),bytes.end())==expected,"Companion marker digest mismatch.");return bytes;
}
std::string_view FileSha(const NativeStaticCharacterRevisionMetadata& base,std::string_view name)
{
    for(const auto& member:base.Files())if(member.name==name)return member.sha256;
    throw std::runtime_error("Missing exact selected base member.");
}
void Flag(const J& j,std::string_view key,bool value){const auto& v=j.at(std::string(key));Need(v.is_boolean()&&v.get<bool>()==value,"Companion must remain unsigned/unverified/nonstageable and not art accepted.");}
}

M::Ptr ReadNativeStaticFaceCompanionMetadata(const NativeStaticCharacterRevisionMetadata::Ptr& selected_base,
    const fs::path& marker,std::string_view expected,std::string& error)
{
    try{
        Need(bool(selected_base),"Select explicit base artist revision metadata first.");
        const auto& base=*selected_base;
        auto d=Strict(ReadMarker(marker,expected));
        Keys(d,{"schema","base","skin_material","geometry_mask_sha256","scalar_dependencies","face_light_profile","unsigned","native_verified","stageable","art_accepted"});
        Need(d.at("schema")=="fate.static-inspection.artist-face-companion.v1","Unsupported artist-face companion schema.");
        Flag(d,"unsigned",true);for(auto key:{"native_verified","stageable","art_accepted"})Flag(d,key,false);
        const auto& b=d.at("base");Keys(b,{"marker_sha256","source_sha256","selection_sha256","measured_witness_sha256","glb_sha256","evaluated_skin_sha256"});
        Need(Digest(b.at("marker_sha256"))==base.MarkerSha256()&&Digest(b.at("source_sha256"))==base.Source().sha256&&
            Digest(b.at("selection_sha256"))==FileSha(base,"selection.json")&&Digest(b.at("measured_witness_sha256"))==FileSha(base,"measured.json")&&
            Digest(b.at("glb_sha256"))==FileSha(base,"inspection.glb")&&Digest(b.at("evaluated_skin_sha256"))==base.Roles()[0].evaluated_sha256,"Companion differs from exact separately selected base revision metadata.");
        const auto skin=Text(d.at("skin_material"),256);Need(skin==base.Roles()[0].material,"Companion differs from exact selected base Skin material.");
        const auto root=base.Marker().parent_path(),companion_root=marker.parent_path();
        Need(!Within(companion_root,root)&&!Within(root,companion_root)&&!Within(base.Source().path,companion_root)&&!Within(base.Request().path,companion_root)&&!Within(companion_root,base.Source().path.parent_path())&&!Within(companion_root,base.Request().path.parent_path()),"Companion marker must be outside exact unmarked base and source/request trees.");
        auto out=std::shared_ptr<M>(new M);out->base_=selected_base;out->marker_=marker;out->marker_sha_=expected;out->mask_sha_=Digest(d.at("geometry_mask_sha256"));out->skin_material_=skin;
        const auto& deps=d.at("scalar_dependencies");Need(deps.is_object()&&deps.size()==Specs.size(),"Exact scalar dependency role inventory required.");
        std::set<fs::path> paths{marker,base.Marker(),base.Source().path,base.Request().path};std::uintmax_t total=0;
        for(const auto& spec:Specs){
            Need(deps.contains(std::string(spec.role)),"Missing exact scalar dependency role.");auto dep=Dependency(deps.at(std::string(spec.role)),spec);
            Need(!Within(dep.path,root)&&paths.insert(dep.path).second,"Companion dependency aliases another path or exact unmarked base inventory.");
            Need(dep.bytes<=TotalLimit-total,"Companion aggregate declared byte budget.");total+=dep.bytes;
            if(spec.role=="authored_source")Need(dep.sha256!=base.Source().sha256,"Companion authored source must be a distinct derivative, not original base.");
            if(spec.role=="marked_glb")Need(dep.sha256!=FileSha(base,"inspection.glb"),"Companion marked GLB must differ from exact unmarked base.");
            out->dependencies_.push_back(std::move(dep));
        }
        Need(out->dependencies_[7].role=="author_receipt"&&out->dependencies_[8].role=="cold_receipt"&&out->dependencies_[7].sha256!=out->dependencies_[8].sha256,"Companion author and independent cold receipt must be distinct exact evidence.");
        if(!d.at("face_light_profile").is_null()){
            auto light=Dependency(d.at("face_light_profile"),Spec{"face_light_profile",".json",16384});
            Need(!Within(light.path,root)&&paths.insert(light.path).second&&light.bytes<=TotalLimit-total,"Companion light profile alias or declared budget.");
            out->light_=std::move(light);
        }
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
