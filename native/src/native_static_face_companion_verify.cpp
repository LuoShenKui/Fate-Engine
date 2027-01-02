#include "native_static_face_companion_verify.h"
#include "native_static_face_companion_graph.h"
#include "native_static_face_companion_raw_glb.h"
#include "native_static_face_light_profile.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#ifdef __linux__
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
using M=NativeStaticFaceCompanionMetadata;
using V=NativeVerifiedStaticFaceCompanion;
using Asset=NativeStaticCharacterInspectionAsset;
using namespace fate::static_character_inspection;
using namespace fate::static_character_inspection::companion_detail;
constexpr std::uintmax_t MiB=1024U*1024U,MarkerLimit=65536,TotalLimit=640*MiB;
constexpr std::array<std::uintmax_t,12> Caps{256*MiB,16*MiB,MiB,MiB,16*MiB,16*MiB,64*MiB,MarkerLimit,MarkerLimit,16*MiB,MarkerLimit,128*MiB};
constexpr std::array<std::string_view,12> Names{"authored_source","raw_inventory","raw_proposal","declaration","raw_point","evaluated_values","evaluated_parent_rows","author_receipt","cold_receipt","selected_table","derivative_receipt","marked_glb"};
constexpr std::array<std::string_view,4> BaseNames{"selection.json","measured.json","inspection.glb","receipt.json"};
constexpr std::array<std::uintmax_t,4> BaseCaps{8*MiB,256*MiB,128*MiB,MarkerLimit};
void Need(bool value,std::string_view why){if(!value)throw std::runtime_error(std::string(why));}
void Keys(const J& j,std::initializer_list<std::string_view> names){Need(j.is_object()&&j.size()==names.size(),"Unexpected/missing companion evidence fields.");for(auto k:names)Need(j.contains(std::string(k)),"Missing exact companion evidence field.");}
J Strict(std::string_view bytes){std::vector<std::set<std::string>> stack;return J::parse(bytes.begin(),bytes.end(),[&](int depth,J::parse_event_t e,J& v){Need(depth>=0&&depth<=32,"Companion evidence JSON nesting budget.");if(e==J::parse_event_t::object_start)stack.emplace_back();if(e==J::parse_event_t::key)Need(!stack.empty()&&stack.back().insert(v.get<std::string>()).second,"Duplicate companion evidence field.");if(e==J::parse_event_t::object_end)stack.pop_back();return true;});}
void Flag(const J& j,std::string_view name,bool expected){const auto& v=j.at(std::string(name));Need(v.is_boolean()&&v.get<bool>()==expected,"Unexpected companion evidence authority/measurement flag.");}
struct FileIdentity {std::uintmax_t size{},device{},inode{};bool operator==(const FileIdentity&)const=default;};
FileIdentity Preflight(const fs::path& path,std::uintmax_t cap){
    Need(path.is_absolute()&&path==path.lexically_normal()&&fs::canonical(path)==path&&fs::is_regular_file(fs::symlink_status(path))&&fs::hard_link_count(path)==1,"Companion dependency must be canonical regular single-link.");
#ifdef __linux__
    struct stat info{};Need(::lstat(path.c_str(),&info)==0&&S_ISREG(info.st_mode)&&info.st_nlink==1&&info.st_uid==::geteuid()&&(info.st_mode&(S_IWGRP|S_IWOTH))==0&&info.st_size>0,"Companion dependency must be owner-local and not group/other writable.");
    const FileIdentity id{static_cast<std::uintmax_t>(info.st_size),static_cast<std::uintmax_t>(info.st_dev),static_cast<std::uintmax_t>(info.st_ino)};
    Need(id.size<=cap&&fs::file_size(path)==id.size,"Companion dependency exceeds byte budget.");return id;
#else
    (void)cap;throw std::runtime_error("Owner-local companion byte verification unavailable on this platform.");
#endif
}
struct Ref {fs::path path;std::string sha;std::uintmax_t cap;FileIdentity identity;};
Ref File(const fs::path& p,std::string_view sha,std::uintmax_t cap,std::optional<std::uintmax_t> declared={}){Need(FaceLightPin(sha),"Exact companion dependency digest.");const auto id=Preflight(p,cap);Need(!declared||id.size==*declared,"Companion declared byte size changed.");return {p,std::string(sha),cap,id};}
std::string Read(const Ref& ref,bool retain){
    Need(Preflight(ref.path,ref.cap)==ref.identity,"Companion dependency inode/size changed.");std::ifstream in(ref.path,std::ios::binary);Need(bool(in),"Companion dependency unavailable.");std::string bytes;if(retain)bytes.reserve(static_cast<std::size_t>(ref.identity.size));std::array<char,8192> block{};picosha2::hash256_one_by_one hash;std::uintmax_t n=0;
    while(in){in.read(block.data(),static_cast<std::streamsize>(block.size()));const auto read=static_cast<std::uintmax_t>(in.gcount());Need(read<=ref.identity.size-n,"Companion dependency grew during read.");n+=read;hash.process(block.begin(),block.begin()+static_cast<std::ptrdiff_t>(read));if(retain)bytes.append(block.data(),static_cast<std::size_t>(read));}
    hash.finish();Need(in.eof()&&!in.bad()&&n==ref.identity.size&&picosha2::get_hash_hex_string(hash)==ref.sha&&Preflight(ref.path,ref.cap)==ref.identity,"Exact companion dependency SHA/size/inode changed.");return bytes;
}
void CheckDistinct(const std::vector<Ref>& refs){std::set<std::pair<std::uintmax_t,std::uintmax_t>> seen;for(const auto& r:refs)Need(seen.insert({r.identity.device,r.identity.inode}).second,"Companion dependency actual file identity alias.");}
std::vector<Ref> BaseRefs(const NativeStaticCharacterRevisionMetadata& base){
    std::vector<Ref> refs;refs.push_back(File(base.Marker(),base.MarkerSha256(),MarkerLimit));refs.push_back(File(base.Source().path,base.Source().sha256,256*MiB));refs.push_back(File(base.Request().path,base.Request().sha256,8*MiB));
    std::uintmax_t sum=refs[1].identity.size+refs[2].identity.size;for(unsigned i=0;i<BaseNames.size();++i){const auto& r=base.Files()[i];Need(r.name==BaseNames[i],"Exact base member name order.");refs.push_back(File(base.Marker().parent_path()/r.name,r.sha256,BaseCaps[i],r.bytes));Need(r.bytes<=TotalLimit-sum,"Base aggregate byte budget.");sum+=r.bytes;}return refs;
}
void Inventory(const NativeStaticCharacterRevisionMetadata& base){std::set<std::string> names{"artist-revision.json"};for(auto n:BaseNames)names.emplace(n);for(const auto& e:fs::directory_iterator(base.Marker().parent_path()))Need(names.erase(e.path().filename().string())==1,"Base inventory changed while verifying companion.");Need(names.empty(),"Base inventory incomplete.");}
void CheckDecoded(const Asset& a,const Asset& b,const RawAppendProof& raw){
    Need(!a.AuthoredFaceOwnership()&&b.AuthoredFaceOwnership()&&a.Surfaces().size()==3&&b.Surfaces().size()==3,"Independent decoded unmarked/marked source modes.");
    for(unsigned i=0;i<3;++i){const auto& x=a.Surfaces()[i];const auto& y=b.Surfaces()[i];Need(x.role==y.role&&x.node_name==y.node_name&&x.mesh_name==y.mesh_name&&x.material_name==y.material_name&&x.material==y.material&&x.source_world==y.source_world&&x.mirrored==y.mirrored&&x.indices==y.indices&&x.indices==raw.roles[i].indices&&x.vertices.size()==y.vertices.size()&&x.vertices.size()==raw.roles[i].positions.size(),"Decoded exact role/frame/index geometry differs.");
        for(std::size_t j=0;j<x.vertices.size();++j){const auto& u=x.vertices[j];const auto& v=y.vertices[j];Need(u.position==v.position&&u.normal==v.normal&&u.uv0==v.uv0&&u.face_ownership==0.F&&v.face_ownership==(i?0.F:raw.marked_scalars[j]),"Decoded actual sole Skin ownership delta mismatch.");}
        const auto& m=a.Materials()[x.material];const auto& n=b.Materials()[y.material];Need(m.name==n.name&&m.base_color==n.base_color&&m.base_texture==n.base_texture&&m.base_texcoord==n.base_texcoord&&m.alpha==n.alpha&&m.base_texture.has_value(),"Decoded pigment material differs.");
        const auto& im=a.Images()[a.Textures()[*m.base_texture].image];const auto& in=b.Images()[b.Textures()[*n.base_texture].image];Need(im.encoded==in.encoded&&picosha2::hash256_hex_string(im.encoded.begin(),im.encoded.end())==raw.roles[i].pigment_sha256,"Decoded exact original embedded pigment differs.");
    }
}
void AuthorReceipts(const J& author,const J& cold,const std::vector<Ref>& deps,const NativeStaticCharacterRevisionMetadata& base,const GraphEvidence& graph){
    const auto check=[&](const J& j,bool is_cold){Keys(j,{"kind","mode","original_source_sha256","authored_source_sha256","declaration_sha256","actual_raw_point_sha256","actual_l2_values_sha256","actual_l2_parent_rows_sha256","original_full_l2_sha256","raw","graph_policy","actual_same_source_capture_no_clipping","cold_verified","stageable","art_accepted"});Need(j.at("kind")=="actual guarded technical reference POINT field, no art"&&j.at("mode")== (is_cold?"cold":"author")&&j.at("original_source_sha256")==base.Source().sha256&&j.at("authored_source_sha256")==deps[0].sha&&j.at("declaration_sha256")==deps[3].sha&&j.at("actual_raw_point_sha256")==deps[4].sha&&j.at("actual_l2_values_sha256")==deps[5].sha&&j.at("actual_l2_parent_rows_sha256")==deps[6].sha&&j.at("original_full_l2_sha256")==base.Roles()[0].evaluated_sha256&&j.at("raw")==graph.raw&&j.at("graph_policy")==graph.graph,"Exact author/cold source and independently checked graph receipt mismatch.");Flag(j,"actual_same_source_capture_no_clipping",true);Flag(j,"cold_verified",is_cold);Flag(j,"stageable",false);Flag(j,"art_accepted",false);};check(author,false);check(cold,true);auto a=author,c=cold;for(auto k:{"mode","cold_verified"}){a.erase(k);c.erase(k);}Need(a==c,"Author and cold receipts differ outside mode and cold flag.");
}
void DerivativeReceipt(const J& dr,const std::vector<Ref>& deps,const NativeStaticCharacterRevisionMetadata& base,const GraphEvidence& graph,const FaceWitnessProof& witness){
    Keys(dr,{"kind","author_receipt_sha256","cold_receipt_sha256","actual_full_field_sha256","actual_full_parent_sha256","independent_selected_counts","actual_skin_split_vertices","derivative","source_unchanged","native_verified","stageable","art_accepted"});Need(dr.at("kind")=="actual private technical reference scalar derivative, not artist model"&&dr.at("author_receipt_sha256")==deps[7].sha&&dr.at("cold_receipt_sha256")==deps[8].sha&&dr.at("actual_full_field_sha256")==deps[5].sha&&dr.at("actual_full_parent_sha256")==deps[6].sha,"Exact derivative independent actual field receipt links.");Flag(dr,"source_unchanged",true);for(auto k:{"native_verified","stageable","art_accepted"})Flag(dr,k,false);
    J counts=J::object();for(auto k:{"selected_vertices","zero_vertices","core_vertices","transition_vertices","excluded_zero_corners"})counts[k]=graph.graph.at(k);Need(dr.at("independent_selected_counts")==counts&&dr.at("actual_skin_split_vertices")==witness.same_source_split_vertices,"Derivative selected and split actual counts mismatch.");
    const auto& d=dr.at("derivative");Keys(d,{"schema","original_glb_sha256","measured_witness_sha256","mask_sha256","authored_table_sha256","authored_source_sha256","derived_glb_sha256","original_bin_exact","actual_raw_proof","native_verified","stageable","art_accepted"});Need(d.at("schema")=="fate.static-inspection.skin-ownership-derivative.v1"&&d.at("original_glb_sha256")==base.Files()[2].sha256&&d.at("measured_witness_sha256")==base.Files()[1].sha256&&d.at("mask_sha256")==base.Files()[0].sha256&&d.at("authored_table_sha256")==deps[9].sha&&d.at("authored_source_sha256")==deps[0].sha&&d.at("derived_glb_sha256")==deps[11].sha,"Exact marked derivative original/source/selected table pins mismatch.");Flag(d,"original_bin_exact",true);for(auto k:{"native_verified","stageable","art_accepted"})Flag(d,k,false);
    J expected=J::object();for(unsigned i=0;i<3;++i){J r={{"actual_oriented_corners",witness.oriented_corners[i]},{"actual_unique_vertices",witness.unique_indexed_vertices[i]},{"indices_exact",true},{"position_normal_uv_exact",true},{"packed_png_exact",true}};if(!i){r["ownership_scalar_exact"]=true;r["ownership_source_vertices"]=witness.selected_source_vertices;}expected[base.Roles()[i].role]=r;}Need(d.at("actual_raw_proof")==expected,"Actual derivative raw receipt differs from independently streamed witness proof.");
}
}

