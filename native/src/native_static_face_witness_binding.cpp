#include "native_static_face_witness_binding.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <streambuf>
#include <unordered_map>
#include <vector>

namespace fate::static_character_inspection {
namespace {
using J=nlohmann::json;
constexpr std::size_t MaxVertices=500000,MaxTriangles=500000,MaxIndices=1500000;
constexpr std::uintmax_t MaxBytes=256U*1024U*1024U;
void Need(bool value,std::string_view why){if(!value)throw std::runtime_error(std::string(why));}
bool Pin(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');});}
// Hash all actual bytes in the same bounded stream used by SAX. An exact
// external size preflight remains caller responsibility; even an arbitrary
// longer stream cannot bypass this local byte budget or inject trailing data.
class BoundedBuffer final:public std::streambuf{
public:
    BoundedBuffer(std::istream& source,std::uintmax_t bytes):source_(source),expected_(bytes){}
    std::string Finish(){Need(read_==expected_&&gptr()==egptr()&&!source_.bad()&&source_.peek()==std::char_traits<char>::eof()&&!source_.bad(),"Witness stream length or trailing bytes mismatch.");hash_.finish();return picosha2::get_hash_hex_string(hash_);}
protected:
    int_type underflow() override{
        if(gptr()&&gptr()<egptr())return traits_type::to_int_type(*gptr());
        if(read_==expected_)return traits_type::eof();
        const auto count=static_cast<std::streamsize>(std::min<std::uintmax_t>(block_.size(),expected_-read_));
        source_.read(block_.data(),count);Need(source_.gcount()==count&&!source_.bad(),"Truncated measured witness stream.");
        read_+=static_cast<std::uintmax_t>(count);
        // Bound individual lexical tokens before the JSON lexer can allocate
        // a malformed megabyte string/number. Escaped UTF-8 role labels are
        // supported; SAX still checks decoded strings and syntax exactly.
        for(std::streamsize i=0;i<count;++i)Scan(block_[static_cast<std::size_t>(i)]);
        hash_.process(block_.begin(),block_.begin()+count);
        setg(block_.data(),block_.data(),block_.data()+count);return traits_type::to_int_type(*gptr());
    }
private:
    std::istream& source_;std::uintmax_t expected_,read_{};std::array<char,8192> block_{};picosha2::hash256_one_by_one hash_;
    bool in_string_{},escape_{};std::size_t token_{};
    void Scan(char c){
        if(in_string_){Need(++token_<=2048,"Measured witness lexical string budget.");if(escape_)escape_=false;else if(c=='\\')escape_=true;else if(c=='"'){in_string_=false;token_=0;}return;}
        if(c=='"'){in_string_=true;token_=0;return;}
        if(c=='{'||c=='}'||c=='['||c==']'||c==','||c==':'||c==' '||c=='\t'||c=='\r'||c=='\n'){token_=0;return;}
        Need(++token_<=128,"Measured witness lexical number/token budget.");
    }
};
struct CornerKey {
    std::uint32_t source{};
    std::array<float,3> position,normal;
    std::array<float,2> uv;
    bool operator==(const CornerKey&)const=default;
};
struct CornerHash {
    std::size_t operator()(const CornerKey& k)const noexcept{
        std::size_t h=std::hash<std::uint32_t>{}(k.source);
        const auto feed=[&](float f){const auto v=f==0.F?0U:std::bit_cast<std::uint32_t>(f);h^=std::hash<std::uint32_t>{}(v)+0x9e3779b9U+(h<<6)+(h>>2);};
        for(float f:k.position)feed(f);for(float f:k.normal)feed(f);for(float f:k.uv)feed(f);return h;
    }
};
void Keys(const J& j,std::initializer_list<std::string_view> keys){Need(j.is_object()&&j.size()==keys.size(),"Unexpected measured triangle/corner fields.");for(auto k:keys)Need(j.contains(std::string(k)),"Missing measured triangle/corner field.");}
std::uint32_t ID(const J& j,std::size_t limit){Need(j.is_number_unsigned()||(j.is_number_integer()&&j.get<std::int64_t>()>=0),"Measured source ID must be integer.");const auto n=j.get<std::uint64_t>();Need(n<limit,"Measured source ID out of bounds.");return static_cast<std::uint32_t>(n);}
template<std::size_t N> std::array<float,N> Vec(const J& j){Need(j.is_array()&&j.size()==N,"Measured corner vector shape mismatch.");std::array<float,N> v{};for(std::size_t i=0;i<N;++i){Need(j[i].is_number(),"Measured corner vector must be numeric.");const auto f=j[i].get<double>();Need(std::isfinite(f)&&std::abs(f)<=128.0,"Measured corner must fit exact writer finite 128-unit bound.");v[i]=static_cast<float>(f);}return v;}
CornerKey Corner(const J& j){
    Keys(j,{"vertex","position","normal","uv"});const auto p=Vec<3>(j.at("position")),n=Vec<3>(j.at("normal"));const auto uv=Vec<2>(j.at("uv"));
    Need(std::abs(std::hypot(n[0],n[1],n[2])-1.F)<=.002F,"Measured authored normal must be unit length.");
    // Existing source serializer convention, including explicit f32 rounding
    // before axis conversion / UV flip. Compare RAW GLB normals, not the
    // normalized normals of the typed rendering decoder.
    const auto flipped=1.0-double(uv[1]);Need(std::isfinite(flipped)&&std::abs(flipped)<=128.0,"Measured post-flip UV exceeds exact writer bound.");
    return {ID(j.at("vertex"),MaxVertices),{p[0],p[2],-p[1]},{n[0],n[2],-n[1]},{uv[0],static_cast<float>(flipped)}};
}
// A tiny bounded generic JSON collector for ONE triangle, nested vectors
// and corners only. All other witness fields are streamed by exact schema.
class TriangleCollector {
public:
    void Reset(){stack_.clear();value_=nullptr;events_=0;}
    void Object(){Event();Push(J::object());}
    void Array(){Event();Push(J::array());}
    void Key(const std::string& k){Event();Need(!stack_.empty()&&stack_.back().value.is_object()&&stack_.back().pending.empty()&&!k.empty()&&k.size()<=32&&!stack_.back().value.contains(k),"Duplicate or invalid measured triangle member.");stack_.back().pending=k;}
    bool End(bool object){Event();Need(!stack_.empty()&&stack_.back().value.is_object()==object&&stack_.back().pending.empty(),"Invalid measured triangle container.");auto v=std::move(stack_.back().value);stack_.pop_back();if(stack_.empty()){value_=std::move(v);return true;}Add(std::move(v));return false;}
    void Scalar(J v){Event();Need(!v.is_string()||v.get_ref<const std::string&>().size()<=256,"Measured triangle string budget.");Add(std::move(v));}
    const J& Value()const{return value_;}
private:
    struct Frame {J value;std::string pending;};
    std::vector<Frame> stack_;J value_;unsigned events_{};
    void Event(){Need(++events_<=128,"Measured triangle event budget.");}
    void Push(J v){Need(stack_.size()<6,"Measured triangle nesting budget.");stack_.push_back({std::move(v),{}});}
    void Add(J v){Need(!stack_.empty(),"Measured triangle missing container.");auto& f=stack_.back();Need(f.value.size()<16,"Measured triangle member budget.");if(f.value.is_array())f.value.push_back(std::move(v));else{Need(!f.pending.empty(),"Missing measured triangle member name.");f.value[f.pending]=std::move(v);f.pending.clear();}}
};
class WitnessSax final:public nlohmann::json_sax<J>{
public:
    WitnessSax(const FaceWitnessBinding& b,FaceWitnessProof& p,StaticWitnessSourceRows* rows=nullptr):binding_(b),proof_(p),rows_(rows),table_seen_(b.selected_table.size()){}
    bool null()override{return Scalar(nullptr);}
    bool boolean(bool v)override{return Scalar(v);}
    bool number_integer(number_integer_t v)override{return Scalar(v);}
    bool number_unsigned(number_unsigned_t v)override{return Scalar(v);}
    bool number_float(number_float_t v,const string_t&)override{Need(std::isfinite(v),"Nonfinite measured witness number.");return Scalar(v);}
    bool string(string_t& v)override{Need(v.size()<=256,"Measured witness text budget.");return Scalar(v);}
    bool binary(binary_t&)override{return false;}
    bool start_object(std::size_t)override{
        if(state_==State::Start){state_=State::Root;return true;}
        if(state_==State::Surfaces){Need(role_<3,"Unexpected fourth measured role.");role_field_=0;pending_=false;state_=State::Role;StartRole();return true;}
        if(state_==State::Triangles){collector_.Reset();collector_.Object();state_=State::Triangle;return true;}
        if(state_==State::Triangle){collector_.Object();return true;}
        return false;
    }
    bool end_object()override{
        if(state_==State::Triangle){if(collector_.End(true)){CheckTriangle(collector_.Value());state_=State::Triangles;}return true;}
        if(state_==State::Role){Need(!pending_&&role_field_==RoleFields.size(),"Incomplete measured role.");FinishRole();++role_;state_=State::Surfaces;return true;}
        if(state_==State::Root){Need(!pending_&&root_field_==RootFields.size()&&role_==3,"Incomplete measured root.");state_=State::Done;return true;}
        return false;
    }
    bool start_array(std::size_t)override{
        if(state_==State::Triangle){collector_.Array();return true;}
        if(state_==State::Root&&pending_&&root_field_==4){pending_=false;++root_field_;state_=State::Surfaces;return true;}
        if(state_==State::Role&&pending_&&role_field_==6){pending_=false;++role_field_;state_=State::Triangles;return true;}
        return false;
    }
    bool end_array()override{
        if(state_==State::Triangle){Need(!collector_.End(false),"Expected measured triangle object.");return true;}
        if(state_==State::Triangles){state_=State::Role;return true;}
        if(state_==State::Surfaces){Need(role_==3,"Missing measured role.");state_=State::Root;return true;}
        return false;
    }
    bool key(string_t& k)override{
        if(state_==State::Triangle){collector_.Key(k);return true;}
        if(state_==State::Root){Need(!pending_&&root_field_<RootFields.size()&&k==RootFields[root_field_],"Unexpected/duplicate/noncanonical measured root field.");pending_=true;return true;}
        if(state_==State::Role){Need(!pending_&&role_field_<RoleFields.size()&&k==RoleFields[role_field_],"Unexpected/duplicate/noncanonical measured role field.");pending_=true;return true;}
        return false;
    }
    bool parse_error(std::size_t,const std::string&,const nlohmann::detail::exception&)override{return false;}
    void Finish(){Need(state_==State::Done&&std::ranges::all_of(table_seen_,[](bool x){return x;}),"Incomplete measured witness or unused selected source scalar row.");proof_.selected_source_vertices=table_seen_.size();}
private:
    enum class State{Start,Root,Surfaces,Role,Triangles,Triangle,Done};
    static constexpr std::array<std::string_view,5> RootFields{"evaluated_l2_sha256","mask_sha256","schema","source_sha256","surfaces"};
    static constexpr std::array<std::string_view,7> RoleFields{"image_sha256","material","mirrored","node","role","source_triangle_count","triangles"};
    const FaceWitnessBinding& binding_;FaceWitnessProof& proof_;StaticWitnessSourceRows* rows_{};TriangleCollector collector_;
    State state_=State::Start;std::size_t root_field_{},role_field_{},role_{},triangle_{};bool pending_{};
    std::vector<bool> table_seen_,index_seen_;std::size_t next_index_{};
    std::vector<CornerKey> source_by_index_;
    std::unordered_map<CornerKey,std::uint32_t,CornerHash> index_by_corner_;
    std::unordered_map<std::uint32_t,std::array<float,3>> position_by_source_;
    bool Scalar(J v){
        if(state_==State::Triangle){collector_.Scalar(std::move(v));return true;}
        if(state_==State::Root){Need(pending_&&root_field_<4,"Unexpected measured root value.");
            const std::array<std::string_view,4> expected{binding_.evaluated_l2_sha256,binding_.selection_sha256,"fate.static-inspection.measured-triangles.v1",binding_.source_sha256};
            Need(v.is_string()&&v.get<std::string>()==expected[root_field_],"Measured witness exact source/selection/evaluation/schema mismatch.");++root_field_;pending_=false;return true;}
        if(state_==State::Role){Need(pending_&&role_field_<6,"Unexpected measured role value.");const auto& r=binding_.roles[role_];
            if(role_field_==2)Need(v.is_boolean()&&v.get<bool>()==r.mirrored_source,"Measured role mirrored source mismatch.");
            else if(role_field_==5){
                const auto n=ID(v,MaxTriangles+1);
                if(rows_&&role_==0){Need(n>0&&binding_.skin_triangles.back()<n,"Bounded declared measured Skin source triangle count.");rows_->source_triangle_counts[role_]=n;}
                else {Need(n==r.source_triangle_count,"Measured role source triangle count mismatch.");if(rows_)rows_->source_triangle_counts[role_]=n;}
            }
            else{const std::array<std::string_view,5> expected{r.pigment_sha256,r.material,{},r.node,r.role};Need(v.is_string()&&v.get<std::string>()==expected[role_field_],"Measured role/pigment identity mismatch.");}
            ++role_field_;pending_=false;return true;}
        return false;
    }
    void StartRole(){const auto& r=binding_.roles[role_];triangle_=0;next_index_=0;index_seen_.assign(r.positions.size(),false);source_by_index_.resize(r.positions.size());index_by_corner_.clear();position_by_source_.clear();index_by_corner_.reserve(r.positions.size());position_by_source_.reserve(r.positions.size());}
    void CheckTriangle(const J& j){const auto& r=binding_.roles[role_];Keys(j,{"triangle","corners"});Need(triangle_<r.indices.size()/3,"Too many measured triangles for raw role.");
        const auto expected=role_?static_cast<std::uint32_t>(triangle_):binding_.skin_triangles[triangle_];Need(ID(j.at("triangle"),rows_?rows_->source_triangle_counts[role_]:r.source_triangle_count)==expected,"Measured source triangle selection/order mismatch.");
        const auto& rows=j.at("corners");Need(rows.is_array()&&rows.size()==3,"Expected exactly three measured oriented corners.");
        std::array<CornerKey,3> corners{Corner(rows[0]),Corner(rows[1]),Corner(rows[2])};Need(corners[0].source!=corners[1].source&&corners[1].source!=corners[2].source&&corners[0].source!=corners[2].source,"Degenerate measured source triangle IDs.");
        if(rows_)rows_->corners[role_].push_back({corners[0].source,corners[1].source,corners[2].source});
        else if(role_==0)Need(std::array{corners[0].source,corners[1].source,corners[2].source}==binding_.skin_source_corners[triangle_],"Measured Skin source corner order differs from actual full evaluated parent row.");
        if(r.mirrored_source)std::swap(corners[1],corners[2]);
        for(unsigned k=0;k<3;++k){const auto& c=corners[k];const auto index=r.indices[3*triangle_+k];Need(index<r.positions.size(),"Raw GLB index bounds.");
            Need(r.positions[index]==c.position&&r.normals[index]==c.normal&&r.uv[index]==c.uv,"Raw oriented position/normal/UV corner mismatch.");
            const auto [p,new_source]=position_by_source_.emplace(c.source,c.position);Need(new_source||p->second==c.position,"Inconsistent measured source vertex position.");
            const auto [rev,new_corner]=index_by_corner_.emplace(c,index);Need(new_corner||rev->second==index,"Duplicate split index for same measured corner identity.");
            if(index_seen_[index])Need(source_by_index_[index]==c,"Raw index aliases distinct source seam identities.");
            else{Need(index==next_index_,"Raw index is not exact canonical first-encounter vertex order.");++next_index_;source_by_index_[index]=c;index_seen_[index]=true;}
            if(role_==0&&!rows_){const auto table=binding_.selected_table;const auto it=std::lower_bound(table.begin(),table.end(),c.source,[](const auto& row,std::uint32_t id){return row.source_vertex<id;});
                Need(it!=table.end()&&it->source_vertex==c.source&&r.marked_scalars[index]==it->value,"Actual indexed Skin scalar differs from exact measured source vertex table.");table_seen_[static_cast<std::size_t>(it-table.begin())]=true;}
        }
        ++triangle_;
    }
    void FinishRole(){const auto& r=binding_.roles[role_];Need(triangle_==r.indices.size()/3&&next_index_==r.positions.size()&&std::ranges::all_of(index_seen_,[](bool x){return x;}),"Missing measured triangles or unused raw indexed vertex.");
        proof_.oriented_corners[role_]=triangle_*3;proof_.unique_indexed_vertices[role_]=r.positions.size();
        if(role_==0){Need(r.positions.size()>=position_by_source_.size(),"Invalid source seam count.");proof_.same_source_split_vertices=r.positions.size()-position_by_source_.size();}}
};
}

namespace {
bool VerifyWitness(std::istream& input,std::uintmax_t exact_bytes,
    const FaceWitnessBinding& binding,FaceWitnessProof& proof,StaticWitnessSourceRows* rows,std::string& error)
{
    proof={};
    try{
        Need(exact_bytes>0&&exact_bytes<=MaxBytes&&Pin(binding.witness_sha256)&&Pin(binding.source_sha256)&&Pin(binding.evaluated_l2_sha256)&&Pin(binding.selection_sha256),"Exact bounded measured witness integrity inputs.");
        constexpr std::array<std::string_view,3> names{"Skin","LeftEye","RightEye"};std::size_t total_v=0,total_i=0;
        for(unsigned i=0;i<3;++i){const auto& r=binding.roles[i];Need(r.role==names[i]&&!r.node.empty()&&!r.material.empty()&&Pin(r.pigment_sha256)&&r.source_triangle_count>0&&r.source_triangle_count<=MaxTriangles,"Exact bounded expected raw role identity.");
            Need(!r.positions.empty()&&r.positions.size()<=MaxVertices-total_v&&r.positions.size()==r.normals.size()&&r.positions.size()==r.uv.size()&&!r.indices.empty()&&r.indices.size()%3==0&&r.indices.size()<=MaxIndices-total_i,"Bounded actual raw role streams.");
            total_v+=r.positions.size();total_i+=r.indices.size();
            Need(i?(r.marked_scalars.empty()&&r.source_triangle_count==r.indices.size()/3):((rows?r.marked_scalars.empty():r.marked_scalars.size()==r.positions.size())&&binding.skin_triangles.size()==r.indices.size()/3),"Exact actual Skin scalar/selection or complete separate eye streams.");
        }
        Need(!binding.skin_triangles.empty()&&(rows?binding.skin_source_corners.empty():binding.skin_source_corners.size()==binding.skin_triangles.size())&&std::ranges::is_sorted(binding.skin_triangles)&&std::adjacent_find(binding.skin_triangles.begin(),binding.skin_triangles.end())==binding.skin_triangles.end()&&binding.skin_triangles.back()<binding.roles[0].source_triangle_count,"Exact sorted Skin source triangle selection.");
        const auto table=binding.selected_table;if(rows){Need(table.empty(),"Static witness must not contain selected scalar table.");}else{Need(!table.empty()&&table.size()<=MaxVertices,"Bounded complete selected source scalars.");bool zero=false,core=false,interior=false;
        for(std::size_t i=0;i<table.size();++i){const auto& r=table[i];Need(r.source_vertex<MaxVertices&&(!i||table[i-1].source_vertex<r.source_vertex)&&std::isfinite(r.value)&&r.value>=0.F&&r.value<=1.F,"Invalid sorted finite selected source scalar row.");zero|=r.value==0.F;core|=r.value==1.F;interior|=r.value>=.05F&&r.value<=.95F;}
        Need(zero&&core&&interior,"Missing actual selected zero/core/transition samples.");}
        BoundedBuffer buffer(input,exact_bytes);std::istream bounded(&buffer);FaceWitnessProof candidate{};StaticWitnessSourceRows candidate_rows;WitnessSax sax(binding,candidate,rows?&candidate_rows:nullptr);
        Need(J::sax_parse(bounded,&sax),"Measured witness strict streaming parse failed.");sax.Finish();Need(buffer.Finish()==binding.witness_sha256,"Exact measured witness stream SHA mismatch.");
        proof=candidate;if(rows)*rows=std::move(candidate_rows);error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
}
bool VerifyFaceWitnessBinding(std::istream& input,std::uintmax_t bytes,
    const FaceWitnessBinding& binding,FaceWitnessProof& proof,std::string& error){
    return VerifyWitness(input,bytes,binding,proof,nullptr,error);
}
bool VerifyStaticWitnessBinding(std::istream& input,std::uintmax_t bytes,
    const FaceWitnessBinding& binding,StaticWitnessSourceRows& rows,std::string& error){
    rows={};FaceWitnessProof proof;return VerifyWitness(input,bytes,binding,proof,&rows,error);
}
}
