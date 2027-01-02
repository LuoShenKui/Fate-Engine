#include "native_generic_multisurface_review.h"
#include "native_generic_multisurface_textured_review.h"
#include "native_generic_multisurface_pose_review.h"
#include "native_generic_multisurface_textured_pose_review.h"
#include <numbers>
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cerrno>
#include <map>
#include <set>
#include <stdexcept>
#ifdef __linux__
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif
namespace {
using J=nlohmann::json;namespace fs=std::filesystem;
using Review=NativeGenericMultisurfaceReview;using TexturedReview=NativeGenericMultisurfaceTexturedReview;using U=std::uint32_t;
constexpr std::size_t MaxNodes=1024,MaxOwners=8,MaxVertices=196608,MaxIndices=393216,MiB=1024*1024;
constexpr double Eps=2e-5,WeightEps=2e-6;
using Names=std::set<std::string>;
void Need(bool x,const char* why){if(!x)throw std::runtime_error(why);}
bool Pin(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');});}
J Strict(std::string_view raw,std::size_t cap){Need(!raw.empty()&&raw.size()<=cap,"Bounded generic review JSON.");std::vector<Names> keys;
    return J::parse(raw.begin(),raw.end(),[&](int depth,J::parse_event_t e,J& v){Need(depth>=0&&depth<=32,"Generic review JSON nesting.");if(e==J::parse_event_t::object_start)keys.emplace_back();if(e==J::parse_event_t::key)Need(!keys.empty()&&keys.back().insert(v.get<std::string>()).second,"Generic review duplicate JSON member.");if(e==J::parse_event_t::object_end)keys.pop_back();return true;});}
void Keys(const J& j,std::initializer_list<std::string_view> required,std::initializer_list<std::string_view> optional={}){
    Need(j.is_object(),"Expected generic review object.");for(auto k:required)Need(j.contains(std::string(k)),"Missing generic review field.");
    for(auto i=j.begin();i!=j.end();++i)Need(std::ranges::find(required,i.key())!=required.end()||std::ranges::find(optional,i.key())!=optional.end(),"Unexpected generic review field.");}
const J& Arr(const J& j,std::size_t lo,std::size_t hi){Need(j.is_array()&&j.size()>=lo&&j.size()<=hi,"Bounded generic review array.");return j;}
// Never return a borrowed array reference into a destroyed temporary.
const J& Arr(J&&,std::size_t,std::size_t)=delete;
std::string Text(const J& j,bool id=false){Need(j.is_string(),"Expected generic review text.");auto s=j.get<std::string>();Need(!s.empty()&&s.size()<=128&&std::ranges::all_of(s,[&](unsigned char c){if(!id)return c>=32&&c!=127;return(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c==':';}),"Bounded name/stable ID.");return s;}
U Int(const J& j,U max){Need(j.is_number_unsigned()||(j.is_number_integer()&&j.get<std::int64_t>()>=0),"Expected unsigned generic index/count.");const auto n=j.get<std::uint64_t>();Need(n<=max,"Generic index/count bound.");return static_cast<U>(n);}
double Num(const J& j){Need(j.is_number(),"Expected finite generic number.");const auto v=j.get<double>();Need(std::isfinite(v)&&std::abs(v)<=1e12,"Generic coordinate bound.");return v;}
template<std::size_t N>std::array<float,N> Vec(const J& j,bool exact=false){Arr(j,N,N);std::array<float,N> a{};for(unsigned i=0;i<N;++i){const auto v=Num(j[i]);a[i]=float(v);Need(!exact||double(a[i])==v,"Source corner must specify actual float32 coordinates.");}return a;}
template<class T>bool Near(const T& a,const T& b,double eps=Eps){return std::ranges::equal(a,b,[&](auto x,auto y){return std::isfinite(x)&&std::isfinite(y)&&std::abs(double(x)-double(y))<=eps;});}
void Flag(const J& j,std::string_view k,bool v){const auto& a=j.at(std::string(k));Need(a.is_boolean()&&a.get<bool>()==v,"Generic receipt authority/measurement flag.");}
const CharacterMatrix I{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
bool Rigid(const CharacterMatrix& m){for(float f:m)if(!std::isfinite(f))return false;if(std::abs(m[3])>Eps||std::abs(m[7])>Eps||std::abs(m[11])>Eps||std::abs(m[15]-1)>Eps)return false;for(unsigned i=0;i<3;++i)for(unsigned j=0;j<=i;++j){double q=0;for(unsigned k=0;k<3;++k)q+=double(m[4*i+k])*m[4*j+k];if(std::abs(q-(i==j?1.:0.))>Eps)return false;}const double det=double(m[0])*(double(m[5])*m[10]-double(m[6])*m[9])-double(m[4])*(double(m[1])*m[10]-double(m[2])*m[9])+double(m[8])*(double(m[1])*m[6]-double(m[2])*m[5]);return std::abs(det-1.)<=Eps;}
bool Product(const CharacterMatrix& a,const CharacterMatrix& b,const CharacterMatrix& c){for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j){double q=0;for(unsigned k=0;k<4;++k)q+=double(a[4*k+j])*b[4*i+k];if(!std::isfinite(q)||std::abs(q-c[4*i+j])>Eps)return false;}return true;}
bool Unit(const std::array<float,3>& v){return std::abs(double(v[0])*v[0]+double(v[1])*v[1]+double(v[2])*v[2]-1.)<=Eps;}
void Triangle(const std::array<float,3>& a,const std::array<float,3>& b,const std::array<float,3>& c){const std::array<double,3> u{double(b[0])-a[0],double(b[1])-a[1],double(b[2])-a[2]},v{double(c[0])-a[0],double(c[1])-a[1],double(c[2])-a[2]};const auto x=u[1]*v[2]-u[2]*v[1],y=u[2]*v[0]-u[0]*v[2],z=u[0]*v[1]-u[1]*v[0];Need(x*x+y*y+z*z>1e-24,"Nondegenerate actual source/indexed triangle.");}
std::vector<std::string> Ids(const J& j,std::size_t cap){std::vector<std::string> v;Names seen;for(const auto& x:Arr(j,1,cap)){auto s=Text(x,true);Need(seen.insert(s).second,"Duplicate stable ID.");v.push_back(std::move(s));}return v;}
Names Set(const std::vector<std::string>& a){return {a.begin(),a.end()};}
std::optional<std::string> OptionalId(const J& j){return j.is_null()?std::nullopt:std::optional(Text(j,true));}
struct Identity{
    std::uintmax_t size{},dev{},ino{},mode{},uid{},links{};
    std::intmax_t mtime_s{},mtime_ns{};
    bool operator==(const Identity&)const=default;
};
#ifdef __linux__
Identity FileStat(const struct stat& s,std::size_t cap){
    Need(S_ISREG(s.st_mode)&&s.st_uid==::geteuid()&&s.st_nlink==1&&(s.st_mode&(S_IWGRP|S_IWOTH))==0&&s.st_size>0&&std::uintmax_t(s.st_size)<=cap,"Bounded owner-local generic input.");
    return {std::uintmax_t(s.st_size),std::uintmax_t(s.st_dev),std::uintmax_t(s.st_ino),std::uintmax_t(s.st_mode),std::uintmax_t(s.st_uid),std::uintmax_t(s.st_nlink),std::intmax_t(s.st_mtim.tv_sec),std::intmax_t(s.st_mtim.tv_nsec)};
}
struct DirectoryIdentity {
    std::uintmax_t dev{},ino{},mode{},uid{};
    std::intmax_t mtime_s{},mtime_ns{};
    bool operator==(const DirectoryIdentity&)const=default;
};
DirectoryIdentity Directory(const fs::path& p){
    struct stat s{};Need(p.is_absolute()&&p==p.lexically_normal()&&fs::canonical(p)==p&&::lstat(p.c_str(),&s)==0&&S_ISDIR(s.st_mode)&&s.st_uid==::geteuid()&&(s.st_mode&0777)==0700,"Exact canonical owner-private generic stage/cold directory.");
    return {std::uintmax_t(s.st_dev),std::uintmax_t(s.st_ino),std::uintmax_t(s.st_mode),std::uintmax_t(s.st_uid),std::intmax_t(s.st_mtim.tv_sec),std::intmax_t(s.st_mtim.tv_nsec)};
}
#endif
Identity Preflight(const fs::path& p,std::size_t cap){
    Need(p.is_absolute()&&p==p.lexically_normal()&&fs::canonical(p)==p&&fs::is_regular_file(fs::symlink_status(p))&&fs::hard_link_count(p)==1,"Canonical regular single-link generic input.");
#ifdef __linux__
    struct stat s{};Need(::lstat(p.c_str(),&s)==0,"Generic input pathname stat.");return FileStat(s,cap);
#else
    (void)cap;throw std::runtime_error("Owner-local generic review unavailable on platform.");
#endif
}
using File=NativeGenericMultisurfaceReviewInputs::File;
std::string Read(const File& f,std::size_t cap,const Identity& id,bool retain){
#ifdef __linux__
    Need(Pin(f.sha256)&&Preflight(f.path,cap)==id,"Generic source identity/pin changed.");
    struct Fd {int value;~Fd(){if(value>=0)::close(value);}} fd{::open(f.path.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC)};
    Need(fd.value>=0,"Generic source open.");
    const auto opened=[&]{struct stat s{};Need(::fstat(fd.value,&s)==0,"Generic input opened file stat.");return FileStat(s,cap);};
    Need(opened()==id,"Generic opened input identity changed.");
    std::string bytes;if(retain)bytes.reserve(id.size);picosha2::hash256_one_by_one hash;std::array<char,8192> buf{};std::uintmax_t n=0;
    for(;;){const auto got=::read(fd.value,buf.data(),buf.size());if(got<0&&errno==EINTR)continue;Need(got>=0,"Generic input read failure.");
        if(got==0)break;const auto k=static_cast<std::size_t>(got);Need(k<=id.size-n,"Generic source read size changed.");n+=k;hash.process(buf.begin(),buf.begin()+k);if(retain)bytes.append(buf.data(),k);}
    hash.finish();Need(n==id.size&&picosha2::get_hash_hex_string(hash)==f.sha256&&opened()==id&&Preflight(f.path,cap)==id,"Generic exact source SHA/size/inode changed.");return bytes;
#else
    (void)f;(void)cap;(void)id;(void)retain;throw std::runtime_error("Owner-local generic review unavailable on platform.");
#endif
}
U RawUInt(std::string_view b,std::size_t at,unsigned width){Need(width<=4&&at<=b.size()&&width<=b.size()-at,"Raw generic byte bounds.");U v=0;for(unsigned i=0;i<width;++i)v|=U(static_cast<unsigned char>(b[at+i]))<<(8*i);return v;}
struct RawGlb{
    J doc;std::string_view bin;std::size_t length{};
    explicit RawGlb(std::string_view raw,bool textured){Need(raw.size()>=28&&raw.size()<=64*MiB&&RawUInt(raw,0,4)==0x46546c67&&RawUInt(raw,4,4)==2&&RawUInt(raw,8,4)==raw.size()&&RawUInt(raw,16,4)==0x4e4f534a,"Exact bounded generic GLB header.");const auto n=RawUInt(raw,12,4);Need(n>0&&n%4==0&&n<=raw.size()-28&&RawUInt(raw,24+n,4)==0x004e4942&&RawUInt(raw,20+n,4)==raw.size()-28-n,"Exact generic GLB chunks.");doc=Strict(raw.substr(20,n),64*MiB);bin=raw.substr(28+n);
        if(textured)Keys(doc,{"asset","scene","scenes","nodes","meshes","skins","materials","buffers","bufferViews","accessors","images","textures","samplers"});else Keys(doc,{"asset","scene","scenes","nodes","meshes","skins","materials","buffers","bufferViews","accessors"});const auto& a=doc.at("asset");Keys(a,{"version"},{"generator","copyright"});Need(a.at("version")=="2.0"&&doc.at("scene").is_number_integer()&&doc.at("scene")==0,"Exact generic stock asset/scene.");for(auto k:{"generator","copyright"})if(a.contains(k))(void)Text(a.at(k));
        const auto& b=Arr(doc.at("buffers"),1,1)[0];Keys(b,{"byteLength"});length=Int(b.at("byteLength"),U(bin.size()));Need(length>0&&bin.size()-length<=3&&std::ranges::all_of(bin.substr(length),[](char x){return x==0;}),"Exact generic embedded BIN padding.");}
};
class RawStreams{
public:
    explicit RawStreams(const RawGlb& g,bool textured):g_(g),textured_(textured){Arr(g.doc.at("accessors"),1,MaxOwners*7);Arr(g.doc.at("bufferViews"),1,MaxOwners*(textured?8:7));}
    struct View{std::string_view data;unsigned component,width;std::size_t count;const J* metadata;};
    View Get(U index,std::string_view kind,unsigned dim,std::initializer_list<unsigned> allowed,std::size_t limit,std::string_view role){
        const auto& a=g_.doc.at("accessors").at(index);Keys(a,{"bufferView","componentType","count","type"},{"byteOffset","min","max","normalized"});Need(a.at("type")==std::string(kind)&&(!a.contains("normalized")||(a.at("normalized").is_boolean()&&!a.at("normalized").get<bool>())),"Exact raw dense unnormalized generic accessor.");
        unsigned ct=Int(a.at("componentType"),5126);Need(std::ranges::find(allowed,ct)!=allowed.end(),"Raw generic accessor component.");const unsigned width=ct==5121?1:ct==5123?2:4;
        const auto count=Int(a.at("count"),U(limit));Need(count>0,"Empty generic accessor.");
        const auto v=Int(a.at("bufferView"),U(g_.doc.at("bufferViews").size()-1));const auto& b=g_.doc.at("bufferViews").at(v);Keys(b,{"buffer","byteLength"},{"byteOffset","target"});Need(Int(b.at("buffer"),0)==0,"Exact embedded generic view.");
        auto [ar,new_ar]=access_.emplace(index,std::string(role));Need(new_ar||ar->second==role,"Incompatible raw accessor semantic alias.");
        auto [vr,new_v]=views_.emplace(v,index);Need(new_v||vr->second==index,"Distinct generic accessor/view binding.");
        if(role!="indices"&&role!="inverse-bind")Need(new_ar,"Distinct actual per-owner raw vertex attribute streams.");
        const auto start=Int(b.value("byteOffset",J(0)),U(g_.length)),len=Int(b.at("byteLength"),U(g_.length));
        Need(start%4==0&&len>0&&len<=g_.length-start&&Int(a.value("byteOffset",J(0)),0)==0&&std::size_t(count)*width*dim==len,"Exact packed aligned generic view/accessor bytes.");
        if(b.contains("target"))Need(role!="inverse-bind"&&Int(b.at("target"),35000)==(role=="indices"?34963:34962),"Exact generic bufferView role target.");
        ranges_[v]={start,start+len};return {g_.bin.substr(start,len),ct,width,count,&a};
    }
    template<unsigned N>std::vector<std::array<float,N>> Floats(const View& v,bool position=false){Need(v.component==5126,"Expected raw float accessor.");std::vector<std::array<float,N>> out(v.count);
        for(std::size_t j=0;j<out.size();++j)for(unsigned k=0;k<N;++k){const auto f=std::bit_cast<float>(RawUInt(v.data,(j*N+k)*4,4));Need(std::isfinite(f)&&std::abs(f)<=1e12F,"Finite bounded raw float.");out[j][k]=f;}
        Extents(out,*v.metadata,position);return out;}
    template<unsigned N>std::vector<std::array<U,N>> UInts(const View& v){Need(v.component!=5126,"Expected raw unsigned accessor.");std::vector<std::array<U,N>> out(v.count);for(std::size_t j=0;j<out.size();++j)for(unsigned k=0;k<N;++k)out[j][k]=RawUInt(v.data,(j*N+k)*v.width,v.width);Extents(out,*v.metadata,false);return out;}
    std::string_view Image(U view){
        Need(textured_&&views_.emplace(view,UINT32_MAX).second,"Distinct actual embedded PNG bufferView; no geometry/image alias.");
        const auto& b=g_.doc.at("bufferViews").at(view);Keys(b,{"buffer","byteLength"},{"byteOffset"});Need(Int(b.at("buffer"),0)==0,"Exact embedded PNG buffer.");
        const auto start=Int(b.value("byteOffset",J(0)),U(g_.length)),len=Int(b.at("byteLength"),32*MiB);
        Need(start%4==0&&len>0&&len<=g_.length-start,"Exact bounded embedded PNG range.");
        ranges_[view]={start,start+len};return g_.bin.substr(start,len);
    }
    void Finish(){Need(access_.size()==g_.doc.at("accessors").size()&&views_.size()==g_.doc.at("bufferViews").size(),"No hidden unused generic raw accessor/view.");std::vector<std::pair<std::size_t,std::size_t>> r;for(auto [_,q]:ranges_)r.push_back(q);std::ranges::sort(r);std::size_t end=0;for(auto [a,b]:r){Need(a>=end&&a-end<=3&&std::ranges::all_of(g_.bin.substr(end,a-end),[](char x){return x==0;}),"No overlapping/unconsumed raw generic payload.");end=b;}Need(g_.length>=end&&g_.length-end<=3&&std::ranges::all_of(g_.bin.substr(end),[](char x){return x==0;}),"Exact raw generic payload end.");}
private:
    template<class T,std::size_t N>void Extents(const std::vector<std::array<T,N>>& out,const J& a,bool pos){Need(!pos||(a.contains("min")&&a.contains("max")),"Raw POSITION bounds required.");for(auto k:{"min","max"})if(a.contains(k)){Arr(a.at(k),N,N);for(unsigned i=0;i<N;++i){T v=out[0][i];for(const auto& x:out)v=std::string_view(k)=="min"?std::min(v,x[i]):std::max(v,x[i]);Need(std::abs(Num(a.at(k)[i])-double(v))<=Eps,"Exact raw generic accessor bounds.");}}}
    const RawGlb& g_;bool textured_{};std::map<U,std::string> access_;std::map<U,U> views_;std::map<U,std::pair<std::size_t,std::size_t>> ranges_;
};
using Corner=std::array<float,8>;using Weights=std::map<std::string,float>;using Tri=std::array<U,3>;using TriKey=std::array<Corner,3>;
Corner CornerOf(const std::array<float,3>& p,const std::array<float,3>& n,const std::array<float,2>& uv){return {p[0],p[1],p[2],n[0],n[1],n[2],uv[0],uv[1]};}
std::array<float,3> P(const Corner& c){return {c[0],c[1],c[2]};}
TriKey Cycle(TriKey t){return std::min({t,TriKey{t[1],t[2],t[0]},TriKey{t[2],t[0],t[1]}});}
Weights ParseWeights(const J& j,const Names& allowed,const std::optional<std::string>& exclusive){Need(j.is_object()&&j.size()>0&&j.size()<=4,"Source named four-slot weights.");Weights out;double sum=0;for(auto it=j.begin();it!=j.end();++it){const auto q=Num(it.value());Need(allowed.contains(it.key())&&q>0&&q<=1,"Source positive owner weight domain.");out.emplace(it.key(),float(q));sum+=q;}Need(std::abs(sum-1)<=WeightEps&&(!exclusive||(out.size()==1&&out.contains(*exclusive)&&out.at(*exclusive)==1.F&&j.at(*exclusive).get<double>()==1.0)),"Source normalized/exclusive exact unit.");return out;}
bool SameWeights(const Weights& a,const Weights& b){if(a.size()!=b.size())return false;for(auto [k,v]:a){auto i=b.find(k);if(i==b.end()||std::abs(v-i->second)>WeightEps)return false;}return true;}
}
namespace {
CharacterMatrix Local(const J& n){
    if(n.contains("matrix")){Need(!n.contains("translation")&&!n.contains("rotation")&&!n.contains("scale"),"Ambiguous raw node transform.");auto m=Vec<16>(n.at("matrix"));Need(Rigid(m),"Rigid raw node matrix.");return m;}
    const auto t=Vec<3>(n.value("translation",J::array({0,0,0})));const auto r=Vec<4>(n.value("rotation",J::array({0,0,0,1})));const auto s=Vec<3>(n.value("scale",J::array({1,1,1})));Need(Near(s,std::array{1.F,1.F,1.F}),"No scaled raw deform node.");
    const auto [x,y,z,w]=r;Need(std::abs(double(x)*x+double(y)*y+double(z)*z+double(w)*w-1.)<=Eps,"Unit raw quaternion.");
    CharacterMatrix m{1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y),0,2*(x*y-w*z),1-2*(x*x+z*z),2*(y*z+w*x),0,2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y),0,t[0],t[1],t[2],1};
    Need(Rigid(m),"Actual raw rigid TRS.");return m;
}
struct PlanSurface{std::string id,node,object,role,material;std::vector<std::string> allowed;std::optional<std::string> exclusive;std::string image;};
struct Plan {std::string rig,rig_name;std::map<std::string,std::string> bones;std::vector<PlanSurface> surfaces;std::vector<Review::SemanticGroup> groups;Names exclusive;};
Plan ParsePlan(const J& p,bool textured=false){Keys(p,{"schema","rig","bones","surfaces","semantic_groups"});Need(p.at("schema")== (textured?"fate.artist.generic-deform-rig-textured.v2":"fate.artist.generic-deform-rig.v2"),textured?"Separate generic textured V2 plan only.":"Separate generic V2 plan only.");Plan out;const auto& r=p.at("rig");Keys(r,{"id","object"});out.rig=Text(r.at("id"),true);out.rig_name=Text(r.at("object"));Names ids{out.rig},names{out.rig_name},roles,materials,images;
    for(const auto& b:Arr(p.at("bones"),1,MaxNodes-3)){Keys(b,{"id","bone"});auto id=Text(b.at("id"),true),name=Text(b.at("bone"));Need(ids.insert(id).second&&names.insert(name).second,"Unique explicit deform IDs/names.");out.bones.emplace(id,name);}
    for(const auto& s:Arr(p.at("surfaces"),2,MaxOwners)){if(textured)Keys(s,{"id","node_id","object","role","material","allowed_bones","exclusive_bone","image"});else Keys(s,{"id","node_id","object","role","material","allowed_bones","exclusive_bone"});PlanSurface x{Text(s.at("id"),true),Text(s.at("node_id"),true),Text(s.at("object")),Text(s.at("role"),true),Text(s.at("material")),Ids(s.at("allowed_bones"),out.bones.size()),OptionalId(s.at("exclusive_bone")),textured?Text(s.at("image")):std::string{}};
        if(textured)Need(x.image!="Render Result"&&images.insert(x.image).second,"Distinct explicit actual packed image owner.");
        Need(ids.insert(x.id).second&&ids.insert(x.node).second&&names.insert(x.object).second&&roles.insert(x.role).second&&materials.insert(x.material).second,"Unique planned surface/node/role/material owners.");for(const auto& k:x.allowed)Need(out.bones.contains(k),"Planned owner has foreign deform ID.");
        if(x.exclusive)Need(x.allowed==std::vector<std::string>{*x.exclusive}&&out.exclusive.insert(*x.exclusive).second,"Exact distinct rigid exclusive owner.");out.surfaces.push_back(std::move(x));}
    Need(1+out.bones.size()+out.surfaces.size()<=MaxNodes,"Aggregate actual node plan budget.");
    for(const auto& s:out.surfaces)for(const auto& k:s.allowed)Need(!out.exclusive.contains(k)||s.exclusive==k,"Foreign exclusive owner domain.");
    Names claimed;
    for(const auto& g:Arr(p.at("semantic_groups"),0,128)){Keys(g,{"id","kind","root","bones"});Review::SemanticGroup x{Text(g.at("id"),true),Text(g.at("kind"),true),Text(g.at("root"),true),Ids(g.at("bones"),out.bones.size())};Need(ids.insert(x.id).second&&Set(x.bones).contains(x.root),"Exact unique semantic group root.");for(const auto& k:x.bones)Need(out.bones.contains(k)&&claimed.insert(k).second,"Disjoint actual semantic group members.");out.groups.push_back(std::move(x));}
    return out;
}
struct WitnessNode {std::string name,kind;std::optional<std::string> parent;CharacterMatrix world;};
std::map<std::string,WitnessNode> WitnessNodes(const J& w,const Plan& p){std::map<std::string,WitnessNode> nodes;Names names;for(const auto& n:Arr(w.at("nodes"),1,MaxNodes)){Keys(n,{"id","node","kind","parent","world"});auto id=Text(n.at("id"),true);WitnessNode row{Text(n.at("node")),Text(n.at("kind")),OptionalId(n.at("parent")),Vec<16>(n.at("world"))};Need(Rigid(row.world)&&names.insert(row.name).second&&nodes.emplace(id,row).second,"Unique rigid source node identity.");}
    Need(nodes.size()==1+p.bones.size()+p.surfaces.size(),"Exact complete planned source node inventory.");const auto& root=nodes.at(p.rig);Need(root.name==p.rig_name&&root.kind=="structural"&&!root.parent&&Near(root.world,I),"Exact identity structural rig source.");
    for(const auto& [id,name]:p.bones){const auto& n=nodes.at(id);Need(n.name==name&&n.kind=="deform"&&n.parent&&(*n.parent==p.rig||p.bones.contains(*n.parent)),"Exact named actual source deform parent.");Names seen;auto pos=id;while(pos!=p.rig){Need(p.bones.contains(pos)&&seen.insert(pos).second,"Source deform graph cycle/escape.");pos=*nodes.at(pos).parent;}}
    for(const auto& s:p.surfaces){const auto& n=nodes.at(s.node);Need(n.name==s.object&&n.kind=="surface"&&!n.parent&&Near(n.world,I),"Exact separate identity source mesh owner.");}
    for(const auto& g:p.groups){Names desc;for(const auto& [id,_]:p.bones){auto x=id;while(x!=p.rig){if(x==g.root){desc.insert(id);break;}x=*nodes.at(x).parent;}}Need(desc==Set(g.bones),"Semantic group must be complete actual subtree.");}
    return nodes;
}
std::vector<U> UIntList(const J& j,std::size_t lo,std::size_t hi,U max){std::vector<U> a;for(const auto& x:Arr(j,lo,hi))a.push_back(Int(x,max));return a;}
std::map<std::string,const J*> OwnerRows(const J& j,std::size_t n){std::map<std::string,const J*> rows;for(const auto& x:Arr(j,n,n))Need(rows.emplace(Text(x.at("id"),true),&x).second,"Duplicate actual source/export owner row.");return rows;}
void GeometryReceipt(const J& p,const NativeGenericMultisurfaceReviewInputs& in,std::size_t nodes,std::size_t surfaces,std::size_t skins,std::size_t vertices,std::size_t indices){
    Keys(p,{"schema","glb_sha256","witness_sha256","source_sha256","source_kind","nodes","surfaces","skins","vertices","triangles","corner_matches","raw_source_witness_matched","native_import_verified","blender_verified","signed","production_admitted","art_accepted"});
    Need(p.at("schema")=="fate.generic-multisurface-raw-comparison.v1"&&p.at("glb_sha256")==in.glb.sha256&&p.at("witness_sha256")==in.witness.sha256&&p.at("source_sha256")==in.source.sha256&&p.at("source_kind")=="externally-measured"&&Int(p.at("nodes"),MaxNodes)==nodes&&Int(p.at("surfaces"),MaxOwners)==surfaces&&Int(p.at("skins"),MaxOwners)==skins&&Int(p.at("vertices"),MaxVertices)==vertices&&Int(p.at("triangles"),MaxIndices/3)==indices/3&&Int(p.at("corner_matches"),MaxIndices)==indices,"Exact independently observed generic raw inventory/receipt.");
    Flag(p,"raw_source_witness_matched",true);for(auto k:{"native_import_verified","blender_verified","signed","production_admitted","art_accepted"})Flag(p,k,false);
}
void Receipt(const J& stage,const J& cold,const NativeGenericMultisurfaceReviewInputs& in,std::size_t nodes,std::size_t surfaces,std::size_t skins,std::size_t vertices,std::size_t indices){
    Keys(stage,{"schema","source_blend_sha256","plan_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256","proof","source_unchanged","strict_stock_raw_pass","native_verified","signed","stageable","art_accepted"});
    Keys(cold,{"schema","source_blend_sha256","plan_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256","proof","exact_cold_review","stage_receipt_sha256","native_verified","signed","stageable","art_accepted"});
    for(const auto* r:{&stage,&cold}){Need(r->at("schema")=="fate.artist.generic-deform-rig.v2"&&r->at("source_blend_sha256")==in.source.sha256&&r->at("plan_sha256")==in.plan.sha256&&r->at("source_witness_sha256")==in.witness.sha256&&r->at("source_map_sha256")==in.source_map.sha256&&r->at("actual_export_map_sha256")==in.export_map.sha256,"Exact generic stage/cold independent source pins.");for(auto k:{"native_verified","signed","stageable","art_accepted"})Flag(*r,k,false);}
    Flag(stage,"source_unchanged",true);Flag(stage,"strict_stock_raw_pass",true);Flag(cold,"exact_cold_review",true);Need(cold.at("stage_receipt_sha256")==in.stage_receipt.sha256&&cold.at("proof")==stage.at("proof"),"Exact independent cold review stage/proof pin.");
    GeometryReceipt(stage.at("proof"),in,nodes,surfaces,skins,vertices,indices);
}
void TexturedReceipt(const J& stage,const J& cold,const NativeGenericMultisurfaceReviewInputs& in,const File& pigment,
    const J& actual,std::size_t nodes,std::size_t surfaces,std::size_t skins,std::size_t vertices,std::size_t indices){
    Keys(stage,{"schema","source_blend_sha256","plan_sha256","source_witness_sha256","source_map_sha256","pigment_witness_sha256","actual_export_map_sha256","proof","source_unchanged","strict_stock_raw_pass","native_verified","signed","stageable","art_accepted"});
    Keys(cold,{"schema","source_blend_sha256","plan_sha256","source_witness_sha256","source_map_sha256","pigment_witness_sha256","actual_export_map_sha256","proof","exact_cold_review","stage_receipt_sha256","native_verified","signed","stageable","art_accepted"});
    for(const auto* r:{&stage,&cold}){
        Need(r->at("schema")=="fate.artist.generic-deform-rig-textured.v2"&&r->at("source_blend_sha256")==in.source.sha256&&r->at("plan_sha256")==in.plan.sha256&&r->at("source_witness_sha256")==in.witness.sha256&&r->at("source_map_sha256")==in.source_map.sha256&&r->at("pigment_witness_sha256")==pigment.sha256&&r->at("actual_export_map_sha256")==in.export_map.sha256,"Exact separate textured stage/cold source pins.");
        for(auto k:{"native_verified","signed","stageable","art_accepted"})Flag(*r,k,false);}
    Flag(stage,"source_unchanged",true);Flag(stage,"strict_stock_raw_pass",true);Flag(cold,"exact_cold_review",true);
    Need(cold.at("stage_receipt_sha256")==in.stage_receipt.sha256&&cold.at("proof")==stage.at("proof"),"Exact textured cold stage/proof identity.");
    const auto& r=stage.at("proof");Keys(r,{"schema","geometry","pigment_witness_sha256","actual_texture_owners","native_verified","stageable","art_accepted"});
    Need(r.at("schema")=="fate.generic-multisurface-textured-raw-comparison.v2"&&r.at("pigment_witness_sha256")==pigment.sha256&&r.at("actual_texture_owners")==actual,"Exact independently observed raw texture owner receipt.");
    for(auto k:{"native_verified","stageable","art_accepted"})Flag(r,k,false);
    GeometryReceipt(r.at("geometry"),in,nodes,surfaces,skins,vertices,indices);
}

U Big32(std::string_view b,std::size_t p){Need(p<=b.size()&&b.size()-p>=4,"Bounded PNG uint32.");U v=0;for(unsigned i=0;i<4;++i)v=(v<<8)|static_cast<unsigned char>(b[p+i]);return v;}
U PngCrc(std::string_view bytes){
    static const auto table=[](){std::array<U,256> t{};for(U i=0;i<t.size();++i){U v=i;for(unsigned k=0;k<8;++k)v=(v>>1)^((v&1)?0xedb88320U:0U);t[i]=v;}return t;}();
    U crc=0xffffffffU;for(unsigned char c:bytes)crc=(crc>>8)^table[(crc^c)&255U];return crc^0xffffffffU;
}
// Independent encoded PNG structure/CRC and source dimension check.
// Deliberately no inflate/decode: exact full pixel decompression is the
// separately pinned, independently cold DCC proof, not native rendering.
std::array<U,2> CheckRgbPng(std::string_view b){
    constexpr std::array<unsigned char,8> sig{137,80,78,71,13,10,26,10};
    Need(b.size()>=45&&b.size()<=32*MiB&&std::equal(sig.begin(),sig.end(),b.begin(),[](unsigned char a,char c){return a==static_cast<unsigned char>(c);}),"Bounded original packed RGB8 PNG signature.");
    std::size_t at=8;std::array<U,2> dims{};bool data=false,ended=false;Names ancillary;std::size_t idat_bytes=0;
    while(at<b.size()){
        Need(b.size()-at>=12,"Truncated original PNG chunk.");const auto n=Big32(b,at);Need(n<=b.size()-at-12,"Bounded original PNG chunk.");
        const auto kind=b.substr(at+4,4),payload=b.substr(at+8,n);const auto end=at+12+std::size_t(n);
        Need(PngCrc(b.substr(at+4,4+std::size_t(n)))==Big32(b,end-4),"Actual embedded PNG chunk CRC.");
        if(!dims[0]){Need(kind=="IHDR"&&n==13,"Actual first PNG header.");dims={Big32(payload,0),Big32(payload,4)};Need(dims[0]>0&&dims[0]<=4096&&dims[1]>0&&dims[1]<=4096&&static_cast<unsigned char>(payload[8])==8&&static_cast<unsigned char>(payload[9])==2&&payload[10]==0&&payload[11]==0&&payload[12]==0,"Opaque RGB8 noninterlaced PNG only.");}
        else if(kind=="IDAT"){Need(!ended,"Contiguous PNG data.");data=true;idat_bytes+=n;}
        else if(kind=="IEND"){Need(n==0&&data&&idat_bytes>0&&end==b.size(),"Exact complete PNG end.");ended=true;break;}
        else{
            Need(!data&&ancillary.insert(std::string(kind)).second,"Unexpected or noncontiguous PNG metadata.");
            if(kind=="sRGB")Need(n==1&&static_cast<unsigned char>(payload[0])<=3,"Valid PNG sRGB intent.");
            else if(kind=="gAMA")Need(n==4&&Big32(payload,0)==45455,"Exact supported sRGB PNG gamma.");
            else if(kind=="cHRM"){constexpr std::array<U,8> x{31270,32900,64000,33000,30000,60000,15000,6000};Need(n==32,"Exact PNG chromaticity length.");for(unsigned i=0;i<8;++i)Need(Big32(payload,4*i)==x[i],"Exact supported sRGB PNG chromaticities.");}
            else if(kind=="pHYs")Need(n==9&&Big32(payload,0)>0&&Big32(payload,4)>0&&static_cast<unsigned char>(payload[8])<=1,"Valid PNG physical pixel metadata.");
            else Need(false,"Unsupported PNG metadata, transparency or hidden payload.");
        }
        at=end;
    }
    Need(ended&&dims[0]&&dims[1],"Complete embedded original RGB PNG.");return dims;
}
struct PigmentRow {std::string material,image,sha;U bytes{},width{},height{};bool double_sided{};};
std::map<std::string,PigmentRow> Pigments(const J& p,const Plan& plan,const NativeGenericMultisurfaceReviewInputs& in){
    Keys(p,{"schema","source_sha256","plan_sha256","geometry_witness_sha256","surfaces"});
    Need(p.at("schema")=="fate.artist.generic-multisurface-pigment-witness.v1"&&p.at("source_sha256")==in.source.sha256&&p.at("plan_sha256")==in.plan.sha256&&p.at("geometry_witness_sha256")==in.witness.sha256,"Exact independent measured pigment/geometry/source pins.");
    std::map<std::string,PigmentRow> out;Names names,hashes;std::size_t total=0;
    for(const auto& r:Arr(p.at("surfaces"),plan.surfaces.size(),plan.surfaces.size())){
        Keys(r,{"id","material","image","png_sha256","size_bytes","width","height","uv_set","projection","wrap","interpolation","double_sided"});
        const auto id=Text(r.at("id"),true);const auto it=std::ranges::find(plan.surfaces,id,&PlanSurface::id);Need(it!=plan.surfaces.end(),"Actual pigment source owner.");
        PigmentRow row{Text(r.at("material")),Text(r.at("image")),r.at("png_sha256").get<std::string>(),Int(r.at("size_bytes"),32*MiB),Int(r.at("width"),4096),Int(r.at("height"),4096),false};
        Need(row.material==it->material&&row.image==it->image&&Pin(row.sha)&&row.bytes>0&&row.width>0&&row.height>0&&r.at("double_sided").is_boolean()&&names.insert(row.image).second&&hashes.insert(row.sha).second&&row.bytes<=64*MiB-total,"Distinct exact measured packed pigment/owner/dimensions.");
        Need(Int(r.at("uv_set"),0)==0&&r.at("projection")=="FLAT"&&r.at("wrap")=="REPEAT"&&r.at("interpolation")=="Linear","Explicit source UV0 flat/repeat/linear pigment sampling.");row.double_sided=r.at("double_sided").get<bool>();total+=row.bytes;Need(out.emplace(id,std::move(row)).second,"Duplicate actual pigment owner.");
    }
    return out;
}
class TextureBindings {
public:
    TextureBindings(const RawGlb& raw,RawStreams& decoder,const SkinnedCharacter& asset,std::size_t count):d_(raw.doc),decoder_(decoder),asset_(asset){
        Arr(d_.at("textures"),count,count);Arr(d_.at("images"),count,count);Arr(d_.at("samplers"),1,count);
        Need(asset_.textures.size()==count&&asset_.images.size()==count,"Exact native textured resource inventory.");
    }
    TexturedReview::TextureOwner Check(const PlanSurface& s,const PigmentRow& p,const J& material,const J& pbr,U mat_id){
        Need(material.value("doubleSided",J(false))==p.double_sided,"Exact raw source double-sided material flag.");
        const auto& binding=pbr.at("baseColorTexture");Keys(binding,{"index"},{"texCoord"});Need(Int(binding.value("texCoord",J(0)),0)==0,"Actual base pigment UV0 only/no transform.");
        const auto ti=Int(binding.at("index"),U(d_.at("textures").size()-1));Need(textures_.insert(ti).second,"Distinct actual texture owner.");
        const auto& t=d_.at("textures").at(ti);Keys(t,{"source","sampler"},{"name"});if(t.contains("name"))(void)Text(t.at("name"));
        const auto si=Int(t.at("sampler"),U(d_.at("samplers").size()-1));samplers_.insert(si);const auto& sampler=d_.at("samplers").at(si);Keys(sampler,{"magFilter","minFilter"},{"wrapS","wrapT","name"});if(sampler.contains("name"))(void)Text(sampler.at("name"));
        const int mag=Int(sampler.at("magFilter"),9987),min=Int(sampler.at("minFilter"),9987),wrap_s=Int(sampler.value("wrapS",J(10497)),10497),wrap_t=Int(sampler.value("wrapT",J(10497)),10497);
        Need(mag==9729&&(min==9729||min==9987)&&wrap_s==10497&&wrap_t==10497,"Actual explicit linear/repeat stock sampler.");
        const auto ii=Int(t.at("source"),U(d_.at("images").size()-1));Need(images_.insert(ii).second,"Distinct actual embedded image owner.");const auto& im=d_.at("images").at(ii);Keys(im,{"name","mimeType","bufferView"});Need(im.at("name")==p.image&&im.at("mimeType")=="image/png","Exact named embedded PNG owner.");
        const auto vi=Int(im.at("bufferView"),U(d_.at("bufferViews").size()-1));const auto bytes=decoder_.Image(vi);const auto dims=CheckRgbPng(bytes);
        Need(bytes.size()==p.bytes&&dims==std::array{p.width,p.height}&&picosha2::hash256_hex_string(bytes.begin(),bytes.end())==p.sha,"Actual embedded PNG differs from measured original pigment hash/size/dimensions.");
        const auto& nm=asset_.materials.at(mat_id);Need(nm.base_texture==ti&&nm.base_texcoord==0,"Exact native actual material-to-texture UV0 owner.");
        const auto& nt=asset_.textures.at(ti);Need(nt.image==ii&&nt.wrap_s==wrap_s&&nt.wrap_t==wrap_t&&nt.mag_filter==mag&&nt.min_filter==min,"Exact native texture image and sampler fields.");
        const auto& ni=asset_.images.at(ii);Need(ni.name==p.image&&ni.media_type=="image/png"&&std::string_view(reinterpret_cast<const char*>(ni.encoded.data()),ni.encoded.size())==bytes,"Exact native encoded PNG bytes and image owner.");
        return {s.id,s.material,p.image,p.sha,ti,ii,si,vi,p.width,p.height,bytes.size(),wrap_s,wrap_t,mag,min,p.double_sided};
    }
    void Finish(){Need(textures_.size()==d_.at("textures").size()&&images_.size()==d_.at("images").size()&&samplers_.size()==d_.at("samplers").size(),"Complete actual texture/image/sampler inventory.");}
private:
    const J& d_;RawStreams& decoder_;const SkinnedCharacter& asset_;std::set<U> textures_,images_,samplers_;
};
J TextureReceipts(const std::vector<TexturedReview::TextureOwner>& rows){
    J out=J::array();for(const auto& r:rows)out.push_back({{"id",r.id},{"material",r.material},{"image",r.image},{"texture_index",r.texture_index},{"image_index",r.image_index},{"buffer_view",r.buffer_view},{"png_sha256",r.png_sha256},{"size_bytes",r.size_bytes},{"sampler",{{"wrap_s",r.wrap_s},{"wrap_t",r.wrap_t},{"mag_filter",r.mag_filter},{"min_filter",r.min_filter}}}});return out;
}
struct CoreReview {
    SkinnedCharacter asset_;U rig_node_{};
    std::vector<Review::Joint> joints_;std::vector<Review::Owner> owners_;std::vector<Review::SemanticGroup> groups_;
    std::vector<TexturedReview::TextureOwner> textures_;
};

}
namespace {
std::unique_ptr<CoreReview> VerifyGenericCore(const NativeGenericMultisurfaceReviewInputs& in,const File* pigment,std::string& error){
    try{
        const bool textured=pigment!=nullptr;
        std::vector<File> files{in.source,in.plan,in.glb,in.witness,in.source_map,in.export_map,in.stage_receipt,in.cold_receipt};
        std::vector<std::size_t> caps{256*MiB,MiB,64*MiB,32*MiB,8*MiB,8*MiB,MiB,MiB};
        if(textured){files.push_back(*pigment);caps.push_back(MiB);}
        std::vector<Identity> identities(files.size());
        constexpr std::array<std::string_view,8> names{"","", "character.glb","source-witness.json","source-map.json","actual-export-map.json","stage-receipt.json","cold-receipt.json"};
        Need(in.source.path.extension()==".blend"&&in.plan.path.extension()==".json","Explicit saved Blender and plan files.");
        const auto stage=in.stage_receipt.path.parent_path(),cold=in.cold_receipt.path.parent_path();
        Need(stage!=cold,"Distinct actual stage and cold trees.");for(unsigned i=2;i<=6;++i)Need(files[i].path.parent_path()==stage&&files[i].path.filename()==names[i],"Exact stage member location/name.");Need(in.cold_receipt.path.filename()==names[7],"Exact cold receipt filename.");
        if(textured)Need(pigment->path.parent_path()==stage&&pigment->path.filename()=="pigment-witness.json","Exact separate stage pigment witness location/name.");
        const auto within=[](const fs::path& a,const fs::path& b){const auto r=a.lexically_relative(b);return a==b||(!r.empty()&&!r.has_root_path()&&*r.begin()!="..");};
        Need(!within(stage,cold)&&!within(cold,stage),"Separate stage/cold trees.");
        for(unsigned i=0;i<2;++i)for(const auto& d:{stage,cold})Need(!within(files[i].path,d)&&!within(d,files[i].path.parent_path()),"Separate source/plan and output trees.");
        const auto inventory=[&]{Names a{"character.glb","source-witness.json","source-map.json","actual-export-map.json","stage-receipt.json"},b{"cold-receipt.json"};if(textured)a.insert("pigment-witness.json");for(const auto& e:fs::directory_iterator(stage))Need(a.erase(e.path().filename().string())==1,"Unexpected stage member.");for(const auto& e:fs::directory_iterator(cold))Need(b.erase(e.path().filename().string())==1,"Unexpected cold member.");Need(a.empty()&&b.empty(),"Incomplete stage/cold inventory.");};
#ifdef __linux__
        const auto stage_id=Directory(stage),cold_id=Directory(cold);
#else
        throw std::runtime_error("Owner-local generic review unavailable on platform.");
#endif
        std::set<std::pair<std::uintmax_t,std::uintmax_t>> seen;
        for(unsigned i=0;i<files.size();++i){Need(Pin(files[i].sha256),"Independent exact generic review pins.");identities[i]=Preflight(files[i].path,caps[i]);Need(seen.emplace(identities[i].dev,identities[i].ino).second,"Aliased generic review input files.");}
#ifdef __linux__
        Need(Directory(stage)==stage_id&&Directory(cold)==cold_id,"Generic stage/cold directory identity changed.");
#endif
        inventory();
        const auto read=[&](unsigned i,bool retain=true){return Read(files[i],caps[i],identities[i],retain);};
        (void)read(0,false);const auto pjson=Strict(read(1),caps[1]);const auto plan=ParsePlan(pjson,textured);
        const auto gb=read(2);const RawGlb raw(gb,textured);const auto w=Strict(read(3),caps[3]),sm=Strict(read(4),caps[4]),em=Strict(read(5),caps[5]),sr=Strict(read(6),caps[6]),cr=Strict(read(7),caps[7]);
        const auto pigments=textured?Pigments(Strict(read(8),caps[8]),plan,in):std::map<std::string,PigmentRow>{};
        Keys(w,{"schema","source_kind","source_sha256","nodes","surfaces"});Need(w.at("schema")=="fate.artist.generic-multisurface-source-witness.v1"&&w.at("source_kind")=="externally-measured"&&w.at("source_sha256")==in.source.sha256,"Exact measured source witness.");
        Keys(sm,{"schema","source_sha256","surfaces","semantic_groups"});Need(sm.at("schema")=="fate.artist.generic-multisurface-source-map.v2"&&sm.at("source_sha256")==in.source.sha256&&sm.at("semantic_groups")==pjson.at("semantic_groups"),"Exact source seam/semantic map pin.");
        Keys(em,{"schema","source_sha256","glb_sha256","witness_sha256","source_map_sha256","surfaces"});Need(em.at("schema")=="fate.artist.generic-multisurface-export-map.v2"&&em.at("source_sha256")==in.source.sha256&&em.at("glb_sha256")==in.glb.sha256&&em.at("witness_sha256")==in.witness.sha256&&em.at("source_map_sha256")==in.source_map.sha256,"Exact measured export map provenance.");
        const auto wn=WitnessNodes(w,plan);const auto ws=OwnerRows(w.at("surfaces"),plan.surfaces.size()),sms=OwnerRows(sm.at("surfaces"),plan.surfaces.size()),ems=OwnerRows(em.at("surfaces"),plan.surfaces.size());
        const auto& rawdoc=raw.doc;Arr(rawdoc.at("nodes"),wn.size(),wn.size());Arr(rawdoc.at("meshes"),plan.surfaces.size(),plan.surfaces.size());Arr(rawdoc.at("materials"),plan.surfaces.size(),plan.surfaces.size());Arr(rawdoc.at("skins"),1,plan.surfaces.size());Arr(rawdoc.at("accessors"),1,MaxOwners*7);Arr(rawdoc.at("bufferViews"),1,MaxOwners*(textured?8:7));if(textured){Arr(rawdoc.at("textures"),plan.surfaces.size(),plan.surfaces.size());Arr(rawdoc.at("images"),plan.surfaces.size(),plan.surfaces.size());Arr(rawdoc.at("samplers"),1,plan.surfaces.size());}
        auto asset=LoadSkinnedCharacterBytes(gb,error);if(!asset)return {};
        const auto node_count=wn.size();Need(asset->node_names.size()==node_count&&asset->node_parents.size()==node_count&&asset->bind_world.size()==node_count&&asset->bind_local.size()==node_count&&!asset->authored_vrm0_springs&&!asset->face_width_identity&&!asset->appearance_identity&&(textured?(asset->images.size()==plan.surfaces.size()&&asset->textures.size()==plan.surfaces.size()):(asset->images.empty()&&asset->textures.empty()))&&asset->expressions.empty()&&asset->garment_contacts.empty()&&asset->morph_delta_streams.empty(),"Exact native neutral no hidden extended feature.");
        const auto& d=raw.doc;const auto& nd=Arr(d.at("nodes"),node_count,node_count);std::map<std::string,U> id_to_node;std::map<std::string,std::string> name_to_id;for(const auto& [k,n]:wn)name_to_id.emplace(n.name,k);
        std::vector<std::string> node_ids;std::vector<std::optional<U>> parents(node_count);std::set<U> raw_roots;
        for(U i=0;i<node_count;++i){const auto& n=nd[i];Keys(n,{"name"},{"children","matrix","translation","rotation","scale","mesh","skin"});const auto name=Text(n.at("name"));const auto& id=name_to_id.at(name);
            Need(id_to_node.emplace(id,i).second&&asset->node_names[i]==name&&Near(asset->bind_local[i],Local(n))&&Rigid(asset->bind_world[i]),"Exact actual raw/native named node/local rest.");node_ids.push_back(id);
            const bool surface=wn.at(id).kind=="surface";Need(n.contains("mesh")==surface&&n.contains("skin")==surface,"Exact raw mesh/skin node ownership.");
            if(n.contains("children"))for(const auto& x:Arr(n.at("children"),0,MaxNodes)){const auto child=Int(x,U(node_count-1));Need(child!=i&&!parents[child],"Unique actual child ownership.");parents[child]=i;}}
        for(U i=0;i<node_count;++i){const auto& n=wn.at(node_ids[i]);Need(parents[i]==asset->node_parents[i]&&((parents[i]&&n.parent&&node_ids[*parents[i]]==*n.parent)||(!parents[i]&&!n.parent))&&Near(asset->bind_world[i],n.world)&&Product(parents[i]?asset->bind_world[*parents[i]]:I,asset->bind_local[i],asset->bind_world[i]),"Exact source/raw/native rest graph.");if(!parents[i])raw_roots.insert(i);}
        const auto& scene=Arr(d.at("scenes"),1,1)[0];Keys(scene,{"nodes"},{"name"});if(scene.contains("name"))(void)Text(scene.at("name"));const auto roots=UIntList(scene.at("nodes"),1,MaxNodes,U(node_count-1));Need(std::set<U>(roots.begin(),roots.end())==raw_roots&&roots.size()==raw_roots.size(),"Exact selected raw scene root closure.");
        const auto count=plan.surfaces.size();const auto& meshes=Arr(d.at("meshes"),count,count);const auto& mats=Arr(d.at("materials"),count,count);const auto& skins=Arr(d.at("skins"),1,count);
        Need(asset->primitives.size()==count&&asset->vertex_streams.size()==count&&asset->materials.size()==count&&asset->skins.size()==skins.size(),"Exact actual native mesh/stream/material/skin inventory.");
        RawStreams decoder(raw,textured);std::optional<TextureBindings> texture_bindings;if(textured)texture_bindings.emplace(raw,decoder,*asset,count);std::vector<std::vector<U>> palettes;std::vector<std::vector<CharacterMatrix>> inverse;Names all_deform;for(const auto& [k,_]:plan.bones)all_deform.insert(k);
        for(unsigned si=0;si<skins.size();++si){const auto& s=skins[si];Keys(s,{"joints","inverseBindMatrices"},{"skeleton","name"});if(s.contains("name"))(void)Text(s.at("name"));auto pal=UIntList(s.at("joints"),1,MaxNodes,U(node_count-1));std::set<U> unique;for(auto n:pal)Need(unique.insert(n).second&&all_deform.contains(node_ids[n]),"Actual unique deform palette, no structural promotion.");
            if(s.contains("skeleton")){const auto root=Int(s.at("skeleton"),U(node_count-1));for(auto n:pal){while(n!=root&&parents[n])n=*parents[n];Need(n==root,"Actual common skeleton ancestor.");}}
            auto ib=decoder.Floats<16>(decoder.Get(Int(s.at("inverseBindMatrices"),U(d.at("accessors").size()-1)),"MAT4",16,{5126},MaxNodes,"inverse-bind"));
            Need(ib.size()==pal.size()&&asset->skins[si].size()==pal.size(),"Exact native/raw inverse bind inventory.");for(std::size_t k=0;k<pal.size();++k)Need(Rigid(ib[k])&&asset->skins[si][k].node==pal[k]&&Near(asset->skins[si][k].inverse_bind,ib[k]),"Exact native actual palette/IBM.");palettes.push_back(std::move(pal));inverse.push_back(std::move(ib));}
        auto out=std::make_unique<CoreReview>();out->rig_node_=id_to_node.at(plan.rig);for(const auto& [k,_]:plan.bones)out->joints_.push_back({k,id_to_node.at(k)});out->groups_=plan.groups;
        std::set<U> mesh_seen,skin_seen,material_seen,primitive_seen,stream_seen;Names positive_all,palette_all;std::size_t total_v=0,total_i=0,total_witness_v=0,total_witness_i=0;
        for(const auto& s:plan.surfaces){
            const auto& sw=*ws.at(s.id);const auto& map=*sms.at(s.id);const auto& export_map=*ems.at(s.id);
            Keys(sw,{"id","node","palette","allowed","exclusive","material","vertices","triangles"});Keys(map,{"id","role","raw_vertex_count","seam_vertex_source_ids"});Keys(export_map,{"id","node_id","export_vertex_source_ids","export_vertex_witness_indices"});
            const auto allowed=Set(s.allowed);Need(sw.at("node")==s.node&&Set(Ids(sw.at("allowed"),MaxNodes))==allowed&&OptionalId(sw.at("exclusive"))==s.exclusive&&map.at("role")==s.role&&export_map.at("node_id")==s.node,"Exact planned owner/source/export row.");
            const auto node=id_to_node.at(s.node);const auto& n=nd[node];const auto mi=Int(n.at("mesh"),U(count-1)),si=Int(n.at("skin"),U(skins.size()-1));Need(mesh_seen.insert(mi).second,"Distinct raw mesh owner.");skin_seen.insert(si);
            Names pal;for(auto j:palettes[si])pal.insert(node_ids[j]);palette_all.insert(pal.begin(),pal.end());Need(pal==Set(Ids(sw.at("palette"),MaxNodes))&&std::ranges::includes(pal,allowed),"Exact actual owner palette.");for(std::size_t i=0;i<palettes[si].size();++i)Need(Product(asset->bind_world[palettes[si][i]],inverse[si][i],asset->bind_world[node]),"Actual inverse bind equals identity owner world.");
            const auto& mesh=meshes[mi];Keys(mesh,{"primitives"},{"name"});if(mesh.contains("name"))(void)Text(mesh.at("name"));const auto& prim=Arr(mesh.at("primitives"),1,1)[0];Keys(prim,{"attributes","indices","material"},{"mode"});Need(Int(prim.value("mode",J(4)),4)==4,"Indexed raw triangles only.");
            const auto mat_id=Int(prim.at("material"),U(count-1));Need(material_seen.insert(mat_id).second,"Distinct actual material owner.");const auto& mat=mats[mat_id];Keys(mat,{"name"},{"alphaMode","doubleSided","pbrMetallicRoughness"});Need(mat.at("name")==s.material&&mat.value("alphaMode",J("OPAQUE"))=="OPAQUE"&&(!mat.contains("doubleSided")||mat.at("doubleSided").is_boolean()),"Exact raw neutral opaque material.");
            const auto pbr=mat.value("pbrMetallicRoughness",J::object());
            if(textured){Keys(pbr,{"baseColorTexture"},{"baseColorFactor","metallicFactor","roughnessFactor"});Need(std::abs(Num(pbr.value("metallicFactor",J(1))))<=WeightEps&&std::abs(Num(pbr.value("roughnessFactor",J(1)))-.5)<=WeightEps,"Exact selected textured neutral material factors.");}
            else{Keys(pbr,{},{"baseColorFactor","metallicFactor","roughnessFactor"});Need(Num(pbr.value("metallicFactor",J(1)))==0&&Num(pbr.value("roughnessFactor",J(1)))==.5,"Exact selected neutral material factors.");}
            const auto rgba=Vec<4>(pbr.value("baseColorFactor",J::array({1,1,1,1})));const auto& wm=sw.at("material");Keys(wm,{"name","base_color"});Need(wm.at("name")==s.material&&Near(rgba,Vec<4>(wm.at("base_color")),WeightEps)&&rgba[3]==1.F&&std::ranges::all_of(rgba,[](float x){return x>=0&&x<=1;}),"Exact source/raw neutral RGBA.");
            if(textured){Need(wm.at("base_color")==J::array({1,1,1,1})&&Near(rgba,std::array{1.F,1.F,1.F,1.F},WeightEps),"Exact independently measured textured white base factor.");
                out->textures_.push_back(texture_bindings->Check(s,pigments.at(s.id),mat,pbr,mat_id));}
            const auto& attrs=prim.at("attributes");Keys(attrs,{"POSITION","NORMAL","TEXCOORD_0","JOINTS_0","WEIGHTS_0"});
            const auto acc=[&](std::string_view k){return Int(attrs.at(std::string(k)),U(d.at("accessors").size()-1));};
            const auto pos=decoder.Floats<3>(decoder.Get(acc("POSITION"),"VEC3",3,{5126},MaxVertices,"POSITION"),true),norm=decoder.Floats<3>(decoder.Get(acc("NORMAL"),"VEC3",3,{5126},MaxVertices,"NORMAL"));
            const auto uv=decoder.Floats<2>(decoder.Get(acc("TEXCOORD_0"),"VEC2",2,{5126},MaxVertices,"TEXCOORD_0"));
            const auto joints=decoder.UInts<4>(decoder.Get(acc("JOINTS_0"),"VEC4",4,{5121,5123},MaxVertices,"JOINTS_0"));
            const auto weights=decoder.Floats<4>(decoder.Get(acc("WEIGHTS_0"),"VEC4",4,{5126},MaxVertices,"WEIGHTS_0"));
            const auto index_rows=decoder.UInts<1>(decoder.Get(Int(prim.at("indices"),U(d.at("accessors").size()-1)),"SCALAR",1,{5121,5123,5125},MaxIndices,"indices"));std::vector<U> indices;for(auto x:index_rows)indices.push_back(x[0]);
            const auto nv=pos.size();Need(nv>=3&&norm.size()==nv&&uv.size()==nv&&joints.size()==nv&&weights.size()==nv&&indices.size()%3==0&&nv<=MaxVertices-total_v&&indices.size()<=MaxIndices-total_i,"Exact bounded raw streams.");total_v+=nv;total_i+=indices.size();
            std::vector<Weights> observed;std::vector<Corner> raw_corners;Names owner_positive;
            for(std::size_t i=0;i<nv;++i){Need(Unit(norm[i]),"Actual raw unit normal.");Weights named;double sum=0;for(unsigned k=0;k<4;++k){const auto j=joints[i][k];const auto v=weights[i][k];Need(j<palettes[si].size()&&v>=0&&v<=1,"Actual raw four slots/palette bounds.");sum+=v;if(v>0){const auto& id=node_ids[palettes[si][j]];Need(allowed.contains(id)&&named.emplace(id,v).second&&(!plan.exclusive.contains(id)||s.exclusive==id),"Raw positive owner domain without aliases.");owner_positive.insert(id);}}
                Need(std::abs(sum-1.)<=WeightEps&&(!s.exclusive||(named.size()==1&&named.contains(*s.exclusive)&&named.at(*s.exclusive)==1.F)),"Raw normalized/exclusive unit weights before native import.");observed.push_back(std::move(named));raw_corners.push_back(CornerOf(pos[i],norm[i],uv[i]));}
            Need(owner_positive==allowed,"Every allowed owner joint actually positive.");positive_all.insert(owner_positive.begin(),owner_positive.end());
            const auto& vv=Arr(sw.at("vertices"),3,MaxVertices),tt=Arr(sw.at("triangles"),1,MaxIndices/3);Need(vv.size()<=MaxVertices-total_witness_v&&tt.size()*3<=MaxIndices-total_witness_i&&tt.size()*3==indices.size(),"Exact witness aggregate/triangles.");total_witness_v+=vv.size();total_witness_i+=tt.size()*3;
            std::vector<Corner> corners;std::vector<Weights> witness_weights;for(const auto& v:vv){Keys(v,{"position","normal","uv","weights"});const auto p=Vec<3>(v.at("position"),true),n=Vec<3>(v.at("normal"),true);Need(Unit(n),"Source unit corner normal.");corners.push_back(CornerOf(p,n,Vec<2>(v.at("uv"),true)));witness_weights.push_back(ParseWeights(v.at("weights"),allowed,s.exclusive));}
            const auto raw_count=Int(map.at("raw_vertex_count"),MaxVertices);Need(raw_count>=3,"Actual raw owner source count.");const auto source_ids=UIntList(map.at("seam_vertex_source_ids"),vv.size(),vv.size(),raw_count-1);std::map<U,std::size_t> first;for(std::size_t i=0;i<source_ids.size();++i){auto [it,fresh]=first.emplace(source_ids[i],i);Need(fresh||(P(corners[i])==P(corners[it->second])&&witness_weights[i]==witness_weights[it->second]),"Conflicting raw source identity across measured seams.");}Need(first.size()==raw_count,"Complete raw vertex source identity coverage.");
            std::map<TriKey,Tri> lookup;std::set<U> used_witness;for(const auto& t:tt){Arr(t,3,3);const Tri tri{Int(t[0],U(vv.size()-1)),Int(t[1],U(vv.size()-1)),Int(t[2],U(vv.size()-1))};const TriKey key{corners[tri[0]],corners[tri[1]],corners[tri[2]]};Need(key[0]!=key[1]&&key[1]!=key[2]&&key[0]!=key[2]&&lookup.emplace(Cycle(key),tri).second,"Unambiguous source oriented triangle.");Triangle(P(key[0]),P(key[1]),P(key[2]));used_witness.insert(tri.begin(),tri.end());}Need(used_witness.size()==vv.size(),"No unused measured corner owner.");
            std::vector<U> export_raw(nv,UINT32_MAX),export_witness(nv,UINT32_MAX);std::set<TriKey> matched;
            for(std::size_t z=0;z<indices.size();z+=3){const Tri tri{indices[z],indices[z+1],indices[z+2]};for(auto j:tri)Need(j<nv,"Actual raw index bounds.");const TriKey key{raw_corners[tri[0]],raw_corners[tri[1]],raw_corners[tri[2]]};const auto cycle=Cycle(key);Need(key[0]!=key[1]&&key[1]!=key[2]&&key[0]!=key[2]&&lookup.contains(cycle)&&matched.insert(cycle).second,"Actual oriented raw source triangle/winding.");Triangle(P(key[0]),P(key[1]),P(key[2]));
                const auto src=lookup.at(cycle);for(unsigned k=0;k<3;++k){const auto j=tri[k];const auto it=std::ranges::find_if(src,[&](U i){return corners[i]==key[k];});Need(it!=src.end()&&SameWeights(observed[j],witness_weights[*it]),"Actual named weight/source corner correspondence.");const auto wi=*it,ri=source_ids[wi];Need((export_raw[j]==UINT32_MAX||export_raw[j]==ri)&&(export_witness[j]==UINT32_MAX||export_witness[j]==wi),"Actual export index aliases different source/seam identities.");export_raw[j]=ri;export_witness[j]=wi;}}
            Need(matched.size()==lookup.size()&&std::ranges::none_of(export_raw,[](U x){return x==UINT32_MAX;})&&std::set<U>(export_witness.begin(),export_witness.end()).size()==vv.size(),"Complete raw exported source/corner coverage.");
            Need(export_raw==UIntList(export_map.at("export_vertex_source_ids"),nv,nv,raw_count-1)&&export_witness==UIntList(export_map.at("export_vertex_witness_indices"),nv,nv,U(vv.size()-1)),"Independent actual exported-index source map mismatch.");
            const auto found=std::ranges::find(asset->primitives,node,&SkinnedPrimitive::node);Need(found!=asset->primitives.end(),"Exact actual native primitive owner.");const auto pi=U(found-asset->primitives.begin());
            Need(primitive_seen.insert(pi).second&&found->mesh==mi&&found->skin==si&&found->material==mat_id&&found->indices==indices&&found->morph_targets.empty()&&found->camera_morphs.empty()&&!found->has_shadow_bias&&found->vertex_stream<asset->vertex_streams.size()&&stream_seen.insert(found->vertex_stream).second,"Distinct exact native actual primitive/stream/material/skin binding.");
            const auto& nm=asset->materials[mat_id];Need(nm.name==s.material&&nm.alpha==CharacterMaterial::Alpha::Opaque&&(textured?nm.base_texture.has_value():!nm.base_texture)&&Near(nm.base_color,rgba,WeightEps)&&nm.face_layer==FaceLayerRole::None&&!nm.face_field&&!nm.camera_correction&&!nm.eye_overlay_stack,"Exact native neutral material identity.");
            const auto& native=asset->vertex_streams[found->vertex_stream];Need(native.size()==nv,"Exact native raw vertex count.");for(std::size_t i=0;i<nv;++i){const auto& v=native[i];Need(v.position==pos[i]&&v.normal&&Near(*v.normal,norm[i])&&v.uv0&&*v.uv0==uv[i]&&v.joints==joints[i]&&Near(v.weights,weights[i],WeightEps),"Exact native imported raw corner/four-slot stream.");const auto neutral=SkinPosition(v,asset->skins[si],asset->bind_world);Need(neutral&&Near(*neutral,pos[i]),"Actual neutral native indexed position from real IBM.");}
            out->owners_.push_back({s.id,s.node,s.role,node,pi,si,found->vertex_stream,mat_id,s.allowed,s.exclusive,raw_count,std::move(export_raw),std::move(export_witness)});
        }
        Need(mesh_seen.size()==count&&material_seen.size()==count&&primitive_seen.size()==count&&stream_seen.size()==count&&skin_seen.size()==skins.size()&&positive_all==all_deform&&palette_all==all_deform,"Complete exact no unowned native mesh/skin/positive deform node.");if(textured){texture_bindings->Finish();Need(out->textures_.size()==count,"Complete distinct actual pigment owners.");}decoder.Finish();
        if(textured)TexturedReceipt(sr,cr,in,*pigment,TextureReceipts(out->textures_),node_count,count,skins.size(),total_v,total_i);
        else Receipt(sr,cr,in,node_count,count,skins.size(),total_v,total_i);
        // Independent byte closure remains owner-local trusted quiescent;
        // native does not reopen Blender or infer an independent posed state.
        for(unsigned i=0;i<files.size();++i)(void)read(i,false);
#ifdef __linux__
        Need(Directory(stage)==stage_id&&Directory(cold)==cold_id,"Generic final stage/cold directory identity changed.");
#endif
        inventory();
        out->asset_=std::move(*asset);error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
}
Review::Ptr VerifyNativeGenericMultisurfaceReview(const NativeGenericMultisurfaceReviewInputs& in,std::string& error){
    try{
        auto core=VerifyGenericCore(in,nullptr,error);if(!core)return {};
        Need(core->textures_.empty()&&core->asset_.images.empty()&&core->asset_.textures.empty(),"Neutral public review never admits textured assets.");
        auto out=std::unique_ptr<Review>(new Review);out->inputs_=in;out->asset_=std::move(core->asset_);out->rig_node_=core->rig_node_;
        out->joints_=std::move(core->joints_);out->owners_=std::move(core->owners_);out->groups_=std::move(core->groups_);error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
TexturedReview::Ptr VerifyNativeGenericMultisurfaceTexturedReview(const NativeGenericMultisurfaceTexturedReviewInputs& in,std::string& error){
    try{
        auto core=VerifyGenericCore(in.common,&in.pigment_witness,error);if(!core)return {};
        Need(core->textures_.size()==core->owners_.size()&&!core->textures_.empty(),"Separate textured review requires complete actual pigment owners.");
        auto out=std::unique_ptr<TexturedReview>(new TexturedReview);out->inputs_=in;out->asset_=std::move(core->asset_);out->rig_node_=core->rig_node_;
        out->joints_=std::move(core->joints_);out->owners_=std::move(core->owners_);out->groups_=std::move(core->groups_);out->textures_=std::move(core->textures_);error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}

namespace {
using PoseReview=NativeGenericMultisurfacePoseReview;
constexpr double PoseWorldEps=2e-6,PosePositionEps=2e-6,MovementMinimum=.02;
using Position=std::array<float,3>;
double Distance(const Position& a,const Position& b){
    return std::hypot(double(a[0])-b[0],double(a[1])-b[1],double(a[2])-b[2]);
}
double MatrixError(const CharacterMatrix& a,const CharacterMatrix& b){
    double e=0;for(unsigned i=0;i<16;++i)e=std::max(e,std::abs(double(a[i])-b[i]));return e;
}
CharacterMatrix Multiply(const CharacterMatrix& a,const CharacterMatrix& b){
    CharacterMatrix c{};for(unsigned col=0;col<4;++col)for(unsigned row=0;row<4;++row){double x=0;for(unsigned k=0;k<4;++k)x+=double(a[4*k+row])*b[4*col+k];c[4*col+row]=float(x);}
    Need(Rigid(c),"Native explicit pose rigid product.");return c;
}
CharacterMatrix RigidInverse(const CharacterMatrix& m){
    Need(Rigid(m),"Independent measured parent world must be rigid.");
    CharacterMatrix v=I;for(unsigned col=0;col<3;++col)for(unsigned row=0;row<3;++row)v[4*col+row]=m[4*row+col];
    for(unsigned row=0;row<3;++row){double x=0;for(unsigned k=0;k<3;++k)x-=double(v[4*k+row])*m[12+k];v[12+row]=float(x);}
    Need(Rigid(v),"Independent measured parent inverse rigid.");return v;
}
CharacterMatrix MeasuredLocal(const std::vector<CharacterMatrix>& world,const std::vector<std::optional<U>>& parents,U node){
    return parents[node]?Multiply(RigidInverse(world[*parents[node]]),world[node]):world[node];
}
CharacterMatrix AxisRotation(const std::array<float,3>& axis,double degrees){
    const double x=axis[0],y=axis[1],z=axis[2],norm=std::hypot(x,y,z);
    Need(std::abs(norm*norm-1.)<=PosePositionEps&&degrees!=0&&std::abs(degrees)<=90,"Explicit bounded local unit axis/rotation.");
    // glTF imported local bone axes are the Blender bone-local axes:
    // source world matrices are C @ Blender bone world, hence the global
    // conversion cancels in relative locals. The independent authored
    // quaternion is a RIGHT local postmultiply, not a world-axis edit.
    const double h=degrees*std::numbers::pi_v<double>/360.,k=std::sin(h)/norm,w=std::cos(h);
    const double qx=x*k,qy=y*k,qz=z*k;
    CharacterMatrix m{float(1-2*(qy*qy+qz*qz)),float(2*(qx*qy+w*qz)),float(2*(qx*qz-w*qy)),0,
        float(2*(qx*qy-w*qz)),float(1-2*(qx*qx+qz*qz)),float(2*(qy*qz+w*qx)),0,
        float(2*(qx*qz+w*qy)),float(2*(qy*qz-w*qx)),float(1-2*(qx*qx+qy*qy)),0,0,0,0,1};
    Need(Rigid(m),"Native explicit local rotation rigid.");return m;
}
struct MeasuredState {
    std::vector<CharacterMatrix> world;
    std::map<std::string,std::vector<Position>> owners;
};
template<class Base> MeasuredState State(const J& j,const std::map<std::string,U>& nodes,const Base& base){
    Keys(j,{"world_by_node","positions_by_surface"});const auto& w=j.at("world_by_node");const auto& p=j.at("positions_by_surface");
    Need(w.is_object()&&w.size()==nodes.size()&&p.is_object()&&p.size()==base.Owners().size(),"Complete actual measured pose node/owner inventory.");
    MeasuredState out;out.world.resize(nodes.size());
    for(const auto& [id,index]:nodes){const auto m=Vec<16>(w.at(id),true);Need(Rigid(m),"Actual measured pose world rigid.");out.world.at(index)=m;}
    for(const auto& o:base.Owners()){auto& v=out.owners[o.id];for(const auto& x:Arr(p.at(o.id),o.raw_vertex_count,o.raw_vertex_count))v.push_back(Vec<3>(x,true));}
    return out;
}
void PoseFlags(const J& j){Flag(j,"actual_blender_evaluated",true);Flag(j,"source_restored",true);for(auto k:{"native_verified","stageable","signed","art_accepted"})Flag(j,k,false);}
void Lineage(const J& j,const NativeGenericMultisurfacePoseReviewInputs& in,bool all,const File* pigment){
    const auto& n=in.neutral;Need(j.at("source_sha256")==n.source.sha256&&j.at("plan_sha256")==n.plan.sha256&&j.at("stage_receipt_sha256")==n.stage_receipt.sha256&&j.at("cold_receipt_sha256")==n.cold_receipt.sha256,"Exact independent pose neutral source/plan/stage/cold lineage.");
    if(all)Need(j.at("pose_spec_sha256")==in.spec.sha256,"Exact independent pose spec/stock/witness/index-map lineage.");
    if(all||pigment)Need(j.at("glb_sha256")==n.glb.sha256&&j.at("source_witness_sha256")==n.witness.sha256&&j.at("source_map_sha256")==n.source_map.sha256&&j.at("actual_export_map_sha256")==n.export_map.sha256,"Exact independent pose spec/stock/witness/index-map lineage.");
    if(pigment)Need(j.at("pigment_witness_sha256")==pigment->sha256,"Exact same textured pigment witness lineage.");
}
// Keep the old exact key sets; only the distinct textured profile requires
// its extra fields. No JSON rewriting or neutral profile promotion.
void PoseKeys(const J& j,std::initializer_list<std::string_view> required,const File* pigment,bool spec=false){
    if(!pigment){Keys(j,required);return;}
    if(spec){
        Keys(j,required,{"glb_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256","pigment_witness_sha256"});
        for(auto k:{"glb_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256"})Need(j.contains(k),"Missing exact textured pose stock lineage field.");
    }else Keys(j,required,{"pigment_witness_sha256"});
    Need(j.contains("pigment_witness_sha256"),"Missing exact textured pigment witness lineage.");
}
template<class Base> struct PoseCore {
    typename Base::Ptr base;
    std::vector<PoseReview::OwnerEvidence> owners_;
    std::vector<CharacterMatrix> posed_world_;
    std::size_t protected_world_nodes_{},protected_raw_vertices_{},positive_mixed_raw_vertices_{},compared_export_vertices_{};
    double max_world_error_{},max_local_error_{},max_position_error_{},restored_native_world_error_{},restored_native_position_error_{};
};
template<class Base,class Factory> std::unique_ptr<PoseCore<Base>> VerifyPoseCore(const NativeGenericMultisurfacePoseReviewInputs& in,const File* pigment,Factory&& factory,std::string& error){
    try{
        const auto& n=in.neutral;std::vector<File> files{n.source,n.plan,n.glb,n.witness,n.source_map,n.export_map,n.stage_receipt,n.cold_receipt,in.spec,in.measured_pose,in.cold_pose_receipt};
        std::vector<std::size_t> caps{256*MiB,MiB,64*MiB,32*MiB,8*MiB,8*MiB,MiB,MiB,MiB,32*MiB,MiB};
        if(pigment){files.push_back(*pigment);caps.push_back(MiB);}
        std::vector<Identity> identities(files.size());std::set<std::pair<std::uintmax_t,std::uintmax_t>> unique;
        Need(in.spec.path.extension()==".json"&&in.measured_pose.path.filename()=="evaluated-pose.json"&&in.cold_pose_receipt.path.filename()=="evaluated-pose-receipt.json"&&in.measured_pose.path.parent_path()==in.cold_pose_receipt.path.parent_path(),"Exact explicit independent pose input/receipt paths.");
        const auto pose_dir=in.measured_pose.path.parent_path();
        const auto within=[](const fs::path& a,const fs::path& b){const auto q=a.lexically_relative(b);return a==b||(!q.empty()&&!q.has_root_path()&&*q.begin()!="..");};
        for(unsigned i=0;i<files.size();++i)if(i!=9&&i!=10)
            Need(!within(files[i].path,pose_dir)&&!within(pose_dir,files[i].path.parent_path()),"Independent pose output outside every source/spec tree.");
#ifdef __linux__
        const auto pose_dir_id=Directory(pose_dir),stage_dir_id=Directory(n.stage_receipt.path.parent_path()),cold_dir_id=Directory(n.cold_receipt.path.parent_path());
#else
        throw std::runtime_error("Owner-local generic pose review unavailable.");
#endif
        for(unsigned i=0;i<files.size();++i){Need(Pin(files[i].sha256),"Independent explicit pose file pin.");identities[i]=Preflight(files[i].path,caps[i]);Need(unique.emplace(identities[i].dev,identities[i].ino).second,"Aliased independent pose source/input file.");}
        const auto inventory=[&]{Names expected{"evaluated-pose.json","evaluated-pose-receipt.json"};for(const auto& e:fs::directory_iterator(pose_dir))Need(expected.erase(e.path().filename().string())==1,"Unexpected independent pose output member.");Need(expected.empty(),"Incomplete independent pose output.");};
        const auto base_inventory=[&]{
            Names stage_names{"character.glb","source-witness.json","source-map.json","actual-export-map.json","stage-receipt.json"},cold_names{"cold-receipt.json"};
            if(pigment)stage_names.insert("pigment-witness.json");
            for(const auto& e:fs::directory_iterator(n.stage_receipt.path.parent_path()))Need(stage_names.erase(e.path().filename().string())==1,"Unexpected neutral stage member during pose review.");
            for(const auto& e:fs::directory_iterator(n.cold_receipt.path.parent_path()))Need(cold_names.erase(e.path().filename().string())==1,"Unexpected neutral cold member during pose review.");
            Need(stage_names.empty()&&cold_names.empty(),"Incomplete neutral stage/cold inventory during pose review.");};
        inventory();base_inventory();const auto read=[&](unsigned i,bool retain=true){return Read(files[i],caps[i],identities[i],retain);};
        auto base=factory();if(!base)return {};
        const auto plan=ParsePlan(Strict(read(1),caps[1]),pigment!=nullptr);const auto& a=base->Asset();const auto count=a.node_names.size();
        std::map<std::string,U> nodes{{plan.rig,base->RigNode()}},bones;
        for(const auto& b:base->Joints()){Need(nodes.emplace(b.id,b.node).second&&bones.emplace(b.id,b.node).second,"Exact stable native deform pose IDs.");}
        for(const auto& o:base->Owners())Need(nodes.emplace(o.node_id,o.node).second,"Exact stable native surface pose IDs.");
        Need(nodes.size()==count,"Complete actual native stable pose node inventory.");
        const auto spec=Strict(read(8),caps[8]);PoseKeys(spec,{"schema","source_sha256","plan_sha256","stage_receipt_sha256","cold_receipt_sha256","rotations","required_moving_owners","require_mixed_positive"},pigment,true);
        Need(spec.at("schema")== (pigment?"fate.artist.generic-multisurface-textured-pose-selection.v2":"fate.artist.generic-multisurface-pose-selection.v2"),"Separate explicit local pose spec.");Lineage(spec,in,false,pigment);
        std::map<U,CharacterMatrix> rotations;
        for(const auto& r:Arr(spec.at("rotations"),1,std::min<std::size_t>(8,bones.size()))){Keys(r,{"bone_id","local_axis","degrees"});const auto id=Text(r.at("bone_id"),true);const auto& axis=r.at("local_axis");Arr(axis,3,3);double axis_square=0;for(const auto& x:axis){const auto v=Num(x);axis_square+=v*v;}Need(std::abs(axis_square-1.)<=PosePositionEps,"Explicit source local unit axis.");
            Need(bones.contains(id)&&rotations.emplace(bones.at(id),AxisRotation(Vec<3>(axis),Num(r.at("degrees")))).second,"Unique explicit existing deform rotation.");}
        const auto required=Set(Ids(spec.at("required_moving_owners"),base->Owners().size()));Names owners;for(const auto& o:base->Owners())owners.insert(o.id);Need(std::ranges::includes(owners,required)&&spec.at("require_mixed_positive").is_boolean(),"Explicit actual owner/mixed pose requirements.");
        const bool mixed_required=spec.at("require_mixed_positive").template get<bool>();
        const auto payload=Strict(read(9),caps[9]),receipt=Strict(read(10),caps[10]);
        PoseKeys(payload,{"schema","source_sha256","plan_sha256","stage_receipt_sha256","cold_receipt_sha256","pose_spec_sha256","glb_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256","rotations","required_moving_owners","require_mixed_positive","neutral","posed","restored_neutral","movement","actual_blender_evaluated","source_restored","native_verified","stageable","signed","art_accepted"},pigment);
        PoseKeys(receipt,{"schema","source_sha256","plan_sha256","stage_receipt_sha256","cold_receipt_sha256","pose_spec_sha256","glb_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256","evaluated_pose_sha256","movement","independent_cold_source_witness_exact","actual_blender_evaluated","source_restored","native_verified","stageable","signed","art_accepted"},pigment);
        Need(payload.at("schema")== (pigment?"fate.artist.generic-multisurface-textured-evaluated-pose.v2":"fate.artist.generic-multisurface-evaluated-pose.v2")&&receipt.at("schema")== (pigment?"fate.artist.generic-multisurface-textured-evaluated-pose-receipt.v2":"fate.artist.generic-multisurface-evaluated-pose-receipt.v2")&&receipt.at("evaluated_pose_sha256")==in.measured_pose.sha256&&payload.at("rotations")==spec.at("rotations")&&payload.at("required_moving_owners")==spec.at("required_moving_owners")&&payload.at("require_mixed_positive")==spec.at("require_mixed_positive")&&payload.at("movement")==receipt.at("movement"),"Exact separately authored pose spec/witness/cold receipt binding.");
        Lineage(payload,in,true,pigment);Lineage(receipt,in,true,pigment);PoseFlags(payload);PoseFlags(receipt);Flag(receipt,"independent_cold_source_witness_exact",true);
        const auto neutral=State(payload.at("neutral"),nodes,*base),posed=State(payload.at("posed"),nodes,*base),restored=State(payload.at("restored_neutral"),nodes,*base);
        // Preserve the exact native neutral matrices for unrelated nodes.
        // Derive affected descendants independently from actual native parent
        // links, then recompute only those worlds from actual bind locals.
        std::vector<bool> affected(count),ready(count);for(U i=0;i<count;++i){auto j=std::optional<U>{i};while(j){if(rotations.contains(*j)){affected[i]=true;break;}j=a.node_parents[*j];}}
        auto local=a.bind_local;auto world=a.bind_world;
        for(const auto& [node,r]:rotations)local[node]=Multiply(local[node],r);
        for(U i=0;i<count;++i)ready[i]=!affected[i];
        for(std::size_t pass=0;pass<count;++pass){bool advanced=false;for(U i=0;i<count;++i)if(!ready[i]&&(!a.node_parents[i]||ready[*a.node_parents[i]])){world[i]=Multiply(a.node_parents[i]?world[*a.node_parents[i]]:I,local[i]);ready[i]=true;advanced=true;}if(!advanced)break;}
        Need(std::ranges::all_of(ready,[](bool v){return v;}),"Complete actual affected native pose graph propagation.");
        auto out=std::make_unique<PoseCore<Base>>();double dcc_restore_world=0,dcc_restore_position=0;
        for(U i=0;i<count;++i){
            const auto e0=MatrixError(a.bind_world[i],neutral.world[i]),e1=MatrixError(world[i],posed.world[i]);out->max_world_error_=std::max({out->max_world_error_,e0,e1});
            Need(e0<=PoseWorldEps&&e1<=PoseWorldEps,"Independent actual measured world differs from native local-rotation propagation.");
            // Source measured matrices are independent actual DCC worlds.
            // Their relative locals are reconstructed from the measured
            // parent inverse, not from the authored requested rotation.
            const auto dl0=MeasuredLocal(neutral.world,a.node_parents,i),dl1=MeasuredLocal(posed.world,a.node_parents,i),dl2=MeasuredLocal(restored.world,a.node_parents,i);
            const auto l0=MatrixError(a.bind_local[i],dl0),l1=MatrixError(local[i],dl1),l2=MatrixError(a.bind_local[i],dl2);
            out->max_local_error_=std::max({out->max_local_error_,l0,l1,l2});
            Need(l0<=PoseWorldEps&&l1<=PoseWorldEps&&l2<=PoseWorldEps,"Independent actual measured relative local differs from native neutral/posed/restored local.");
            if(!rotations.contains(i))Need(local[i]==a.bind_local[i],"Unselected native local matrix must remain exact.");
            if(!affected[i]){Need(world[i]==a.bind_world[i]&&posed.world[i]==neutral.world[i],"Exact protected unrelated native/DCC world matrices.");++out->protected_world_nodes_;}
            dcc_restore_world=std::max(dcc_restore_world,MatrixError(neutral.world[i],restored.world[i]));
        }
        Need(out->protected_world_nodes_>0&&dcc_restore_world<=PosePositionEps,"Actual protected world and independent DCC restore.");
        // Actual indexed SkinPosition at each export vertex, then independently
        // resolve the measured raw owner vertex by the verified source map.
        struct LocalRows{std::vector<Position> neutral,posed;std::vector<bool> used,affected,mixed;};
        std::map<std::string,LocalRows> natives;
        const auto& movement=payload.at("movement");Keys(movement,{"protected_world_nodes","protected_raw_vertices","positive_mixed_raw_vertices","restored_neutral_world_max","restored_neutral_position_max","minimum_required_movement_m","owners"});
        Need(Num(movement.at("minimum_required_movement_m"))==MovementMinimum&&movement.at("owners").is_object()&&movement.at("owners").size()==base->Owners().size(),"Exact unchanged DCC positive movement threshold/owner inventory.");
        for(const auto& o:base->Owners()){
            const auto& stream=a.vertex_streams.at(o.vertex_stream);const auto& skin=a.skins.at(o.skin);Need(stream.size()==o.export_vertex_source_ids.size(),"Exact native export-index pose map coverage.");
            auto& rows=natives[o.id];rows.neutral.resize(o.raw_vertex_count);rows.posed.resize(o.raw_vertex_count);rows.used.resize(o.raw_vertex_count);rows.affected.resize(o.raw_vertex_count);rows.mixed.resize(o.raw_vertex_count);
            const auto& d0=neutral.owners.at(o.id),d1=posed.owners.at(o.id),d2=restored.owners.at(o.id);
            for(std::size_t i=0;i<stream.size();++i){const auto& v=stream[i];const auto id=o.export_vertex_source_ids[i];Need(id<o.raw_vertex_count,"Actual exported source raw pose ID bounds.");
                const auto p0=SkinPosition(v,skin,a.bind_world),p1=SkinPosition(v,skin,world);Need(p0&&p1,"Actual native neutral/posed indexed SkinPosition.");
                const auto e0=Distance(*p0,d0[id]),e1=Distance(*p1,d1[id]);out->max_position_error_=std::max({out->max_position_error_,e0,e1});Need(e0<=PosePositionEps&&e1<=PosePositionEps,"Independent actual DCC raw owner position differs from native exported-index SkinPosition.");
                bool moves=false;unsigned positive=0;for(unsigned k=0;k<4;++k)if(v.weights[k]>0){moves|=affected[skin.at(v.joints[k]).node];++positive;}
                const bool mixed=positive>1;if(rows.used[id])Need(rows.neutral[id]==*p0&&rows.posed[id]==*p1&&rows.affected[id]==moves&&rows.mixed[id]==mixed,"Exact native UV seam copies resolve same raw pose and owner domain.");
                else{rows.used[id]=true;rows.neutral[id]=*p0;rows.posed[id]=*p1;rows.affected[id]=moves;rows.mixed[id]=mixed;}++out->compared_export_vertices_;
            }
            Need(std::ranges::all_of(rows.used,[](bool x){return x;}),"Complete measured raw owner pose IDs, no omitted source vertex.");
            PoseReview::OwnerEvidence e;e.id=o.id;e.raw_vertices=o.raw_vertex_count;double dcc_max=0;unsigned dcc_positive=0,dcc_mixed=0;
            for(std::size_t i=0;i<o.raw_vertex_count;++i){
                const auto dd=Distance(d0[i],d1[i]),nd=Distance(rows.neutral[i],rows.posed[i]);dcc_max=std::max(dcc_max,dd);e.max_displacement_m=std::max(e.max_displacement_m,nd);dcc_restore_position=std::max(dcc_restore_position,Distance(d0[i],d2[i]));
                if(!rows.affected[i]){Need(d0[i]==d1[i]&&rows.neutral[i]==rows.posed[i],"Exact protected unrelated raw owner vertex.");++e.protected_raw_vertices;}
                else{++e.affected_raw_vertices;if(nd>MovementMinimum){++e.positive_raw_vertices;e.positive_mixed_raw_vertices+=rows.mixed[i];}if(dd>MovementMinimum){++dcc_positive;dcc_mixed+=rows.mixed[i];}}
            }
            Need(e.positive_raw_vertices==dcc_positive&&e.positive_mixed_raw_vertices==dcc_mixed&&std::abs(e.max_displacement_m-dcc_max)<=2*PosePositionEps,"Native and independent DCC actual positive/mixed owner movement agreement.");
            Need(!required.contains(o.id)||e.positive_raw_vertices>0,"Actual required owner movement above unchanged threshold.");
            const auto& r=movement.at("owners").at(o.id);Keys(r,{"raw_vertices","protected_raw_vertices","affected_raw_vertices","positive_raw_vertices","positive_mixed_raw_vertices","max_displacement_m"});
            Need(Int(r.at("raw_vertices"),MaxVertices)==e.raw_vertices&&Int(r.at("protected_raw_vertices"),MaxVertices)==e.protected_raw_vertices&&Int(r.at("affected_raw_vertices"),MaxVertices)==e.affected_raw_vertices&&Int(r.at("positive_raw_vertices"),MaxVertices)==dcc_positive&&Int(r.at("positive_mixed_raw_vertices"),MaxVertices)==dcc_mixed&&std::abs(Num(r.at("max_displacement_m"))-dcc_max)<=1e-10,"Exact independent DCC owner movement receipt recomputed from witness.");
            out->protected_raw_vertices_+=e.protected_raw_vertices;out->positive_mixed_raw_vertices_+=e.positive_mixed_raw_vertices;out->owners_.push_back(e);
        }
        Need(out->protected_raw_vertices_>0&&(!mixed_required||out->positive_mixed_raw_vertices_>0)&&dcc_restore_position<=PosePositionEps,"Actual protected/mixed raw and DCC restored positions.");
        Need(Int(movement.at("protected_world_nodes"),MaxNodes)==out->protected_world_nodes_&&Int(movement.at("protected_raw_vertices"),MaxVertices)==out->protected_raw_vertices_&&Int(movement.at("positive_mixed_raw_vertices"),MaxVertices)==out->positive_mixed_raw_vertices_&&std::abs(Num(movement.at("restored_neutral_world_max"))-dcc_restore_world)<=1e-10&&std::abs(Num(movement.at("restored_neutral_position_max"))-dcc_restore_position)<=1e-10,"Exact actual DCC movement/restoration receipt recomputed.");
        // This pure validation owns its temporary pose. Explicitly reset
        // local/world arrays, then skin every indexed vertex again; no
        // runtime mutable pose state or animation playback is implied.
        if(pigment)out->posed_world_=world; // immutable validated static value, not runtime authority
        local=a.bind_local;world=a.bind_world;
        for(U i=0;i<count;++i){Need(local[i]==a.bind_local[i]&&world[i]==a.bind_world[i],"Exact native neutral local/world reset.");out->restored_native_world_error_=std::max(out->restored_native_world_error_,MatrixError(world[i],a.bind_world[i]));Need(MatrixError(world[i],restored.world[i])<=PoseWorldEps,"Native reset/independent restored world agreement.");}
        for(const auto& o:base->Owners()){const auto& stream=a.vertex_streams[o.vertex_stream];const auto& skin=a.skins[o.skin];const auto& rows=natives.at(o.id);const auto& d=restored.owners.at(o.id);for(std::size_t i=0;i<stream.size();++i){const auto id=o.export_vertex_source_ids[i];const auto result=SkinPosition(stream[i],skin,world);Need(result&&*result==rows.neutral[id]&&Distance(*result,d[id])<=PosePositionEps,"Exact native restored indexed raw pose and DCC restored agreement.");out->restored_native_position_error_=std::max(out->restored_native_position_error_,Distance(*result,rows.neutral[id]));}}
        for(unsigned i=0;i<files.size();++i)(void)read(i,false);
#ifdef __linux__
        Need(Directory(pose_dir)==pose_dir_id&&Directory(n.stage_receipt.path.parent_path())==stage_dir_id&&Directory(n.cold_receipt.path.parent_path())==cold_dir_id,"Independent final pose/neutral directory identity changed.");
#endif
        inventory();base_inventory();out->base=std::move(base);error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
}
PoseReview::Ptr VerifyNativeGenericMultisurfacePoseReview(const NativeGenericMultisurfacePoseReviewInputs& in,std::string& error){
    try{
        auto core=VerifyPoseCore<Review>(in,nullptr,[&]{return VerifyNativeGenericMultisurfaceReview(in.neutral,error);},error);if(!core)return {};
        auto out=std::unique_ptr<PoseReview>(new PoseReview);out->inputs_=in;out->neutral_=std::move(core->base);
        out->owners_=std::move(core->owners_);out->protected_world_nodes_=core->protected_world_nodes_;out->protected_raw_vertices_=core->protected_raw_vertices_;
        out->positive_mixed_raw_vertices_=core->positive_mixed_raw_vertices_;out->compared_export_vertices_=core->compared_export_vertices_;
        out->max_world_error_=core->max_world_error_;out->max_local_error_=core->max_local_error_;out->max_position_error_=core->max_position_error_;
        out->restored_native_world_error_=core->restored_native_world_error_;out->restored_native_position_error_=core->restored_native_position_error_;
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
using TexturedPoseReview=NativeGenericMultisurfaceTexturedPoseReview;
TexturedPoseReview::Ptr VerifyNativeGenericMultisurfaceTexturedPoseReview(const NativeGenericMultisurfaceTexturedPoseReviewInputs& in,std::string& error){
    try{
        const NativeGenericMultisurfacePoseReviewInputs shared{in.textured.common,in.spec,in.measured_pose,in.cold_pose_receipt};
        auto core=VerifyPoseCore<TexturedReview>(shared,&in.textured.pigment_witness,[&]{return VerifyNativeGenericMultisurfaceTexturedReview(in.textured,error);},error);if(!core)return {};
        auto out=std::unique_ptr<TexturedPoseReview>(new TexturedPoseReview);out->inputs_=in;out->textured_=std::move(core->base);
        out->posed_world_=std::move(core->posed_world_);out->owners_=std::move(core->owners_);out->protected_world_nodes_=core->protected_world_nodes_;out->protected_raw_vertices_=core->protected_raw_vertices_;
        out->positive_mixed_raw_vertices_=core->positive_mixed_raw_vertices_;out->compared_export_vertices_=core->compared_export_vertices_;
        out->max_world_error_=core->max_world_error_;out->max_local_error_=core->max_local_error_;out->max_position_error_=core->max_position_error_;
        out->restored_native_world_error_=core->restored_native_world_error_;out->restored_native_position_error_=core->restored_native_position_error_;
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
