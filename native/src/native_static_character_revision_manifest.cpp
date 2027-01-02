#include "native_static_character_revision_manifest.h"

#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
using M=NativeStaticCharacterRevisionMetadata;
constexpr std::uintmax_t MiB=1024U*1024U;
constexpr std::uintmax_t MarkerLimit=65536,SourceLimit=256*MiB,RequestLimit=8*MiB,TotalLimit=640*MiB;
constexpr std::array<std::string_view,4> Names{"selection.json","measured.json","inspection.glb","receipt.json"};
constexpr std::array<std::uintmax_t,4> Limits{8*MiB,256*MiB,128*MiB,65536};
constexpr std::array<std::string_view,3> Roles{"Skin","LeftEye","RightEye"};
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
bool Pin(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
std::string Text(const J& j,std::size_t n)
{
    Need(j.is_string(),"Expected bounded literal text.");const auto s=j.get<std::string>();
    Need(!s.empty()&&s.size()<=n&&std::ranges::none_of(s,[](unsigned char c){return c<32||c==127;}),"Unsupported text/control characters.");
    return s;
}
std::string Label(const J& j)
{
    auto text=Text(j,256);std::size_t codepoints=0;
    for(unsigned char c:text)codepoints+=(c&0xc0U)!=0x80U;
    Need(codepoints<=128,"Role name exceeds source label budget.");return text;
}
std::string Digest(const J& j){auto s=Text(j,64);Need(Pin(s),"Invalid exact lowercase SHA-256.");return s;}
std::uintmax_t Positive(const J& j,std::uintmax_t cap)
{
    Need(j.is_number_unsigned()||(j.is_number_integer()&&j.get<std::int64_t>()>0),"Expected positive integer.");
    const auto n=j.get<std::uint64_t>();Need(n>0&&n<=cap,"Integer or byte budget exceeded.");return n;
}
void Keys(const J& j,std::initializer_list<std::string_view> keys)
{
    Need(j.is_object()&&j.size()==keys.size(),"Unexpected or missing exact manifest/receipt fields.");
    for(auto key:keys)Need(j.contains(std::string(key)),"Missing required manifest/receipt field.");
}
J Strict(std::string_view bytes)
{
    std::vector<std::set<std::string>> stack;
    return J::parse(bytes.begin(),bytes.end(),[&](int depth,J::parse_event_t event,J& value){
        Need(depth>=0&&depth<=32,"JSON nesting budget exceeded.");
        if(event==J::parse_event_t::object_start)stack.emplace_back();
        if(event==J::parse_event_t::key)Need(!stack.empty()&&stack.back().insert(value.get<std::string>()).second,"Duplicate JSON member.");
        if(event==J::parse_event_t::object_end)stack.pop_back();
        return true;
    });
}
fs::path LiteralPath(const J& j,std::string_view ext)
{
    // Syntax only! No filesystem probe of external paths at metadata stage.
    const auto p=fs::u8path(Text(j,4096));
    Need(p.is_absolute()&&p==p.lexically_normal()&&p.extension()==fs::u8path(ext)&&p.has_filename(),"External path must be explicit absolute canonical-form file name.");
    return p;
}
bool Within(const fs::path& child,const fs::path& root)
{
    if(child==root)return true;
    const auto rel=child.lexically_relative(root);
    return !rel.empty()&&!rel.has_root_path()&&*rel.begin()!="..";
}
std::uintmax_t Size(const fs::path& p,std::uintmax_t cap)
{
    const auto diagnostic="Expected canonical regular single-link local file: "+p.generic_string();
    std::error_code ec;
    Need(p.is_absolute()&&p==p.lexically_normal(),diagnostic);
    const auto status=fs::symlink_status(p,ec);Need(!ec&&fs::is_regular_file(status),diagnostic);
    const auto canonical=fs::canonical(p,ec);Need(!ec&&canonical==p,diagnostic);
    const auto links=fs::hard_link_count(p,ec);Need(!ec&&links==1,diagnostic);
    const auto n=fs::file_size(p,ec);
    Need(!ec&&n>0&&n<=cap,"Local dependency exceeds bounded byte budget: "+p.generic_string());return n;
}
struct ReadResult{std::string sha,bytes;};
ReadResult Read(const fs::path& p,std::uintmax_t expected,std::uintmax_t cap,bool retain)
{
    Need(Size(p,cap)==expected,"Local dependency size changed.");
    std::ifstream in(p,std::ios::binary);Need(bool(in),"Cannot read local dependency.");
    ReadResult result;if(retain)result.bytes.reserve(static_cast<std::size_t>(expected));
    picosha2::hash256_one_by_one hash;std::array<char,8192> block{};std::uintmax_t total=0;
    while(in){
        in.read(block.data(),static_cast<std::streamsize>(block.size()));const auto n=static_cast<std::uintmax_t>(in.gcount());
        Need(n<=expected-total,"Dependency exceeded exact measured size while reading.");
        total+=n;hash.process(block.begin(),block.begin()+static_cast<std::ptrdiff_t>(n));
        if(retain)result.bytes.append(block.data(),static_cast<std::size_t>(n));
    }
    Need(in.eof()&&!in.bad()&&total==expected&&Size(p,cap)==expected,"Local dependency changed while reading.");
    hash.finish();result.sha=picosha2::get_hash_hex_string(hash);return result;
}
M::External External(const J& j,std::string_view ext)
{
    Keys(j,{"path","sha256"});return {LiteralPath(j.at("path"),ext),Digest(j.at("sha256"))};
}
std::array<M::Role,3> RoleRows(const J& j)
{
    Need(j.is_array()&&j.size()==3,"Exactly three ordered role rows required.");
    std::array<M::Role,3> result;std::set<std::string> names,pigments;
    for(unsigned i=0;i<3;++i){
        const auto& row=j[i];Keys(row,{"role","object","material","raw_sha256","evaluated_sha256","png_sha256","raw_face_count"});
        auto& r=result[i];r={Text(row.at("role"),16),Label(row.at("object")),Label(row.at("material")),
            Digest(row.at("raw_sha256")),Digest(row.at("evaluated_sha256")),Digest(row.at("png_sha256")),
            static_cast<std::size_t>(Positive(row.at("raw_face_count"),500000))};
        Need(r.role==Roles[i]&&names.insert(r.object).second&&names.insert(r.material).second&&pigments.insert(r.png_sha256).second,
             "Exact ordered role identity and distinct material/object/pigment.");
    }
    return result;
}
float Metric(const J& j,double lo,double hi)
{
    Need(j.is_number(),"Expected numeric metric frame value.");const auto v=j.get<double>();
    Need(std::isfinite(v)&&v>=lo&&v<=hi,"Metric frame value outside supported bounds.");
    return static_cast<float>(v);
}
void FalseFlag(const J& j,std::string_view key)
{
    const auto& v=j.at(std::string(key));Need(v.is_boolean()&&!v.get<bool>(),"Manifest/receipt must remain unsigned local-only, unreviewed and nonstageable.");
}
void LocalFlags(const J& j){for(auto k:{"native_verified","stageable","art_accepted"})FalseFlag(j,k);}
void TrueFlag(const J& j,std::string_view key)
{
    const auto& v=j.at(std::string(key));Need(v.is_boolean()&&v.get<bool>(),"Missing explicit required true evidence flag.");
}
std::size_t SortedIds(const J& j,std::uintmax_t limit)
{
    Need(j.is_array()&&!j.empty()&&j.size()<=500000,"Invalid explicit selection size.");
    std::uintmax_t previous=0;bool first=true;
    for(const auto& v:j){
        Need(v.is_number_unsigned()||(v.is_number_integer()&&v.get<std::int64_t>()>=0),"Selection ID must be an integer.");
        const auto n=v.get<std::uint64_t>();Need(n<limit&&(first||n>previous),"Selection IDs must be exact sorted unique bounded values.");
        first=false;previous=n;
    }
    return j.size();
}
void Inventory(const fs::path& root)
{
    std::set<std::string> expected{"artist-revision.json"};
    for(auto name:Names)expected.emplace(name);
    for(const auto& entry:fs::directory_iterator(root)){
        const auto name=entry.path().filename().string();
        Need(expected.erase(name)==1,"Unexpected or duplicate output member in artist revision.");
    }
    Need(expected.empty(),"Missing exact artist revision output member.");
}
}

