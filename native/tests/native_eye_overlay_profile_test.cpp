#include "native_eye_overlay_profile.h"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
using namespace fate::npr;
using Json=nlohmann::json;

namespace
{
constexpr std::string_view asset_sha="f8cdeec01643f832b2ab13856f7b95911a16228b035866d325a3ef122ab12cd7";
void Require(bool value,const char* label){if(!value)throw std::runtime_error(label);}
CharacterMaterial Material(std::string name,std::optional<CharacterEyeOverlayStack> stack={})
{
    CharacterMaterial m{};
    m.name=std::move(name);m.base_color={1,1,1,1};m.base_texture=0;
    m.alpha=CharacterMaterial::Alpha::Blend;m.semantic="Eye";m.eye_overlay_stack=std::move(stack);
    return m;
}
SkinnedCharacter Fixture()
{
    SkinnedCharacter a{};
    a.images.push_back({"fixture","image/png",{1}}); // structural test, no decoding/render
    a.textures.push_back({0,0,0,0,0});
    a.materials={Material("Highlight",CharacterEyeOverlayStack{"Eye.L",0}),
        Material("Lash",CharacterEyeOverlayStack{"Eye.L",3}),Material("Ordinary")};
    a.materials[1].semantic="Generic";a.materials[1].region="Line";
    a.vertex_streams.emplace_back(3);
    for(auto& v:a.vertex_streams[0])v.uv0=std::array<float,2>{.5F,.5F};
    for(auto slot:{0U,1U,2U,2U})
    {
        SkinnedPrimitive p{};p.material=slot;p.vertex_stream=0;p.indices={0,1,2};a.primitives.push_back(p);
    }
    return a;
}
Json Profile()
{
    return {{"version",2},{"asset_sha256",std::string(asset_sha)},{"materials",{
        {"Highlight",{{"semantic","Eye"},{"eye_overlay_stack",{{"group","Eye.L"},{"rank",0}}}}},
        {"Lash",{{"semantic","Generic"},{"region","Line"},{"eye_overlay_stack",{{"group","Eye.L"},{"rank",3}}}}},
        {"Ordinary",{{"semantic","Eye"}}}
    }}};
}
}

