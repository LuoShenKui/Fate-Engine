#include "native_sewn_identity_review.h"
#include "native_character_identity.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using V=std::array<float,3>;
constexpr CharacterMatrix Id{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
NativeSewnIdentityReviewV1 Recipe(){NativeSewnIdentityReviewV1 r;
    r.runtime_sha256=std::string(64,'a');r.source_witness_sha256=std::string(64,'b');r.export_map_sha256=std::string(64,'c');
    r.roles={"Fate_Head_Base_v01","Fate_Neck_Interface_v01","Fate_BaseBody_v01","Fate_Original_Tailored_Vest","Fate_Original_Pleated_Skirt"};
    r.controls={NativeSewnIdentityReviewV1::Control{"FATE_ID_ChinLength",r.roles[0],r.roles[1],"FATE_ID_ChinLength"},NativeSewnIdentityReviewV1::Control{"FATE_ID_BodyShoulder",r.roles[2],r.roles[1],"FATE_ID_BodyShoulder"}};
    r.shoulder_existing_dependents={r.roles[3],r.roles[4]};r.head_neck_ring_vertices=4;r.neck_body_ring_vertices=4;r.support_min_y=1.43F;r.support_max_y=1.48F;r.mixed_support_triangles=12;return r;}
SkinnedCharacter Fixture(){SkinnedCharacter a;auto r=Recipe();a.node_names={"Fate_Neck","Fate_Head","Fate_Chest"};a.node_parents={2,0,std::nullopt};for(const auto& name:r.roles){a.node_names.push_back(name);a.node_parents.push_back(std::nullopt);}a.bind_local.assign(a.node_names.size(),Id);a.bind_world.assign(a.node_names.size(),Id);a.skins={{{0,Id},{1,Id},{2,Id}}};
    const std::array<std::string,5> materials{"Fate_Head_Skin","Fate_Neck_Skin","Fate_BaseBody_Neutral","Fate_Original_Tailored_Vest","Fate_Original_Pleated_Skirt"};
    const std::array<std::string,5> regions{"Face","","Fate.BodyFit.Base","Fate.BodyFit.Vest","Fate.BodyFit.Skirt"};
    for(unsigned k=0;k<5;++k){CharacterMaterial m{};m.name=materials[k];m.region=regions[k];m.semantic=k<3?"Skin":k==3?"Generic":"Cloth";if(k==0){CharacterFaceField field{};field.head=1;m.face_field=field;}a.materials.push_back(std::move(m));}
    auto ring=[](float y){return std::vector<V>{{-.03F,y,-.03F},{.03F,y,-.03F},{.03F,y,.03F},{-.03F,y,.03F}};};
    auto upper=ring(1.46F),lower=ring(1.43F);std::array<std::vector<V>,5> pos{upper,upper,lower,{{-.04F,1.3F,0},{.04F,1.3F,0},{0,1.34F,.01F}},{{-.04F,1.2F,0},{.04F,1.2F,0},{0,1.24F,.01F}}};
    pos[0].push_back({0,1.48F,0});pos[1].insert(pos[1].end(),lower.begin(),lower.end());pos[2].push_back({0,1.4F,0});
    const std::array<std::vector<std::string>,5> keys{{{"FATE_ID_JawTaper","FATE_ID_ChinLength","FATE_ID_CheekFull","FATE_EXP_Smile"},{"FATE_ID_ChinLength","FATE_ID_BodyShoulder"},{"FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"},{"FATE_BODY_DRAFT_Waist","FATE_BODY_DRAFT_Shoulder","FATE_BODY_DRAFT_LegBuild"},{"FATE_BODY_DRAFT_Waist","FATE_BODY_DRAFT_Shoulder","FATE_BODY_DRAFT_LegBuild"}}};
    for(unsigned k=0;k<5;++k){SkinnedPrimitive p{};p.node=k+3;p.skin=0;p.material=k;p.vertex_stream=k;p.mesh=k;std::vector<SkinVertex> verts;
        for(unsigned i=0;i<pos[k].size();++i){SkinVertex v{};v.position=pos[k][i];v.normal=V{0,0,1};v.uv0=std::array<float,2>{float(i)/10.F,0};v.joints={0,1,2,0};v.weights=(k==0&&i<4)||(k==1&&i<4)?std::array<float,4>{.4F,.6F,0,0}:k==0?std::array<float,4>{0,1,0,0}:std::array<float,4>{1,0,0,0};verts.push_back(v);}
        if(k==0||k==2)for(unsigned i=0;i<4;++i){unsigned j=(i+1)%4;if(k==0)p.indices.insert(p.indices.end(),{i,j,4});else p.indices.insert(p.indices.end(),{j,i,4});}
        if(k==1)for(unsigned i=0;i<4;++i){auto j=(i+1)%4;p.indices.insert(p.indices.end(),{j,i,i+4,j,i+4,j+4});}
        if(k>=3)p.indices={0,1,2};
        a.vertex_streams.push_back(std::move(verts));
        for(const auto& label:keys[k]){std::vector<V> d(pos[k].size());if(label=="FATE_ID_ChinLength")for(unsigned i=0;i<4;++i)d[i]={0,.001F,0};if(label=="FATE_ID_BodyShoulder")for(unsigned i=k==1?4:0;i<(k==1?8:4);++i)d[i]={.001F,0,0};CharacterMorphTarget t{};t.name=label;t.position=static_cast<std::uint32_t>(a.morph_delta_streams.size());p.morph_targets.push_back(t);a.morph_delta_streams.push_back(std::move(d));}
        a.primitives.push_back(std::move(p));}
    a.expressions.push_back({"smile",false,{{0,3,1.F}}});return a;}
}
int main(){try{
    auto a=Fixture();auto r=Recipe();std::string error;
    auto verify=[&](const SkinnedCharacter& p,const NativeSewnIdentityReviewV1& q){return ValidateReviewedSewnIdentityV1(p,q,r.runtime_sha256,r.source_witness_sha256,r.export_map_sha256,error);};
    Need(verify(a,r),error);Need(!ValidateBodyGirthIdentityLayout(a,error)&&error=="Body girth can only be advertised by the signed base role.","Existing legacy BodyFit unexpectedly admitted unreviewed companion");
    auto legacy=a;legacy.primitives[1].morph_targets.pop_back();Need(ValidateBodyGirthIdentityLayout(legacy,error),"Legacy Base/Vest/Skirt layout unexpectedly changed");
    auto before=a.vertex_streams[0][0].position;const std::array< CharacterIdentityShape,2> chin{{{0,"FATE_ID_ChinLength",.5F},{1,"FATE_ID_ChinLength",.5F}}};
    Need(!ApplyCharacterIdentityShapes(a,chin,error)&&a.vertex_streams[0][0].position==before,"Legacy mixed Head/Neck application unexpectedly mutated asset");
    unsigned n=0;auto bad=[&](auto fn,std::string_view why){auto p=a;auto q=r;fn(p,q);Need(!verify(p,q)&&error.find(why)!=std::string::npos,error);++n;};
    bad([](auto&,auto& q){q.runtime_sha256[0]='0';},"digest");
    bad([](auto&,auto& q){q.source_witness_sha256[0]='0';},"digest");
    bad([](auto&,auto& q){q.export_map_sha256[0]='0';},"digest");
    bad([](auto&,auto& q){q.version=2;},"digest");
    bad([](auto&,auto& q){q.controls[0].companion="Fate_Head_Base_v01";},"Unreviewed identity owner");
    bad([](auto&,auto& q){q.controls[1].companion_target="FATE_ID_Unexpected";},"Unreviewed identity owner");
    bad([](auto& p,auto&){p.primitives[1].morph_targets.push_back(p.primitives[0].morph_targets.back());},"Invalid source position-only");
    bad([](auto& p,auto&){p.materials[1].semantic="Generic";},"Neck needs exactly");
    bad([](auto& p,auto&){p.vertex_streams[1][0].normal=V{1,0,0};},"normal/named skin");
    bad([](auto& p,auto&){p.vertex_streams[1][0].weights={.3F,.7F,0,0};},"normal/named skin");
    bad([](auto& p,auto&){p.morph_delta_streams[*p.primitives[1].morph_targets[0].position][0][1]+=.001F;},"morph delta differs");
    bad([](auto&,auto& q){q.head_neck_ring_vertices=5;},"ring cardinality");
    bad([](auto&,auto& q){q.mixed_support_triangles++;},"bounds/count");
    bad([](auto&,auto& q){q.support_min_y-=.005F;},"bounds/count");
    bad([](auto& p,auto&){p.vertex_streams[0][4].weights={0,0,1,0};},"outside reviewed Head/Neck");
    bad([](auto& p,auto&){p.morph_delta_streams[*p.primitives[0].morph_targets[3].position][4]={0,.001F,0};},"overlaps live expression");
    bad([](auto& p,auto&){auto& n=p.morph_delta_streams[*p.primitives[1].morph_targets[1].position];auto& b=p.morph_delta_streams[*p.primitives[2].morph_targets[1].position];for(unsigned i=0;i<4;++i)n[i+4]=b[i]=V{0,.025F,0};},"endpoint triangle orientation/area");
    bad([](auto& p,auto&){p.expressions.push_back({"bad",false,{{1,0,1.F}}});},"aliases live expression");
    std::cout<<"Pure native versioned sewn review: synthetic 4+4 exact ring positive, "<<n<<" negatives; existing legacy BodyFit allowed old layout and refused new companion; old rigid identity refusal atomic. No runtime admission.\n";return 0;
}catch(const std::exception& e){std::cerr<<"Sewn identity review test failed: "<<e.what()<<'\n';return 1;}}
