#include "native_generic_multisurface_review.h"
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
using Review=NativeGenericMultisurfaceReview;using U=std::uint32_t;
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
    explicit RawGlb(std::string_view raw){Need(raw.size()>=28&&raw.size()<=64*MiB&&RawUInt(raw,0,4)==0x46546c67&&RawUInt(raw,4,4)==2&&RawUInt(raw,8,4)==raw.size()&&RawUInt(raw,16,4)==0x4e4f534a,"Exact bounded generic GLB header.");const auto n=RawUInt(raw,12,4);Need(n>0&&n%4==0&&n<=raw.size()-28&&RawUInt(raw,24+n,4)==0x004e4942&&RawUInt(raw,20+n,4)==raw.size()-28-n,"Exact generic GLB chunks.");doc=Strict(raw.substr(20,n),64*MiB);bin=raw.substr(28+n);
        Keys(doc,{"asset","scene","scenes","nodes","meshes","skins","materials","buffers","bufferViews","accessors"});const auto& a=doc.at("asset");Keys(a,{"version"},{"generator","copyright"});Need(a.at("version")=="2.0"&&doc.at("scene").is_number_integer()&&doc.at("scene")==0,"Exact generic stock asset/scene.");for(auto k:{"generator","copyright"})if(a.contains(k))(void)Text(a.at(k));
        const auto& b=Arr(doc.at("buffers"),1,1)[0];Keys(b,{"byteLength"});length=Int(b.at("byteLength"),U(bin.size()));Need(length>0&&bin.size()-length<=3&&std::ranges::all_of(bin.substr(length),[](char x){return x==0;}),"Exact generic embedded BIN padding.");}
};
class RawStreams{
public:
    explicit RawStreams(const RawGlb& g):g_(g){Arr(g.doc.at("accessors"),1,MaxOwners*7);Arr(g.doc.at("bufferViews"),1,MaxOwners*7);}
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
    void Finish(){Need(access_.size()==g_.doc.at("accessors").size()&&views_.size()==g_.doc.at("bufferViews").size(),"No hidden unused generic raw accessor/view.");std::vector<std::pair<std::size_t,std::size_t>> r;for(auto [_,q]:ranges_)r.push_back(q);std::ranges::sort(r);std::size_t end=0;for(auto [a,b]:r){Need(a>=end&&a-end<=3&&std::ranges::all_of(g_.bin.substr(end,a-end),[](char x){return x==0;}),"No overlapping/unconsumed raw generic payload.");end=b;}Need(g_.length>=end&&g_.length-end<=3&&std::ranges::all_of(g_.bin.substr(end),[](char x){return x==0;}),"Exact raw generic payload end.");}
private:
    template<class T,std::size_t N>void Extents(const std::vector<std::array<T,N>>& out,const J& a,bool pos){Need(!pos||(a.contains("min")&&a.contains("max")),"Raw POSITION bounds required.");for(auto k:{"min","max"})if(a.contains(k)){Arr(a.at(k),N,N);for(unsigned i=0;i<N;++i){T v=out[0][i];for(const auto& x:out)v=std::string_view(k)=="min"?std::min(v,x[i]):std::max(v,x[i]);Need(std::abs(Num(a.at(k)[i])-double(v))<=Eps,"Exact raw generic accessor bounds.");}}}
    const RawGlb& g_;std::map<U,std::string> access_;std::map<U,U> views_;std::map<U,std::pair<std::size_t,std::size_t>> ranges_;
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
struct PlanSurface{std::string id,node,object,role,material;std::vector<std::string> allowed;std::optional<std::string> exclusive;};
struct Plan {std::string rig,rig_name;std::map<std::string,std::string> bones;std::vector<PlanSurface> surfaces;std::vector<Review::SemanticGroup> groups;Names exclusive;};
Plan ParsePlan(const J& p){Keys(p,{"schema","rig","bones","surfaces","semantic_groups"});Need(p.at("schema")=="fate.artist.generic-deform-rig.v2","Separate generic V2 plan only.");Plan out;const auto& r=p.at("rig");Keys(r,{"id","object"});out.rig=Text(r.at("id"),true);out.rig_name=Text(r.at("object"));Names ids{out.rig},names{out.rig_name},roles,materials;
    for(const auto& b:Arr(p.at("bones"),1,MaxNodes-3)){Keys(b,{"id","bone"});auto id=Text(b.at("id"),true),name=Text(b.at("bone"));Need(ids.insert(id).second&&names.insert(name).second,"Unique explicit deform IDs/names.");out.bones.emplace(id,name);}
    for(const auto& s:Arr(p.at("surfaces"),2,MaxOwners)){Keys(s,{"id","node_id","object","role","material","allowed_bones","exclusive_bone"});PlanSurface x{Text(s.at("id"),true),Text(s.at("node_id"),true),Text(s.at("object")),Text(s.at("role"),true),Text(s.at("material")),Ids(s.at("allowed_bones"),out.bones.size()),OptionalId(s.at("exclusive_bone"))};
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
void Receipt(const J& stage,const J& cold,const NativeGenericMultisurfaceReviewInputs& in,std::size_t nodes,std::size_t surfaces,std::size_t skins,std::size_t vertices,std::size_t indices){
    Keys(stage,{"schema","source_blend_sha256","plan_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256","proof","source_unchanged","strict_stock_raw_pass","native_verified","signed","stageable","art_accepted"});
    Keys(cold,{"schema","source_blend_sha256","plan_sha256","source_witness_sha256","source_map_sha256","actual_export_map_sha256","proof","exact_cold_review","stage_receipt_sha256","native_verified","signed","stageable","art_accepted"});
    for(const auto* r:{&stage,&cold}){Need(r->at("schema")=="fate.artist.generic-deform-rig.v2"&&r->at("source_blend_sha256")==in.source.sha256&&r->at("plan_sha256")==in.plan.sha256&&r->at("source_witness_sha256")==in.witness.sha256&&r->at("source_map_sha256")==in.source_map.sha256&&r->at("actual_export_map_sha256")==in.export_map.sha256,"Exact generic stage/cold independent source pins.");for(auto k:{"native_verified","signed","stageable","art_accepted"})Flag(*r,k,false);}
    Flag(stage,"source_unchanged",true);Flag(stage,"strict_stock_raw_pass",true);Flag(cold,"exact_cold_review",true);Need(cold.at("stage_receipt_sha256")==in.stage_receipt.sha256&&cold.at("proof")==stage.at("proof"),"Exact independent cold review stage/proof pin.");
    const auto& p=stage.at("proof");Keys(p,{"schema","glb_sha256","witness_sha256","source_sha256","source_kind","nodes","surfaces","skins","vertices","triangles","corner_matches","raw_source_witness_matched","native_import_verified","blender_verified","signed","production_admitted","art_accepted"});
    Need(p.at("schema")=="fate.generic-multisurface-raw-comparison.v1"&&p.at("glb_sha256")==in.glb.sha256&&p.at("witness_sha256")==in.witness.sha256&&p.at("source_sha256")==in.source.sha256&&p.at("source_kind")=="externally-measured"&&Int(p.at("nodes"),MaxNodes)==nodes&&Int(p.at("surfaces"),MaxOwners)==surfaces&&Int(p.at("skins"),MaxOwners)==skins&&Int(p.at("vertices"),MaxVertices)==vertices&&Int(p.at("triangles"),MaxIndices/3)==indices/3&&Int(p.at("corner_matches"),MaxIndices)==indices,"Exact independently observed generic raw inventory/receipt.");
    Flag(p,"raw_source_witness_matched",true);for(auto k:{"native_import_verified","blender_verified","signed","production_admitted","art_accepted"})Flag(p,k,false);
}
}
Review::Ptr VerifyNativeGenericMultisurfaceReview(const NativeGenericMultisurfaceReviewInputs& in,std::string& error){
    try{
        const std::array<File,8> files{in.source,in.plan,in.glb,in.witness,in.source_map,in.export_map,in.stage_receipt,in.cold_receipt};
        constexpr std::array<std::size_t,8> caps{256*MiB,MiB,64*MiB,32*MiB,8*MiB,8*MiB,MiB,MiB};std::array<Identity,8> identities{};
        constexpr std::array<std::string_view,8> names{"","", "character.glb","source-witness.json","source-map.json","actual-export-map.json","stage-receipt.json","cold-receipt.json"};
        Need(in.source.path.extension()==".blend"&&in.plan.path.extension()==".json","Explicit saved Blender and plan files.");
        const auto stage=in.stage_receipt.path.parent_path(),cold=in.cold_receipt.path.parent_path();
        Need(stage!=cold,"Distinct actual stage and cold trees.");for(unsigned i=2;i<=6;++i)Need(files[i].path.parent_path()==stage&&files[i].path.filename()==names[i],"Exact stage member location/name.");Need(in.cold_receipt.path.filename()==names[7],"Exact cold receipt filename.");
        const auto within=[](const fs::path& a,const fs::path& b){const auto r=a.lexically_relative(b);return a==b||(!r.empty()&&!r.has_root_path()&&*r.begin()!="..");};
        Need(!within(stage,cold)&&!within(cold,stage),"Separate stage/cold trees.");
        for(unsigned i=0;i<2;++i)for(const auto& d:{stage,cold})Need(!within(files[i].path,d)&&!within(d,files[i].path.parent_path()),"Separate source/plan and output trees.");
        const auto inventory=[&]{Names a{"character.glb","source-witness.json","source-map.json","actual-export-map.json","stage-receipt.json"},b{"cold-receipt.json"};for(const auto& e:fs::directory_iterator(stage))Need(a.erase(e.path().filename().string())==1,"Unexpected stage member.");for(const auto& e:fs::directory_iterator(cold))Need(b.erase(e.path().filename().string())==1,"Unexpected cold member.");Need(a.empty()&&b.empty(),"Incomplete stage/cold inventory.");};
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
        (void)read(0,false);const auto pjson=Strict(read(1),caps[1]);const auto plan=ParsePlan(pjson);
        const auto gb=read(2);const RawGlb raw(gb);const auto w=Strict(read(3),caps[3]),sm=Strict(read(4),caps[4]),em=Strict(read(5),caps[5]),sr=Strict(read(6),caps[6]),cr=Strict(read(7),caps[7]);
        Keys(w,{"schema","source_kind","source_sha256","nodes","surfaces"});Need(w.at("schema")=="fate.artist.generic-multisurface-source-witness.v1"&&w.at("source_kind")=="externally-measured"&&w.at("source_sha256")==in.source.sha256,"Exact measured source witness.");
        Keys(sm,{"schema","source_sha256","surfaces","semantic_groups"});Need(sm.at("schema")=="fate.artist.generic-multisurface-source-map.v2"&&sm.at("source_sha256")==in.source.sha256&&sm.at("semantic_groups")==pjson.at("semantic_groups"),"Exact source seam/semantic map pin.");
        Keys(em,{"schema","source_sha256","glb_sha256","witness_sha256","source_map_sha256","surfaces"});Need(em.at("schema")=="fate.artist.generic-multisurface-export-map.v2"&&em.at("source_sha256")==in.source.sha256&&em.at("glb_sha256")==in.glb.sha256&&em.at("witness_sha256")==in.witness.sha256&&em.at("source_map_sha256")==in.source_map.sha256,"Exact measured export map provenance.");
        const auto wn=WitnessNodes(w,plan);const auto ws=OwnerRows(w.at("surfaces"),plan.surfaces.size()),sms=OwnerRows(sm.at("surfaces"),plan.surfaces.size()),ems=OwnerRows(em.at("surfaces"),plan.surfaces.size());
        const auto& rawdoc=raw.doc;Arr(rawdoc.at("nodes"),wn.size(),wn.size());Arr(rawdoc.at("meshes"),plan.surfaces.size(),plan.surfaces.size());Arr(rawdoc.at("materials"),plan.surfaces.size(),plan.surfaces.size());Arr(rawdoc.at("skins"),1,plan.surfaces.size());Arr(rawdoc.at("accessors"),1,MaxOwners*7);Arr(rawdoc.at("bufferViews"),1,MaxOwners*7);
        auto asset=LoadSkinnedCharacterBytes(gb,error);if(!asset)return {};
        const auto node_count=wn.size();Need(asset->node_names.size()==node_count&&asset->node_parents.size()==node_count&&asset->bind_world.size()==node_count&&asset->bind_local.size()==node_count&&!asset->authored_vrm0_springs&&!asset->face_width_identity&&!asset->appearance_identity&&asset->images.empty()&&asset->textures.empty()&&asset->expressions.empty()&&asset->garment_contacts.empty()&&asset->morph_delta_streams.empty(),"Exact native neutral no hidden extended feature.");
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
        RawStreams decoder(raw);std::vector<std::vector<U>> palettes;std::vector<std::vector<CharacterMatrix>> inverse;Names all_deform;for(const auto& [k,_]:plan.bones)all_deform.insert(k);
        for(unsigned si=0;si<skins.size();++si){const auto& s=skins[si];Keys(s,{"joints","inverseBindMatrices"},{"skeleton","name"});if(s.contains("name"))(void)Text(s.at("name"));auto pal=UIntList(s.at("joints"),1,MaxNodes,U(node_count-1));std::set<U> unique;for(auto n:pal)Need(unique.insert(n).second&&all_deform.contains(node_ids[n]),"Actual unique deform palette, no structural promotion.");
            if(s.contains("skeleton")){const auto root=Int(s.at("skeleton"),U(node_count-1));for(auto n:pal){while(n!=root&&parents[n])n=*parents[n];Need(n==root,"Actual common skeleton ancestor.");}}
            auto ib=decoder.Floats<16>(decoder.Get(Int(s.at("inverseBindMatrices"),U(d.at("accessors").size()-1)),"MAT4",16,{5126},MaxNodes,"inverse-bind"));
            Need(ib.size()==pal.size()&&asset->skins[si].size()==pal.size(),"Exact native/raw inverse bind inventory.");for(std::size_t k=0;k<pal.size();++k)Need(Rigid(ib[k])&&asset->skins[si][k].node==pal[k]&&Near(asset->skins[si][k].inverse_bind,ib[k]),"Exact native actual palette/IBM.");palettes.push_back(std::move(pal));inverse.push_back(std::move(ib));}
        auto out=std::unique_ptr<Review>(new Review);out->rig_node_=id_to_node.at(plan.rig);for(const auto& [k,_]:plan.bones)out->joints_.push_back({k,id_to_node.at(k)});out->groups_=plan.groups;
        std::set<U> mesh_seen,skin_seen,material_seen,primitive_seen,stream_seen;Names positive_all,palette_all;std::size_t total_v=0,total_i=0,total_witness_v=0,total_witness_i=0;
        for(const auto& s:plan.surfaces){
            const auto& sw=*ws.at(s.id);const auto& map=*sms.at(s.id);const auto& export_map=*ems.at(s.id);
            Keys(sw,{"id","node","palette","allowed","exclusive","material","vertices","triangles"});Keys(map,{"id","role","raw_vertex_count","seam_vertex_source_ids"});Keys(export_map,{"id","node_id","export_vertex_source_ids","export_vertex_witness_indices"});
            const auto allowed=Set(s.allowed);Need(sw.at("node")==s.node&&Set(Ids(sw.at("allowed"),MaxNodes))==allowed&&OptionalId(sw.at("exclusive"))==s.exclusive&&map.at("role")==s.role&&export_map.at("node_id")==s.node,"Exact planned owner/source/export row.");
            const auto node=id_to_node.at(s.node);const auto& n=nd[node];const auto mi=Int(n.at("mesh"),U(count-1)),si=Int(n.at("skin"),U(skins.size()-1));Need(mesh_seen.insert(mi).second,"Distinct raw mesh owner.");skin_seen.insert(si);
            Names pal;for(auto j:palettes[si])pal.insert(node_ids[j]);palette_all.insert(pal.begin(),pal.end());Need(pal==Set(Ids(sw.at("palette"),MaxNodes))&&std::ranges::includes(pal,allowed),"Exact actual owner palette.");for(std::size_t i=0;i<palettes[si].size();++i)Need(Product(asset->bind_world[palettes[si][i]],inverse[si][i],asset->bind_world[node]),"Actual inverse bind equals identity owner world.");
            const auto& mesh=meshes[mi];Keys(mesh,{"primitives"},{"name"});if(mesh.contains("name"))(void)Text(mesh.at("name"));const auto& prim=Arr(mesh.at("primitives"),1,1)[0];Keys(prim,{"attributes","indices","material"},{"mode"});Need(Int(prim.value("mode",J(4)),4)==4,"Indexed raw triangles only.");
            const auto mat_id=Int(prim.at("material"),U(count-1));Need(material_seen.insert(mat_id).second,"Distinct actual material owner.");const auto& mat=mats[mat_id];Keys(mat,{"name"},{"alphaMode","doubleSided","pbrMetallicRoughness"});Need(mat.at("name")==s.material&&mat.value("alphaMode",J("OPAQUE"))=="OPAQUE"&&(!mat.contains("doubleSided")||mat.at("doubleSided").is_boolean()),"Exact raw neutral opaque material.");
            const auto pbr=mat.value("pbrMetallicRoughness",J::object());Keys(pbr,{},{"baseColorFactor","metallicFactor","roughnessFactor"});Need(Num(pbr.value("metallicFactor",J(1)))==0&&Num(pbr.value("roughnessFactor",J(1)))==.5,"Exact selected neutral material factors.");const auto rgba=Vec<4>(pbr.value("baseColorFactor",J::array({1,1,1,1})));const auto& wm=sw.at("material");Keys(wm,{"name","base_color"});Need(wm.at("name")==s.material&&Near(rgba,Vec<4>(wm.at("base_color")),WeightEps)&&rgba[3]==1.F&&std::ranges::all_of(rgba,[](float x){return x>=0&&x<=1;}),"Exact source/raw neutral RGBA.");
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
            const auto& nm=asset->materials[mat_id];Need(nm.name==s.material&&nm.alpha==CharacterMaterial::Alpha::Opaque&&!nm.base_texture&&Near(nm.base_color,rgba,WeightEps)&&nm.face_layer==FaceLayerRole::None&&!nm.face_field&&!nm.camera_correction&&!nm.eye_overlay_stack,"Exact native neutral material identity.");
            const auto& native=asset->vertex_streams[found->vertex_stream];Need(native.size()==nv,"Exact native raw vertex count.");for(std::size_t i=0;i<nv;++i){const auto& v=native[i];Need(v.position==pos[i]&&v.normal&&Near(*v.normal,norm[i])&&v.uv0&&*v.uv0==uv[i]&&v.joints==joints[i]&&Near(v.weights,weights[i],WeightEps),"Exact native imported raw corner/four-slot stream.");const auto neutral=SkinPosition(v,asset->skins[si],asset->bind_world);Need(neutral&&Near(*neutral,pos[i]),"Actual neutral native indexed position from real IBM.");}
            out->owners_.push_back({s.id,s.node,s.role,node,pi,si,found->vertex_stream,mat_id,s.allowed,s.exclusive,raw_count,std::move(export_raw),std::move(export_witness)});
        }
        Need(mesh_seen.size()==count&&material_seen.size()==count&&primitive_seen.size()==count&&stream_seen.size()==count&&skin_seen.size()==skins.size()&&positive_all==all_deform&&palette_all==all_deform,"Complete exact no unowned native mesh/skin/positive deform node.");decoder.Finish();
        Receipt(sr,cr,in,node_count,count,skins.size(),total_v,total_i);
        // Independent byte closure remains owner-local trusted quiescent;
        // native does not reopen Blender or infer an independent posed state.
        for(unsigned i=0;i<files.size();++i)(void)read(i,false);
#ifdef __linux__
        Need(Directory(stage)==stage_id&&Directory(cold)==cold_id,"Generic final stage/cold directory identity changed.");
#endif
        inventory();
        out->inputs_=in;out->asset_=std::move(*asset);error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
