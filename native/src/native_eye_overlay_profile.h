#pragma once
#include "native_eye_overlay_stack.h"
#include <json.hpp>
#include <stdexcept>
#include <string>
#include <unordered_set>

namespace fate::npr
{
// Strict duplicate-key checking restricted to signed material profiles,
// not a change to all legacy Project/Recipe JSON parsing.
inline nlohmann::json ParseCharacterMaterialProfile(const std::string& bytes,std::string_view runtime_sha)
{
    using Json=nlohmann::json;
    std::vector<std::unordered_set<std::string>> keys;
    const auto document=Json::parse(bytes,[&](int,Json::parse_event_t event,Json& value) {
        if(event==Json::parse_event_t::object_start)keys.emplace_back();
        else if(event==Json::parse_event_t::key)
        {
            if(keys.empty()||!keys.back().insert(value.get<std::string>()).second)
                throw std::runtime_error("Duplicate character material profile JSON member.");
        }
        else if(event==Json::parse_event_t::object_end)keys.pop_back();
        return true;
    });
    if(!document.is_object()||!document.contains("version")||!document.contains("materials")||
       !document.at("materials").is_object())
        throw std::runtime_error("Invalid character material profile.");
    const auto& version=document.at("version");
    const bool v2=version.is_number_integer()&&version==2;
    if(!v2&&version!=1)throw std::runtime_error("Character material profile: unsupported version");
    if(document.contains("eye_overlay_stack"))
        throw std::runtime_error("Eye overlay stack must be declared inside a named material slot.");
    if(v2&&(document.size()!=3||!document.contains("asset_sha256")||
        !document.at("asset_sha256").is_string()||document.at("asset_sha256").get<std::string>()!=runtime_sha))
        throw std::runtime_error("Eye overlay profile v2 requires exact selected character runtime asset SHA.");
    bool any=false;
    for(const auto& slot:document.at("materials"))
    {
        if(!slot.is_object())throw std::runtime_error("Expected named character material slot object.");
        if(slot.contains("eye_overlay_stack"))
        {
            if(!v2)throw std::runtime_error("Eye overlay stack requires character material profile version 2.");
            any=true;
        }
        if(v2)
        {
            // Exact material-level fields already consumed by the current
            // native parser. The existing nested validators remain authoritative.
            constexpr std::array<std::string_view,17> allowed{
                "semantic","region","base_color_rgb","eye_catchlight","outline_width_scale",
                "use_outline_vertex_alpha","vertex_shadow_bias_strength","ramp_normal_guide",
                "hair_cutout_mips","face_layer","internal_ink_distance","hair_band","face_field",
                "camera_morph","camera_morphs","camera_correction","garment_contact"};
            for(auto i=slot.begin();i!=slot.end();++i)
                if(i.key()!="eye_overlay_stack"&&std::ranges::find(allowed,i.key())==allowed.end())
                    throw std::runtime_error("Unknown character material profile v2 field: "+i.key());
        }
    }
    if(v2&&!any)throw std::runtime_error("Eye overlay profile v2 requires at least one explicit stack.");
    return document;
}
inline CharacterEyeOverlayStack ParseEyeOverlayStack(const nlohmann::json& value)
{
    if(!value.is_object()||value.size()!=2||!value.contains("group")||!value.at("group").is_string()||
        !value.contains("rank")||!value.at("rank").is_number_integer())
        throw std::runtime_error("Eye overlay stack requires an exact group and integer rank.");
    auto group=value.at("group").get<std::string>();
    // Compare numerically as JSON before narrowing, including unsigned values.
    const auto& r=value.at("rank");
    if(!ValidOverlayGroup(group)||
       (r.is_number_unsigned()?r.get<std::uint64_t>()>static_cast<std::uint64_t>(MaxOverlayRank):
           r.get<std::int64_t>()<0||r.get<std::int64_t>()>MaxOverlayRank))
        throw std::runtime_error("Eye overlay stack group or rank out of bounds.");
    return {std::move(group),r.get<int>()};
}
}
