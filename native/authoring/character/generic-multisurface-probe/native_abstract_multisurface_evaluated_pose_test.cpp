// Actual Blender-measured source -> native indexed CPU skin; no Ozz playback,
// renderer, human model or runtime admission. All ownership via named nodes.
#include "native_skinned_character.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>

namespace {
using json=nlohmann::json;
using V=std::array<float,3>;
using U=std::uint32_t;
namespace fs=std::filesystem;
constexpr std::string_view Source="d547a6fe0b04b68ac35d002756762eabc7f0a259f33ece684f037bb1b747d03b";
constexpr std::string_view Stock="536282955b5a158d09b3f31e0f4aa919667e507f3abb26cc0c4c663e678cab9f";
constexpr std::string_view Witness="1ea1ca6da9d2b1ebfed27dba62778d80c00ffc41e41a6abf2d6279237a40004c";
constexpr std::string_view Derived="0ac8a1d23a568a0c5ed00428971ba62d542b20051aa3891997677003d47a760b";
constexpr std::string_view Prior="884c4f514d5db872ad9fb1608dd551dc60897680d4260873b1e5ac255ccb929f";
constexpr float Eps=2e-6F;
void Need(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
std::string Text(const json& j){Need(j.is_string(),"Exact named string required");return j.get<std::string>();}
void True(const json& j){Need(j.is_boolean()&&j.get<bool>(),"Actual positive evidence flag required");}
void False(const json& j){Need(j.is_boolean()&&!j.get<bool>(),"Explicit false authority flag required");}
void Keys(const json& j,std::initializer_list<const char*> keys){
    Need(j.is_object()&&j.size()==keys.size(),"Exact evidence schema fields");
    for(auto k:keys)Need(j.contains(k),"Missing evidence schema field");
}
void Inventory(const fs::path& dir){
    std::set<std::string> seen;
    for(const auto& e:fs::directory_iterator(dir)){
        Need(e.is_regular_file()&&!e.is_symlink()&&fs::hard_link_count(e.path())==1,"Only independent ordinary actual evidence files");
        seen.insert(e.path().filename().string());
    }
    Need(seen==std::set<std::string>{"evaluated-pose-receipt.json","evaluated-pose.json","source-witness.json","abstract-normalized-derivative.glb"},"Exact four-file actual evidence inventory");
}
std::string Read(const fs::path& p,std::string_view pin,std::uintmax_t limit){
    Need(pin.size()==64&&std::ranges::all_of(pin,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}),"Exact lowercase SHA-256 pin required");
    Need(fs::is_regular_file(p)&&!fs::is_symlink(p)&&fs::hard_link_count(p)==1,"Exact ordinary input file required");
    const auto size=fs::file_size(p);Need(size>0&&size<=limit,"Bounded actual input size");
    std::ifstream f(p,std::ios::binary);Need(bool(f),"Open pinned actual file");
    std::string raw(static_cast<std::size_t>(size),'\0');
    f.read(raw.data(),static_cast<std::streamsize>(size));
    Need(f.gcount()==static_cast<std::streamsize>(size)&&f.peek()==std::char_traits<char>::eof()&&!f.bad(),"Actual bounded input read differs");
    Need(picosha2::hash256_hex_string(raw.begin(),raw.end())==pin,"Actual input SHA mismatch");return raw;
}
U Find(const SkinnedCharacter& a,std::string_view s){
    const auto it=std::ranges::find(a.node_names,s);Need(it!=a.node_names.end()&&std::ranges::count(a.node_names,s)==1,"Exact actual named node");
    return static_cast<U>(it-a.node_names.begin());
}
template<class T> bool Near(const T& a,const T& b,float eps){
    for(std::size_t i=0;i<a.size();++i)if(!std::isfinite(a[i])||!std::isfinite(b[i])||std::abs(a[i]-b[i])>eps)return false;
    return true;
}
float Distance(V a,V b){return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);}
bool Cyclic(const std::vector<U>& actual,const std::vector<U>& expected){
    if(actual.size()!=3||expected.size()!=3)return false;
    for(unsigned i=0;i<3;++i)if(actual[0]==expected[i]&&actual[1]==expected[(i+1)%3]&&actual[2]==expected[(i+2)%3])return true;
    return false;
}
std::vector<CharacterMatrix> Pose(const SkinnedCharacter& a,const json& obj){
    Need(obj.is_object()&&obj.size()==a.node_names.size(),"Exact measured named world matrices");
    std::vector<CharacterMatrix> out;
    for(const auto& n:a.node_names){
        const auto m=obj.at(n).get<CharacterMatrix>();Need(Near(m,m,0),"Finite measured world matrix");out.push_back(m);
    }
    return out;
}
}
int main(int argc,char** argv){
    try{
        Need(argc==3,"Actual evaluated pose directory and independently pinned receipt SHA required");
        const fs::path dir=argv[1];Need(dir.is_absolute()&&fs::canonical(dir)==dir&&fs::is_directory(dir),"Canonical actual evaluated evidence directory");
        Inventory(dir);
        const auto receipt_raw=Read(dir/"evaluated-pose-receipt.json",argv[2],1024*1024);
        const auto receipt=json::parse(receipt_raw);
        Keys(receipt,{"schema","source_sha256","stock_sha256","stock_original_strict_pass","source_witness_sha256","strict_derivative_receipt_sha256",
            "derivative_sha256","evaluated_pose_sha256","independent_cold_source_witness_exact","actual_blender_evaluated","source_restored",
            "restored_neutral_world_max","restored_neutral_position_max","native_verified","signed","production_admitted","art_accepted"});
        Need(Text(receipt.at("schema"))=="fate.abstract-multisurface-evaluated-pose-receipt.v1"&&Text(receipt.at("source_sha256"))==Source&&
             Text(receipt.at("stock_sha256"))==Stock&&Text(receipt.at("source_witness_sha256"))==Witness&&Text(receipt.at("derivative_sha256"))==Derived&&
             Text(receipt.at("strict_derivative_receipt_sha256"))==Prior,"Exact real abstract source/stock/derived lineage");
        True(receipt.at("independent_cold_source_witness_exact"));True(receipt.at("actual_blender_evaluated"));True(receipt.at("source_restored"));
        for(auto k:{"stock_original_strict_pass","native_verified","signed","production_admitted","art_accepted"})False(receipt.at(k));
        const auto wr=Read(dir/"source-witness.json",Witness,1024*1024);
        const auto glb=Read(dir/"abstract-normalized-derivative.glb",Derived,1024*1024);
        const auto pose_pin=Text(receipt.at("evaluated_pose_sha256"));
        const auto ev_raw=Read(dir/"evaluated-pose.json",pose_pin,1024*1024);
        const auto ev=json::parse(ev_raw);
        Keys(ev,{"schema","source_sha256","stock_sha256","source_witness_sha256","derivative_sha256","rotations","neutral","posed","restored_neutral",
            "restored_neutral_world_max","restored_neutral_position_max","source_restored","actual_blender_evaluated","native_verified","signed","production_admitted","art_accepted"});
        const auto w=json::parse(wr);
        Need(Text(w.at("source_sha256"))==Source&&Text(w.at("source_kind"))=="externally-measured"&&
             Text(ev.at("schema"))=="fate.abstract-multisurface-blender-evaluated-pose.v1"&&Text(ev.at("source_sha256"))==Source&&
             Text(ev.at("stock_sha256"))==Stock&&Text(ev.at("source_witness_sha256"))==Witness&&Text(ev.at("derivative_sha256"))==Derived,"Exact measured source and actual pose witness lineage");
        True(ev.at("actual_blender_evaluated"));True(ev.at("source_restored"));
        for(auto k:{"native_verified","signed","production_admitted","art_accepted"})False(ev.at(k));
        const auto& rotations=ev.at("rotations");
        Need(rotations.is_array()&&rotations.size()==2&&Text(rotations[0].at("node"))=="joint:branch"&&
             Text(rotations[1].at("node"))=="joint:left"&&rotations[0].at("degrees").get<float>()==30.F&&
             rotations[1].at("degrees").get<float>()==-45.F&&rotations[0].at("local_axis").get<V>()==V{0,0,1}&&rotations[1].at("local_axis").get<V>()==V{0,0,1},"Exact explicit abstract pose definition");
        std::string error;const auto got=LoadSkinnedCharacterBytes(glb,error);if(!got)throw std::runtime_error(error);
        const auto& a=*got;
        Need(a.node_names.size()==9&&a.bind_world.size()==9&&a.node_parents.size()==9&&a.primitives.size()==3&&a.vertex_streams.size()==3&&
             a.materials.size()==3&&a.skins.size()==1&&a.skins[0].size()==4&&a.images.empty()&&a.textures.empty()&&a.expressions.empty()&&a.garment_contacts.empty(),"Exact native abstract imported inventory");
        std::map<std::string,U> ids;std::map<U,std::string> node_ids;
        for(const auto& n:w.at("nodes")){
            const auto id=Text(n.at("id")),name=Text(n.at("node"));const auto j=Find(a,name);
            Need(ids.emplace(id,j).second&&node_ids.emplace(j,id).second,"Exact stable named node mapping");
            Need(Near(a.bind_world[j],n.at("world").get<CharacterMatrix>(),2e-5F),"Native actual rest vs independent source world");
        }
        Need(ids.size()==9&&node_ids.size()==9,"Complete stable named source graph");
        for(const auto& n:w.at("nodes")){
            const auto j=ids.at(Text(n.at("id")));const auto& parent=n.at("parent");
            Need(parent.is_null()?!a.node_parents[j]:a.node_parents[j]==ids.at(Text(parent)),"Exact native actual source hierarchy by name");
        }
        const auto& neutral=ev.at("neutral");const auto& posed=ev.at("posed");const auto& restored=ev.at("restored_neutral");
        for(const auto* x:{&neutral,&posed,&restored}){
            Keys(*x,{"world_by_node","positions_by_surface"});
            Keys(x->at("positions_by_surface"),{"surface:body","surface:left","surface:right"});
        }
        const auto nw=Pose(a,neutral.at("world_by_node")),pw=Pose(a,posed.at("world_by_node")),rw=Pose(a,restored.at("world_by_node"));
        float restored_world_max=0,restored_position_max=0;
        for(U j=0;j<9;++j){
            Need(Near(nw[j],rw[j],Eps),"Actual restored neutral named world differs");
            for(unsigned k=0;k<16;++k)restored_world_max=std::max(restored_world_max,std::abs(nw[j][k]-rw[j][k]));
        }
        for(const auto& name:{"surface:body","surface:left","surface:right"}){
            const auto& before=neutral.at("positions_by_surface").at(name);
            const auto& after=restored.at("positions_by_surface").at(name);
            Need(before.is_array()&&after.is_array()&&before.size()==3&&after.size()==3,"Actual restored neutral surface coverage");
            for(unsigned j=0;j<3;++j){
                const auto err=Distance(before[j].get<V>(),after[j].get<V>());
                Need(std::isfinite(err)&&err<=Eps,"Actual restored evaluated neutral vertex differs");
                restored_position_max=std::max(restored_position_max,err);
            }
        }
        for(const auto& [key,actual]:std::array<std::pair<const char*,float>,2>{{{"restored_neutral_world_max",restored_world_max},{"restored_neutral_position_max",restored_position_max}}}){
            Need(receipt.at(key).is_number()&&ev.at(key).is_number(),"Actual neutral restore metric required");
            const auto measured=ev.at(key).get<double>();
            Need(std::isfinite(measured)&&measured>=0&&measured<=Eps&&measured==receipt.at(key).get<double>()&&
                 std::abs(measured-actual)<=1e-9,"Independent actual restored neutral metric mismatch");
        }
        const auto branch=Find(a,"joint:branch"),left=Find(a,"joint:left"),root=Find(a,"structural:root");
        for(U j=0;j<9;++j){
            Need(Near(a.bind_world[j],nw[j],2e-5F),"Native actual neutral world vs Blender evaluated neutral");
            if(j!=branch&&j!=left)Need(Near(nw[j],pw[j],Eps),"Protected actual named Blender node changed");
            else Need(!Near(nw[j],pw[j],.05F),"Authored actual abstract joint pose not changed");
        }
        std::set<U> owner_nodes,streams,meshes,materials;
        float neutral_max=0,posed_max=0;unsigned corners=0;std::map<std::string,std::array<float,3>> delta;
        for(const auto& s:w.at("surfaces")){
            const auto owner=ids.at(Text(s.at("node")));const auto& name=a.node_names[owner];
            const auto it=std::ranges::find(a.primitives,owner,&SkinnedPrimitive::node);
            Need(it!=a.primitives.end()&&std::ranges::count(a.primitives,owner,&SkinnedPrimitive::node)==1&&owner_nodes.insert(owner).second,"Exact actual one primitive per source owner");
            const auto& p=*it;
            Need(p.skin==0&&p.vertex_stream<a.vertex_streams.size()&&streams.insert(p.vertex_stream).second&&meshes.insert(p.mesh).second&&
                 p.material&&*p.material<a.materials.size()&&materials.insert(*p.material).second&&a.materials[*p.material].name==Text(s.at("material").at("name"))&&
                 p.indices.size()==3&&p.morph_targets.empty()&&p.camera_morphs.empty(),"Exact owned native stream/skin/material/indices");
            const auto& palette=a.skins[p.skin];std::set<std::string> actual_palette,expected_palette;
            for(const auto& joint:palette)Need(joint.node!=root&&actual_palette.insert(node_ids.at(joint.node)).second,"Actual distinct deform palette excludes structural root");
            for(const auto& id:s.at("palette"))expected_palette.insert(Text(id));
            Need(actual_palette==expected_palette,"Actual palette matches source by stable names");
            const auto& v=a.vertex_streams[p.vertex_stream];const auto& sv=s.at("vertices");
            Need(v.size()==3&&sv.is_array()&&sv.size()==3,"Actual complete source/indexed stream");
            const auto& neutral_rows=neutral.at("positions_by_surface").at(name);const auto& posed_rows=posed.at("positions_by_surface").at(name);
            Need(neutral_rows.size()==3&&posed_rows.size()==3,"Actual Blender evaluated source index coverage");
            std::set<U> seen_indices,seen_source;std::vector<U> source_triangle;std::array<float,3> moves{};
            for(auto i:p.indices){
                Need(i<v.size()&&seen_indices.insert(i).second,"Actual indexed coverage all vertices");
                const auto& row=v[i];Need(row.normal&&row.uv0,"Actual native normal/UV");
                std::optional<U> src;
                for(U j=0;j<3;++j)if(row.position==sv[j].at("position").get<V>()&&*row.normal==sv[j].at("normal").get<V>()&&
                    *row.uv0==sv[j].at("uv").get<std::array<float,2>>()){
                    Need(!src,"Unambiguous exact source corner");src=j;
                }
                Need(src&&seen_source.insert(*src).second,"Actual source corner not matched exactly");source_triangle.push_back(*src);
                std::map<std::string,float> weights;float sum=0;
                for(unsigned k=0;k<4;++k){
                    Need(row.joints[k]<palette.size()&&std::isfinite(row.weights[k])&&row.weights[k]>=0.F&&row.weights[k]<=1.F,"Actual four slots valid including zero");
                    sum+=row.weights[k];if(row.weights[k]>0)Need(weights.emplace(node_ids.at(palette[row.joints[k]].node),row.weights[k]).second,"No duplicate positive joint");
                }
                Need(std::abs(sum-1.F)<=Eps&&weights==sv[*src].at("weights").get<std::map<std::string,float>>(),"Actual native named weights exact independent source");
                const auto b=SkinPosition(row,palette,a.bind_world),q=SkinPosition(row,palette,pw);
                Need(b&&q,"Actual native neutral/posed indexed skin");
                const auto ne=Distance(*b,neutral_rows[*src].get<V>()),pe=Distance(*q,posed_rows[*src].get<V>());
                Need(std::isfinite(ne)&&std::isfinite(pe)&&ne<=Eps&&pe<=Eps,"Native skin vs actual independent Blender evaluated positions");
                neutral_max=std::max(neutral_max,ne);posed_max=std::max(posed_max,pe);
                moves[*src]=Distance(*b,*q);++corners;
            }
            Need(seen_indices.size()==3&&seen_source.size()==3&&Cyclic(source_triangle,s.at("triangles")[0].get<std::vector<U>>()),"Exact oriented indexed source triangle");
            Need(delta.emplace(name,moves).second,"Exact separate owner displacement evidence");
        }
        Need(owner_nodes.size()==3&&streams.size()==3&&meshes.size()==3&&materials.size()==3&&corners==9&&delta.size()==3,"Complete actual three surfaces/nine indexed corners");
        const auto body=delta.at("surface:body"),eye_l=delta.at("surface:left"),eye_r=delta.at("surface:right");
        Need(body[1]>.02F&&body[0]<=Eps&&body[2]<=Eps&&*std::ranges::max_element(eye_l)>.05F&&*std::ranges::max_element(eye_r)<=Eps,"Actual native mixed-body/left move and opposite owner protected");
        Inventory(dir);
        Need(Read(dir/"evaluated-pose-receipt.json",argv[2],1024*1024)==receipt_raw&&
             Read(dir/"evaluated-pose.json",pose_pin,1024*1024)==ev_raw&&
             Read(dir/"source-witness.json",Witness,1024*1024)==wr&&
             Read(dir/"abstract-normalized-derivative.glb",Derived,1024*1024)==glb,"Actual four input bytes changed during skin test");
        std::cout<<"actual abstract Blender/native named indexed pose surfaces=3 corners="<<corners<<" neutral_max="<<neutral_max<<" posed_max="<<posed_max<<
            " restore_world_max="<<restored_world_max<<" restore_position_max="<<restored_position_max<<" body_mixed_move="<<body[1]<<" left_move="<<*std::ranges::max_element(eye_l)<<" right_max="<<*std::ranges::max_element(eye_r)<<
            " cpu_skin_only=true stock_original_strict=false production_admitted=false art=false\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
