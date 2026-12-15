#pragma once

#include <array>
#include <filesystem>
#include <string>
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
