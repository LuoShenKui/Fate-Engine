#include "native_static_sculpt_comparison.h"
#include "native_static_face_companion_raw_glb.h"

#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>
#ifdef __linux__
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
using M=NativeStaticSculptComparisonMetadata;
using namespace fate::static_character_inspection;
constexpr std::uintmax_t MiB=1024U*1024U;
constexpr std::uintmax_t MarkerLimit=65536,SourceLimit=256*MiB,RequestLimit=8*MiB,TotalLimit=640*MiB;
constexpr std::array<std::string_view,7> Names{"neutral/selection.json","neutral/measured.json","neutral/inspection.glb","posed/selection.json","posed/measured.json","posed/inspection.glb","sculpt-comparison-receipt.json"};
constexpr std::array<std::uintmax_t,7> Limits{8*MiB,256*MiB,128*MiB,8*MiB,256*MiB,128*MiB,65536};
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
struct Identity {std::uintmax_t size,device,inode;bool operator==(const Identity&)const=default;};
Identity FileIdentity(const fs::path& p,std::uintmax_t cap)
{
    const auto diagnostic="Expected canonical regular single-link local file: "+p.generic_string();
    std::error_code ec;
    Need(p.is_absolute()&&p==p.lexically_normal(),diagnostic);
    const auto status=fs::symlink_status(p,ec);Need(!ec&&fs::is_regular_file(status),diagnostic);
    const auto canonical=fs::canonical(p,ec);Need(!ec&&canonical==p,diagnostic);
    const auto links=fs::hard_link_count(p,ec);Need(!ec&&links==1,diagnostic);
    const auto n=fs::file_size(p,ec);
    Need(!ec&&n>0&&n<=cap,"Local dependency exceeds bounded byte budget: "+p.generic_string());
#ifdef __linux__
    struct stat st{};Need(::lstat(p.c_str(),&st)==0&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_uid==::geteuid()&&(st.st_mode&(S_IWGRP|S_IWOTH))==0&&st.st_size>0&&static_cast<std::uintmax_t>(st.st_size)==n,"Comparison requires owner-local file with no group/other writable mode.");
    return {n,static_cast<std::uintmax_t>(st.st_dev),static_cast<std::uintmax_t>(st.st_ino)};
#else
    throw std::runtime_error("Owner-local sculpt comparison unavailable on this platform.");
#endif
}
std::uintmax_t Size(const fs::path& p,std::uintmax_t cap){return FileIdentity(p,cap).size;}
struct ReadResult{std::string sha,bytes;};
ReadResult Read(const fs::path& p,std::uintmax_t expected,std::uintmax_t cap,bool retain)
{
    const auto identity=FileIdentity(p,cap);Need(identity.size==expected,"Local dependency size changed.");
    std::ifstream in(p,std::ios::binary);Need(bool(in),"Cannot read local dependency.");
    ReadResult result;if(retain)result.bytes.reserve(static_cast<std::size_t>(expected));
    picosha2::hash256_one_by_one hash;std::array<char,8192> block{};std::uintmax_t total=0;
    while(in){
        in.read(block.data(),static_cast<std::streamsize>(block.size()));const auto n=static_cast<std::uintmax_t>(in.gcount());
        Need(n<=expected-total,"Dependency exceeded exact measured size while reading.");
        total+=n;hash.process(block.begin(),block.begin()+static_cast<std::ptrdiff_t>(n));
        if(retain)result.bytes.append(block.data(),static_cast<std::size_t>(n));
    }
    Need(in.eof()&&!in.bad()&&total==expected&&FileIdentity(p,cap)==identity,"Local dependency changed while reading.");
    hash.finish();result.sha=picosha2::get_hash_hex_string(hash);return result;
}
M::External External(const J& j,std::string_view ext,std::uintmax_t cap)
{
    Keys(j,{"path","sha256","size_bytes"});return {LiteralPath(j.at("path"),ext),Digest(j.at("sha256")),Positive(j.at("size_bytes"),cap)};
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
M::RelativeKey Key(const J& j){
    Keys(j,{"name","coordinates_sha256","weight"});M::RelativeKey out{Label(j.at("name")),Digest(j.at("coordinates_sha256")),Metric(j.at("weight"),0,1)};
    Need(out.name!="Basis"&&out.weight>0.F&&double(out.weight)==j.at("weight").get<double>(),"Exact positive saved float32 sculpt weight.");return out;
}
struct Frame {std::array<float,3> pivot;float radius;std::string front;bool operator==(const Frame&)const=default;};
Frame FrameValue(const J& j){
    Keys(j,{"pivot","radius","front"});const auto& p=j.at("pivot");Need(p.is_array()&&p.size()==3,"Exact comparison pivot.");
    Frame f{{Metric(p[0],-8,8),Metric(p[1],-8,8),Metric(p[2],-8,8)},Metric(j.at("radius"),.15,2),Text(j.at("front"),2)};
    Need(f.front=="+z"||f.front=="-z","Exact comparison front.");return f;
}
void Flags(const J& j){TrueFlag(j,"unsigned");LocalFlags(j);}
void CheckPairRoles(const std::array<std::array<M::Role,3>,2>& r){
    for(unsigned i=0;i<3;++i){auto copy=r[0][i];copy.evaluated_sha256=r[1][i].evaluated_sha256;
        Need(copy==r[1][i]&&(i?r[0][i]==r[1][i]:r[0][i].evaluated_sha256!=r[1][i].evaluated_sha256),"Exact common raw/role/pigment and eye identity and positive Skin evaluation.");}
}
void Inventory(const fs::path& root){
    std::set<std::string> expected{"artist-sculpt-comparison.json","neutral","posed","sculpt-comparison-receipt.json"};
    for(const auto& entry:fs::directory_iterator(root))Need(expected.erase(entry.path().filename().string())==1,"Unexpected comparison output member.");
    Need(expected.empty(),"Missing exact comparison output member.");
    for(auto name:{"neutral","posed"}){const auto dir=root/name;Need(fs::is_directory(fs::symlink_status(dir))&&fs::canonical(dir)==dir,"Exact local comparison member directory.");
        std::set<std::string> sub{"selection.json","measured.json","inspection.glb"};
        for(const auto& entry:fs::directory_iterator(dir))Need(sub.erase(entry.path().filename().string())==1,"Unexpected comparison state member.");
        Need(sub.empty(),"Missing comparison state member.");}
}
std::vector<std::uint32_t> Ids(const J& j,std::uintmax_t limit){(void)SortedIds(j,limit);return j.get<std::vector<std::uint32_t>>();}
std::uintmax_t Nonnegative(const J& j,std::uintmax_t max){Need(j.is_number_unsigned()||(j.is_number_integer()&&j.get<std::int64_t>()>=0),"Expected unsigned count.");const auto n=j.get<std::uint64_t>();Need(n<=max,"Count budget.");return n;}
std::array<double,3> Normal(const std::array<float,3>& a,const std::array<float,3>& b,const std::array<float,3>& c){
    const std::array<double,3> u{double(b[0])-a[0],double(b[1])-a[1],double(b[2])-a[2]},v{double(c[0])-a[0],double(c[1])-a[1],double(c[2])-a[2]};return {u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};
}
double Dot(const std::array<double,3>& a,const std::array<double,3>& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
}
M::Ptr ReadNativeStaticSculptComparisonMetadata(const fs::path& marker,std::string_view expected,std::string& error){
    try{
        Need(marker.filename()=="artist-sculpt-comparison.json"&&Pin(expected),"Exact separate sculpt comparison marker and SHA required.");
        const auto bytes=Read(marker,Size(marker,MarkerLimit),MarkerLimit,true);Need(bytes.sha==expected,"Sculpt comparison marker digest mismatch.");
        const auto d=Strict(bytes.bytes);Keys(d,{"schema","source","request","frame_input","relative_key","frame","roles","files","unsigned","native_verified","stageable","art_accepted"});
        Need(d.at("schema")=="fate.static-inspection.artist-sculpt-comparison.v1","Unsupported separate sculpt comparison schema.");Flags(d);
        auto out=std::shared_ptr<M>(new M);out->marker_=marker;out->marker_sha_=expected;
        out->externals_={External(d.at("source"),".blend",SourceLimit),External(d.at("request"),".json",RequestLimit),External(d.at("frame_input"),".json",65536)};
        std::set<fs::path> paths;
        for(const auto& ext:out->externals_)Need(paths.insert(ext.path).second&&!Within(ext.path,marker.parent_path())&&!Within(marker.parent_path(),ext.path.parent_path()),"Separate explicit input trees outside comparison output.");
        auto& files=d.at("files");Need(files.is_object()&&files.size()==Names.size(),"Exact comparison file list.");
        for(unsigned i=0;i<Names.size();++i){const auto& row=files.at(std::string(Names[i]));Keys(row,{"sha256","size_bytes"});out->files_[i]={std::string(Names[i]),Digest(row.at("sha256")),Positive(row.at("size_bytes"),Limits[i])};}
        const auto& roles=d.at("roles");Keys(roles,{"neutral","posed"});out->roles_={RoleRows(roles.at("neutral")),RoleRows(roles.at("posed"))};CheckPairRoles(out->roles_);
        out->key_=Key(d.at("relative_key"));const auto f=FrameValue(d.at("frame"));out->pivot_=f.pivot;out->radius_=f.radius;out->front_=f.front;
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
NativeVerifiedStaticSculptComparison::Ptr VerifyNativeStaticSculptComparison(const M::Ptr& selected,std::string_view approved,std::string& error){
    try{
        Need(bool(selected)&&approved==selected->MarkerSha256(),"Explicit consent to this exact sculpt comparison marker required.");
        auto m=ReadNativeStaticSculptComparisonMetadata(selected->Marker(),approved,error);if(!m)return {};
        const auto root=m->Marker().parent_path();Inventory(root);
        const auto exts=std::array{m->Source(),m->Request(),m->FrameInput()};constexpr std::array caps{SourceLimit,RequestLimit,MarkerLimit};
        std::uintmax_t total=0;const auto marker_id=FileIdentity(m->Marker(),MarkerLimit);
        std::array<Identity,3> ext_ids{};std::array<Identity,7> file_ids{};
        std::set<std::pair<std::uintmax_t,std::uintmax_t>> identities{{marker_id.device,marker_id.inode}};
        for(unsigned i=0;i<3;++i){ext_ids[i]=FileIdentity(exts[i].path,caps[i]);Need(identities.insert({ext_ids[i].device,ext_ids[i].inode}).second&&ext_ids[i].size==exts[i].bytes&&exts[i].bytes<=TotalLimit-total,"Comparison exact external size/aggregate budget.");total+=exts[i].bytes;}
        for(unsigned i=0;i<Names.size();++i){const auto& f=m->Files()[i];file_ids[i]=FileIdentity(root/f.name,Limits[i]);Need(identities.insert({file_ids[i].device,file_ids[i].inode}).second&&file_ids[i].size==f.bytes&&f.bytes<=TotalLimit-total,"Comparison exact member size/aggregate budget.");total+=f.bytes;}
        const auto ext_read=[&](unsigned i,bool retain){Need(FileIdentity(exts[i].path,caps[i])==ext_ids[i],"Comparison external identity changed.");const auto result=Read(exts[i].path,exts[i].bytes,caps[i],retain);Need(result.sha==exts[i].sha256&&FileIdentity(exts[i].path,caps[i])==ext_ids[i],"Comparison external digest changed.");return result.bytes;};
        const auto file_read=[&](unsigned i,bool retain){const auto& f=m->Files()[i];Need(FileIdentity(root/f.name,Limits[i])==file_ids[i],"Comparison member identity changed.");const auto result=Read(root/f.name,f.bytes,Limits[i],retain);Need(result.sha==f.sha256&&FileIdentity(root/f.name,Limits[i])==file_ids[i],"Comparison member digest changed.");return result.bytes;};
        (void)ext_read(0,false);
        const auto request=Strict(ext_read(1,true));Keys(request,{"schema","source_sha256","neutral_roles","posed_roles","skin_raw_faces","editable_raw_faces","relative_key"});
        Need(request.at("schema")=="fate.static-inspection.local-relative-key-request.v1"&&Digest(request.at("source_sha256"))==m->Source().sha256&&RoleRows(request.at("neutral_roles"))==m->Roles()[0]&&RoleRows(request.at("posed_roles"))==m->Roles()[1]&&Key(request.at("relative_key"))==m->Key(),"Exact comparison measured request source/roles/key.");
        const auto raw=Ids(request.at("skin_raw_faces"),m->Roles()[0][0].raw_face_count),editable=Ids(request.at("editable_raw_faces"),m->Roles()[0][0].raw_face_count);
        Need(editable.size()<m->Roles()[0][0].raw_face_count&&std::ranges::includes(raw,editable),"Explicit editable subset and protected complement.");
        const Frame frame{m->Pivot(),m->Radius(),m->Front()};Need(FrameValue(Strict(ext_read(2,true)))==frame,"Exact explicit comparison frame.");
        const auto receipt=Strict(file_read(6,true));Keys(receipt,{"schema","source_sha256","request_sha256","frame_input_sha256","relative_key","neutral_roles","posed_roles","frame","neutral","posed","actual_geometry_protection","actual_pair_proof","source_unchanged","unsigned","native_verified","stageable","art_accepted"});
        Need(receipt.at("schema")=="fate.static-inspection.evaluated-relative-key-comparison.v1"&&Digest(receipt.at("source_sha256"))==m->Source().sha256&&Digest(receipt.at("request_sha256"))==m->Request().sha256&&Digest(receipt.at("frame_input_sha256"))==m->FrameInput().sha256&&Key(receipt.at("relative_key"))==m->Key()&&RoleRows(receipt.at("neutral_roles"))==m->Roles()[0]&&RoleRows(receipt.at("posed_roles"))==m->Roles()[1]&&FrameValue(receipt.at("frame"))==frame,"Exact cold comparison receipt bindings.");Flags(receipt);TrueFlag(receipt,"source_unchanged");
        const auto& dcc=receipt.at("actual_geometry_protection");Keys(dcc,{"changed_skin_vertices","protected_skin_vertices","protected_skin_corners","actual_eye_geometry_exact","neutral_bvh_candidate_counts","posed_bvh_candidate_counts","new_bvh_candidate_identities"});
        const auto full_changed=Positive(dcc.at("changed_skin_vertices"),500000);(void)Positive(dcc.at("protected_skin_vertices"),500000);(void)Positive(dcc.at("protected_skin_corners"),1500000);TrueFlag(dcc,"actual_eye_geometry_exact");Need(Nonnegative(dcc.at("new_bvh_candidate_identities"),0)==0,"Pinned DCC no new overlap candidate assertion.");
        const auto& nc=dcc.at("neutral_bvh_candidate_counts");const auto& pc=dcc.at("posed_bvh_candidate_counts");Need(nc.is_array()&&pc.is_array()&&nc.size()==pc.size()&&nc.size()==6,"Pinned DCC complete comparison candidate counts.");std::uintmax_t sum=0;for(unsigned i=0;i<nc.size();++i){const auto n=Nonnegative(nc[i],5000000);Need(Nonnegative(pc[i],5000000)<=n&&n<=5000000-sum,"Pinned DCC candidate count assertion.");sum+=n;}
        auto out=std::unique_ptr<NativeVerifiedStaticSculptComparison>(new NativeVerifiedStaticSculptComparison);
        std::array<std::array<companion_detail::RawRoleStreams,3>,2> streams;
        std::array<StaticWitnessSourceRows,2> source_rows;
        std::array<std::array<bool,3>,2> mirror{};
        std::array<std::vector<std::uint32_t>,2> selections;
        for(unsigned state=0;state<2;++state){
            const auto offset=3*state;const auto sel=Strict(file_read(offset,true));Keys(sel,{"schema","source_sha256","evaluated_l2_sha256","skin_triangles"});
            const auto& roles=m->Roles()[state];Need(sel.at("schema")=="fate.static-inspection.explicit-l2-mask.v1"&&Digest(sel.at("source_sha256"))==m->Source().sha256&&Digest(sel.at("evaluated_l2_sha256"))==roles[0].evaluated_sha256,"Exact comparison selection binding.");
            selections[state]=Ids(sel.at("skin_triangles"),500000);
            const auto& r=receipt.at(state?"posed":"neutral");Keys(r,{"mask_sha256","witness_sha256","serializer","actual_raw_proof"});
            Need(Digest(r.at("mask_sha256"))==m->Files()[offset].sha256&&Digest(r.at("witness_sha256"))==m->Files()[offset+1].sha256,"Exact comparison receipt selection/witness binding.");
            const auto& ser=r.at("serializer");Keys(ser,{"glb_sha256","role_counts","native_verified","stageable","art_accepted"});LocalFlags(ser);
            Need(Digest(ser.at("glb_sha256"))==m->Files()[offset+2].sha256,"Exact comparison serializer asset pin.");
            const auto bytes=file_read(offset+2,true);streams[state]=companion_detail::ReadRawStaticWriter(bytes);
            const std::array<std::string,3> materials{roles[0].material,roles[1].material,roles[2].material};
            out->assets_[state]=DecodeNativeStaticCharacterInspection(bytes,m->Files()[offset+2].sha256,materials,error,NativeStaticCharacterInspectionAsset::FaceOwnershipMode::Forbidden);if(!out->assets_[state])return {};
            out->frames_[state]=ValidateFrame(*out->assets_[state],frame.pivot,frame.radius,frame.front);
            FaceWitnessBinding binding{};binding.witness_sha256=m->Files()[offset+1].sha256;binding.source_sha256=m->Source().sha256;binding.evaluated_l2_sha256=roles[0].evaluated_sha256;binding.selection_sha256=m->Files()[offset].sha256;binding.skin_triangles=selections[state];
            const auto& counts=ser.at("role_counts");const auto& proofs=r.at("actual_raw_proof");Keys(counts,{"Skin","LeftEye","RightEye"});Keys(proofs,{"Skin","LeftEye","RightEye"});
            for(unsigned i=0;i<3;++i){const auto& role=roles[i];const auto& s=streams[state][i];const auto& q=counts.at(role.role);Keys(q,{"source_triangles","export_vertices","indices","mirrored_source","png_sha256"});
                const auto& p=proofs.at(role.role);Keys(p,{"actual_oriented_corners","actual_unique_vertices","indices_exact","position_normal_uv_exact","packed_png_exact"});for(auto k:{"indices_exact","position_normal_uv_exact","packed_png_exact"})TrueFlag(p,k);
                Need(q.at("mirrored_source").is_boolean(),"Exact source mirror flag.");mirror[state][i]=q.at("mirrored_source").get<bool>();
                Need(s.node==role.object&&s.material==role.material&&s.pigment_sha256==role.png_sha256&&Digest(q.at("png_sha256"))==s.pigment_sha256,"Exact actual raw role/pigment.");
                const auto& decoded=out->assets_[state]->Surfaces().at(i);
                constexpr CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
                Need(decoded.role==static_cast<NativeStaticCharacterInspectionAsset::Role>(i)&&decoded.node_name==s.node&&decoded.mesh_name==s.node+".mesh"&&decoded.material_name==s.material&&decoded.source_world==identity&&!decoded.mirrored&&decoded.indices==s.indices&&decoded.vertices.size()==s.positions.size(),"Exact actual decoded static role/index geometry.");
                for(std::size_t j=0;j<decoded.vertices.size();++j){const auto& v=decoded.vertices[j];Need(v.position==s.positions[j]&&v.uv0==s.uv[j]&&v.face_ownership==0.F,"Exact actual decoded static position/UV.");}
                const auto& mat=out->assets_[state]->Materials().at(decoded.material);Need(mat.base_texture.has_value(),"Exact decoded embedded pigment material.");
                const auto& image=out->assets_[state]->Images().at(out->assets_[state]->Textures().at(*mat.base_texture).image);
                Need(picosha2::hash256_hex_string(image.encoded.begin(),image.encoded.end())==s.pigment_sha256,"Exact actual decoded pigment digest.");
                Need(Positive(q.at("source_triangles"),500000)==s.indices.size()/3&&Positive(q.at("export_vertices"),500000)==s.positions.size()&&Positive(q.at("indices"),1500000)==s.indices.size()&&Positive(p.at("actual_oriented_corners"),1500000)==s.indices.size()&&Positive(p.at("actual_unique_vertices"),500000)==s.positions.size(),"Exact actual raw role counts.");
                binding.roles[i]={role.role,s.node,s.material,s.pigment_sha256,mirror[state][i],i?s.indices.size()/3:500000,s.positions,s.normals,s.uv,s.indices,{}};
            }
            Need(FileIdentity(root/m->Files()[offset+1].name,Limits[offset+1])==file_ids[offset+1],"Comparison witness identity changed.");std::ifstream witness(root/m->Files()[offset+1].name,std::ios::binary);Need(bool(witness),"Exact measured witness input.");
            if(!VerifyStaticWitnessBinding(witness,m->Files()[offset+1].bytes,binding,source_rows[state],error))return {};
        }
        Need(selections[0]==selections[1]&&mirror[0]==mirror[1]&&source_rows[0].corners==source_rows[1].corners&&source_rows[0].source_triangle_counts==source_rows[1].source_triangle_counts,"Actual cross-state exact source IDs/selection/orientation.");
        std::set<std::uint32_t> changed;
        for(unsigned i=0;i<3;++i){const auto& a=streams[0][i];const auto& b=streams[1][i];Need(a.indices.size()==b.indices.size(),"Actual matched oriented counts.");
            if(i){Need(a.positions==b.positions&&a.normals==b.normals&&a.uv==b.uv&&a.indices==b.indices,"Actual separate eye geometry/UV/index exact.");continue;}
            for(std::size_t t=0;t<a.indices.size()/3;++t){
                std::array<std::array<float,3>,3> p{},q{};
                for(unsigned k=0;k<3;++k){const auto x=a.indices[3*t+k],y=b.indices[3*t+k];
                    Need(a.uv[x]==b.uv[y],"Actual exact matched Skin oriented corner UV.");p[k]=a.positions[x];q[k]=b.positions[y];
                    if(p[k]!=q[k])changed.insert(source_rows[0].corners[i][t][mirror[0][i]&&k?3-k:k]);}
                const auto n=Normal(p[0],p[1],p[2]),o=Normal(q[0],q[1],q[2]);
                Need(Dot(n,n)>1e-24&&Dot(o,o)>1e-24&&Dot(n,o)>0,"Actual nondegenerate oriented comparison Skin triangles.");
            }
        }
        const auto& pair=receipt.at("actual_pair_proof");Keys(pair,{"skin_source_triangles","skin_oriented_corners","changed_skin_source_vertices","exact_source_corner_ids_uv_order","exact_eye_rows","exact_pigment_bytes"});for(auto k:{"exact_source_corner_ids_uv_order","exact_eye_rows","exact_pigment_bytes"})TrueFlag(pair,k);
        Need(!changed.empty()&&changed.size()<=full_changed&&Positive(pair.at("changed_skin_source_vertices"),500000)==changed.size()&&Positive(pair.at("skin_source_triangles"),500000)==selections[0].size()&&Positive(pair.at("skin_oriented_corners"),1500000)==streams[0][0].indices.size(),"Exact independently measured positive Skin pair change.");
        // Final rehash of all explicitly approved bytes. This assumes trusted
        // quiescent owner-local files; not a hostile concurrent path sandbox.
        for(unsigned i=0;i<3;++i)(void)ext_read(i,false);for(unsigned i=0;i<Names.size();++i)(void)file_read(i,false);
        Inventory(root);Need(FileIdentity(m->Marker(),MarkerLimit)==marker_id&&Read(root/"artist-sculpt-comparison.json",marker_id.size,MarkerLimit,false).sha==approved&&FileIdentity(m->Marker(),MarkerLimit)==marker_id,"Comparison marker changed before admission.");
        out->metadata_=std::move(m);out->changed_=changed.size();error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
