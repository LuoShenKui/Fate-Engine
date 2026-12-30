#include "native_project.h"
#include "native_character_motion.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using J=nlohmann::json;
using V=std::array<double,3>;
using T=std::array<std::uint32_t,3>;
void Require(bool ok,const std::string& text){if(!ok)throw std::runtime_error(text);}
V Read(const std::array<float,3>& p){return {p[0],p[1],p[2]};}
V Sub(const V& a,const V& b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V Cross(const V& a,const V& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double Dot(const V& a,const V& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double Norm(const V& a){return std::sqrt(Dot(a,a));}
V Normal(const std::vector<V>& p,const T& t){return Cross(Sub(p[t[1]],p[t[0]]),Sub(p[t[2]],p[t[0]]));}
std::string Group(const std::string& n)
{
    const std::string side=n.ends_with(".L")?"left-":n.ends_with(".R")?"right-":"";
    if(n.find("UpperArm")!=std::string::npos)return side+"upperarm";
    if(n.find("ForeArm")!=std::string::npos)return side+"forearm";
    if(n.find("Hand")!=std::string::npos)return side+"hand";
    if(n.find("Index")!=std::string::npos||n.find("Thumb")!=std::string::npos||
       n.find("Middle")!=std::string::npos||n.find("Ring")!=std::string::npos||n.find("Little")!=std::string::npos)
        return side+"fingers";
    if(n.find("Thigh")!=std::string::npos||n.find("Shin")!=std::string::npos||n.find("Foot")!=std::string::npos)return side+"leg";
    if(n.find("Head")!=std::string::npos||n.find("Neck")!=std::string::npos)return "head-neck";
    return "torso";
}
bool IsArm(const std::string& g)
{
    return g.ends_with("upperarm")||g.ends_with("forearm")||g.ends_with("hand")||g.ends_with("fingers");
}
// Transport an unshaded geometric rest normal through the actual native
// weighted skin matrices (world * inverse_bind). Matches the artist-side
// linear deform-group normal comparison; does not depend on NPR artist normals.
V Transport(const SkinVertex& v,const std::vector<std::array<double,9>>& matrices,const V& n)
{
    V out{};
    for(unsigned i=0;i<4;++i)if(v.weights[i]>0)
    {
        const auto& m=matrices.at(v.joints[i]);
        for(unsigned row=0;row<3;++row)
            out[row]+=v.weights[i]*(m[row]*n[0]+m[3+row]*n[1]+m[6+row]*n[2]);
    }
    return out;
}
std::vector<std::array<double,9>> LinearMatrices(std::span<const SkinJoint> skin,std::span<const CharacterMatrix> pose)
{
    std::vector<std::array<double,9>> out;
    for(const auto& joint:skin)
    {
        const auto& a=pose[joint.node];const auto& b=joint.inverse_bind;
        std::array<double,9> m{};
        for(unsigned c=0;c<3;++c)for(unsigned r=0;r<3;++r)
            for(unsigned k=0;k<4;++k)m[c*3+r]+=double(a[k*4+r])*b[c*4+k];
        out.push_back(m);
    }
    return out;
}
}

int main(int argc,char** argv)
{
    try
    {
        Require(argc==3,"usage: signed Project new output JSON");
        const std::filesystem::path destination=argv[2];
        Require(!std::filesystem::exists(destination),"output already exists");
        std::string error;
        NativeProjectSource captured;
        auto p=LoadNativeProject(argv[1],error,&captured);
        Require(bool(p),error);
        Require(p->character&&p->character_locomotion&&p->character_binds_player,"signed original player Move required");
        const auto& ch=*p->character;
        const auto body=std::ranges::find_if(ch.primitives,[&](const auto& q){return ch.node_names.at(q.node)=="Fate_BaseBody_v01";});
        Require(body!=ch.primitives.end(),"missing actual original body primitive");
        Require(std::ranges::count_if(ch.primitives,[&](const auto& q){return ch.node_names.at(q.node)=="Fate_BaseBody_v01";})==1,
            "unique original body primitive required");
        const auto& verts=ch.vertex_streams.at(body->vertex_stream);
        const auto& skin=ch.skins.at(body->skin);
        Require(body->indices.size()%3==0&&!body->indices.empty(),"invalid original body triangle list");
        std::vector<std::uint32_t> indices=body->indices;
        std::ranges::sort(indices);indices.erase(std::unique(indices.begin(),indices.end()),indices.end());
        std::map<std::uint32_t,std::uint32_t> compact;
        std::vector<V> source,rest;
        std::vector<std::map<std::string,double>> groups;
        for(std::uint32_t i=0;i<indices.size();++i)
        {
            const auto index=indices[i];
            compact[index]=i;
            const auto& v=verts.at(index);
            source.push_back(Read(v.position));
            const auto skinned=SkinPosition(v,skin,ch.bind_world);
            Require(bool(skinned),"bind skin evaluation");
            rest.push_back(Read(*skinned));
            std::map<std::string,double> weights;
            for(unsigned j=0;j<4;++j)if(v.weights[j]>0)
                weights[Group(ch.node_names.at(skin.at(v.joints[j]).node))]+=v.weights[j];
            groups.push_back(std::move(weights));
        }
        std::vector<T> triangles;
        std::vector<V> raw_normal;
        std::vector<double> rest_area;
        std::vector<std::string> regions;
        std::vector<unsigned> arm_flags,rest_degenerate;
        for(std::size_t i=0;i<body->indices.size();i+=3)
        {
            const T t{compact.at(body->indices[i]),compact.at(body->indices[i+1]),compact.at(body->indices[i+2])};
            triangles.push_back(t);
            auto normal=Normal(source,t);
            const double raw=Norm(normal);
            const double area=Norm(Normal(rest,t))*.5;
            std::map<std::string,double> total;
            for(auto id:t)for(const auto& [region,w]:groups[id])total[region]+=w;
            auto winner=std::ranges::max_element(total,{},[](const auto& entry){return entry.second;});
            Require(winner!=total.end(),"missing triangle bone weights");
            regions.push_back(winner->first);
            bool influenced=false;
            for(auto id:t){double w=0.;for(const auto& [region,weight]:groups[id])if(IsArm(region))w+=weight;influenced|=w>=.25;}
            arm_flags.push_back(influenced);
            if(raw<=1.e-10||area<=1.e-10){rest_degenerate.push_back(static_cast<unsigned>(triangles.size()-1));normal={};}
            else for(auto& x:normal)x/=raw;
            raw_normal.push_back(normal);rest_area.push_back(area);
        }
        const auto& clip=p->character_locomotion->clips[1];
        NativeCharacterMotion motion;
        Require(motion.Initialize(ch,clip),"actual Ozz Move initialization");
        J samples=J::array();
        // 17 native authored key phases plus 16 midpoint phases (48 Hz).
        constexpr unsigned divisions=32;
        for(unsigned index=0;index<=divisions;++index)
        {
            const float phase=static_cast<float>(index)/divisions;
            Require(motion.SampleLoop(clip.duration_seconds*phase),"actual Ozz sampled Move");
            const auto pose=motion.WorldPose();
            std::vector<V> positions;
            for(auto id:indices)
            {
                const auto point=SkinPosition(verts.at(id),skin,pose);
                Require(bool(point),"actual native skin position");
                positions.push_back(Read(*point));
            }
            const auto matrices=LinearMatrices(skin,pose);
            std::vector<unsigned> inverted,low_area,zero_area,invalid_reference;
            double min_arm_dot=1.;
            for(unsigned i=0;i<triangles.size();++i)
            {
                if(rest_area[i]<=1.e-10||Norm(raw_normal[i])<=1.e-10)continue;
                const auto actual=Normal(positions,triangles[i]);
                const double area=Norm(actual)*.5;
                if(area<1.e-10)zero_area.push_back(i);
                if(area/rest_area[i]<.1)low_area.push_back(i);
                V expected{};
                for(auto compact_id:triangles[i])
                {
                    const auto n=Transport(verts.at(indices[compact_id]),matrices,raw_normal[i]);
                    for(unsigned a=0;a<3;++a)expected[a]+=n[a];
                }
                const double d=Norm(actual)*Norm(expected);
                if(!std::isfinite(d)||d<=1.e-20){invalid_reference.push_back(i);continue;}
                const double dot=std::clamp(Dot(actual,expected)/d,-1.,1.);
                if(dot<=0.)inverted.push_back(i);
                if(arm_flags[i])min_arm_dot=std::min(min_arm_dot,dot);
            }
            auto arm_count=[&](const auto& ids){return std::ranges::count_if(ids,[&](unsigned i){return arm_flags[i]!=0;});};
            samples.push_back({{"index",index},{"phase",phase},{"positions",positions},
                {"inverted",inverted},{"inverted_arm_count",arm_count(inverted)},{"low_area",low_area},
                {"zero_area",zero_area},{"invalid_reference",invalid_reference},{"min_arm_normal_dot",min_arm_dot}});
            std::cout<<"SkinSample,"<<index<<','<<phase<<','<<inverted.size()<<','<<arm_count(inverted)<<','<<min_arm_dot<<'\n';
        }
        const auto descriptor=J::parse(captured.project_bytes);
        const auto move_digest=descriptor.at("character").at("locomotion").at("move").at("sha256");
        const auto project_digest=picosha2::hash256_hex_string(captured.project_bytes.begin(),captured.project_bytes.end());
        const J audit={{"schema","fate.native.original-skin-pose-audit.v1"},{"character_sha256",p->character_runtime_sha256},
            {"project_sha256",project_digest},{"signed_move_sha256",move_digest},
            {"material_sha256",p->character_material_sha256},{"primitive","Fate_BaseBody_v01"},
            {"duration_seconds",clip.duration_seconds},{"pose_source","actual NativeCharacterMotion Ozz Move / SkinPosition"},
            {"source_indices",indices},{"rest_positions",rest},{"triangles",triangles},
            {"regions",regions},{"arm_flags",arm_flags},{"rest_degenerate",rest_degenerate},{"samples",samples}};
        std::ofstream output(destination,std::ios::binary);output<<audit.dump()<<'\n';Require(bool(output),"write proof");
        return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
