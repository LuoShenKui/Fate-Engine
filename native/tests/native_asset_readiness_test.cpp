#include "native_asset_readiness.h"
#include "native_project.h"
#include "native_skinned_character.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
namespace {
void Need(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
SkinnedCharacter Fixture()
{
    SkinnedCharacter a;
    a.node_names={"Fate_Head","Fate_Eye_Surface_L","Fate_Eye_Surface_R","joint_A","joint_B","eye_named_decoy"};
    a.node_parents={std::nullopt,0U,0U,0U,0U,std::nullopt};
    a.skins={{{0,{}},{3,{}},{4,{}},{5,{}}}};
    SkinVertex v{};v.weights={1,0,0,0};
    a.vertex_streams={{v,v,v},{v,v,v}};
    for(unsigned i=0;i<2;++i){SkinnedPrimitive p{};p.node=i+1;p.skin=0;p.vertex_stream=i;p.indices={0,1,2};a.primitives.push_back(p);}
    return a;
}
}
int main(int argc,char** argv)
{
    try{
        auto a=Fixture();
        auto g=InspectCharacterGeometryReadiness(a);
        Need(g.joint_nodes==4&&g.eye_ownership==NativeEyeOwnership::RigidHeadOnly&&g.eyes[0].rigid_owner=="Fate_Head","Named eye joints alone are not ownership");
        for(auto& v:a.vertex_streams[0])v.joints[0]=1;
        for(auto& v:a.vertex_streams[1])v.joints[0]=2;
        g=InspectCharacterGeometryReadiness(a);
        Need(g.eye_ownership==NativeEyeOwnership::DistinctRigidHeadDescendants&&g.eyes[0].rigid_owner=="joint_A"&&g.eyes[1].rigid_owner=="joint_B","Actual independent rigid descendants, not gaze admission");
        a.vertex_streams[0][0].weights={.5F,.5F,0,0};
        a.vertex_streams[0][0].joints={1,0,0,0};
        g=InspectCharacterGeometryReadiness(a);
        Need(g.eye_ownership==NativeEyeOwnership::MixedOrUnverified&&g.eyes[0].rigid_owner.empty(),"mixed weights must not be reported as independent");
        a.vertex_streams[0][0].weights={1,0,0,0};
        a.node_parents[3].reset();
        Need(InspectCharacterGeometryReadiness(a).eye_ownership==NativeEyeOwnership::MixedOrUnverified,"Unrelated joint not head descendant");
        a.node_names[1]="generic import role";
        Need(InspectCharacterGeometryReadiness(a).eye_ownership==NativeEyeOwnership::Unmapped,"No verified original role mapping");
        CharacterMaterial m{};m.name="EyeSurface";m.semantic="Eye";m.base_color={1,1,1,1};m.base_texture=0;m.alpha=CharacterMaterial::Alpha::Opaque;
        a.materials={m};a.textures.resize(1);a.primitives[0].material=0;
        auto roles=InspectVerifiedCharacterMaterialReadiness(a);
        Need(roles.eyes.size()==1&&!roles.eyes[0].positive_catchlight_material_requirements&&!roles.eyes[0].reveal_line_material_requirements,"Opaque Eye blocked");
        a.materials[0].alpha=CharacterMaterial::Alpha::Blend;
        roles=InspectVerifiedCharacterMaterialReadiness(a);
        Need(roles.eyes.size()==1&&roles.eyes[0].positive_catchlight_material_requirements&&roles.eyes[0].reveal_line_material_requirements,"Blended texture material rule only");
        a.materials[0].base_texture.reset();
        Need(!InspectVerifiedCharacterMaterialReadiness(a).eyes[0].positive_catchlight_material_requirements,"No texture blocked");
        if(argc==2)
        {
            std::string error;const auto project=LoadNativeProject(argv[1],error);
            Need(project&&project->character,"Actual verified original Project loader");
            g=InspectCharacterGeometryReadiness(*project->character);
            roles=InspectVerifiedCharacterMaterialReadiness(*project->character);
            Need(g.joint_nodes==38&&g.eye_ownership==NativeEyeOwnership::RigidHeadOnly&&g.eyes[0].referenced_vertices==79&&g.eyes[1].referenced_vertices==79,"Actual original 38/79 rigid Head");
            Need(roles.used_face_fields>0&&std::ranges::any_of(roles.eyes,[](const auto& eye){return eye.name=="Fate_Eye_Surface"&&!eye.positive_catchlight_material_requirements&&!eye.reveal_line_material_requirements;}),"Actual original signed slot material blocks");
            std::cout<<"Actual verified original 38 joints, 79+79 indexed rigid Head, signed opaque Eye blocks catchlight/reveal material rules PASS\n";
        }else Need(argc==1,"optional explicit original Project only");
        std::cout<<"Actual CPU role/palette ownership and material rules: original/mixed/unmapped/decoy/unrelated and texture gates PASS; no gaze acceptance\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
