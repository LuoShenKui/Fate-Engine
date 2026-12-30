#include "native_sewn_identity_review.h"
#include "native_character_identity.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {
using V=std::array<float,3>;
using Edge=std::pair<V,V>;
using P=SkinnedPrimitive;
constexpr std::array<std::string_view,5> Roles{"Fate_Head_Base_v01","Fate_Neck_Interface_v01","Fate_BaseBody_v01","Fate_Original_Tailored_Vest","Fate_Original_Pleated_Skirt"};
constexpr std::array<std::string_view,5> Slots{"Fate_Head_Skin","Fate_Neck_Skin","Fate_BaseBody_Neutral","Fate_Original_Tailored_Vest","Fate_Original_Pleated_Skirt"};
constexpr std::array<std::string_view,7> All{"FATE_ID_JawTaper","FATE_ID_ChinLength","FATE_ID_CheekFull","FATE_EXP_Smile","FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"};
constexpr auto Chin=All[1],Shoulder=All[5];
void Need(bool ok,std::string_view what){if(!ok)throw std::runtime_error(std::string(what));}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
bool Finite(const V& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x);});}
V Sub(const V& a,const V& b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V Cross(const V& a,const V& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
float Dot(const V& a,const V& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
bool Close(const V& a,const V& b,float eps){for(unsigned i=0;i<3;++i)if(std::abs(a[i]-b[i])>eps)return false;return true;}
std::set<std::string> Keys(const P& p){std::set<std::string> names;for(const auto& t:p.morph_targets)names.insert(t.name);Need(names.size()==p.morph_targets.size(),"Duplicate authored target");return names;}
const CharacterMorphTarget* Target(const P& p,std::string_view key){auto i=std::ranges::find(p.morph_targets,key,&CharacterMorphTarget::name);return i==p.morph_targets.end()?nullptr:&*i;}
V Delta(const SkinnedCharacter& a,const P& p,std::string_view key,std::uint32_t id){auto t=Target(p,key);return t?a.morph_delta_streams.at(*t->position).at(id):V{};}
using Weight=std::map<std::string,float>;
Weight Weights(const SkinnedCharacter& a,const P& p,const SkinVertex& v){
    Weight out;float total=0;
    for(unsigned j=0;j<4;++j){const auto w=v.weights[j];Need(std::isfinite(w)&&w>=0.F,"Invalid seam skin weight");if(w>0){const auto bone=a.skins.at(p.skin).at(v.joints[j]).node;const auto& n=a.node_names.at(bone);Need(!n.empty()&&std::ranges::count(a.node_names,n)==1,"Ambiguous seam joint name");out[n]+=w;total+=w;}}
    Need(std::abs(total-1.F)<=1e-5F,"Unnormalized seam weight");return out;
}
bool EqualWeights(const Weight& a,const Weight& b){if(a.size()!=b.size())return false;for(const auto& [k,w]:a){auto i=b.find(k);if(i==b.end()||std::abs(w-i->second)>1e-7F)return false;}return true;}
Edge Ordered(V a,V b){return a<b?Edge{a,b}:Edge{b,a};}
struct MeshBoundary {std::map<Edge,Edge> boundary;std::map<V,std::set<std::uint32_t>> rows;};
MeshBoundary MeshTopology(const SkinnedCharacter& a,const P& p){
    MeshBoundary out;const auto& v=a.vertex_streams.at(p.vertex_stream);Need(!v.empty()&&v.size()<=20000&&!p.indices.empty()&&p.indices.size()%3==0&&p.indices.size()<=60000,"Unbounded source topology");
    std::map<Edge,std::vector<Edge>> edges;std::set<std::uint32_t> used;std::set<std::array<V,3>> unique;std::map<V,std::set<V>> links;std::map<V,std::map<V,std::set<V>>> fans;
    for(std::size_t t=0;t<p.indices.size();t+=3){
        std::array<V,3> pts{};
        for(unsigned k=0;k<3;++k){auto i=p.indices[t+k];const auto& x=v.at(i);Need(Finite(x.position)&&x.normal&&Finite(*x.normal)&&x.uv0&&std::ranges::all_of(*x.uv0,[](float q){return std::isfinite(q);}),"Invalid source position/normal/UV");pts[k]=x.position;out.rows[x.position].insert(i);used.insert(i);(void)Weights(a,p,x);}
        auto key=pts;std::ranges::sort(key);Need(key[0]!=key[1]&&key[1]!=key[2]&&unique.insert(key).second,"Degenerate or duplicate seam face");
        const V u{pts[1][0]-pts[0][0],pts[1][1]-pts[0][1],pts[1][2]-pts[0][2]},w{pts[2][0]-pts[0][0],pts[2][1]-pts[0][1],pts[2][2]-pts[0][2]};
        const V c{u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]};Need(std::hypot(c[0],c[1],c[2])>1e-12F,"Zero-area seam face");
        for(unsigned k=0;k<3;++k){auto x=pts[k],y=pts[(k+1)%3],z=pts[(k+2)%3];edges[Ordered(x,y)].emplace_back(x,y);links[x].insert(y);links[y].insert(x);fans[x][y].insert(z);fans[x][z].insert(y);}
    }
    Need(used.size()==v.size(),"Unreferenced role vertex");
    auto connected=[](const auto& g){std::set<V> seen;std::vector<V> todo{g.begin()->first};while(!todo.empty()){auto x=todo.back();todo.pop_back();if(seen.insert(x).second)for(const auto& n:g.at(x))todo.push_back(n);}return seen.size()==g.size();};
    Need(!links.empty()&&connected(links),"Disconnected role surface");
    for(const auto& [_,g]:fans){unsigned endpoints=0;for(const auto& [x,y]:g){Need(y.size()==1||y.size()==2,"Nonmanifold seam vertex link");endpoints+=y.size()==1;}Need((endpoints==0||endpoints==2)&&connected(g),"Disconnected seam vertex fan");}
    for(const auto& [key,es]:edges){Need(es.size()<=2&&(es.size()==1||es[0]==Edge{es[1].second,es[1].first}),"Nonmanifold edge or winding");if(es.size()==1)out.boundary.emplace(key,es[0]);}
    return out;
}
std::set<Edge> ValidateRing(const SkinnedCharacter& a,const P& p,const P& q,const MeshBoundary& x,const MeshBoundary& y,unsigned count){
    std::set<Edge> ring;std::map<V,std::set<V>> adj;
    for(const auto& [key,e]:x.boundary){auto i=y.boundary.find(key);if(i==y.boundary.end())continue;Need(e==Edge{i->second.second,i->second.first},"Paired seam winding changed");ring.insert(key);adj[key.first].insert(key.second);adj[key.second].insert(key.first);}
    Need(ring.size()==count&&adj.size()==count&&count>=3,"Explicit seam ring cardinality mismatch");std::set<V> seen;std::vector<V> todo{adj.begin()->first};
    while(!todo.empty()){auto x=todo.back();todo.pop_back();if(!seen.insert(x).second)continue;Need(adj.at(x).size()==2,"Seam is partial or branching");for(auto v:adj.at(x))todo.push_back(v);}
    Need(seen.size()==count,"Several disconnected seam rings");const auto& vx=a.vertex_streams.at(p.vertex_stream);const auto& vy=a.vertex_streams.at(q.vertex_stream);
    for(const auto& [pos,ids]:x.rows){auto it=y.rows.find(pos);if(it==y.rows.end())continue;Need(seen.contains(pos),"Unexpected coincident role vertex outside reviewed seam");
        for(auto i:ids)for(auto j:it->second){Need(Close(*vx[i].normal,*vy[j].normal,1e-6F)&&EqualWeights(Weights(a,p,vx[i]),Weights(a,q,vy[j])),"Seam split normal/named skin row differs");
            for(auto name:All){const auto l=Delta(a,p,name,i),r=Delta(a,q,name,j);Need(Close(l,r,1e-7F),"Seam split morph delta differs");if(name!=Chin&&name!=Shoulder)Need(Close(l,V{},1e-8F)&&Close(r,V{},1e-8F),"Unreviewed static/dynamic seam displacement");}}
    }
    return ring;
}
}

bool ValidateReviewedSewnIdentityV1(const SkinnedCharacter& a,const NativeSewnIdentityReviewV1& r,
    std::string_view runtime,std::string_view witness,std::string_view exporter,std::string& error)
{
    try{
        Need(r.version==1&&Digest(runtime)&&Digest(witness)&&Digest(exporter)&&r.runtime_sha256==runtime&&r.source_witness_sha256==witness&&r.export_map_sha256==exporter,"Reviewed exact runtime/source/export digests or version mismatch");
        for(unsigned k=0;k<Roles.size();++k)Need(r.roles[k]==Roles[k],"Unreviewed named companion role");
        Need(r.controls[0].name==Chin&&r.controls[0].owner==Roles[0]&&r.controls[0].companion==Roles[1]&&r.controls[0].companion_target==Chin&&
             r.controls[1].name==Shoulder&&r.controls[1].owner==Roles[2]&&r.controls[1].companion==Roles[1]&&r.controls[1].companion_target==Shoulder&&r.shoulder_existing_dependents[0]==Roles[3]&&r.shoulder_existing_dependents[1]==Roles[4],"Unreviewed identity owner, companion, target or existing dependent");
        Need(r.head_neck_ring_vertices>=3&&r.head_neck_ring_vertices<=128&&r.neck_body_ring_vertices>=3&&r.neck_body_ring_vertices<=128&&r.mixed_support_triangles>0&&r.mixed_support_triangles<=2000&&std::isfinite(r.support_min_y)&&std::isfinite(r.support_max_y)&&r.support_min_y>=1.2F&&r.support_max_y<=1.8F&&r.support_max_y>r.support_min_y&&r.support_max_y-r.support_min_y<=.12F,"Unbounded reviewed sewn support region");
        Need(a.garment_contacts.empty()&&!a.authored_vrm0_springs,"Sewn identity review requires nonphysical source; no live garment mutation");
        const auto node=[&](std::string_view name){auto i=std::ranges::find(a.node_names,name);Need(i!=a.node_names.end()&&std::ranges::count(a.node_names,name)==1,"Missing unique original rig node");return static_cast<std::uint32_t>(i-a.node_names.begin());};
        const auto head=node("Fate_Head"),neck=node("Fate_Neck");Need(a.node_parents.size()==a.node_names.size()&&a.node_parents[head]==neck,"Original Head/Neck rig hierarchy changed");
        constexpr CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        std::array<const P*,5> ps{};std::set<std::uint32_t> streams,meshes;
        for(unsigned k=0;k<Roles.size();++k){
            const auto n=node(Roles[k]);for(const auto& p:a.primitives)if(p.node==n){Need(!ps[k],"Multiple primitives for named companion role");ps[k]=&p;}
            Need(ps[k]&&ps[k]->material&&a.materials.at(*ps[k]->material).name==Slots[k]&&a.bind_world.at(n)==identity&&ps[k]->camera_morphs.empty()&&streams.insert(ps[k]->vertex_stream).second&&meshes.insert(ps[k]->mesh).second,"Invalid exclusive named semantic material/mesh/rig role");
            const auto& p=*ps[k];const auto& m=a.materials.at(*p.material);const auto& vs=a.vertex_streams.at(p.vertex_stream);
            for(const auto& t:p.morph_targets){Need(t.position&&!t.normal&&!t.tangent&&t.default_weight==0.F&&a.morph_delta_streams.at(*t.position).size()==vs.size()&&std::ranges::all_of(a.morph_delta_streams.at(*t.position),Finite),"Invalid source position-only neutral endpoint");}
            for(const auto& q:a.primitives)if(&q!=&p)Need(q.mesh!=p.mesh&&q.vertex_stream!=p.vertex_stream,"Unreviewed shared physical identity stream");
            if(k==0)Need(m.semantic=="Skin"&&m.region=="Face"&&m.face_field&&m.face_field->head==head&&Keys(p)==std::set<std::string>{"FATE_ID_JawTaper","FATE_ID_ChinLength","FATE_ID_CheekFull","FATE_EXP_Smile"},"Original face owner/target layout changed");
            if(k==1)Need(m.semantic=="Skin"&&m.region.empty()&&!m.face_field&&Keys(p)==std::set<std::string>{"FATE_ID_ChinLength","FATE_ID_BodyShoulder"},"Neck needs exactly two reviewed static companion endpoints");
            if(k==2)Need(m.semantic=="Skin"&&m.region=="Fate.BodyFit.Base"&&!m.face_field&&Keys(p)==std::set<std::string>{"FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"},"Original Base body fit changed");
            if(k>=3)Need(m.region==(k==3?"Fate.BodyFit.Vest":"Fate.BodyFit.Skirt")&&!m.face_field&&Keys(p)==std::set<std::string>{"FATE_BODY_DRAFT_Waist","FATE_BODY_DRAFT_Shoulder","FATE_BODY_DRAFT_LegBuild"},"Original signed fitted dependents changed");
            for(const auto& e:a.expressions)for(const auto& b:e.binds)if(b.mesh==p.mesh)Need(k==0&&b.target<p.morph_targets.size()&&p.morph_targets[b.target].name=="FATE_EXP_Smile","Static sewn target aliases live expression");
        }
        Need(std::ranges::all_of(ps,[&](auto p){return p->skin==ps[0]->skin;}),"Different original rig skin palettes");
        for(const auto& p:a.primitives)if(&p!=ps[2]&&&p!=ps[1])Need(std::ranges::none_of(p.morph_targets,[](const auto& t){return IsBodyGirthIdentity(t.name);}),"Unreviewed BodyFit identity owner");
        const auto h=MeshTopology(a,*ps[0]),n=MeshTopology(a,*ps[1]),b=MeshTopology(a,*ps[2]);auto hn=ValidateRing(a,*ps[0],*ps[1],h,n,r.head_neck_ring_vertices);auto nb=ValidateRing(a,*ps[1],*ps[2],n,b,r.neck_body_ring_vertices);
        for(const auto& [e,_]:n.boundary)Need(hn.contains(e)||nb.contains(e),"Unmatched Neck opening");for(const auto& [e,_]:b.boundary)Need(nb.contains(e),"Unmatched Body opening");for(const auto& [v,_]:h.rows)Need(!b.rows.contains(v),"Direct Head/Body coincidence");
        // Future special identity path is scoped to mixed support only; no
        // relaxation for changed unrelated nonrigid bones or live expression.
        bool chin_nonzero=false,shoulder_nonzero=false;unsigned mixed_triangles=0;float observed_min=10.F,observed_max=-10.F;
        for(unsigned k=0;k<2;++k){const auto& p=*ps[k];const auto& vs=a.vertex_streams.at(p.vertex_stream);
            for(std::size_t t=0;t<p.indices.size();t+=3){std::array ids{p.indices[t],p.indices[t+1],p.indices[t+2]};bool move=false,mixed=false;
                for(auto i:ids){auto x=Delta(a,p,Chin,i),y=Delta(a,p,Shoulder,i);move|=x!=V{}||y!=V{};if(k==1){chin_nonzero|=x!=V{};shoulder_nonzero|=y!=V{};}Need(std::hypot(x[0],x[1],x[2])<=.025F&&std::hypot(y[0],y[1],y[2])<=.025F,"Sewn companion displacement outside reviewed face bound");auto w=Weights(a,p,vs.at(i));mixed|=w.size()!=1||!w.contains("Fate_Head");}
                if(!move||(!mixed&&k==0))continue;
                ++mixed_triangles;
                for(auto i:ids){const auto& v=vs.at(i);const auto w=Weights(a,p,v);observed_min=std::min(observed_min,v.position[1]);observed_max=std::max(observed_max,v.position[1]);Need(v.position[1]>=r.support_min_y&&v.position[1]<=r.support_max_y&&std::abs(v.position[0])<=.10F&&std::ranges::all_of(w,[](const auto& x){return x.first=="Fate_Head"||x.first=="Fate_Neck";}),"Moved mixed support triangle outside reviewed Head/Neck region");Need(Close(Delta(a,p,"FATE_EXP_Smile",i),V{},1e-8F),"Mixed support overlaps live expression");}
                const auto before=Cross(Sub(vs.at(ids[1]).position,vs.at(ids[0]).position),Sub(vs.at(ids[2]).position,vs.at(ids[0]).position));const auto area=Dot(before,before);
                for(unsigned mask=1;mask<=3;++mask){std::array<V,3> shaped{};for(unsigned j=0;j<3;++j){auto i=ids[j];shaped[j]=vs.at(i).position;for(unsigned c=0;c<3;++c){if(mask&1)shaped[j][c]+=Delta(a,p,Chin,i)[c];if(mask&2)shaped[j][c]+=Delta(a,p,Shoulder,i)[c];}}
                    const auto after=Cross(Sub(shaped[1],shaped[0]),Sub(shaped[2],shaped[0]));Need(area>1e-18F&&Dot(before,after)>=.30F*area&&Dot(after,after)<=9.F*area,"Mixed support endpoint triangle orientation/area rejected");}
            }
        }
        Need(chin_nonzero&&shoulder_nonzero,"Missing actual authored Neck companion displacement");
        Need(mixed_triangles==r.mixed_support_triangles&&std::abs(observed_min-r.support_min_y)<=1e-6F&&std::abs(observed_max-r.support_max_y)<=1e-6F,"Reviewed source mixed-support bounds/count differ from actual occupied triangles");
        error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
