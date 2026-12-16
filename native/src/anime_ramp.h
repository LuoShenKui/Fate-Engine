#pragma once

#include "actor_outline_style.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct AnimeRamp
{
    std::array<std::array<float, 4>, 8> colors{};
    std::array<std::array<float, 4>, 7> stops{};
    int count = 0;
    bool antialias = false;
};

struct AnimeRampProfile
{
    struct Override
    {
        std::string semantic;
        std::string region;
        AnimeRamp ramp;
    };

    std::string id;
    AnimeRamp default_ramp;
    std::vector<Override> overrides;

    const AnimeRamp& ForMaterial(const char* semantic, const char* region = "") const;
};

AnimeRampProfile ReadAnimeRampProfile(const std::filesystem::path& file);
AnimeRampProfile ParseAnimeRampProfile(std::string_view bytes,const std::filesystem::path& source);

struct NativeFidelityProfile
{
    std::string id;
    std::string label;
    AnimeRampProfile ramp;
    std::array<float,3> key_light;
    bool outlines;
    bool eye;
    bool hair;
    bool face;
    ActorOutlineStyle actor_outline;
    std::string signed_preset_sha256;
    std::string signed_ramp_sha256;
    unsigned viewport_samples = 1;
    std::optional<std::array<float,3>> actor_key_light = std::nullopt;
};
