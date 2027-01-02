#pragma once

#include "native_static_character_inspection.h"
#include "anime_ramp.h"
#include <json.hpp>
#include <picosha2.h>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>

namespace fate::static_character_inspection {
// Unreviewed static source artist control. This is not NativeFidelity signing,
// an authority token or a material/SDF profile. Reuses the exact existing
// Skin ramp for both keys; no new ramp/shader, camera-follow or scene light.
struct NativeStaticFaceLightProfile {
    std::string profile_sha256,asset_sha256,geometry_mask_sha256,skin_material;
    NativeFaceKey key;
};
inline bool FaceLightPin(std::string_view value)
{
    return value.size()==64&&std::ranges::all_of(value,[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
inline void FaceLightNeed(bool value,std::string_view why)
{
    if(!value)throw std::runtime_error(std::string(why));
}
inline std::string FaceLightSha256(std::string_view bytes)
{
    return picosha2::hash256_hex_string(bytes.begin(),bytes.end());
}
// Domain-separated exact indexed Skin mask. The source GLB SHA closes the
// original positions/normals/UV/transform/pigments; actual decoded scalar
// float bits and actual oriented (post-mirror) uint32 indices are appended
// in fixed little-endian order, with vertex/index counts included.
inline std::string GeometryMaskSha256(const NativeStaticCharacterInspectionAsset& source)
{
    using Asset=NativeStaticCharacterInspectionAsset;
    FaceLightNeed(source.AuthoredFaceOwnership().has_value()&&FaceLightPin(source.SourceSha256()),"Face light requires explicitly authored actual Skin ownership.");
    const auto& surfaces=source.Surfaces();
    FaceLightNeed(surfaces.size()==3&&surfaces[0].role==Asset::Role::Skin,"Face light requires exact actual Skin owner.");
    const auto& s=surfaces[0];
    FaceLightNeed(!s.vertices.empty()&&s.vertices.size()<=500000U&&!s.indices.empty()&&s.indices.size()<=1500000U,"Face light indexed source budget.");
    std::string bytes="fate.static-inspection.geometry-mask.v1\n";
    bytes+=source.SourceSha256();
    bytes.reserve(bytes.size()+8+4*(s.vertices.size()+s.indices.size()));
    const auto u32=[&](std::uint32_t value){for(unsigned i=0;i<4;++i)bytes.push_back(static_cast<char>((value>>(8*i))&255));};
    u32(static_cast<std::uint32_t>(s.vertices.size()));u32(static_cast<std::uint32_t>(s.indices.size()));
    for(const auto& v:s.vertices)u32(std::bit_cast<std::uint32_t>(v.face_ownership));
    for(const auto index:s.indices)u32(index);
    return FaceLightSha256(bytes);
}
inline std::string ReadFaceLightProfile(const std::filesystem::path& input)
{
    namespace fs=std::filesystem;
    FaceLightNeed(input.is_absolute()&&fs::canonical(input)==input&&input.extension()==".json"&&fs::is_regular_file(fs::symlink_status(input)),"Exact canonical bounded face-light JSON required.");
    const auto size=fs::file_size(input);
    FaceLightNeed(size>0&&size<=16384U,"Face-light JSON byte budget.");
    std::string bytes(static_cast<std::size_t>(size),'\0');std::ifstream in(input,std::ios::binary);
    FaceLightNeed(bool(in.read(bytes.data(),static_cast<std::streamsize>(size)))&&in.peek()==std::char_traits<char>::eof(),"Face-light JSON read failed.");
    return bytes;
}
inline NativeStaticFaceLightProfile ParseFaceLightProfile(std::string_view bytes,std::string_view expected_sha256,
    const NativeStaticCharacterInspectionAsset& source)
{
    using J=nlohmann::json;
    FaceLightNeed(!bytes.empty()&&bytes.size()<=16384U&&FaceLightPin(expected_sha256)&&FaceLightSha256(bytes)==expected_sha256,"Exact face-light profile integrity pin required.");
    std::vector<std::set<std::string>> stack;
    const auto j=J::parse(bytes.begin(),bytes.end(),[&](int depth,J::parse_event_t event,J& value){
        FaceLightNeed(depth>=0&&depth<=8,"Face-light JSON nesting budget.");
        if(event==J::parse_event_t::object_start)stack.emplace_back();
        if(event==J::parse_event_t::key)FaceLightNeed(!stack.empty()&&stack.back().insert(value.get<std::string>()).second,"Duplicate face-light JSON member.");
        if(event==J::parse_event_t::object_end)stack.pop_back();
        return true;
    });
    constexpr std::array<std::string_view,8> fields{"schema","asset_sha256","geometry_mask_sha256","skin_material","ramp_policy","key_space","direction","tint_linear"};
    FaceLightNeed(j.is_object()&&j.size()==fields.size()&&std::ranges::all_of(fields,[&](auto k){return j.contains(std::string(k));}),"Exact face-light v1 fields required.");
    const auto text=[&](std::string_view name){const auto& v=j.at(std::string(name));FaceLightNeed(v.is_string(),"Face-light text field required.");const auto s=v.get<std::string>();FaceLightNeed(!s.empty()&&s.size()<=256&&std::ranges::none_of(s,[](unsigned char c){return c<32||c==127;}),"Face-light bounded literal text required.");return s;};
    FaceLightNeed(text("schema")=="fate.static-inspection.face-light.v1"&&text("ramp_policy")=="existing_skin_ramp", "Unsupported face-light source or ramp policy.");
    NativeStaticFaceLightProfile result{};result.profile_sha256=expected_sha256;
    result.asset_sha256=text("asset_sha256");result.geometry_mask_sha256=text("geometry_mask_sha256");result.skin_material=text("skin_material");
    FaceLightNeed(FaceLightPin(result.asset_sha256)&&result.asset_sha256==source.SourceSha256()&&FaceLightPin(result.geometry_mask_sha256)&&result.geometry_mask_sha256==GeometryMaskSha256(source)&&result.skin_material==source.Surfaces()[0].material_name,"Face-light exact source, indexed mask and Skin material mismatch.");
    const auto space=text("key_space");
    FaceLightNeed(space=="actor"||space=="world","Face-light key must be actor or world space, never camera-follow.");
    result.key.space=space=="actor"?ActorKeySpace::Actor:ActorKeySpace::World;
    const auto vector=[](const J& v,double low,double high){std::array<float,3> out{};FaceLightNeed(v.is_array()&&v.size()==3,"Face-light vector requires exactly three numbers.");for(unsigned i=0;i<3;++i){FaceLightNeed(v[i].is_number(),"Face-light numeric vector required.");const double x=v[i].get<double>();FaceLightNeed(std::isfinite(x)&&x>=low&&x<=high,"Face-light vector component out of bounds.");out[i]=static_cast<float>(x);}return out;};
    result.key.direction=vector(j.at("direction"),-1.,1.);
    const auto& d=result.key.direction;const float length=std::hypot(d[0],d[1],d[2]);
    FaceLightNeed(std::abs(length-1.F)<=.002F,"Face-light direction must be authored as a unit vector.");
    if(!j.at("tint_linear").is_null())result.key.tint_linear=vector(j.at("tint_linear"),0.,2.);
    FaceLightNeed(result.key.Valid(),"Invalid typed FaceKey.");
    return result;
}
}
