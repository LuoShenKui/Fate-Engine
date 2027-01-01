#include "native_generic_rig_semantics.h"
#include <json.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace {
using json=nlohmann::json;using Node=std::uint32_t;
constexpr std::size_t MaxNodes=1024,MaxVertices=65536*3,MaxIndices=131072*3,MaxPlan=1024*1024;
constexpr double EpsRest=2e-5,EpsWeight=2e-6;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
json Strict(std::string_view bytes)
{
    Need(!bytes.empty()&&bytes.size()<=MaxPlan,"Generic rig plan byte budget");
    std::vector<std::set<std::string>> keys;
    return json::parse(bytes.begin(),bytes.end(),[&](int depth,json::parse_event_t event,json& value){
        Need(depth>=0&&depth<=32,"Generic rig plan nesting budget");
        if(event==json::parse_event_t::object_start)keys.emplace_back();
        if(event==json::parse_event_t::key)
            Need(!keys.empty()&&keys.back().insert(value.get<std::string>()).second,"Generic rig plan duplicate JSON member");
        if(event==json::parse_event_t::object_end)keys.pop_back();
        return true;
    });
}
void Keys(const json& x,std::initializer_list<const char*> required)
{
    Need(x.is_object()&&x.size()==required.size(),"Generic rig plan exact object shape required");
    for(auto key:required)Need(x.contains(key),"Generic rig plan missing member");
}
bool Name(std::string_view x)
{return !x.empty()&&x.size()<=128&&std::ranges::all_of(x,[](unsigned char c){return c>=32;});}
bool Id(std::string_view x)
{return Name(x)&&std::ranges::all_of(x,[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c==':';});}
std::string Text(const json& x,bool identifier=false)
{
    Need(x.is_string(),"Generic rig name/ID must be a string");auto s=x.get<std::string>();
    Need(identifier?Id(s):Name(s),"Invalid bounded generic rig name/ID");return s;
}
template<class T> bool Finite(const T& a){return std::ranges::all_of(a,[](float x){return std::isfinite(x);});}
bool Identity(const CharacterMatrix& m)
{
    for(unsigned i=0;i<16;++i)if(!std::isfinite(m[i])||std::abs(double(m[i])-(i%5==0?1.:0.))>EpsRest)return false;
    return true;
}
bool ProductMatches(const CharacterMatrix& a,const CharacterMatrix& b,const CharacterMatrix& c)
{
    for(unsigned col=0;col<4;++col)for(unsigned row=0;row<4;++row){
        double x=0;for(unsigned k=0;k<4;++k)x+=double(a[k*4+row])*b[col*4+k];
        if(!std::isfinite(x)||!std::isfinite(c[col*4+row])||std::abs(x-c[col*4+row])>EpsRest)return false;
    }return true;
}
bool Rigid(const CharacterMatrix& m)
{
    if(!Finite(m)||std::abs(m[3])>EpsRest||std::abs(m[7])>EpsRest||std::abs(m[11])>EpsRest||std::abs(m[15]-1.F)>EpsRest)return false;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<=i;++j){
        double d=0;for(unsigned k=0;k<3;++k)d+=double(m[4*i+k])*m[4*j+k];
        if(std::abs(d-(i==j?1.:0.))>EpsRest)return false;
    }
    const double det=double(m[0])*(double(m[5])*m[10]-double(m[6])*m[9])-
        double(m[4])*(double(m[1])*m[10]-double(m[2])*m[9])+double(m[8])*(double(m[1])*m[6]-double(m[2])*m[5]);
    return std::abs(det-1.)<=EpsRest;
}
const CharacterMatrix I{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
}
std::optional<NativeGenericRigSemantics> InspectNativeGenericRigSemantics(
    const SkinnedCharacter& a,std::string_view raw,std::string& error)
{
    try{
        const auto p=Strict(raw);
        Keys(p,{"schema","rig_object","mesh_object","bone_ids","semantic_groups","shape_targets","excluded_control_objects"});
        Need(Text(p.at("schema"))=="fate.artist.generic-deform-rig.v1","Unsupported generic rig authoring plan schema");
        NativeGenericRigSemantics out;
        const auto count=a.node_names.size();
        Need(count>=3&&count<=MaxNodes&&a.node_parents.size()==count&&a.bind_local.size()==count&&a.bind_world.size()==count,
            "Generic rig actual node/parent/rest inventory");
        std::map<std::string,Node> names;
        for(Node n=0;n<count;++n)Need(Name(a.node_names[n])&&names.emplace(a.node_names[n],n).second,"Generic rig duplicate or invalid actual node name");
        const auto resolve=[&](const std::string& key){const auto i=names.find(key);Need(i!=names.end(),"Generic rig named node absent from actual asset");return i->second;};
        out.rig_node=resolve(Text(p.at("rig_object")));out.mesh_node=resolve(Text(p.at("mesh_object")));
        Need(out.rig_node!=out.mesh_node&&!a.node_parents[out.rig_node]&&
            (!a.node_parents[out.mesh_node]||*a.node_parents[out.mesh_node]==out.rig_node)&&
            Identity(a.bind_world[out.rig_node])&&Identity(a.bind_world[out.mesh_node]),"Generic rig/mesh object ownership or frame mismatch");
        // Validate actual hierarchy before any ancestor walk; all nodes must
        // terminate within the bounded node inventory and rest data agrees.
        for(Node n=0;n<count;++n){
            Need(Finite(a.bind_local[n])&&Finite(a.bind_world[n]),"Generic rig nonfinite rest transform");
            const auto parent=a.node_parents[n];if(parent){Need(*parent<count&&*parent!=n,"Generic rig invalid parent");
                Need(ProductMatches(a.bind_world[*parent],a.bind_local[n],a.bind_world[n]),"Generic rig parent/rest mismatch");}
            else Need(ProductMatches(I,a.bind_local[n],a.bind_world[n]),"Generic rig root/rest mismatch");
            auto cur=std::optional<Node>{n};std::size_t hops=0;
            while(cur){Need(*cur<count&&++hops<=count,"Generic rig cyclic/invalid hierarchy");cur=a.node_parents[*cur];}
        }
        Need(a.skins.size()==1&&a.primitives.size()==1&&a.vertex_streams.size()==1&&a.materials.size()==1,
            "Generic rig review needs one exact mesh/skin/primitive/material");
        Need(a.garment_contacts.empty()&&!a.authored_vrm0_springs&&a.expressions.empty()&&!a.face_width_identity&&!a.appearance_identity&&
            a.images.empty()&&a.textures.empty(),"Generic rig review refuses unreviewed physics, original identity, expressions or image bindings");
        const auto& primitive=a.primitives.front();const auto& vertices=a.vertex_streams.front();const auto& material=a.materials.front();
        Need(primitive.node==out.mesh_node&&primitive.mesh==0&&primitive.skin==0&&primitive.vertex_stream==0&&
            primitive.material==0&&primitive.camera_morphs.empty()&&material.semantic=="Generic"&&
            material.alpha==CharacterMaterial::Alpha::Opaque&&!material.base_texture&&!material.face_field,
            "Generic rig actual neutral primitive ownership/material mismatch");
        const auto& ids=p.at("bone_ids");const auto& skin=a.skins.front();
        Need(ids.is_array()&&!ids.empty()&&ids.size()+2==count&&ids.size()==skin.size(),"Generic rig declared and actual deform counts differ");
        std::map<std::string,Node> by_id;std::map<Node,std::string> by_node;
        for(const auto& b:ids){Keys(b,{"id","bone"});auto id=Text(b.at("id"),true),name=Text(b.at("bone"));const auto n=resolve(name);
            Need(n!=out.rig_node&&n!=out.mesh_node&&by_id.emplace(id,n).second&&by_node.emplace(n,id).second,"Generic rig duplicate or non-bone stable ID");
            out.bones.push_back({std::move(id),std::move(name),n,{}});
        }
        std::set<Node> palette;
        for(const auto& j:skin){
            Need(by_node.contains(j.node)&&palette.insert(j.node).second,"Generic rig actual skin palette differs from declared deform IDs");
            Need(Rigid(a.bind_world[j.node])&&Rigid(j.inverse_bind)&&ProductMatches(a.bind_world[j.node],j.inverse_bind,I),"Generic rig actual rest/inverse bind mismatch");
        }
        for(auto& b:out.bones){
            const auto parent=a.node_parents[b.node];Need(parent.has_value(),"Generic rig deform node missing actual parent");
            if(*parent!=out.rig_node){auto i=by_node.find(*parent);Need(i!=by_node.end(),"Generic rig deform parent not declared");b.parent_id=i->second;}
            auto n=b.node;while(n!=out.rig_node){Need(by_node.contains(n)&&a.node_parents[n].has_value(),"Generic rig deform ancestry escapes rig");n=*a.node_parents[n];}
        }
        const auto& controls=p.at("excluded_control_objects");Need(controls.is_array()&&controls.size()<=64,"Generic rig excluded control list budget");
        std::set<std::string> excluded;for(const auto& c:controls){auto name=Text(c);Need(excluded.insert(name).second&&!names.contains(name),"Generic rig excluded control is duplicate or present in runtime nodes");}
        const auto& groups=p.at("semantic_groups");Need(groups.is_array()&&groups.size()<=128,"Generic rig group count budget");
        std::set<std::string> group_ids;std::set<Node> claimed;
        auto bone=[&](const json& j){const auto id=Text(j,true);const auto i=by_id.find(id);Need(i!=by_id.end(),"Generic rig group references unknown stable ID");return i->second;};
        for(const auto& g:groups){
            Keys(g,{"id","kind","root","bones"});NativeGenericRigSemantics::Group group;
            group.id=Text(g.at("id"),true);group.kind=Text(g.at("kind"),true);group.root=bone(g.at("root"));
            Need(group_ids.insert(group.id).second,"Generic rig duplicate group ID");
            const auto& members=g.at("bones");Need(members.is_array()&&!members.empty()&&members.size()<=ids.size(),"Generic rig invalid declared group members");
            std::set<Node> member_nodes;for(const auto& m:members)Need(member_nodes.insert(bone(m)).second,"Generic rig duplicate group member");
            for(Node n=0;n<count;++n){bool inside=false;for(auto cur=std::optional<Node>{n};cur;cur=a.node_parents[*cur])if(*cur==group.root){inside=true;break;}
                if(inside)group.nodes.push_back(n);else group.protected_nodes.push_back(n);}
            Need(member_nodes==std::set<Node>(group.nodes.begin(),group.nodes.end()),"Generic rig group is not a complete actual subtree");
            for(auto n:group.nodes)Need(claimed.insert(n).second,"Generic rig overlapping groups");
            out.groups.push_back(std::move(group));
        }
        Need(vertices.size()>=3&&vertices.size()<=MaxVertices&&!primitive.indices.empty()&&primitive.indices.size()<=MaxIndices&&primitive.indices.size()%3==0,
            "Generic rig indexed skin budget");
        std::vector<bool> covered(vertices.size());for(auto i:primitive.indices){Need(i<vertices.size(),"Generic rig index outside stream");covered[i]=true;}
        Need(std::ranges::all_of(covered,[](bool x){return x;}),"Generic rig loose runtime vertex");
        for(const auto& v:vertices){
            Need(Finite(v.position)&&Finite(v.weights),"Generic rig nonfinite skin data");double sum=0;std::set<Node> positive;
            for(unsigned k=0;k<4;++k){Need(v.joints[k]<skin.size()&&v.weights[k]>=0&&v.weights[k]<=1,"Generic rig invalid actual weight/palette slot");
                if(v.weights[k]>0)Need(positive.insert(v.joints[k]).second,"Generic rig duplicate positive palette slot");sum+=v.weights[k];}
            Need(!positive.empty()&&std::abs(sum-1.)<=EpsWeight,"Generic rig nonnormalized weights");
        }
        const auto& targets=p.at("shape_targets");Need(targets.is_array()&&targets.size()<=64&&targets.size()==primitive.morph_targets.size()&&
            vertices.size()*std::max<std::size_t>(1,targets.size())<=2000000,"Generic rig neutral morph inventory or budget mismatch");
        std::set<std::string> target_names;std::set<Node> delta_streams;
        for(std::size_t i=0;i<targets.size();++i){auto name=Text(targets[i]);const auto& m=primitive.morph_targets[i];
            Need(name!="Basis"&&!name.starts_with("FATE_EXP_")&&target_names.insert(name).second&&name==m.name&&m.default_weight==0&&
                m.position.has_value()&&!m.normal&&!m.tangent&&*m.position<a.morph_delta_streams.size()&&delta_streams.insert(*m.position).second,
                "Generic rig neutral position-only morph ownership mismatch");
            const auto& stream=a.morph_delta_streams[*m.position];Need(stream.size()==vertices.size()&&std::ranges::all_of(stream,[](const auto& x){return Finite(x);}),"Generic rig actual morph delta stream mismatch");
            out.shape_targets.push_back(std::move(name));
        }
        Need(delta_streams.size()==a.morph_delta_streams.size(),"Generic rig unowned morph delta stream");
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
