#include "native_character_identity.h"
#include <cmath>
#include <iostream>
#include <limits>
namespace {
constexpr CharacterMatrix id{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
constexpr std::array<const char*,3> regions{"Fate.BodyFit.Base","Fate.BodyFit.Vest","Fate.BodyFit.Skirt"};
constexpr std::array<const char*,3> body{"FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"};
constexpr std::array<const char*,3> dep{"FATE_BODY_DRAFT_Waist","FATE_BODY_DRAFT_Shoulder","FATE_BODY_DRAFT_LegBuild"};
SkinnedCharacter Fixture(){
    SkinnedCharacter a;a.bind_world={id,id,id};a.skins={{{0,id}}};
    for(std::uint32_t k=0;k<3;++k){
        CharacterMaterial m{};m.region=regions[k];a.materials.push_back(m);
        const float z=k==0?0.F:k==1?.02F:.07F;
        std::vector<SkinVertex> v;
        for(auto pos:std::array<std::array<float,3>,3>{{{0,0,z},{.1F,0,z},{0,.1F,z}}}){
            SkinVertex x{};x.position=pos;x.normal=std::array<float,3>{0,0,1};x.weights={1,0,0,0};v.push_back(x);
        }
        a.vertex_streams.push_back(v);
        SkinnedPrimitive p{};p.node=k;p.skin=0;p.material=k;p.vertex_stream=k;p.mesh=k;p.indices={0,1,2};
        for(std::uint32_t q=0;q<3;++q){
            CharacterMorphTarget t{};t.name=k==0?body[q]:dep[q];t.position=static_cast<std::uint32_t>(a.morph_delta_streams.size());
            a.morph_delta_streams.push_back(std::vector<std::array<float,3>>(3,{.01F,0,0}));p.morph_targets.push_back(t);
        }
        a.primitives.push_back(p);
    }
    return a;
}
bool Same(const SkinnedCharacter& a,const SkinnedCharacter& b){
    if(a.vertex_streams.size()!=b.vertex_streams.size())return false;
    for(std::size_t k=0;k<a.vertex_streams.size();++k)
        for(std::size_t v=0;v<a.vertex_streams[k].size();++v)
            if(a.vertex_streams[k][v].position!=b.vertex_streams[k][v].position||a.vertex_streams[k][v].normal!=b.vertex_streams[k][v].normal)return false;
    return true;
}
}
int main(){
    std::string e;auto base=Fixture();if(!ValidateBodyGirthIdentityLayout(base,e)){std::cerr<<e<<'\n';return 1;}
    auto fit=base;const std::array shapes{CharacterIdentityShape{0,body[0],.5F},CharacterIdentityShape{0,body[1],.25F}};
    if(!ApplyCharacterIdentityShapes(fit,shapes,e)){std::cerr<<e<<'\n';return 2;}
    for(const auto& v:fit.vertex_streams)if(std::abs(v[0].position[0]-.0075F)>1e-6F||v[0].normal!=base.vertex_streams[0][0].normal)return 3;
    auto reject=[&](SkinnedCharacter a,std::vector<CharacterIdentityShape> controls){const auto before=a;return !ApplyCharacterIdentityShapes(a,controls,e)&&!e.empty()&&Same(a,before);};
    if(!reject(base,{{1,body[0],1}})||!reject(base,{{0,body[0],std::numeric_limits<float>::quiet_NaN()}})||
        !reject(base,{{0,body[0],1},{0,body[0],1}})||!reject(base,{{0,body[0],1.01F}}))return 4;
    auto missing=base;missing.primitives.pop_back();if(ValidateBodyGirthIdentityLayout(missing,e)||!reject(missing,{{0,body[0],1}}))return 5;
    auto cross=base;for(auto& v:cross.morph_delta_streams[3])v={.01F,0,-.02F};
    if(!reject(cross,{{0,body[0],1}})||e.find("collision")==std::string::npos){std::cerr<<e<<'\n';return 6;}
    auto large=base;for(auto& v:large.morph_delta_streams[0])v={.046F,0,0};
    if(!reject(large,{{0,body[0],1}}))return 7;
    auto forged=base;forged.materials[0].region="";if(ValidateBodyGirthIdentityLayout(forged,e))return 8;
    std::cout<<"Body fit: three linked role streams, neutral layout, range/duplicate/mesh/partial/unsigned/oversize/collision rejection and atomic preservation passed.\n";
}
