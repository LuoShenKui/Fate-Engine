#include "native_original_character_cook.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <set>

namespace {
using J=nlohmann::ordered_json;
void Require(bool condition,const char* what){if(!condition)throw std::runtime_error(what);}
std::uint32_t U32(std::string_view b,std::size_t i)
{
    Require(i<=b.size()&&b.size()-i>=4,"Truncated GLB");
    std::uint32_t v=0;
    for(unsigned j=0;j<4;++j)v|=std::uint32_t(static_cast<unsigned char>(b[i+j]))<<(8*j);
    return v;
}
void Put(std::string& b,std::uint32_t v){for(unsigned j=0;j<4;++j)b.push_back(static_cast<char>((v>>(8*j))&255));}
void Float(std::string& b,float v){Require(std::isfinite(v),"Nonfinite cooked vertex");Put(b,std::bit_cast<std::uint32_t>(v));}
std::string Digest(std::string_view b){return picosha2::hash256_hex_string(b.begin(),b.end());}
struct Glb {
    J doc;std::string bin;
    explicit Glb(std::string_view raw,bool allow_authored=false)
    {
        Require(raw.size()<=64*1024*1024&&U32(raw,0)==0x46546c67&&U32(raw,4)==2&&U32(raw,8)==raw.size(),"Invalid original GLB");
        const auto size=U32(raw,12);Require(size%4==0&&size<=raw.size()-20&&U32(raw,16)==0x4e4f534a,"Invalid GLB JSON");
        doc=J::parse(raw.substr(20,size));
        const auto pos=std::size_t(20)+size;const auto len=U32(raw,pos);
        Require(U32(raw,pos+4)==0x004e4942&&pos+8+len==raw.size(),"Expected a single embedded GLB buffer");
        bin=raw.substr(pos+8,len);
        Require(doc.at("buffers").size()==1&&!doc.at("buffers")[0].contains("uri"),"Embedded source only");
        Require(!doc.contains("extensionsRequired")||doc["extensionsRequired"].empty(),"Original cook does not support required GLB extensions");
        if(doc.contains("extensionsUsed")&&!doc["extensionsUsed"].empty())
            Require(allow_authored&&AuthoredExpressionLayout(),"Original cook does not support other GLB extensions");
        if(doc.contains("extensions")&&!doc["extensions"].empty())
            Require(allow_authored&&AuthoredExpressionLayout(),"Original cook does not support other GLB extensions");
    }
    bool AuthoredExpressionLayout() const
    {
        return doc.contains("extensionsUsed")&&doc["extensionsUsed"]==J::array({"FATE_npr_expression"})&&
            doc.contains("extensions")&&doc["extensions"].is_object()&&doc["extensions"].size()==1&&
            doc["extensions"].contains("FATE_npr_expression")&&
            doc["extensions"]["FATE_npr_expression"].at("version")==3;
    }
    unsigned Add(std::string bytes,unsigned ctype,const char* type,std::size_t count,unsigned target,std::optional<J> min={},std::optional<J> max={})
    {
        while(bin.size()%4)bin.push_back(0);
        const auto offset=bin.size();bin+=bytes;
        Require(bin.size()<64*1024*1024,"Cooked GLB exceeds size limit");
        auto& views=doc.at("bufferViews");const auto vi=views.size();
        views.push_back({{"buffer",0},{"byteOffset",offset},{"byteLength",bytes.size()},{"target",target}});
        J a={{"bufferView",vi},{"componentType",ctype},{"count",count},{"type",type}};
        if(min&&max){a["min"]=*min;a["max"]=*max;}
        auto& acc=doc.at("accessors");const auto ai=acc.size();acc.push_back(std::move(a));return static_cast<unsigned>(ai);
    }
    std::string AccessorBytes(unsigned i,unsigned expected_type,const char* kind,std::size_t count) const
    {
        const auto& a=doc.at("accessors").at(i);
        const auto& view=doc.at("bufferViews").at(a.at("bufferView").get<unsigned>());
        Require(!a.contains("sparse")&&a.at("componentType")==expected_type&&a.at("type")==kind&&
            a.at("count")==count&&view.at("buffer")==0,"Unsupported original skin accessor");
        const std::size_t width=4*(expected_type==5126?4:expected_type==5123?2:1);
        const auto start=view.value("byteOffset",std::size_t{})+a.value("byteOffset",std::size_t{});
        const auto stride=view.value("byteStride",width);
        Require(count&&stride>=width&&start<=bin.size()&&width<=bin.size()-start&&
            count-1<=(bin.size()-start-width)/stride,"Original skin accessor out of bounds");
        std::string bytes;bytes.reserve(count*width);
        for(std::size_t j=0;j<count;++j)bytes.append(bin,start+j*stride,width);
        return bytes;
    }
    std::string Finish()
    {
        while(bin.size()%4)bin.push_back(0);doc["buffers"][0]["byteLength"]=bin.size();
        auto j=doc.dump();while(j.size()%4)j.push_back(' ');
        std::string o;Put(o,0x46546c67);Put(o,2);Put(o,static_cast<unsigned>(28+j.size()+bin.size()));
        Put(o,static_cast<unsigned>(j.size()));Put(o,0x4e4f534a);o+=j;
        Put(o,static_cast<unsigned>(bin.size()));Put(o,0x004e4942);o+=bin;return o;
    }
};
bool SameRig(const SkinnedCharacter& a,const SkinnedCharacter& b)
{
    if(a.node_names!=b.node_names||a.node_parents!=b.node_parents||a.bind_local!=b.bind_local||
       a.bind_world!=b.bind_world||a.skins.size()!=b.skins.size())return false;
    for(std::size_t s=0;s<a.skins.size();++s)
    {
        if(a.skins[s].size()!=b.skins[s].size())return false;
        for(std::size_t i=0;i<a.skins[s].size();++i)
            if(a.skins[s][i].node!=b.skins[s][i].node||a.skins[s][i].inverse_bind!=b.skins[s][i].inverse_bind)return false;
    }
    return true;
}
// Physical templates are compatible by skeletal joint semantics, not the
// incidental mesh-node list. A hair module may add/remove mesh-only nodes.
bool CompatibleSkeleton(const SkinnedCharacter& a,const SkinnedCharacter& b)
{
    if(a.skins.size()!=b.skins.size()||a.faces_negative_z!=b.faces_negative_z)return false;
    for(std::size_t s=0;s<a.skins.size();++s)
    {
        if(a.skins[s].size()!=b.skins[s].size())return false;
        for(std::size_t i=0;i<a.skins[s].size();++i)
        {
            const auto& x=a.skins[s][i];const auto& y=b.skins[s][i];
            if(x.inverse_bind!=y.inverse_bind)return false;
            std::optional<std::uint32_t> l=x.node,r=y.node;
            for(std::size_t k=0;l&&r;++k)
            {
                if(k>=a.node_names.size()||k>=b.node_names.size()||*l>=a.node_names.size()||*r>=b.node_names.size())return false;
                if(a.node_names[*l]!=b.node_names[*r]||a.bind_local[*l]!=b.bind_local[*r]||a.bind_world[*l]!=b.bind_world[*r])return false;
                l=a.node_parents[*l];r=b.node_parents[*r];
            }
            if(l||r)return false;
        }
    }
    return !a.skins.empty();
}
bool SameVertex(const SkinVertex& a,const SkinVertex& b)
{
    return a.position==b.position&&a.normal==b.normal&&a.uv0==b.uv0&&a.joints==b.joints&&a.weights==b.weights&&
        a.outline_vertex_alpha==b.outline_vertex_alpha&&a.shadow_bias==b.shadow_bias;
}
bool StaticTarget(const std::string& s){return s.starts_with("FATE_ID_")||s.starts_with("FATE_BODY_DRAFT_")||s.starts_with("FATE_EYE_DRAFT_");}
J Stream(Glb& g,std::span<const SkinVertex> v)
{
    Require(!v.empty(),"Empty original vertex stream");
    std::string pos,norm,uv;
    auto lo=v.front().position,hi=lo;
    const bool has_uv=v.front().uv0.has_value();
    for(const auto& x:v)
    {
        Require(x.normal&&has_uv==x.uv0.has_value()&&x.outline_vertex_alpha==1.F&&x.shadow_bias==0.F,"Unsupported original vertex attributes");
        for(unsigned i=0;i<3;++i){Float(pos,x.position[i]);Float(norm,(*x.normal)[i]);lo[i]=std::min(lo[i],x.position[i]);hi[i]=std::max(hi[i],x.position[i]);}
        if(has_uv)for(auto t:*x.uv0)Float(uv,t);

    }
    J attr={{"POSITION",g.Add(std::move(pos),5126,"VEC3",v.size(),34962,J(lo),J(hi))},{"NORMAL",g.Add(std::move(norm),5126,"VEC3",v.size(),34962)}};
    if(has_uv)attr["TEXCOORD_0"]=g.Add(std::move(uv),5126,"VEC2",v.size(),34962);
    return attr;
}
// Build the four actual skinned eyelid surfaces from the *evaluated*
// original iris aperture. Existing head/iris vertex and UV data is immutable.
using EV=std::array<double,3>;
using EP=std::array<double,2>;
using ET=std::array<std::uint16_t,3>;
double ECross(EP a,EP b,EP c){return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);}
EP EPoint(EV v){return {v[0],v[1]};}
EV EVec(const std::array<float,3>& p){return {p[0],p[1],p[2]};}
EV ESub(EV a,EV b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
EV ECross3(EV a,EV b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
EV ELerp(EV a,EV b,double w){return {a[0]+(b[0]-a[0])*w,a[1]+(b[1]-a[1])*w,a[2]+(b[2]-a[2])*w};}
const SkinnedPrimitive& EMesh(const SkinnedCharacter& c,std::string_view name)
{
    const SkinnedPrimitive* found=nullptr;
    for(const auto& p:c.primitives)if(c.node_names.at(p.node)==name){Require(!found,"Duplicate original eyelid mesh");found=&p;}
    Require(found,"Missing original eyelid mesh");return *found;
}
struct Aperture
{
    std::vector<EV> v;std::vector<std::array<unsigned,3>> triangles;std::vector<EP> hull;
    Aperture(const SkinnedCharacter& c,const SkinnedPrimitive& p)
    {
        const auto& stream=c.vertex_streams.at(p.vertex_stream);
        Require(stream.size()>=12&&stream.size()<=512&&p.indices.size()%3==0&&p.indices.size()<=4096,"Original iris topology outside eyelid budget");
        std::vector<EP> points;
        for(const auto& x:stream){v.push_back(EVec(x.position));points.push_back(EPoint(v.back()));}
        for(std::size_t i=0;i<p.indices.size();i+=3){
            std::array<unsigned,3> t{p.indices[i],p.indices[i+1],p.indices[i+2]};
            for(auto k:t)Require(k<v.size(),"Original iris index outside aperture");
            if(std::abs(ECross(EPoint(v[t[0]]),EPoint(v[t[1]]),EPoint(v[t[2]])))>1e-12)triangles.push_back(t);
        }
        std::ranges::sort(points);points.erase(std::unique(points.begin(),points.end()),points.end());
        std::vector<EP> lo,hi;
        const auto append=[](auto& h,EP q){while(h.size()>=2&&ECross(h[h.size()-2],h.back(),q)<=1e-12)h.pop_back();h.push_back(q);};
        for(auto q:points)append(lo,q);for(auto i=points.rbegin();i!=points.rend();++i)append(hi,*i);
        Require(lo.size()>=2&&hi.size()>=2,"Degenerate original eye hull");
        lo.pop_back();hi.pop_back();hull=lo;hull.insert(hull.end(),hi.begin(),hi.end());
        Require(hull.size()>=8&&hull.size()<=128,"Original eye aperture hull is invalid");
    }
    std::pair<double,double> Interval(double x)const
    {
        double lo=1e9,hi=-1e9;
        for(std::size_t i=0;i<hull.size();++i){
            auto a=hull[i],b=hull[(i+1)%hull.size()];
            if(x<std::min(a[0],b[0])-1e-8||x>std::max(a[0],b[0])+1e-8)continue;
            if(std::abs(a[0]-b[0])<1e-9){lo=std::min({lo,a[1],b[1]});hi=std::max({hi,a[1],b[1]});}
            else {const auto y=a[1]+(b[1]-a[1])*(x-a[0])/(b[0]-a[0]);lo=std::min(lo,y);hi=std::max(hi,y);}
        }
        Require(lo<=hi,"Original eye interval unavailable");return {lo,hi};
    }
    std::optional<double> Surface(double x,double y)const
    {
        std::optional<double> best;const EP q{x,y};
        for(const auto& t:triangles){
            const auto a=v[t[0]],b=v[t[1]],c=v[t[2]];
            const auto aa=EPoint(a),bb=EPoint(b),cc=EPoint(c);const double den=ECross(aa,bb,cc);
            const auto u=ECross(aa,q,cc)/den,w=ECross(aa,bb,q)/den;
            if(u>=-1e-5&&w>=-1e-5&&u+w<=1.+1e-5){
                const double z=a[2]+u*(b[2]-a[2])+w*(c[2]-a[2]);
                best=best?std::max(*best,z):z;
            }
        }return best;
    }
    std::vector<double> Columns()const
    {
        auto [a,b]=std::ranges::minmax_element(hull,{},[](const EP& p){return p[0];});
        const double min=(*a)[0],max=(*b)[0];Require(max-min>.015&&max-min<.09,"Original iris width is invalid");
        std::vector<double> x;for(auto p:hull)x.push_back(p[0]);
        for(unsigned i=0;i<=32;++i)x.push_back(min+(max-min)*i/32.);
        std::ranges::sort(x);x.erase(std::unique(x.begin(),x.end(),[](double a,double b){return std::abs(a-b)<1e-7;}),x.end());
        return x;
    }
    double Area()const
    {
        double area=0;for(std::size_t i=0;i<hull.size();++i)area+=hull[i][0]*hull[(i+1)%hull.size()][1]-hull[i][1]*hull[(i+1)%hull.size()][0];
        return area*.5;
    }
};
struct LidPatch{std::vector<EV> a,b;std::vector<ET> f;};
LidPatch EMakePatch(const Aperture& ap,bool upper)
{
    LidPatch out;std::vector<std::vector<std::uint16_t>> cols;
    const auto xs=ap.Columns();
    for(auto x:xs){
        const auto [lo,hi]=ap.Interval(x);const double gap=hi-lo;
        Require(gap>=-1e-8&&gap<.06,"Original eye aperture height is invalid");
        std::vector<std::uint16_t> col;const unsigned count=gap<1e-7?1:4;
        for(unsigned j=0;j<count;++j){
            const auto r=count==1?0.:double(j)/3;
            const double rim=upper?hi:lo,short_y=upper?hi-.065*gap:lo+.035*gap,seam=lo+.35*gap;
            const double y0=count==1?(lo+hi)*.5:rim+(short_y-rim)*r,y1=count==1?y0:rim+(seam-rim)*r;
            const auto z0=ap.Surface(x,y0),z1=ap.Surface(x,y1);Require(z0&&z1,"Original eyelid leaves the iris surface");
            double extra=0.;for(unsigned k=0;k<=32;++k){
                const double t=double(k)/32;auto z=ap.Surface(x,y0+(y1-y0)*t);
                Require(z.has_value(),"Original eyelid sweep leaves the iris");
                extra=std::max(extra,*z-(*z0+(*z1-*z0)*t));
            }
            Require(out.a.size()<1024,"Original eyelid vertex budget exceeded");
            col.push_back(static_cast<std::uint16_t>(out.a.size()));
            out.a.push_back({x,y0,*z0+extra+.00065});out.b.push_back({x,y1,*z1+extra+.00065});
        }cols.push_back(std::move(col));
    }
    for(std::size_t i=1;i<cols.size();++i){
        const auto& a=cols[i-1];const auto& b=cols[i];
        if(a.size()==1&&b.size()==4)for(unsigned j=0;j<3;++j)out.f.push_back({a[0],b[j],b[j+1]});
        else if(b.size()==1&&a.size()==4)for(unsigned j=0;j<3;++j)out.f.push_back({a[j],b[0],a[j+1]});
        else if(a.size()==4&&b.size()==4)for(unsigned j=0;j<3;++j){out.f.push_back({a[j],b[j],b[j+1]});out.f.push_back({a[j],b[j+1],a[j+1]});}
        else throw std::runtime_error("Original eyelid coincident columns");
    }
    double margin=1.;
    const std::array<std::array<double,3>,4> samples{{{1./3,1./3,1./3},{.5,.25,.25},{.25,.5,.25},{.25,.25,.5}}};
    for(auto& f:out.f){
        const auto area=ECross3(ESub(out.a[f[1]],out.a[f[0]]),ESub(out.a[f[2]],out.a[f[0]]));
        Require(std::abs(area[2])>1e-11,"Original eyelid neutral triangle degeneracy");
        if(area[2]<0)std::swap(f[1],f[2]);
        for(unsigned i=0;i<=8;++i){
            const double t=double(i)/8;const auto x=ELerp(out.a[f[0]],out.b[f[0]],t),y=ELerp(out.a[f[1]],out.b[f[1]],t),z=ELerp(out.a[f[2]],out.b[f[2]],t);
            Require(ECross3(ESub(y,x),ESub(z,x))[2]>0.,"Original eyelid projected triangle reversed");
            for(auto w:samples){
                EV q{};for(unsigned c=0;c<3;++c)q[c]=w[0]*x[c]+w[1]*y[c]+w[2]*z[c];
                const auto depth=ap.Surface(q[0],q[1]);Require(depth.has_value(),"Original eyelid triangle leaves iris");
                margin=std::min(margin,q[2]-*depth);
            }
        }
    }
    const auto correction=std::max(0.,.00025-margin);
    Require(correction<=.002,"Original eyelid coverage floats above skin");
    for(auto& a:out.a)a[2]+=correction;for(auto& b:out.b)b[2]+=correction;return out;
}
double EArea(const LidPatch& p,bool closed)
{
    const auto& v=closed?p.b:p.a;double area=0;
    for(const auto& f:p.f)area+=ECross3(ESub(v[f[1]],v[f[0]]),ESub(v[f[2]],v[f[0]]))[2]*.5;
    return area;
}
unsigned EDelta(Glb& g,const std::vector<EV>& a,const std::vector<EV>& b)
{
    Require(a.size()==b.size(),"Eyelid target mismatch");std::string bytes;
    for(std::size_t i=0;i<a.size();++i)for(unsigned j=0;j<3;++j)Float(bytes,static_cast<float>(b[i][j]-a[i][j]));
    return g.Add(std::move(bytes),5126,"VEC3",a.size(),34962);
}
void ETarget(Glb& g,unsigned mesh,unsigned delta)
{
    auto& m=g.doc.at("meshes").at(mesh);auto& p=m.at("primitives").at(0);
    Require(!p.contains("targets"),"Original cooked eyelid target already present");
    p["targets"]=J::array({J{{"POSITION",delta}}});m["weights"]=J::array({0.});m["extras"]["targetNames"]=J::array({"FATE_EXP_Blink"});
}
std::string AddOriginalEyelids(std::string_view baked,std::string& error)
{
    auto base=LoadSkinnedCharacterBytes(baked,error);Require(base.has_value(),"Static cooked original eye import failed");
    const auto& c=*base;Glb g(baked);
    const auto& head=EMesh(c,"Fate_Head_Base_v01");Require(head.material.has_value(),"Original face skin material required");
    const auto hnode=std::ranges::find(c.node_names,"Fate_Head");Require(hnode!=c.node_names.end(),"Original head bone missing");
    const auto ybase=double(c.bind_world.at(hnode-c.node_names.begin())[13])-.010;
    J binds=J::array();
    for(const std::string side:{"L","R"}){
        const auto& lens=EMesh(c,"Fate_Eye_Surface_"+side);Require(lens.skin==head.skin&&lens.material&&c.node_parents.at(lens.node),"Original iris skin hierarchy invalid");
        const auto parent=*c.node_parents[lens.node];const auto& iris=c.vertex_streams.at(lens.vertex_stream);Aperture ap(c,lens);
        const auto upper=EMakePatch(ap,true),lower=EMakePatch(ap,false);
        const auto area=ap.Area();Require(area>1e-5,"Original eye area invalid");
        Require(std::abs((EArea(upper,true)+EArea(lower,true))/area-1.)<1e-4,"Closed eyelids do not cover original aperture");
        Require(std::abs((EArea(upper,false)+EArea(lower,false))/area-.10)<1e-4,"Neutral eyelid coverage changed");
        for(bool is_upper:{true,false}){
            const auto& patch=is_upper?upper:lower;const auto part=is_upper?"Upper":"Lower";const auto name="Fate_EyelidSkin_"+std::string(part)+"_"+side;
            std::vector<SkinVertex> verts;std::string joints,weights,indices;
            for(std::size_t i=0;i<patch.a.size();++i){
                const auto& a=patch.a[i];const auto& b=patch.b[i];const auto nearest=std::ranges::min_element(iris,{},[&](const auto& x){const double dx=x.position[0]-a[0],dy=x.position[1]-a[1];return dx*dx+dy*dy;});
                auto v=*nearest;Require(v.normal.has_value(),"Original eye normal missing");
                v.position={float(a[0]),float(a[1]),float(a[2])};
                if((*v.normal)[2]<0.F)for(auto& n:*v.normal)n=-n;
                Require((*v.normal)[2]>.5F,"Original eyelid has invalid outward normal");
                v.uv0=std::array<float,2>{float(.5+b[0]/.2),float(1.-(b[1]-ybase)/.225)};
                for(auto j:v.joints){Require(j<65536,"Original eyelid joint outside palette");joints.push_back(static_cast<char>(j&255));joints.push_back(static_cast<char>(j>>8));}
                for(auto w:v.weights)Float(weights,w);verts.push_back(v);
            }
            for(auto f:patch.f)for(auto i:f){indices.push_back(static_cast<char>(i&255));indices.push_back(static_cast<char>(i>>8));}
            auto attr=Stream(g,verts);attr["JOINTS_0"]=g.Add(std::move(joints),5123,"VEC4",verts.size(),34962);
            attr["WEIGHTS_0"]=g.Add(std::move(weights),5126,"VEC4",verts.size(),34962);
            J primitive={{"attributes",std::move(attr)},{"indices",g.Add(std::move(indices),5123,"SCALAR",patch.f.size()*3,34963)},{"material",*head.material}};
            const auto mi=static_cast<unsigned>(g.doc.at("meshes").size());g.doc["meshes"].push_back({{"name",name},{"primitives",J::array({primitive})}});
            const auto ni=g.doc.at("nodes").size();g.doc["nodes"].push_back({{"mesh",mi},{"name",name},{"skin",lens.skin}});
            g.doc["nodes"].at(parent).at("children").push_back(ni);
            ETarget(g,mi,EDelta(g,patch.a,patch.b));binds.push_back(mi);
        }
        const auto xx=ap.Columns();
        for(bool upper_lid:{true,false}){
            const std::string name="Fate_"+std::string(upper_lid?"Upper":"Lower")+"Lid_"+side;
            const auto& lid=EMesh(c,name);std::vector<EV> a,b;
            for(const auto& v:c.vertex_streams.at(lid.vertex_stream)){
                const auto p=EVec(v.position);auto q=p;const auto x=std::clamp(p[0],xx.front(),xx.back());const auto [lo,hi]=ap.Interval(x);
                const double rim=upper_lid?hi:lo,seam=lo+.35*(hi-lo);
                q[1]+=seam-rim;const auto z0=ap.Surface(x,rim),z1=ap.Surface(x,seam);
                if(z0&&z1)q[2]+=*z1-*z0+(upper_lid?.0005:.0003);
                a.push_back(p);b.push_back(q);
            }
            ETarget(g,lid.mesh,EDelta(g,a,b));binds.push_back(lid.mesh);
        }
    }
    g.doc["extensionsUsed"]=J::array({"FATE_npr_expression"});g.doc["extensions"]={{"FATE_npr_expression",{{"version",2},{"blink",binds}}}};
    auto bytes=g.Finish();auto verify=LoadSkinnedCharacterBytes(bytes,error);
    Require(verify&&CompatibleSkeleton(c,*verify)&&verify->primitives.size()==c.primitives.size()+4&&verify->expressions.size()==1&&verify->expressions[0].binds.size()==8,"Original generated eyelid native reload failed");
    // Every original primitive, its evaluated positions, normals and UVs,
    // original skin and triangle indices remain exact; only ink gets a target.
    for(const auto& p:c.primitives){
        const auto& q=EMesh(*verify,c.node_names.at(p.node));
        const auto& a=c.vertex_streams.at(p.vertex_stream);const auto& b=verify->vertex_streams.at(q.vertex_stream);
        Require(p.mesh==q.mesh&&p.node==q.node&&p.skin==q.skin&&p.material==q.material&&p.indices==q.indices&&a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),SameVertex),"Generated eyelid changed original vertex data");
    }
    error.clear();return bytes;
}

}
std::optional<NativeOriginalCharacterCook> CookOriginalCharacterGlb(const NativeProject& saved,std::string_view raw,std::string& error)
{
    try
    {
        Require(saved.character&&Digest(raw)==saved.character_runtime_sha256,"Original source digest mismatch");
        const auto& a=*saved.character;
        Glb g(raw,true);const bool authored=g.AuthoredExpressionLayout();
        Require(!a.authored_vrm0_springs&&!a.face_width_identity&&!a.appearance_identity&&
            (authored?!a.expressions.empty():a.expressions.empty())&&a.garment_contacts.empty(),"Only editable original nonphysical identity assets are supported");
        Require(std::ranges::find(a.node_names,"Fate_Head")!=a.node_names.end(),"Fate original skeleton required");
        auto base=LoadSkinnedCharacterBytes(raw,error);Require(base.has_value(),"Original source importer rejected GLB");
        Require(SameRig(a,*base)&&a.primitives.size()==base->primitives.size(),"Original rig or topology changed");
        auto& meshes=g.doc.at("meshes");Require(meshes.size()==a.primitives.size(),"Original one primitive per mesh expected");
        Require(a.expressions.size()==base->expressions.size(),"Original authored expression groups changed");
        for(std::size_t i=0;i<a.expressions.size();++i){
            const auto& x=a.expressions[i];const auto& y=base->expressions[i];
            Require(x.id==y.id&&x.binary==y.binary&&x.binds.size()==y.binds.size(),"Original authored expression groups changed");
            for(std::size_t k=0;k<x.binds.size();++k){
                const auto& u=x.binds[k];const auto& v=y.binds[k];
                Require(u.mesh==v.mesh&&u.target==v.target&&u.weight==v.weight,"Original authored expression binding changed");
            }
        }
        for(const auto& anim:g.doc.value("animations",J::array()))for(const auto& c:anim.at("channels"))
            Require(c.at("target").at("path")!="weights","Animated morphs cannot be cooked as identity");
        std::optional<std::size_t> body,skirt;
        for(std::size_t i=0;i<a.primitives.size();++i)
        {
            const auto& p=a.primitives[i];const auto& q=base->primitives[i];
            Require(p.mesh==i&&q.mesh==i&&p.node==q.node&&p.skin==q.skin&&p.indices==q.indices&&p.material==q.material&&p.material,"Mesh mapping rejected");
            auto& m=meshes[i];Require(m.at("primitives").size()==1,"Multiple mesh primitives");
            auto& gp=m["primitives"][0];auto& at=gp.at("attributes");
            for(const auto& [key,val]:at.items())Require(key=="POSITION"||key=="NORMAL"||key=="TEXCOORD_0"||key=="JOINTS_0"||key=="WEIGHTS_0","Unsupported source attribute");
            const auto& v=a.vertex_streams.at(p.vertex_stream);const auto& bv=base->vertex_streams.at(q.vertex_stream);
            Require(v.size()==bv.size(),"Original vertex count changed");
            for(std::size_t k=0;k<v.size();++k)Require(v[k].joints==bv[k].joints&&v[k].weights==bv[k].weights,"Original skin weights altered");
            const auto& node=a.node_names.at(p.node);
            if(node=="Fate_BaseBody_v01")body=i;
            else if(node=="Fate_Original_Pleated_Skirt")skirt=i;
            else {
                const auto joints=at.at("JOINTS_0"),weights=at.at("WEIGHTS_0");
                auto replacement=Stream(g,v);replacement["JOINTS_0"]=joints;replacement["WEIGHTS_0"]=weights;at=std::move(replacement);
            }
            if(gp.contains("targets"))
            {
                auto& names=m.at("extras").at("targetNames");
                Require(names.size()==gp["targets"].size(),"Original morph catalog mismatch");
                J kept_names=J::array(),kept_targets=J::array();
                for(std::size_t t=0;t<names.size();++t){
                    const auto name=names[t].get<std::string>();
                    if(StaticTarget(name))continue;
                    Require(authored&&name.starts_with("FATE_EXP_")&&node!="Fate_BaseBody_v01"&&node!="Fate_Original_Pleated_Skirt",
                        "Dynamic expression cannot be discarded");
                    kept_names.push_back(name);kept_targets.push_back(gp["targets"][t]);
                }
                m.erase("weights");g.doc.at("nodes").at(p.node).erase("weights");
                if(kept_names.empty()){gp.erase("targets");m["extras"].erase("targetNames");}
                else{
                    // Version three references explicit node/target names, so
                    // the loader remaps compacted indices after static bake.
                    gp["targets"]=std::move(kept_targets);m["extras"]["targetNames"]=std::move(kept_names);
                    m["weights"]=J::array();
                    for(std::size_t t=0;t<gp["targets"].size();++t)m["weights"].push_back(0.);
                }
            }
        }
        Require(body&&skirt&&*body!=*skirt,"Original physical body/skirt pair missing");
        const auto& bp=a.primitives[*body];const auto& sp=a.primitives[*skirt];
        const auto& bv=a.vertex_streams.at(bp.vertex_stream);const auto& sv=a.vertex_streams.at(sp.vertex_stream);
        Require(bv.size()+sv.size()<65536,"Original shared physical stream exceeds limit");
        auto combined=bv;combined.insert(combined.end(),sv.begin(),sv.end());auto attrs=Stream(g,combined);
        const auto ba=meshes[*body]["primitives"][0]["attributes"],sa=meshes[*skirt]["primitives"][0]["attributes"];
        for(const auto* key:{"JOINTS_0","WEIGHTS_0"})
        {
            auto bi=ba.at(key).get<unsigned>(),si=sa.at(key).get<unsigned>();
            const auto ctype=g.doc["accessors"][bi]["componentType"].get<unsigned>();
            Require((std::string_view(key)=="JOINTS_0"&&(ctype==5121||ctype==5123))||
                (std::string_view(key)=="WEIGHTS_0"&&ctype==5126),"Unsupported original skin component");
            auto bbytes=g.AccessorBytes(bi,ctype,"VEC4",bv.size());
            bbytes+=g.AccessorBytes(si,ctype,"VEC4",sv.size());
            attrs[key]=g.Add(std::move(bbytes),ctype,"VEC4",combined.size(),34962);
        }
        meshes[*body]["primitives"][0]["attributes"]=attrs;meshes[*skirt]["primitives"][0]["attributes"]=attrs;
        std::string indices;
        for(auto i:sp.indices){Require(i<sv.size(),"Skirt index outside source");i+=static_cast<unsigned>(bv.size());indices.push_back(static_cast<char>(i&255));indices.push_back(static_cast<char>(i>>8));}
        meshes[*skirt]["primitives"][0]["indices"]=g.Add(std::move(indices),5123,"SCALAR",sp.indices.size(),34963);
        // Original body texture is opaque by construction. Do not alter alpha
        // or materials for any other mesh; gameplay collision uses this mask.
        auto& mat=g.doc.at("materials").at(*bp.material);
        Require(mat.at("name")=="Fate_BaseBody_Neutral","Original body material required");
        mat["alphaMode"]="MASK";mat["alphaCutoff"]=.5F;
        auto bytes=g.Finish();auto reloaded=LoadSkinnedCharacterBytes(bytes,error);
        Require(reloaded&&SameRig(a,*reloaded)&&reloaded->primitives.size()==a.primitives.size(),"Cooked GLB failed native reload");
        for(std::size_t i=0;i<a.primitives.size();++i)
        {
            const auto& p=a.primitives[i];const auto& r=reloaded->primitives[i];
            Require(p.mesh==r.mesh&&p.node==r.node&&p.skin==r.skin&&p.material==r.material&&p.indices.size()==r.indices.size(),"Cooked mesh mapping changed");
            std::size_t expression_targets=0;
            for(const auto& t:p.morph_targets)if(authored&&t.name.starts_with("FATE_EXP_"))
            {
                Require(expression_targets<r.morph_targets.size(),"Cooked authored expression lost");
                const auto& v=r.morph_targets[expression_targets++];
                Require(t.name==v.name&&t.default_weight==v.default_weight&&t.position&&v.position&&
                    !t.normal&&!v.normal&&!t.tangent&&!v.tangent&&
                    a.morph_delta_streams.at(*t.position)==reloaded->morph_delta_streams.at(*v.position),
                    "Cooked authored expression delta changed");
            }
            Require(expression_targets==r.morph_targets.size(),"Unexpected cooked dynamic targets");
            const std::size_t offset=i==*skirt?bv.size():0;
            const auto& old=a.vertex_streams.at(p.vertex_stream);const auto& cooked=reloaded->vertex_streams.at(r.vertex_stream);
            Require(cooked.size()>=offset+old.size(),"Cooked stream too small");
            for(std::size_t j=0;j<old.size();++j)
            {
                if(!SameVertex(old[j],cooked[j+offset]))
                {
                    const auto& x=old[j];const auto& y=cooked[j+offset];
                    throw std::runtime_error("Cooked vertex differs from evaluated identity at "+std::to_string(i)+":"+std::to_string(j)+
                        " position="+std::to_string(x.position!=y.position)+" normal="+std::to_string(x.normal!=y.normal)+
                        " uv="+std::to_string(x.uv0!=y.uv0)+" joints="+std::to_string(x.joints!=y.joints)+" weights="+std::to_string(x.weights!=y.weights));
                }
            }
            for(std::size_t j=0;j<p.indices.size();++j)Require(p.indices[j]+offset==r.indices[j],"Cooked triangle differs from source");
        }
        Require(reloaded->expressions.size()==a.expressions.size(),"Cooked authored expression groups changed");
        for(std::size_t i=0;i<a.expressions.size();++i){
            const auto& x=a.expressions[i];const auto& y=reloaded->expressions[i];
            Require(x.id==y.id&&x.binary==y.binary&&x.binds.size()==y.binds.size(),"Cooked authored expression groups changed");
            for(std::size_t k=0;k<x.binds.size();++k){
                const auto& u=x.binds[k];const auto& v=y.binds[k];
                Require(u.mesh==v.mesh&&u.weight==v.weight&&
                    a.primitives.at(u.mesh).morph_targets.at(u.target).name==
                        reloaded->primitives.at(v.mesh).morph_targets.at(v.target).name,
                    "Cooked semantic expression bind changed");
            }
        }
        auto hash=Digest(bytes);error.clear();return NativeOriginalCharacterCook{std::move(bytes),saved.character_runtime_sha256,saved.character_identity_sha256,std::move(hash)};
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}

#include "native_project_files.h"
#include <fstream>
#include <map>

namespace {
namespace fs=std::filesystem;
std::string Utf8(const fs::path& p){const auto s=p.u8string();return {s.begin(),s.end()};}
class CapturedProject final:public NativeProjectFileAccess
{
public:
    explicit CapturedProject(const fs::path& path):root(fs::canonical(path.parent_path())){}
    fs::path Local(const fs::path& path)const
    {
        const auto p=fs::canonical(path).lexically_relative(root);
        Require(!p.empty()&&!p.has_root_path()&&*p.begin()!=".."&&p!=".","Cook dependency leaves Project root");
        return p;
    }
    void BeforeRead(const fs::path& file)override{(void)Local(file);}
    void AfterRead(const fs::path& file,std::string_view bytes)override
    {
        const auto key=Local(file);const auto it=files.find(key);
        if(it!=files.end()){Require(it->second==bytes,"Cook dependency changed during read");return;}
        Require(bytes.size()<=64*1024*1024&&total<=256*1024*1024-bytes.size(),"Cook dependency size limit");
        total+=bytes.size();files.emplace(key,bytes);
    }
    const std::string& Read(const fs::path& path)const{return files.at(Local(path));}
    fs::path root;
    std::map<fs::path,std::string> files;
    std::size_t total{};
};
fs::path Relative(const J& x)
{
    auto p=fs::u8path(x.get<std::string>());
    Require(!p.empty()&&!p.has_root_path()&&std::ranges::none_of(p,[](const auto& part){return part==".."||part==".";}),"Expected Project-local path");
    return p;
}
void WriteNew(const fs::path& path,std::string_view bytes)
{
    fs::create_directories(path.parent_path());
    Require(!fs::exists(path),"Cook output path already present");
    std::ofstream file(path,std::ios::binary);file.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));file.close();
    Require(bool(file),"Cook output write failed");
}
struct PendingCook{
    fs::path dir;bool owned=false;
    ~PendingCook(){if(owned){std::error_code ec;fs::remove_all(dir,ec);}}
};
}
static std::optional<std::filesystem::path> CookOriginalCharacterProjectMode(
    const NativeProjectSource& saved_source,const NativeProject& saved,const fs::path& physical_template,
    const fs::path& new_directory,std::string& error,std::string_view expected_template_sha256,bool animated_eyelids)
{
    try
    {
        Require(saved.character&&!saved.empty_scene&&saved.additional_actors.empty(),"Single saved original character required");
        Require(new_directory.is_absolute()&&physical_template.is_absolute()&&!fs::exists(new_directory)&&
            fs::is_directory(new_directory.parent_path()),"Choose a new absolute output directory with an existing parent");
        CapturedProject author(saved_source.project_path),fixture(physical_template);
        const auto author_path=Utf8(saved_source.project_path),fixture_path=Utf8(physical_template);
        auto fresh=LoadNativeProjectWithFileAccess(author_path.c_str(),error,author);
        if(!fresh)return std::nullopt;
        Require(author.Read(saved_source.project_path)==saved_source.project_bytes&&author.Read(saved_source.recipe_path)==saved_source.recipe_bytes&&
            fresh->character_runtime_sha256==saved.character_runtime_sha256&&fresh->character_material_sha256==saved.character_material_sha256&&
            fresh->character_identity_sha256==saved.character_identity_sha256&&fresh->scene_runtime_sha256==saved.scene_runtime_sha256,"Creator revision changed; reopen before cooking");
        auto tpl=LoadNativeProjectWithFileAccess(fixture_path.c_str(),error,fixture);
        if(!tpl)return std::nullopt;
        Require(expected_template_sha256.empty()||Digest(fixture.Read(physical_template))==expected_template_sha256,"Physical template revision changed");
        Require(tpl->character&&tpl->character_binds_player&&tpl->character_locomotion&&tpl->character_walk_support&&tpl->additional_actors.empty()&&
            tpl->scene_runtime_sha256==fresh->scene_runtime_sha256&&CompatibleSkeleton(*tpl->character,*fresh->character),"Physical template must use the same original rig and scene");
        Require(std::ranges::any_of(tpl->character->garment_contacts,[](const auto& c){return c.jolt_cloth;}),"Physical template lacks signed Jolt garment");
        const auto source_doc=J::parse(saved_source.project_bytes);auto dest_doc=J::parse(fixture.Read(physical_template));
        const auto& sa=source_doc.at("character");auto& da=dest_doc.at("character");
        const auto smpath=author.root/Relative(sa.at("asset_manifest"));auto manifest=J::parse(author.Read(smpath));
        Require(manifest.at("license").at("id")=="Fate-Internal-Original","Only Fate-internal original authored assets can use this cooker");
        const auto& source_rt=manifest.at("runtime");
        auto baked=CookOriginalCharacterGlb(*fresh,author.Read(smpath.parent_path()/Relative(source_rt.at("entry"))),error);
        if(!baked)return std::nullopt;
        const bool authored_expressions=!fresh->character->expressions.empty();
        if(authored_expressions){
            // Exact source-authored presentation is independent of the
            // physical template and does not depend on generated v2 eyelids.
            if(sa.contains("facial_presentation"))da["facial_presentation"]=sa.at("facial_presentation");
            else da.erase("facial_presentation");
        }
        else if(animated_eyelids){
            baked->glb=AddOriginalEyelids(baked->glb,error);
            baked->cooked_sha256=Digest(baked->glb);
            da["facial_presentation"]={{"blink",{{"id","blink"},{"period_seconds",3.2},{"duration_seconds",.24}}}};
        }
        const auto template_manifest=Relative(da.at("asset_manifest"));const auto template_asset=J::parse(fixture.Read(fixture.root/template_manifest));
        const auto template_glb=template_manifest.parent_path()/Relative(template_asset.at("runtime").at("entry"));
        const auto template_material=Relative(da.at("material_profile").at("path"));
        auto physical=J::parse(fixture.Read(fixture.root/template_material));
        const auto source_mpath=author.root/Relative(sa.at("material_profile").at("path"));
        auto material=J::parse(author.Read(source_mpath));
        auto& mats=material.at("materials");
        for(auto& [slot,m]:mats.items())
        {
            auto region=m.value("region",std::string{});
            if(region.starts_with("Fate.BodyFit.")||region.starts_with("Fate.EyeFit."))m["region"]="";
            if(m.contains("face_field"))Require(m["face_field"].contains("png"),"Unsupported source face field");
        }
        mats.at("Fate_BaseBody_Neutral")["semantic"]="Skin";
        mats.at("Fate_Original_Pleated_Skirt")["semantic"]="Cloth";
        mats.at("Fate_Original_Pleated_Skirt")["region"]="Artist.DarkFabric";
        mats.at("Fate_Original_Pleated_Skirt")["garment_contact"]=physical.at("materials").at("Fate_Original_Pleated_Skirt").at("garment_contact");
        // Relocate only the two external PNG resources actually consumed by
        // the character material loader, from its exact captured author closure.
        // Keep the historical face resource naming and default output unchanged.
        const fs::path cooked_material="cooked-character/material.json";
        std::map<fs::path,std::string> new_files;
        for(auto& [slot,m]:mats.items())
        {
            const auto relocate_png=[&](const char* key,const char* stem,const char* mismatch){
                if(!m.contains(key))return;
                auto& field=m[key];const auto rel=Relative(field.at("png"));
                const auto& bytes=author.Read(source_mpath.parent_path()/rel);
                const auto digest=Digest(bytes);
                Require(digest==field.at("sha256").get<std::string>(),mismatch);
                const auto name=std::string(stem)+digest+".png";
                field["png"]=name;
                new_files[cooked_material.parent_path()/name]=bytes;
            };
            relocate_png("face_field","face-","Source face-field digest changed");
            relocate_png("internal_ink_distance","ink-","Source surface ink digest changed");
        }
        auto physical_text=material.dump(2)+"\n";
        manifest["asset"]["id"]="fate.character.original.cooked."+baked->cooked_sha256.substr(0,16);
        manifest["asset"]["name"]="Fate cooked original identity";
        manifest["runtime"]["entry"]="character.glb";manifest["runtime"]["sha256"]=baked->cooked_sha256;
        manifest["provenance"]["source"]="Fate native identity cooker; source GLB "+baked->source_asset_sha256+"; signed identity "+baked->source_identity_sha256;
        const fs::path cooked_manifest="cooked-character/character.asset.json";
        da["asset_manifest"]=cooked_manifest.generic_string();
        da["material_profile"]={{"path",cooked_material.generic_string()},{"sha256",Digest(physical_text)}};
        da.erase("identity_profile");
        if(sa.contains("original_iris_palette"))da["original_iris_palette"]=sa.at("original_iris_palette");
        else da.erase("original_iris_palette");
        if(sa.contains("original_hair_palette"))da["original_hair_palette"]=sa.at("original_hair_palette");
        else da.erase("original_hair_palette");
        if(sa.contains("original_skin_palette"))da["original_skin_palette"]=sa.at("original_skin_palette");
        else da.erase("original_skin_palette");
        dest_doc.erase("editor_hair_modules");dest_doc.erase("editor_character_cook_template");
        new_files[cooked_material]=std::move(physical_text);new_files[cooked_manifest]=manifest.dump(2)+"\n";
        new_files[cooked_manifest.parent_path()/"character.glb"]=std::move(baked->glb);
        const auto rel_project=fixture.Local(physical_template);const fs::path dest_project="cooked.project.json";
        new_files[dest_project]=dest_doc.dump(2)+"\n";
        J provenance={{"source_asset_sha256",baked->source_asset_sha256},{"source_identity_sha256",baked->source_identity_sha256},
            {"cooked_asset_sha256",baked->cooked_sha256},{"source_project_sha256",Digest(saved_source.project_bytes)},
            {"physical_template_sha256",Digest(fixture.Read(physical_template))}};
        new_files["cook-receipt.json"]=provenance.dump(2)+"\n";
        PendingCook pending{fs::path(new_directory).concat(".fate-cook-pending")};
        Require(fs::create_directory(pending.dir),"Cook output staging slot occupied");pending.owned=true;
        // Only signed files read by the physical template are copied; its original
        // character and project are not part of the new actor's dependencies.
        for(const auto& [file,bytes]:fixture.files)
        {
            if(file==rel_project||file==template_manifest||file==template_glb||file==template_material)continue;
            Require(!new_files.contains(file),"Cook dependency conflicts with generated path");
            WriteNew(pending.dir/file,bytes);
        }
        for(const auto& [file,bytes]:new_files)WriteNew(pending.dir/file,bytes);
        const auto verify_path=Utf8(pending.dir/dest_project);
        auto verified=LoadNativeProject(verify_path.c_str(),error);
        if(!verified)return std::nullopt;
        Require(verified->character&&verified->character_binds_player&&verified->character_locomotion&&
            verified->character_runtime_sha256==baked->cooked_sha256&&verified->character_identity_sha256.empty()&&
            verified->scene_runtime_sha256==fresh->scene_runtime_sha256&&(animated_eyelids?CompatibleSkeleton(*verified->character,*fresh->character):SameRig(*verified->character,*fresh->character))&&
            std::ranges::any_of(verified->character->garment_contacts,[](const auto& c){return c.jolt_cloth;}),"Cooked Project failed physical reload");
        const auto source_eye=std::ranges::find(fresh->character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
        const auto cooked_eye=std::ranges::find(verified->character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
        Require(source_eye!=fresh->character->materials.end()&&cooked_eye!=verified->character->materials.end()&&
            source_eye->texture_palette==cooked_eye->texture_palette,"Cooked original iris palette did not round-trip.");
        for(const auto* slot:{"Fate_Hair_Base","Fate_Hair_Cap_Painted"})
        {
            const auto original=std::ranges::find(fresh->character->materials,std::string(slot),&CharacterMaterial::name);
            const auto cooked=std::ranges::find(verified->character->materials,std::string(slot),&CharacterMaterial::name);
            Require(original!=fresh->character->materials.end()&&cooked!=verified->character->materials.end()&&
                original->texture_palette==cooked->texture_palette,"Cooked original hair palette did not round-trip.");
        }
        for(const auto* slot:{"Fate_Head_Skin","Fate_Neck_Skin","Fate_BaseBody_Neutral"})
        {
            const auto original=std::ranges::find(fresh->character->materials,std::string(slot),&CharacterMaterial::name);
            const auto cooked=std::ranges::find(verified->character->materials,std::string(slot),&CharacterMaterial::name);
            Require(original!=fresh->character->materials.end()&&cooked!=verified->character->materials.end()&&
                original->base_color==cooked->base_color&&original->texture_palette==cooked->texture_palette,
                "Cooked original skin palette did not round-trip.");
        }
        Require(!fs::exists(new_directory),"Cook output destination appeared during staging");
        fs::rename(pending.dir,new_directory);pending.owned=false;error.clear();return new_directory/dest_project;
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<std::filesystem::path> CookOriginalCharacterProject(
    const NativeProjectSource& source,const NativeProject& saved,const fs::path& physical_template,
    const fs::path& new_directory,std::string& error,std::string_view expected_template_sha256)
{return CookOriginalCharacterProjectMode(source,saved,physical_template,new_directory,error,expected_template_sha256,false);}
std::optional<std::filesystem::path> CookOriginalCharacterProjectAnimated(
    const NativeProjectSource& source,const NativeProject& saved,const fs::path& physical_template,
    const fs::path& new_directory,std::string& error,std::string_view expected_template_sha256)
{return CookOriginalCharacterProjectMode(source,saved,physical_template,new_directory,error,expected_template_sha256,true);}
