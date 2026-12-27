#include "native_character_identity.h"
#include <iostream>
#include <cmath>
#include <limits>

namespace {
SkinnedCharacter fixture()
{
    SkinnedCharacter a;
    a.materials.resize(1);a.materials[0].face_field=CharacterFaceField{0,0,{}};
    a.skins={{{0,{}}}};
    a.vertex_streams.resize(1);
    for(auto p:std::array<std::array<float,3>,3>{{{0,0,0},{.02F,0,0},{0,.02F,0}}}){
        SkinVertex v{};v.position=p;v.weights={1,0,0,0};v.normal=std::array<float,3>{0,0,1};a.vertex_streams[0].push_back(v);
    }
    a.morph_delta_streams={{{.001F,0,0},{0,0,0},{0,0,0}},{{0,0,0},{0,0,0},{0,0,0}}};
    SkinnedPrimitive p{};p.material=0;p.indices={0,1,2};p.mesh=0;
    p.morph_targets={{"FATE_ID_Jaw",0,0,std::nullopt,std::nullopt},{"Blink",0,1,std::nullopt,std::nullopt}};
    a.primitives.push_back(p);a.expressions.push_back({"blink",false,{{0,1,1.F}}});
    return a;
}
SkinnedCharacter face_width_fixture()
{
    SkinnedCharacter a;
    const auto translate=[](float x){return CharacterMatrix{1,0,0,0, 0,1,0,0, 0,0,1,0,x,0,0,1};};
    a.node_names={"Face","Head","LSet","LEye","RSet","REye"};
    a.node_parents={std::nullopt,std::nullopt,1,2,1,4};
    a.bind_local={translate(0),translate(0),translate(-.04F),translate(.01F),translate(.04F),translate(-.01F)};
    a.bind_world={translate(0),translate(0),translate(-.04F),translate(-.03F),translate(.04F),translate(.03F)};
    a.skins={{{1,translate(0)},{2,translate(.04F)},{3,translate(.03F)},{4,translate(-.04F)},{5,translate(-.03F)}}};
    a.face_width_identity=CharacterFaceWidthRecipe{0,1,{2,4},{3,5}};
    a.vertex_streams.resize(2);
    for(auto p:std::array<std::array<float,3>,3>{{{-.04F,0,0},{.04F,0,0},{0,.05F,0}}}){
        SkinVertex v{};v.position=p;v.weights={1,0,0,0};v.normal=std::array<float,3>{0,0,1};a.vertex_streams[0].push_back(v);
    }
    a.vertex_streams[0][0].joints[0]=1; // rigid left-eye vertex retains shape
    a.vertex_streams[1]=a.vertex_streams[0];a.vertex_streams[1][0].joints[0]=0;
    a.morph_delta_streams={{{.001F,0,0},{.002F,0,0},{0,0,0}}};
    SkinnedPrimitive p{};p.indices={0,1,2};p.morph_targets={{"Blink",0,0,std::nullopt,std::nullopt}};
    a.primitives.push_back(p);a.primitives.push_back(p);p.mesh=1;p.vertex_stream=1;a.primitives.push_back(p);
    return a;
}
bool near(float a,float b){return std::abs(a-b)<1e-7F;}
bool unchanged(const SkinnedCharacter& a){return a.vertex_streams[0][0].position[0]==0.F;}
}
int main(){
    std::string e;const std::array shape{CharacterIdentityShape{0,"FATE_ID_Jaw",.5F}};
    auto a=fixture();a.primitives.push_back(a.primitives.front());
    if(!ApplyCharacterIdentityShapes(a,shape,e)||a.vertex_streams[0][0].position[0]!=.0005F||a.expressions.size()!=1){std::cerr<<e;return 1;}
    a=fixture();if(!ApplyCharacterIdentityShapes(a,std::array{CharacterIdentityShape{0,"FATE_ID_Jaw",0}},e)||!unchanged(a))return 2;
    auto rejects=[&](SkinnedCharacter bad,const auto& spec){return !ApplyCharacterIdentityShapes(bad,spec,e)&&unchanged(bad)&&!e.empty();};
    a=fixture();a.materials[0].face_field.reset();if(!rejects(a,shape))return 3;
    a=fixture();a.expressions[0].binds[0].target=0;if(!rejects(a,shape))return 4;
    a=fixture();a.morph_delta_streams[1][2]={0,0,.001F};if(!rejects(a,shape))return 5;
    a=fixture();a.morph_delta_streams[0][0]={.024F,.024F,0};if(!rejects(a,std::array{CharacterIdentityShape{0,"FATE_ID_Jaw",1.F}}))return 6;
    a=fixture();a.vertex_streams[0][0].joints[0]=1;if(!rejects(a,shape))return 7;
    a=fixture();if(!rejects(a,std::array{CharacterIdentityShape{0,"FATE_ID_Jaw",std::numeric_limits<float>::quiet_NaN()}}))return 8;
    a=fixture();if(!rejects(a,std::array{shape[0],shape[0]}))return 9;
    a=fixture();if(!rejects(a,std::array{CharacterIdentityShape{1,"FATE_ID_Jaw",.5F}}))return 10;
    a=fixture();a.morph_delta_streams[0][0]={.019F,.019F,0};if(!rejects(a,std::array{CharacterIdentityShape{0,"FATE_ID_Jaw",.9F}}))return 11;
    a=fixture();a.vertex_streams[0][1].joints[0]=1;if(!rejects(a,shape))return 12;
    a=fixture();a.primitives[0].morph_targets.push_back({"FATE_ID_Alias",0,0,std::nullopt,std::nullopt});
    if(!rejects(a,std::array{shape[0],CharacterIdentityShape{0,"FATE_ID_Alias",.5F}}))return 13;
    std::cout<<"Identity: shared stream, neutral and 11 negative cases passed\n";
    const auto width=CharacterIdentityShape{0,std::string(FaceWidthIdentityTarget),1.F};
    auto f=face_width_fixture();auto neutral=f;
    if(!ValidateCharacterFaceWidthRecipe(f,*f.face_width_identity,e)){std::cerr<<e;return 14;}
    if(!ApplyCharacterIdentityShapes(neutral,std::array{CharacterIdentityShape{0,width.target,0}},e)||
        neutral.morph_delta_streams!=f.morph_delta_streams||neutral.bind_world!=f.bind_world)return 15;
    if(!ApplyCharacterIdentityShapes(f,std::array{width},e)){std::cerr<<e;return 16;}
    if(!near(f.vertex_streams[0][0].position[0],-.0344F)||
       !near(f.vertex_streams[0][1].position[0],.0344F)||
       !near(f.bind_local[2][12],-.0344F)||!near(f.bind_local[3][12],.01F)||
       !near(f.skins[0][1].inverse_bind[12],.0344F)||
       f.primitives[0].morph_targets[0].position!=f.primitives[1].morph_targets[0].position||
       f.primitives[2].morph_targets[0].position!=0||
       !near(f.morph_delta_streams[*f.primitives[0].morph_targets[0].position][0][0],.001F)||
       !near(f.morph_delta_streams[*f.primitives[0].morph_targets[0].position][1][0],.00172F))return 17;
    auto invalid_width=[&](SkinnedCharacter bad,const auto& control){
        const auto old=bad.vertex_streams[0][0].position;
        return !ApplyCharacterIdentityShapes(bad,control,e)&&bad.vertex_streams[0][0].position==old;
    };
    f=face_width_fixture();f.face_width_identity.reset();if(!invalid_width(f,std::array{width}))return 18;
    f=face_width_fixture();f.vertex_streams[1][0].joints[0]=1;if(!invalid_width(f,std::array{width}))return 19;
    f=face_width_fixture();f.face_width_identity->eyes={3,3};if(!invalid_width(f,std::array{width}))return 20;
    f=face_width_fixture();f.primitives[0].morph_targets[0].tangent=0;if(!invalid_width(f,std::array{width}))return 21;
    f=face_width_fixture();if(!invalid_width(f,std::array{width,width}))return 22;
    f=face_width_fixture();f.skins[0][1].inverse_bind[0]=2;if(!invalid_width(f,std::array{width}))return 23;
    std::cout<<"Face width v1: coherent eye geometry, basis remap, non-face isolation, neutral and six negatives passed\n";
    const auto almond=CharacterIdentityShape{0,std::string(EyeAlmondIdentityTarget),1.F};
    const auto round=CharacterIdentityShape{0,std::string(EyeRoundIdentityTarget),1.F};
    auto eyes=face_width_fixture();
    eyes.face_width_identity->eye_almond=true;
    eyes.vertex_streams[0][0].position[1]=.02F;
    eyes.morph_delta_streams[0][0][1]=.003F;
    if(!ValidateCharacterFaceWidthRecipe(eyes,*eyes.face_width_identity,e)){std::cerr<<e;return 24;}
    auto narrow=eyes, mixed=eyes;
    if(!ApplyCharacterIdentityShapes(narrow,std::array{almond},e)||
       !ApplyCharacterIdentityShapes(mixed,std::array{almond,width},e)){std::cerr<<e;return 25;}
    if(!near(narrow.vertex_streams[0][0].position[1],.0156F)||
       !near(mixed.vertex_streams[0][0].position[1],.0156F)||
       !near(mixed.vertex_streams[0][0].position[0],-.0344F)||
       !near(narrow.morph_delta_streams[*narrow.primitives[0].morph_targets[0].position][0][1],.00234F)||
       narrow.vertex_streams[1][0].position!=eyes.vertex_streams[1][0].position)return 26;
    if(!invalid_width(eyes,std::array{round})||!invalid_width(eyes,std::array{almond,round})||!invalid_width(eyes,std::array{almond,almond}))return 27;
    auto unsigned_eye=eyes;unsigned_eye.face_width_identity->eye_almond=false;
    if(!invalid_width(unsigned_eye,std::array{almond}))return 28;
    std::cout<<"Eye shape v1: almond, combined width, basis, and rejected-round/unsigned negatives passed\n";

}
