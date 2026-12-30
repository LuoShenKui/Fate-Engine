#pragma once
#include "native_character_motion.h"
#include <json.hpp>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <unordered_set>

// Existing native v1 decoding, without filesystem or signing assumptions.
// The Project loader STILL verifies the referenced file hash before calling
// this decoder. Unsigned review-only diagnostics may decode in-memory JSON;
// this function does not publish, stage or admit a Project.
inline CharacterMotionClip DecodeNativeMotionV1(const nlohmann::json& motion,
    const SkinnedCharacter& character)
{
    if (motion.at("version") != 1)
        throw std::runtime_error("Character motion: unsupported version");
    CharacterMotionClip clip{};
    clip.duration_seconds = motion.at("duration_seconds").get<float>();
    const auto& tracks = motion.at("tracks");
    if (!std::isfinite(clip.duration_seconds) || clip.duration_seconds <= 0 ||
        clip.duration_seconds > 120.F || !tracks.is_array() || tracks.empty() ||
        tracks.size() > character.node_names.size())
        throw std::runtime_error("Invalid native character motion duration or track count.");
    const auto& names = character.node_names;
    std::unordered_set<std::uint32_t> seen_nodes;
    for (const auto& item : tracks)
    {
        const auto name = item.at("node").get<std::string>();
        const auto it = std::ranges::find(names, name);
        if (name.empty() || it == names.end() || std::find(it+1,names.end(),name) != names.end())
            throw std::runtime_error("Character motion node must resolve uniquely: " + name);
        const auto node=static_cast<std::uint32_t>(it-names.begin());
        if (!seen_nodes.emplace(node).second)
            throw std::runtime_error("Duplicate native character motion track: " + name);
        CharacterRotationTrack assembled{node, {}};
        const auto& keys = item.at("rotation_xyzw");
        if (!keys.is_array() || keys.empty() || keys.size() > 240)
            throw std::runtime_error("Character motion key count is out of bounds.");
        float previous=-1.F;
        for (const auto& key : keys)
        {
            if (!key.is_array() || key.size() != 5 ||
                !std::ranges::all_of(key, [](const auto& value) { return value.is_number(); }))
                throw std::runtime_error("Character motion key must be [seconds,x,y,z,w].");
            // Ozz consumes float32 key times, so validate AFTER conversion.
            // Two different JSON doubles may collapse to the same native time.
            const auto seconds=key.at(0).get<float>();
            if (!std::isfinite(seconds) || seconds<0.F || seconds>clip.duration_seconds || seconds<=previous)
                throw std::runtime_error("Character motion key time must be strictly increasing within the native float32 duration: " + name +
                    " key " + std::to_string(assembled.keys.size()));
            previous=seconds;
            const std::array<float,4> rotation{key.at(1).get<float>(),key.at(2).get<float>(),key.at(3).get<float>(),key.at(4).get<float>()};
            const auto length=std::inner_product(rotation.begin(),rotation.end(),rotation.begin(),0.F);
            if (!std::isfinite(length) || std::abs(length-1.F)>0.002F)
                throw std::runtime_error("Character motion key rotation must be a finite unit quaternion: " + name +
                    " key " + std::to_string(assembled.keys.size()));
            assembled.keys.push_back({seconds,rotation});
        }
        clip.tracks.push_back(std::move(assembled));
    }
    return clip;
}