M::Ptr ReadNativeStaticCharacterRevisionMetadata(const fs::path& marker,std::string_view expected,std::string& error)
{
    try{
        Need(marker.filename()=="artist-revision.json"&&Pin(expected),"Provide exact artist-revision.json and its separate SHA-256.");
        const auto bytes=Read(marker,Size(marker,MarkerLimit),MarkerLimit,true);
        Need(bytes.sha==expected,"Artist revision marker digest mismatch.");
        const auto d=Strict(bytes.bytes);
        Keys(d,{"schema","source","request","files","roles","frame","provenance","unsigned","native_verified","stageable","art_accepted"});
        Need(d.at("schema")=="fate.static-inspection.artist-revision.v1","Unsupported artist revision schema.");
        TrueFlag(d,"unsigned");LocalFlags(d);
        auto out=std::shared_ptr<M>(new M);
        out->marker_=marker;out->marker_sha_=expected;
        out->source_=External(d.at("source"),".blend");out->request_=External(d.at("request"),".json");
        Need(out->source_.path!=out->request_.path&&
            !Within(marker.parent_path(),out->source_.path.parent_path())&&!Within(marker.parent_path(),out->request_.path.parent_path())&&
            !Within(out->source_.path,marker.parent_path())&&!Within(out->request_.path,marker.parent_path()),
            "Source/request must be separate explicit input trees outside the output folder.");
        const auto& files=d.at("files");
        Keys(files,{"selection.json","measured.json","inspection.glb","receipt.json"});
        for(unsigned i=0;i<Names.size();++i){
            const auto& row=files.at(std::string(Names[i]));Keys(row,{"sha256","size_bytes"});
            out->files_[i]={std::string(Names[i]),Digest(row.at("sha256")),Positive(row.at("size_bytes"),Limits[i])};
        }
        out->roles_=RoleRows(d.at("roles"));
        const auto& f=d.at("frame");Keys(f,{"pivot","radius","front"});
        const auto& pivot=f.at("pivot");Need(pivot.is_array()&&pivot.size()==3,"Exact metric pivot required.");
        for(unsigned i=0;i<3;++i)out->pivot_[i]=Metric(pivot[i],-8,8);
        out->radius_=Metric(f.at("radius"),.15,2);
        out->front_=Text(f.at("front"),2);Need(out->front_=="+z"||out->front_=="-z","Unsupported metric front direction.");
        const auto& p=d.at("provenance");Keys(p,{"kind","source_selection","geometry"});
        Need(p.at("kind")=="local-blender-static-review"&&p.at("source_selection")=="explicit-raw-skin-faces-complete-eyes"&&
             p.at("geometry")=="measured-l2-static","Unsupported artist revision provenance profile.");
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}

NativeVerifiedStaticCharacterRevision::Ptr VerifyNativeStaticCharacterRevision(const M::Ptr& selected,std::string& error)
{
    try{
        Need(bool(selected),"Select exact artist revision metadata before verifying external inputs.");
        auto m=ReadNativeStaticCharacterRevisionMetadata(selected->Marker(),selected->MarkerSha256(),error);
        if(!m)return {};
        const auto root=m->Marker().parent_path();Inventory(root);
        // Exact size preflight before any external/dependency payload read.
        const auto source_n=Size(m->Source().path,SourceLimit),request_n=Size(m->Request().path,RequestLimit);
        std::uintmax_t total=source_n+request_n;
        for(unsigned i=0;i<Names.size();++i){
            const auto& file=m->Files()[i];const auto n=Size(root/file.name,Limits[i]);
            Need(n==file.bytes&&n<=TotalLimit-total,"Declared dependency size/aggregate byte budget mismatch.");total+=n;
        }
        const auto source=Read(m->Source().path,source_n,SourceLimit,false);
        Need(source.sha==m->Source().sha256,"Stale saved Blender source digest.");
        const auto request=Read(m->Request().path,request_n,RequestLimit,true);
        Need(request.sha==m->Request().sha256,"Stale explicit source request digest.");
        const auto req=Strict(request.bytes);Keys(req,{"schema","source_sha256","roles","skin_raw_faces"});
        Need(req.at("schema")=="fate.static-inspection.local-request.v1"&&Digest(req.at("source_sha256"))==m->Source().sha256&&
             RoleRows(req.at("roles"))==m->Roles(),"Exact request source/role provenance mismatch.");
        (void)SortedIds(req.at("skin_raw_faces"),m->Roles()[0].raw_face_count);
        std::array<ReadResult,4> f;
        for(unsigned i=0;i<Names.size();++i){
            const auto& file=m->Files()[i];f[i]=Read(root/file.name,file.bytes,Limits[i],i!=1);
            Need(f[i].sha==file.sha256,"Artist revision output dependency digest mismatch: "+file.name);
        }
        const auto selection=Strict(f[0].bytes);
        Keys(selection,{"schema","source_sha256","evaluated_l2_sha256","skin_triangles"});
        Need(selection.at("schema")=="fate.static-inspection.explicit-l2-mask.v1"&&
             Digest(selection.at("source_sha256"))==m->Source().sha256&&
             Digest(selection.at("evaluated_l2_sha256"))==m->Roles()[0].evaluated_sha256,"Exact measured selection source/evaluation mismatch.");
        const auto skin_triangles=SortedIds(selection.at("skin_triangles"),500000);
        const auto receipt=Strict(f[3].bytes);
        Keys(receipt,{"kind","source_sha256","request_sha256","mask_sha256","witness_sha256","serializer","actual_raw_proof","native_verified","stageable","art_accepted"});
        Need(receipt.at("kind")=="local unsigned static inspection"&&Digest(receipt.at("source_sha256"))==m->Source().sha256&&
             Digest(receipt.at("request_sha256"))==m->Request().sha256&&Digest(receipt.at("mask_sha256"))==f[0].sha&&
             Digest(receipt.at("witness_sha256"))==f[1].sha,"Exact cold receipt source/request/selection/witness links mismatch.");
        LocalFlags(receipt);const auto& serializer=receipt.at("serializer");
        Keys(serializer,{"glb_sha256","role_counts","native_verified","stageable","art_accepted"});
        LocalFlags(serializer);Need(Digest(serializer.at("glb_sha256"))==f[2].sha,"Exact cold receipt GLB link mismatch.");
        const auto& counts=serializer.at("role_counts");Keys(counts,{"Skin","LeftEye","RightEye"});
        const auto& proof=receipt.at("actual_raw_proof");Keys(proof,{"Skin","LeftEye","RightEye"});
        const std::array<std::string,3> materials{m->Roles()[0].material,m->Roles()[1].material,m->Roles()[2].material};
        auto asset=DecodeNativeStaticCharacterInspection(f[2].bytes,f[2].sha,materials,error,
            NativeStaticCharacterInspectionAsset::FaceOwnershipMode::Forbidden);
        if(!asset)return {};
        Need(asset->Surfaces().size()==3&&!asset->AuthoredFaceOwnership(),"Expected actual base static three-role GLB only.");
        constexpr CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        for(unsigned i=0;i<3;++i){
            const auto& role=m->Roles()[i];const auto& s=asset->Surfaces()[i];
            const auto& q=counts.at(role.role);Keys(q,{"source_triangles","export_vertices","indices","mirrored_source","png_sha256"});
            const auto& r=proof.at(role.role);Keys(r,{"actual_oriented_corners","actual_unique_vertices","indices_exact","position_normal_uv_exact","packed_png_exact"});
            TrueFlag(r,"indices_exact");TrueFlag(r,"position_normal_uv_exact");TrueFlag(r,"packed_png_exact");
            // Source mirror is DCC provenance; the GLB writer already bakes
            // world positions and reverses orientation exactly once.
            Need(q.at("mirrored_source").is_boolean()&&s.source_world==identity&&!s.mirrored&&
                s.role==static_cast<NativeStaticCharacterInspectionAsset::Role>(i)&&s.node_name==role.object&&
                s.mesh_name==role.object+".mesh"&&s.material_name==role.material,"Actual decoded GLB role/node/mesh/material frame mismatch.");
            const auto n=Positive(q.at("source_triangles"),500000),v=Positive(q.at("export_vertices"),500000),indices=Positive(q.at("indices"),1500000);
            Need(indices==3*n&&indices==s.indices.size()&&v==s.vertices.size()&&
                 Positive(r.at("actual_oriented_corners"),1500000)==indices&&Positive(r.at("actual_unique_vertices"),500000)==v&&
                 (i!=0||n==skin_triangles),"Actual decoded GLB/selection/receipt vertex or index count mismatch.");
            const auto& mat=asset->Materials().at(s.material);
            Need(mat.base_texture.has_value(),"Expected actual embedded base pigment.");
            const auto& image=asset->Images().at(asset->Textures().at(*mat.base_texture).image);
            const auto pigment=picosha2::hash256_hex_string(image.encoded.begin(),image.encoded.end());
            Need(pigment==role.png_sha256&&Digest(q.at("png_sha256"))==pigment,"Actual decoded embedded role pigment digest mismatch.");
        }
        auto frame=fate::static_character_inspection::ValidateFrame(*asset,m->Pivot(),m->Radius(),m->Front());
        // The existing writer proves raw measured corners vs emitted GLB;
        // native verifies that witness/receipt byte closure and actual GLB
        // semantics, not Blender execution or a second measured JSON DOM.
        Inventory(root);
        Need(Read(m->Marker(),Size(m->Marker(),MarkerLimit),MarkerLimit,false).sha==m->MarkerSha256()&&
             Read(m->Source().path,source_n,SourceLimit,false).sha==source.sha&&
             Read(m->Request().path,request_n,RequestLimit,false).sha==request.sha,"Artist revision source/marker/request changed during verification.");
        for(unsigned i=0;i<Names.size();++i){
            const auto& member=m->Files()[i];
            Need(Read(root/member.name,member.bytes,Limits[i],false).sha==member.sha256,"Artist revision output changed during verification.");
        }
        Inventory(root);
        auto owner=std::unique_ptr<NativeVerifiedStaticCharacterRevision>(new NativeVerifiedStaticCharacterRevision);
        owner->metadata_=std::move(m);owner->asset_=std::move(asset);owner->frame_=frame;
        error.clear();return owner;
    }catch(const std::exception& e){error=e.what();return {};}
}