int main()
try
{
    unsigned checks=0;
    const auto check=[&](bool value,const char* label){Require(value,label);++checks;};
    const auto parse_bad=[&](std::string str,const char* label) {
        bool rejected=false;
        try{(void)ParseCharacterMaterialProfile(str,asset_sha);}catch(const std::exception&){rejected=true;}
        check(rejected,label);
    };
    const auto stack_bad=[&](Json value,const char* label) {
        bool rejected=false;
        try{(void)ParseEyeOverlayStack(value);}catch(const std::exception&){rejected=true;}
        check(rejected,label);
    };
    auto good=Profile();
    check(ParseCharacterMaterialProfile(good.dump(),asset_sha)==good,"v2 roundtrip");
    const auto& stack_json=good["materials"]["Highlight"]["eye_overlay_stack"];
    check(ParseEyeOverlayStack(stack_json)==CharacterEyeOverlayStack{"Eye.L",0},"typed parse");
    Json legacy={{"version",1},{"materials",{{"ordinary",{{"semantic","Generic"},{"legacy_note",true}}}}}};
    check(ParseCharacterMaterialProfile(legacy.dump(),asset_sha)==legacy,"v1 ordinary unchanged");
    legacy["materials"]["ordinary"]["eye_overlay_stack"]=stack_json;
    parse_bad(legacy.dump(),"v1 reserved field");
    legacy["materials"]["ordinary"].erase("eye_overlay_stack");legacy["eye_overlay_stack"]=stack_json;
    parse_bad(legacy.dump(),"misplaced reserved field");
    auto altered=good;altered["version"]=2.0;parse_bad(altered.dump(),"float version");
    altered=good;altered["version"]=3;parse_bad(altered.dump(),"unknown version");
    altered=good;altered["asset_sha256"]="wrong";parse_bad(altered.dump(),"wrong asset");
    altered=good;altered.erase("asset_sha256");parse_bad(altered.dump(),"missing asset");
    altered=good;altered["note"]=true;parse_bad(altered.dump(),"unknown root");
    altered=good;altered["materials"]["Ordinary"]["eye_overlay_stac"]=stack_json;parse_bad(altered.dump(),"unknown slot key");
    altered=good;altered["materials"]["Highlight"].erase("eye_overlay_stack");altered["materials"]["Lash"].erase("eye_overlay_stack");parse_bad(altered.dump(),"empty v2");
    parse_bad(R"({"version":1,"version":2,"materials":{}})","duplicate version");
    parse_bad(R"({"version":1,"materials":{"Eye":{},"Eye":{}}})","duplicate material");
    parse_bad(R"({"version":1,"materials":{"Eye":{"semantic":"Eye","semantic":"Generic"}}})","duplicate slot field");
    parse_bad(R"({"version":1,"materials":{"Eye":{"eye_overlay_stack":{"group":"a","group":"b","rank":1}}}})","duplicate stack group");
    for(const auto& value:{Json(-1),Json(16),Json(std::numeric_limits<std::uint64_t>::max()),
        Json(1.0),Json(true),Json("1"),Json(nullptr)})
        stack_bad({{"group","Eye.L"},{"rank",value}},"invalid rank");
    for(const auto& name:{""," Eye","Eye/L",".Eye","abcdefghijklmnopqrstuvwxyz1234567"})
        stack_bad({{"group",name},{"rank",0}},"invalid group");
    stack_bad({{"group","Eye.L"}},"missing rank");
    stack_bad({{"rank",0}},"missing group");
    stack_bad({{"group","Eye.L"},{"rank",0},{"extra",false}},"unknown stack field");

    std::string error;
    const auto base=Fixture();
    check(ValidateEyeOverlayStackBindings(base,error)&&error.empty(),"actual primitive ownership ordinary shared");
    const auto bad_binding=[&](auto change,const char* label) {
        auto a=base;change(a);
        check(!ValidateEyeOverlayStackBindings(a,error)&&!error.empty(),label);
    };
    bad_binding([](auto& a){a.materials[1].eye_overlay_stack->rank=0;},"duplicate rank");
    bad_binding([](auto& a){a.materials[1].eye_overlay_stack.reset();},"singleton");
    bad_binding([](auto& a){a.materials[1].name=a.materials[0].name;},"duplicate named slot");
    bad_binding([](auto& a){a.materials[0].name.clear();},"empty named slot");
    bad_binding([](auto& a){a.materials[0].alpha=CharacterMaterial::Alpha::Opaque;},"opaque");
    bad_binding([](auto& a){a.materials[0].alpha=CharacterMaterial::Alpha::Mask;},"masked");
    bad_binding([](auto& a){a.materials[0].base_color[3]=0;},"zero alpha factor");
    bad_binding([](auto& a){a.materials[0].base_color[3]=std::numeric_limits<float>::quiet_NaN();},"nan alpha");
    bad_binding([](auto& a){a.materials[0].base_texture.reset();},"no texture");
    bad_binding([](auto& a){a.materials[0].base_texture=99;},"bad texture");
    bad_binding([](auto& a){a.textures[0].image=99;},"bad image");
    bad_binding([](auto& a){a.materials[0].base_texcoord=1;},"bad uv set");
    bad_binding([](auto& a){a.materials[0].semantic="Hair";},"bad semantic");
    bad_binding([](auto& a){a.materials[1].region="Face";},"bad line region");
    bad_binding([](auto& a){a.materials[0].face_layer=FaceLayerRole::RevealLine;},"ranked reveal");
    bad_binding([](auto& a){a.materials[0].face_layer=FaceLayerRole::BangsOccluder;},"ranked bangs");
    bad_binding([](auto& a){a.primitives[0].material=2;},"unassigned");
    bad_binding([](auto& a){a.primitives[2].material=0;},"shared ranked material");
    bad_binding([](auto& a){a.primitives[0].indices.clear();},"no triangles");
    bad_binding([](auto& a){a.primitives[0].indices.pop_back();},"invalid triangle count");
    bad_binding([](auto& a){a.primitives[0].indices[0]=99;},"bad index");
    bad_binding([](auto& a){a.primitives[0].vertex_stream=99;},"bad stream");
    bad_binding([](auto& a){a.vertex_streams[0][0].uv0.reset();},"no UV");
    bad_binding([](auto& a){a.vertex_streams[0][0].uv0=std::array{-1.F,.5F};},"bad UV bounds");
    bad_binding([](auto& a){a.vertex_streams[0][0].uv0=std::array{std::numeric_limits<float>::infinity(),.5F};},"bad UV finite");
    auto ordinary=base;for(auto& m:ordinary.materials)m.eye_overlay_stack.reset();
    ordinary.materials[1].name=ordinary.materials[0].name;
    check(ValidateEyeOverlayStackBindings(ordinary,error)&&error.empty(),"no ranked stack leaves legacy alone");
    auto pair=base;
    pair.materials.push_back(Material("Highlight.R",CharacterEyeOverlayStack{"Eye.R",0}));
    pair.materials.push_back(Material("Lash.R",CharacterEyeOverlayStack{"Eye.R",3}));
    auto p=pair.primitives[0];p.material=3;pair.primitives.push_back(p);p.material=4;pair.primitives.push_back(p);
    check(ValidateEyeOverlayStackBindings(pair,error),"independent groups repeat ranks");
    std::cout<<"Eye overlay profile/typed ownership CPU proof "<<checks<<" checks PASS. No GPU claim.\n";
    return 0;
}
catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
