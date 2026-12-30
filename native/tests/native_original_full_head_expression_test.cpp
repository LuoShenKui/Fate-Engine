#include "native_project.h"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>

namespace {
std::string Read(const char* p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>{f},{}};}
void Need(bool b,const char* why){if(!b)throw std::runtime_error(why);}
const SkinnedPrimitive& Mesh(const SkinnedCharacter& c,std::string_view n){
    auto a=std::ranges::find_if(c.primitives,[&](const auto& p){return c.node_names[p.node]==n;});
    if(a==c.primitives.end())throw std::runtime_error("Missing actual original mesh "+std::string(n));return *a;
}
bool Vertex(const SkinVertex& a,const SkinVertex& b){
    return a.position==b.position&&a.normal==b.normal&&a.uv0==b.uv0&&a.joints==b.joints&&a.weights==b.weights&&
        a.outline_vertex_alpha==b.outline_vertex_alpha&&a.shadow_bias==b.shadow_bias;
}
bool Rig(const SkinnedCharacter& a,const SkinnedCharacter& b){
    if(a.skins.size()!=b.skins.size())return false;
    for(std::size_t i=0;i<a.skins.size();++i){
        const auto& x=a.skins[i];const auto& y=b.skins[i];if(x.size()!=y.size())return false;
        for(std::size_t j=0;j<x.size();++j){
            if(x[j].inverse_bind!=y[j].inverse_bind||a.node_names[x[j].node]!=b.node_names[y[j].node]||
               a.bind_local[x[j].node]!=b.bind_local[y[j].node]||a.bind_world[x[j].node]!=b.bind_world[y[j].node])return false;
        }
    }
    return true;
}
}
int main(int argc,char** argv){
    if(argc!=5&&argc!=6)return 1;
    try{
        std::string error;
        auto original=LoadSkinnedCharacterBytes(Read(argv[1]),error),legacy=LoadSkinnedCharacterBytes(Read(argv[2]),error),
             authored=LoadSkinnedCharacterBytes(Read(argv[3]),error);
        if(!original||!legacy||!authored)throw std::runtime_error("Original native source loader: "+error);
        auto cooked=LoadNativeProject(argv[4],error);
        if(!cooked)throw std::runtime_error("Original v3 cooked Project loader: "+error);
        Need(cooked->character&&cooked->character_binds_player&&cooked->character_locomotion&&
            cooked->character_walk_support&&cooked->character_pose_hz==12&&
            std::ranges::any_of(cooked->character->garment_contacts,[](const auto& g){return g.jolt_cloth;}),
            "Actual physical cooked Project missing locomotion/Jolt");
        const auto& a=*authored;const auto& q=*cooked->character;
        Need(Rig(*original,a)&&Rig(*legacy,a)&&Rig(a,q)&&a.primitives.size()==original->primitives.size()+4&&
             a.expressions.size()==2&&q.expressions.size()==2,"Original full-head rig/layout changed");
        const auto& h=Mesh(a,"Fate_Head_Base_v01");const auto& mh=Mesh(a,"Fate_MouthLine");
        Need(a.vertex_streams[h.vertex_stream].size()==2502&&a.vertex_streams[mh.vertex_stream].size()==50&&
             h.morph_targets.size()==4&&mh.morph_targets.size()==1,"Actual original full head/identity or authored smile missing");
        // Optional composed proof requires actual independently reviewed
        // B05 corrected source. Never waive neutral checks: exact seven
        // expected corrected streams, all other original owners exact.
        const std::set<std::string> pieces{"Fate_Original_Collar_-1","Fate_Original_Collar_1",
            "Fate_Original_Bow_-1","Fate_Original_Bow_1","Fate_Original_Bow_Tail_-1",
            "Fate_Original_Bow_Tail_1","Fate_Original_Bow_Knot"};
        std::optional<SkinnedCharacter> corrected;
        if(argc==6){corrected=LoadSkinnedCharacterBytes(Read(argv[5]),error);
            Need(corrected.has_value()&&Rig(*original,*corrected),"Reviewed seven-piece source load/rig failed");}
        unsigned replaced=0;
        for(const auto& p:original->primitives){
            const auto& name=original->node_names[p.node];const auto& n=Mesh(a,name);
            const auto& owner=corrected&&pieces.contains(name)?*corrected:*original;
            const auto& expected=Mesh(owner,name);
            const auto& x=owner.vertex_streams[expected.vertex_stream];const auto& y=a.vertex_streams[n.vertex_stream];
            Need(x.size()==y.size()&&std::equal(x.begin(),x.end(),y.begin(),Vertex)&&expected.indices==n.indices&&
                owner.materials[*expected.material].name==a.materials[*n.material].name,"Original/approved corrected neutral/skin/UV/index/material stream changed");
            if(corrected&&pieces.contains(name)){
                const auto& before=original->vertex_streams[p.vertex_stream];
                Need(before.size()!=x.size()||!std::equal(before.begin(),before.end(),x.begin(),Vertex),
                    "Seven-piece corrected source did not alter the designated accessory");
                ++replaced;
            }
        }
        Need(replaced==(corrected?7U:0U),"Expected exactly seven corrected accessory streams");
        std::set<std::string> blink,smile;
        for(const auto& e:a.expressions)for(const auto& bind:e.binds){
            auto p=std::ranges::find_if(a.primitives,[&](const auto& p){return p.mesh==bind.mesh;});
            Need(p!=a.primitives.end(),"Expression mesh missing");
            (e.id=="blink"?blink:smile).insert(a.node_names[p->node]);
        }
        Need(blink.size()==8&&smile==std::set<std::string>{"Fate_Head_Base_v01","Fate_MouthLine"},
             "Expected 8 historical blink and 2 actual original smile owners");
        unsigned legacy_samples=0,moved=0,cooked_samples=0;
        for(const auto& name:blink){
            const auto& x=Mesh(*legacy,name);const auto& y=Mesh(a,name);
            Need(x.indices==y.indices&&legacy->vertex_streams[x.vertex_stream].size()==a.vertex_streams[y.vertex_stream].size(),
                "Historical original blink topology changed");
            for(float w:{0.F,.25F,.5F,.75F,1.F}){
                std::array mix{CharacterExpressionAmount{"blink",w}};
                auto xa=CharacterExpressionWeights(*legacy,x,mix),ya=CharacterExpressionWeights(a,y,mix);
                Need(xa&&ya,"Historical blink sample unavailable");
                for(std::size_t i=0;i<a.vertex_streams[y.vertex_stream].size();++i){
                    auto v=BlendCharacterVertex(*legacy,x,i,*xa),u=BlendCharacterVertex(a,y,i,*ya);
                    Need(v&&u&&Vertex(*v,*u),"Historical actual blink vertex sample changed");
                    ++legacy_samples;
                }
            }
        }
        auto owners=blink;owners.insert(smile.begin(),smile.end());
        for(const auto& name:owners){
            const auto& p=Mesh(a,name);const auto& n=Mesh(q,name);const auto& stream=a.vertex_streams[p.vertex_stream];
            Need(stream.size()==q.vertex_streams[n.vertex_stream].size()&&p.indices==n.indices,
                 "Native Cook changed authored face topology");
            for(float b:{0.F,.25F,.5F,1.F})for(float s:{0.F,.5F,1.F}){
                const std::array mix{CharacterExpressionAmount{"blink",b},CharacterExpressionAmount{"smile",s}};
                auto aw=CharacterExpressionWeights(a,p,mix),qw=CharacterExpressionWeights(q,n,mix);
                Need(aw&&qw,"Native mixed expression unavailable");
                for(std::size_t i=0;i<stream.size();++i){
                    auto v=BlendCharacterVertex(a,p,i,*aw),u=BlendCharacterVertex(q,n,i,*qw);
                    Need(v&&u&&Vertex(*v,*u),"Original Cook changed actual full-head expression sample");
                    ++cooked_samples;moved+=v->position!=stream[i].position;
                }
            }
        }
        Need(legacy_samples>4000&&cooked_samples>40000&&moved>1000,"Missing actual expression coverage");
        std::cout<<"Original/approved corrected 49 neutral streams exact ("<<replaced<<" corrected), full 2502-vertex head and 50-vertex mouth, 8 historical blink + 2 newly authored smile owners; "
                 <<legacy_samples<<" actual legacy/v3 blink samples exact, "<<cooked_samples
                 <<" actual native source/Cook mixed samples exact, "<<moved<<" visibly displaced samples. No art acceptance.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
