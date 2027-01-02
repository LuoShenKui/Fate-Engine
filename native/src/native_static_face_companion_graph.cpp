#include "native_static_face_companion_graph.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <deque>
#include <map>
#include <numeric>
#include <stdexcept>
#include <tuple>

namespace fate::static_character_inspection::companion_detail {
namespace {
constexpr std::size_t MaxV=500000,MaxT=500000,MaxRawCorners=MaxT/8;
void Need(bool x,std::string_view why){if(!x)throw std::runtime_error(std::string(why));}
void Keys(const J& j,std::initializer_list<std::string_view> keys){Need(j.is_object()&&j.size()==keys.size(),"Unexpected/missing graph evidence fields.");for(auto k:keys)Need(j.contains(std::string(k)),"Missing graph evidence field.");}
std::uint32_t Number(const J& j,std::size_t limit){Need(j.is_number_unsigned()||(j.is_number_integer()&&j.get<std::int64_t>()>=0),"Graph integer required.");const auto n=j.get<std::uint64_t>();Need(n<limit,"Graph integer exceeds actual bounded inventory.");return static_cast<std::uint32_t>(n);}
float F32(const J& j){Need(j.is_number(),"Graph actual POINT scalar must be numeric.");const auto d=j.get<double>();Need(std::isfinite(d)&&d>=0&&d<=1&&double(static_cast<float>(d))==d,"Graph actual POINT scalar must be exact finite float32.");return static_cast<float>(d);}
std::vector<std::uint32_t> IDs(const J& j,std::size_t limit){Need(j.is_array()&&!j.empty()&&j.size()<=limit,"Bounded explicit sorted graph ID rows.");std::vector<std::uint32_t> ids;ids.reserve(j.size());for(const auto& x:j){const auto i=Number(x,limit);Need(ids.empty()||ids.back()<i,"Graph IDs must be strictly sorted unique.");ids.push_back(i);}return ids;}
using Pair=std::array<std::uint32_t,2>;
Pair Ordered(std::uint32_t a,std::uint32_t b){return a<b?Pair{a,b}:Pair{b,a};}
struct Edge{Pair vertices;std::uint32_t face;auto operator<=>(const Edge&)const=default;};
using Links=std::vector<std::vector<std::uint32_t>>;
void Link(Links& links,std::uint32_t a,std::uint32_t b){links[a].push_back(b);links[b].push_back(a);}
std::vector<std::size_t> Components(const std::vector<bool>& mask,const Links& links){std::vector<bool> seen(mask.size());std::vector<std::size_t> sizes;for(std::uint32_t i=0;i<mask.size();++i)if(mask[i]&&!seen[i]){std::vector<std::uint32_t> stack{i};seen[i]=true;std::size_t n=0;while(!stack.empty()){auto a=stack.back();stack.pop_back();++n;for(auto b:links[a])if(mask[b]&&!seen[b]){seen[b]=true;stack.push_back(b);}}sizes.push_back(n);}std::ranges::sort(sizes);return sizes;}
std::vector<std::uint32_t> SetIDs(const std::vector<bool>& mask){std::vector<std::uint32_t> out;for(std::uint32_t i=0;i<mask.size();++i)if(mask[i])out.push_back(i);return out;}
struct RawGraph{std::vector<std::vector<std::uint32_t>> faces;std::vector<bool> owner;std::map<Pair,std::size_t> cross;std::size_t corners{};J receipt;};
RawGraph Raw(const GraphPins& pins,const J& inv,const J& prop,const J& dec,const J& measured){
    Need(inv.at("source_sha256")==std::string(pins.source)&&prop.at("source_sha256")==std::string(pins.source)&&prop.at("source_inventory_sha256")==std::string(pins.inventory),"Actual raw source/inventory/proposal lineage mismatch.");
    Keys(dec,{"schema","source_sha256","inventory_sha256","proposal_sha256","boundary_vertex_ids","zero_guard_rings","transition_rings","core_vertex_ids"});
    Need(dec.at("schema")=="fate.static-inspection.artist-raw-topology-rings.v1"&&dec.at("source_sha256")==std::string(pins.source)&&dec.at("inventory_sha256")==std::string(pins.inventory)&&dec.at("proposal_sha256")==std::string(pins.proposal),"Exact raw artist declaration source lineage mismatch.");
    const auto& verts=inv.at("raw_vertices_world");const auto& faces=inv.at("raw_faces");
    Need(verts.is_array()&&verts.size()>0&&verts.size()<=MaxV&&faces.is_array()&&faces.size()==pins.raw_face_count&&faces.size()>0&&faces.size()<=MaxRawCorners/3,"Bounded exact raw graph inventory.");
    for(const auto& v:verts){Need(v.is_array()&&v.size()==3,"Raw recorded source vertex shape.");for(const auto& f:v){Need(f.is_number()&&std::isfinite(f.get<double>()),"Raw recorded source geometry must be finite.");}}
    const auto nv=verts.size(),nf=faces.size();RawGraph out;out.faces.reserve(nf);out.owner.assign(nf,false);
    const auto owner=IDs(prop.at("reviewed_exterior_facekey_proposal_raw_ids"),nf);Need(Number(prop.at("actual_exterior_owner_face_count"),nf+1)==owner.size(),"Exact exterior owner count.");for(auto i:owner)out.owner[i]=true;
    std::vector<bool> owner_v(nv),excluded_v(nv),boundary(nv);Links face_links(nf),vertex_links(nv),boundary_links(nv);std::vector<Edge> edges;
    for(std::uint32_t i=0;i<nf;++i){const auto& f=faces[i];Need(f.is_array()&&f.size()>=3&&f.size()<=16&&f.size()<=MaxRawCorners-out.corners,"Raw face/actual L2 budget.");std::vector<std::uint32_t> v;for(const auto& x:f){auto a=Number(x,nv);Need(std::ranges::find(v,a)==v.end(),"Degenerate raw source face.");v.push_back(a);(out.owner[i]?owner_v:excluded_v)[a]=true;}out.corners+=v.size();for(unsigned j=0;j<v.size();++j)edges.push_back({Ordered(v[j],v[(j+1)%v.size()]),i});out.faces.push_back(std::move(v));}
    std::vector<bool> set_seen(nf);std::map<std::string,std::size_t> histogram;const auto& sets=inv.at("raw_face_sets");Need(sets.is_object(),"Exact raw face set inventory.");for(auto it=sets.begin();it!=sets.end();++it){for(auto i:IDs(it.value().at("faces"),nf)){Need(!set_seen[i],"Raw source face-set duplicate owner.");set_seen[i]=true;if(out.owner[i])++histogram[it.key()];}}
    Need(std::ranges::all_of(set_seen,[](bool x){return x;})&&J(histogram)==prop.at("actual_selected_face_set_histogram"),"Exact raw face-set footprint mismatch.");
    std::ranges::sort(edges);std::vector<Pair> boundary_edges;
    Need(edges.size()%2==0,"Raw graph edge multiplicity.");
    for(std::size_t i=0;i<edges.size();i+=2){const auto& a=edges[i];const auto& b=edges[i+1];Need(a.vertices==b.vertices&&a.face!=b.face&&(i+2==edges.size()||edges[i+2].vertices!=a.vertices),"Actual raw graph is not closed two-owner manifold.");++out.cross[Ordered(a.face,b.face)];
        const auto x=a.vertices[0],y=a.vertices[1];if(out.owner[a.face]&&out.owner[b.face]){Link(face_links,a.face,b.face);Link(vertex_links,x,y);}else if(out.owner[a.face]!=out.owner[b.face]){boundary_edges.push_back(a.vertices);boundary[x]=boundary[y]=true;Link(boundary_links,x,y);Link(vertex_links,x,y);}}
    Need(Components(out.owner,face_links)==std::vector<std::size_t>{owner.size()},"Disconnected exterior owner graph.");
    std::vector<Pair> claimed;const auto& bc=prop.at("actual_outer_and_inner_boundary_edges");Need(bc.is_array()&&bc.size()<=edges.size(),"Bounded claimed boundary edges.");for(const auto& e:bc){Need(e.is_array()&&e.size()==2,"Claimed boundary row shape.");claimed.push_back(Ordered(Number(e[0],nv),Number(e[1],nv)));}std::ranges::sort(claimed);std::ranges::sort(boundary_edges);Need(claimed==boundary_edges,"Exact actual outer/inner boundary edge mismatch.");
    for(std::size_t i=0;i<nv;++i)Need(boundary[i]==(owner_v[i]&&excluded_v[i])&&(!boundary[i]||boundary_links[i].size()==2),"Actual shared boundary not simple closed cycles.");
    auto sizes=Components(boundary,boundary_links);auto expected=prop.at("actual_boundary_component_sizes");Need(expected.is_array()&&expected.size()==sizes.size(),"Exact boundary cycle count.");std::vector<std::size_t> expected_sizes;for(const auto& x:expected)expected_sizes.push_back(Number(x,nv+1));std::ranges::sort(expected_sizes);Need(sizes==expected_sizes&&IDs(dec.at("boundary_vertex_ids"),nv)==SetIDs(boundary),"Actual declared boundary cycles differ.");
    std::vector<int> distance(nv,-1);std::deque<std::uint32_t> queue;for(const auto i:SetIDs(boundary)){distance[i]=0;queue.push_back(i);}int far=0;while(!queue.empty()){const auto a=queue.front();queue.pop_front();for(const auto b:vertex_links[a])if(distance[b]<0){distance[b]=distance[a]+1;far=std::max(far,distance[b]);queue.push_back(b);}}
    std::vector<std::vector<std::uint32_t>> layers(static_cast<std::size_t>(far)+1);for(std::uint32_t i=0;i<nv;++i){Need(owner_v[i]==(distance[i]>=0),"Incomplete actual exterior topology reachability.");if(distance[i]>=0)layers[distance[i]].push_back(i);}
    const auto& guards=dec.at("zero_guard_rings");const auto& rings=dec.at("transition_rings");Need(guards.is_array()&&rings.is_array()&&guards.size()>=1&&rings.size()>=2&&guards.size()+rings.size()<static_cast<std::size_t>(far),"Explicit guard/transition/core graph policy.");
    std::size_t depth=1;for(const auto& row:guards){Keys(row,{"distance","vertex_ids"});Need(Number(row.at("distance"),layers.size())==depth&&IDs(row.at("vertex_ids"),nv)==layers[depth],"Exact authored zero guard ring.");++depth;}
    float previous=0.F;std::vector<float> weights(nv);for(const auto& row:rings){Keys(row,{"distance","vertex_ids","weight"});const auto w=F32(row.at("weight"));Need(w>previous&&w<1.F&&Number(row.at("distance"),layers.size())==depth&&IDs(row.at("vertex_ids"),nv)==layers[depth],"Exact ordered authored transition ring.");for(auto i:layers[depth]){Need(!excluded_v[i],"Raw authored transition leaks excluded vertex.");weights[i]=w;}++depth;previous=w;}
    std::vector<std::uint32_t> core;for(std::uint32_t i=0;i<nv;++i)if(distance[i]>=static_cast<int>(depth)){Need(!excluded_v[i],"Raw authored core leaks excluded vertex.");weights[i]=1.F;core.push_back(i);}Need(IDs(dec.at("core_vertex_ids"),nv)==core,"Exact authored core IDs.");
    Keys(measured,{"schema","source_sha256","declaration_sha256","values"});Need(measured.at("schema")=="fate.static-inspection.measured-raw-point-ownership.v1"&&measured.at("source_sha256")==std::string(pins.source)&&measured.at("declaration_sha256")==std::string(pins.declaration),"Exact measured raw POINT source/declaration binding.");
    const auto& values=measured.at("values");Need(values.is_array()&&values.size()==nv,"Exact full raw POINT count.");std::size_t zero=0,full=0,transition=0;bool interior=false;
    for(unsigned i=0;i<nv;++i){const auto w=F32(values[i]);Need(w==weights[i]&&(!excluded_v[i]||w==0.F),"Actual raw POINT differs from declaration or leaks outside.");zero+=w==0.F;full+=w==1.F;transition+=w>0.F&&w<1.F;interior|=w>=.05F&&w<=.95F;}
    Need(interior,"Actual raw interior transition missing.");out.receipt={{"owner_faces",owner.size()},{"excluded_faces",nf-owner.size()},{"boundary_cycles",sizes},{"core_vertices",full},{"zero_guard_rings",guards.size()},{"transition_vertices",transition},{"zero_vertices",zero},{"raw_declared_field_exact",true},{"actual_l2_verified",false},{"art_accepted",false}};return out;
}
// Canonical compact numerical array lexer, no parent-row JSON DOM. The
// writer emits these exact JSON arrays (optional final newline allowed).
class NumericCursor {
public:
    explicit NumericCursor(std::string_view s):s_(s){}
    bool Take(char c){if(at_<s_.size()&&s_[at_]==c){++at_;return true;}return false;}
    void Expect(char c){Need(Take(c),"Invalid canonical graph array punctuation.");}
    std::uint32_t Unsigned(std::size_t limit){const auto t=Token();Need(!t.empty()&&(t.size()==1||t[0]!='0')&&std::ranges::all_of(t,[](char c){return c>='0'&&c<='9';}),"Expected canonical nonnegative graph ID.");std::uint32_t n{};const auto r=std::from_chars(t.data(),t.data()+t.size(),n);Need(r.ec==std::errc{}&&r.ptr==t.data()+t.size()&&n<limit,"Actual graph row ID out of bounds.");return n;}
    float Scalar(){const auto t=Token();Need(JsonNumber(t),"Actual canonical numeric scalar required.");double d{};const auto r=std::from_chars(t.data(),t.data()+t.size(),d,std::chars_format::general);Need(r.ec==std::errc{}&&r.ptr==t.data()+t.size()&&std::isfinite(d)&&d>=0&&d<=1&&double(static_cast<float>(d))==d,"Actual evaluated exact float32 POINT scalar required.");return static_cast<float>(d);}
    void Finish(){Take('\n');Need(at_==s_.size(),"Unexpected graph array trailing bytes.");}
private:
    std::string_view s_;std::size_t at_{};
    static bool JsonNumber(std::string_view t){std::size_t i=0;const auto digit=[&](){return i<t.size()&&t[i]>='0'&&t[i]<='9';};if(i<t.size()&&t[i]=='-')++i;if(!digit())return false;if(t[i]=='0')++i;else while(digit())++i;if(i<t.size()&&t[i]=='.'){++i;if(!digit())return false;while(digit())++i;}if(i<t.size()&&(t[i]=='e'||t[i]=='E')){++i;if(i<t.size()&&(t[i]=='+'||t[i]=='-'))++i;if(!digit())return false;while(digit())++i;}return i==t.size();}
    std::string_view Token(){const auto start=at_;while(at_<s_.size()&&s_[at_]!=','&&s_[at_]!=']'){Need(at_-start<64,"Graph number token budget.");++at_;}return s_.substr(start,at_-start);}
};
std::vector<float> Values(std::string_view bytes){NumericCursor p(bytes);p.Expect('[');std::vector<float> out;do{Need(out.size()<MaxV,"Actual full evaluated POINT vertex budget.");out.push_back(p.Scalar());}while(p.Take(','));p.Expect(']');p.Finish();return out;}
std::vector<ParentTriangle> Parents(std::string_view bytes,std::size_t nf,std::size_t nv,std::size_t expected){NumericCursor p(bytes);p.Expect('[');std::vector<ParentTriangle> out;out.reserve(expected);do{Need(out.size()<expected,"Actual full evaluated triangle budget.");p.Expect('[');ParentTriangle row{};row.parent=p.Unsigned(nf);p.Expect(',');p.Expect('[');row.vertices[0]=p.Unsigned(nv);p.Expect(',');row.vertices[1]=p.Unsigned(nv);p.Expect(',');row.vertices[2]=p.Unsigned(nv);p.Expect(']');p.Expect(']');Need(row.vertices[0]!=row.vertices[1]&&row.vertices[1]!=row.vertices[2]&&row.vertices[0]!=row.vertices[2],"Degenerate actual evaluated indexed triangle.");out.push_back(row);}while(p.Take(','));p.Expect(']');p.Finish();Need(out.size()==expected,"Exact full evaluated triangle count.");return out;}
}
GraphEvidence ValidateGraphEvidence(const GraphPins& pins,const J& inventory,const J& proposal,const J& declaration,const J& raw_point,
    std::string_view values_bytes,std::string_view parent_bytes,const J& selection,const J& base_request,const J& table)
{
    const auto raw=Raw(pins,inventory,proposal,declaration,raw_point);GraphEvidence result;result.raw=raw.receipt;
    result.evaluated_values=Values(values_bytes);const auto nv=result.evaluated_values.size();const auto rows=Parents(parent_bytes,raw.faces.size(),nv,raw.corners*8);result.full_triangle_count=rows.size();
    Keys(selection,{"schema","source_sha256","evaluated_l2_sha256","skin_triangles"});Need(selection.at("schema")=="fate.static-inspection.explicit-l2-mask.v1"&&selection.at("source_sha256")==std::string(pins.source)&&selection.at("evaluated_l2_sha256")==std::string(pins.evaluated),"Exact measured selection source/evaluation lineage.");
    result.selected_triangles=IDs(selection.at("skin_triangles"),rows.size());const auto requested_faces=IDs(base_request.at("skin_raw_faces"),raw.faces.size());std::vector<bool> requested(raw.faces.size());for(auto i:requested_faces)requested[i]=true;
    std::vector<bool> all(nv),selected(nv);std::vector<std::size_t> parent_counts(raw.faces.size());std::vector<Edge> edges;edges.reserve(rows.size()*3);std::size_t excluded=0,selection_cursor=0;
    for(std::uint32_t i=0;i<rows.size();++i){const auto& row=rows[i];++parent_counts[row.parent];const bool in_selection=selection_cursor<result.selected_triangles.size()&&result.selected_triangles[selection_cursor]==i;
        Need(in_selection==requested[row.parent],"Actual complete evaluated selected raw parent footprint mismatch.");if(in_selection){++selection_cursor;result.selected_corners.push_back(row.vertices);}
        for(unsigned k=0;k<3;++k){auto v=row.vertices[k];all[v]=true;selected[v]=selected[v]||in_selection;if(!raw.owner[row.parent]){Need(result.evaluated_values[v]==0.F,"Actual excluded evaluated parent corner not exactly zero.");++excluded;}edges.push_back({Ordered(v,row.vertices[(k+1)%3]),row.parent});}}
    Need(selection_cursor==result.selected_triangles.size()&&std::ranges::all_of(all,[](bool b){return b;}),"Unused full evaluated vertex or missing selected parent row.");
    for(unsigned i=0;i<raw.faces.size();++i)Need(parent_counts[i]==8*raw.faces[i].size(),"Actual full evaluated raw-parent child multiplicity mismatch.");
    std::ranges::sort(edges);Need(edges.size()%2==0,"Actual full evaluated graph multiplicity.");std::map<Pair,std::size_t> cross;
    for(std::size_t i=0;i<edges.size();i+=2){const auto& a=edges[i];const auto& b=edges[i+1];Need(a.vertices==b.vertices&&(i+2==edges.size()||edges[i+2].vertices!=a.vertices),"Actual full evaluated graph must be closed two-owner.");if(a.face!=b.face)++cross[Ordered(a.face,b.face)];}
    auto expected=raw.cross;for(auto& [_,n]:expected)n*=4;Need(cross==expected,"Actual full evaluated cross-parent adjacency mismatch.");
    const auto ids=SetIDs(selected);std::size_t zero=0,full=0,transition=0;bool interior=false;for(auto i:ids){const auto w=result.evaluated_values[i];zero+=w==0.F;full+=w==1.F;transition+=w>0.F&&w<1.F;interior|=w>=.05F&&w<=.95F;}Need(zero&&full&&transition&&interior,"Actual selected evaluated scalar support missing.");
    result.graph={{"selected_vertices",ids.size()},{"zero_vertices",zero},{"core_vertices",full},{"transition_vertices",transition},{"excluded_zero_corners",excluded},{"bound_evaluated_graph_policy_checked",true},{"dcc_interpolation_verified",false},{"art_accepted",false}};
    Keys(table,{"schema","source_sha256","authored_source_sha256","evaluated_l2_sha256","mask_sha256","witness_sha256","attribute","authored_attribute","rows"});
    Need(table.at("schema")=="fate.static-inspection.skin-ownership.v1"&&table.at("source_sha256")==std::string(pins.source)&&table.at("authored_source_sha256")==std::string(pins.authored)&&table.at("evaluated_l2_sha256")==std::string(pins.evaluated)&&table.at("mask_sha256")==std::string(pins.selection)&&table.at("witness_sha256")==std::string(pins.witness)&&table.at("attribute")=="_FATE_FACE_OWNERSHIP","Actual selected table exact source/field lineage mismatch.");
    const auto& label=table.at("authored_attribute");Need(label.is_string(),"Explicit authored POINT attribute name.");const auto name=label.get<std::string>();Need(!name.empty()&&name.size()<=128&&std::ranges::none_of(name,[](unsigned char c){return c<32||c==127;}),"Bounded explicit authored POINT label.");
    const auto& sr=table.at("rows");Need(sr.is_array()&&sr.size()==ids.size(),"Exact complete selected evaluated source-ID table count.");result.selected_table.reserve(ids.size());for(unsigned i=0;i<ids.size();++i){const auto& r=sr[i];Need(r.is_array()&&r.size()==2&&Number(r[0],nv)==ids[i],"Selected ownership table missing or foreign source ID.");const auto w=F32(r[1]);Need(w==result.evaluated_values[ids[i]],"Selected source scalar differs from actual full evaluated field.");result.selected_table.push_back({ids[i],w});}
    return result;
}
}
