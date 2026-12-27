#include "native_edit_session.h"
#include <iostream>
#include <algorithm>
#include <filesystem>
#include <array>
#include <string>
namespace fs=std::filesystem;
bool SameEyes(const SkinnedCharacter& a,const SkinnedCharacter& b){
 for(const char* name:{"Fate_Head_Base_v01","Fate_Eye_Surface_L","Fate_Eye_Surface_R"}){
  const auto find=[&](const SkinnedCharacter& c){return std::ranges::find_if(c.primitives,[&](const auto& p){return c.node_names.at(p.node)==name;});};
  auto x=find(a),y=find(b);if(x==a.primitives.end()||y==b.primitives.end()||x->indices!=y->indices||!y->morph_targets.empty())return false;
  const auto& vx=a.vertex_streams.at(x->vertex_stream);const auto& vy=b.vertex_streams.at(y->vertex_stream);
  if(vx.size()!=vy.size())return false;
  for(std::size_t i=0;i<vx.size();++i)if(vx[i].position!=vy[i].position||vx[i].normal!=vy[i].normal||vx[i].uv0!=vy[i].uv0||vx[i].joints!=vy[i].joints||vx[i].weights!=vy[i].weights)return false;
 }return true;
}
int main(int argc,char**argv){
 if(argc!=3)return 1;const bool exhaustive=std::string(argv[2])=="all";
 std::string error;auto e=NativeEditSession::Open(argv[1],error);if(!e){std::cerr<<error;return 2;}
 unsigned count=0;
 for(const std::string family:{"classic","classic-narrow","short","short-narrow"}){
  auto fam=e->CharacterOriginalBaseFamilies(error);if(!fam)return 3;
  if(!std::ranges::any_of(*fam,[&](const auto& x){return x.active&&x.id==family;})){
   auto next=e->ConfigureOriginalBaseFamily(family,error);if(!next){std::cerr<<error;return 3;}e=std::move(next);
  }
  for(const std::string hair:{"bob","pixie","ponytail"}){
   auto hairs=e->CharacterHairModules(error);if(!hairs)return 4;
   if(!std::ranges::any_of(*hairs,[&](const auto& x){return x.active&&x.id==hair;})){
    auto next=e->ConfigureCharacterHairModule(hair,error);if(!next){std::cerr<<error;return 4;}e=std::move(next);
   }
   for(unsigned eye=0;eye<3;++eye){
    if(!exhaustive&&eye!=count%3)continue;
    auto curr=e->CharacterIdentityControls(error);if(!curr)return 5;auto shaped=*curr;
    for(auto& c:shaped){
     if(c.target=="FATE_ID_OriginalEyeOpen")c.weight=eye==1?1.F:0.F;
     if(c.target=="FATE_ID_OriginalEyeSharp")c.weight=eye==2?1.F:0.F;
    }
    if(shaped!=*curr){
     auto next=e->ConfigureCharacterIdentity(shaped,error);if(!next){std::cerr<<error;return 5;}e=std::move(next);
    }
    auto cooked=e->CookOriginalCharacter(error);
    if(!cooked){std::cerr<<family<<"/"<<hair<<"/"<<eye<<": "<<error<<"\n";return 6;}
    auto game=NativeEditSession::Open(cooked->string().c_str(),error);
    if(!game||!game->Project().character||!game->Project().character_facial_presentation||!game->Project().character_binds_player||!game->Project().character_locomotion){std::cerr<<"Native game "<<error;return 7;}
    const auto& a=*game->Project().character;
    if(a.expressions.size()!=1||a.expressions[0].id!="blink"||a.expressions[0].binds.size()!=8||!SameEyes(*e->Project().character,a))return 8;
    for(float w:{0.F,.25F,.5F,.75F,1.F}){
     unsigned n=0;
     for(const auto& p:a.primitives){
      auto weights=CharacterExpressionWeights(a,p,std::array{CharacterExpressionAmount{"blink",w}});
      if(!weights)return 9;if(!p.morph_targets.empty()){if(weights->size()!=1||(*weights)[0]!=w)return 10;++n;}
      else if(!weights->empty())return 11;
     }if(n!=8)return 12;
    }
    std::cout<<family<<"/"<<hair<<" eye="<<eye<<" generated native blink: "<<cooked->string()<<std::endl;
    ++count;if(!exhaustive)break;
   }
  }
 }
 std::cout<<"Native generated "<<count<<" independent original signed eyelid projects, untouched original head and iris vertices/UV, 8 binds x 5 weights, each cold-opened with native physical template."<<std::endl;
 return count==(exhaustive?36U:12U)?0:13;
}