V::Ptr VerifyNativeStaticFaceCompanion(const M::Ptr& selected,std::string_view approved,std::string& error){
    try{
        Need(selected&&FaceLightPin(approved)&&approved==selected->MarkerSha256(),"Explicit exact companion dependency consent required before any verification read.");
        auto base_meta=ReadNativeStaticCharacterRevisionMetadata(selected->Base().Marker(),selected->Base().MarkerSha256(),error);if(!base_meta)return {};
        auto meta=ReadNativeStaticFaceCompanionMetadata(base_meta,selected->Marker(),approved,error);if(!meta)return {};
        // Complete declared size/inode/canonical owner-local preflight before
        // dependency payloads, not before the explicitly approved two markers.
        auto base_refs=BaseRefs(*base_meta);auto marker=File(meta->Marker(),meta->MarkerSha256(),MarkerLimit);
        std::vector<Ref> deps;std::uintmax_t total=0;const auto& rows=meta->ScalarDependencies();Need(rows.size()==Names.size(),"Exact companion scalar roles.");for(unsigned i=0;i<Names.size();++i){const auto& row=rows[i];Need(row.role==Names[i]&&row.bytes<=TotalLimit-total,"Exact companion declared scalar role and aggregate budget.");total+=row.bytes;deps.push_back(File(row.path,row.sha256,Caps[i],row.bytes));}
        std::optional<Ref> light;if(meta->FaceLightProfile()){const auto& r=*meta->FaceLightProfile();Need(r.bytes<=TotalLimit-total,"Companion light aggregate budget.");light=File(r.path,r.sha256,16384,r.bytes);}
        {auto all=base_refs;all.push_back(marker);all.insert(all.end(),deps.begin(),deps.end());if(light)all.push_back(*light);CheckDistinct(all);}
        auto base=VerifyNativeStaticCharacterRevision(base_meta,error);if(!base)return {};
        for(const auto& ref:base_refs)(void)Read(ref,false);
        (void)Read(deps[0],false); // saved derivative bytes, never Blender execution
        const auto req=Strict(Read(base_refs[2],true)),selection=Strict(Read(base_refs[3],true)),base_receipt=Strict(Read(base_refs[6],true));
        const GraphPins pins{base_meta->Source().sha256,deps[0].sha,deps[1].sha,deps[2].sha,deps[3].sha,deps[4].sha,deps[5].sha,deps[6].sha,base_meta->Roles()[0].evaluated_sha256,base_refs[3].sha,base_refs[4].sha,deps[9].sha,base_meta->Roles()[0].raw_face_count};
        auto graph=ValidateGraphEvidence(pins,Strict(Read(deps[1],true)),Strict(Read(deps[2],true)),Strict(Read(deps[3],true)),Strict(Read(deps[4],true)),Read(deps[5],true),Read(deps[6],true),selection,req,Strict(Read(deps[9],true)));
        AuthorReceipts(Strict(Read(deps[7],true)),Strict(Read(deps[8],true)),deps,*base_meta,graph);
        const auto original=Read(base_refs[5],true),marked_bytes=Read(deps[11],true);auto raw=VerifyRawAppendOnly(original,marked_bytes);
        const std::array<std::string,3> materials{base_meta->Roles()[0].material,base_meta->Roles()[1].material,base_meta->Roles()[2].material};auto marked=DecodeNativeStaticCharacterInspection(marked_bytes,deps[11].sha,materials,error,Asset::FaceOwnershipMode::Required);if(!marked)return {};
        CheckDecoded(base->Asset(),*marked,raw);Need(GeometryMaskSha256(*marked)==meta->GeometryMaskSha256(),"Actual marked geometry-mask digest mismatch.");
        std::array<FaceWitnessRawRole,3> role_views;const auto& counts=base_receipt.at("serializer").at("role_counts");
        for(unsigned i=0;i<3;++i){const auto& r=raw.roles[i];const auto& declared=base_meta->Roles()[i];Need(r.node==declared.object&&r.material==declared.material&&r.pigment_sha256==declared.png_sha256,"Actual independent raw role/node/pigment mismatch.");role_views[i]={declared.role,r.node,r.material,r.pigment_sha256,counts.at(declared.role).at("mirrored_source").get<bool>(),i?r.indices.size()/3:graph.full_triangle_count,r.positions,r.normals,r.uv,r.indices,i?std::span<const float>{}:std::span<const float>{raw.marked_scalars}};}
        const FaceWitnessBinding binding{base_refs[4].sha,base_meta->Source().sha256,base_meta->Roles()[0].evaluated_sha256,base_refs[3].sha,graph.selected_triangles,graph.selected_corners,role_views,graph.selected_table};
        FaceWitnessProof witness;Need(Preflight(base_refs[4].path,base_refs[4].cap)==base_refs[4].identity,"Measured witness inode changed before streaming.");std::ifstream stream(base_refs[4].path,std::ios::binary);Need(bool(stream),"Measured witness open failure.");if(!VerifyFaceWitnessBinding(stream,base_refs[4].identity.size,binding,witness,error))return {};
        DerivativeReceipt(Strict(Read(deps[10],true)),deps,*base_meta,graph,witness);
        std::optional<NativeFaceKey> key;std::string light_sha;if(light){auto profile=ParseFaceLightProfile(Read(*light,true),light->sha,*marked);key=profile.key;light_sha=profile.profile_sha256;}
        // Final exact source closure rehash, not a second arbitrary external
        // approval. This is a trusted-quiescent owner-local contract, not a
        // transaction against concurrent/adversarial filesystem mutation.
        // Native still does not recompute DCC interpolation.
        Inventory(*base_meta);for(const auto& r:base_refs)(void)Read(r,false);for(const auto& r:deps)(void)Read(r,false);if(light)(void)Read(*light,false);(void)Read(marker,false);Inventory(*base_meta);
        auto out=std::unique_ptr<V>(new V);out->metadata_=std::move(meta);out->base_=std::move(base);out->marked_=std::move(marked);out->key_=key;out->light_sha_=std::move(light_sha);out->witness_=witness;
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
