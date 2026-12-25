#include "anime_ramp.h"
#include "artist_material_region.h"

#include <json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string_view>

namespace
{
using nlohmann::json;

float InRange(const json& value, float low, float high)
{
    const auto number = value.get<float>();
    if (!std::isfinite(number) || number < low || number > high)
    {
        throw std::runtime_error("Ramp value outside the supported range");
    }
    return number;
}

AnimeRamp ReadRamp(const json& input)
{
    const auto& colors = input.at("colors");
    const auto& thresholds = input.at("thresholds");
    const auto& softness = input.at("softness");
    if (!colors.is_array() || !thresholds.is_array() || !softness.is_array() ||
        colors.empty() || colors.size() > 8 || thresholds.size() + 1 != colors.size() ||
        softness.size() != thresholds.size())
    {
        throw std::runtime_error("Ramp must have one to eight colors and one threshold and width per transition");
    }

    AnimeRamp ramp;
    ramp.antialias = input.at("antialias").get<bool>();
    ramp.count = static_cast<int>(colors.size());
    for (std::size_t i = 0; i < colors.size(); ++i)
    {
        const auto& color = colors.at(i);
        ramp.colors[i] = {InRange(color.at("r"), 0, 4), InRange(color.at("g"), 0, 4),
            InRange(color.at("b"), 0, 4), 1};
    }

    float last = 0.0F;
    for (std::size_t i = 0; i < thresholds.size(); ++i)
    {
        const auto edge = InRange(thresholds.at(i), 0, 1);
        if (edge <= last || edge == 1.0F)
        {
            throw std::runtime_error("Ramp thresholds must increase strictly inside (0, 1)");
        }
        ramp.stops[i] = {edge, InRange(softness.at(i), 0, 0.5F), 0, 0};
        last = edge;
    }
    return ramp;
}
}

const AnimeRamp& AnimeRampProfile::ForMaterial(const char* semantic, const char* region) const
{
    const AnimeRamp* fallback = &default_ramp;
    for (const auto& item : overrides)
    {
        if (item.semantic == semantic)
        {
            if (item.region == region)
            {
                return item.ramp;
            }
            if (item.region.empty())
            {
                fallback = &item.ramp;
            }
        }
    }
    return *fallback;
}

AnimeRampProfile ReadAnimeRampProfile(const std::filesystem::path& file)
{
    std::ifstream input(file,std::ios::binary);
    if (!input) throw std::runtime_error(file.string() + ": cannot open Anime Ramp profile");
    const std::string bytes{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
    if (input.bad()) throw std::runtime_error(file.string() + ": cannot read Anime Ramp profile");
    return ParseAnimeRampProfile(bytes,file);
}

AnimeRampProfile ParseAnimeRampProfile(std::string_view bytes,const std::filesystem::path& file)
{
    try
    {
        const auto document = json::parse(bytes.begin(),bytes.end());
        if (document.at("schemaVersion") != 1 || document.at("track") != "NPR_ARTISTIC" ||
            document.at("style") != "ANIME")
        {
            throw std::runtime_error("expected the v1 NPR_ARTISTIC / ANIME Ramp profile");
        }

        AnimeRampProfile profile;
        profile.id = document.at("id").get<std::string>();
        if (profile.id.empty() || document.at("version").get<std::string>().empty())
        {
            throw std::runtime_error("Ramp profile identity is missing");
        }
        profile.default_ramp = ReadRamp(document.at("defaultRamp"));
        const auto& overrides = document.at("materialOverrides");
        if (!overrides.is_array())
        {
            throw std::runtime_error("materialOverrides must be an array");
        }

        constexpr std::array<std::string_view, 11> semantics{
            "Skin", "Hair", "Eye", "Cloth", "Metal", "Wood", "Stone", "Glass", "Water", "Vegetation", "Generic"};
        std::set<std::pair<std::string, std::string>> keys;
        for (const auto& entry : overrides)
        {
            auto semantic = entry.at("semantic").get<std::string>();
            auto region = entry.at("region").get<std::string>();
            if (std::ranges::find(semantics, semantic) == semantics.end() ||
                (region == "Face" && semantic != "Skin") ||
                (region == "Line" && semantic != "Generic") ||
                (!region.empty() && region != "Face" && region != "Line" && region != "Accessory" && !ValidArtistMaterialRegion(region)) ||
                !keys.emplace(semantic, region).second)
            {
                throw std::runtime_error("invalid or duplicate Ramp material override");
            }
            profile.overrides.push_back({std::move(semantic), std::move(region), ReadRamp(entry.at("ramp"))});
        }
        return profile;
    }
    catch (const std::exception& error)
    {
        throw std::runtime_error(file.string() + ": " + error.what());
    }
}


bool NativeSceneShadowStyle::Valid() const
{
    return std::isfinite(strength) && strength>=0.F && strength<=1.F &&
        std::isfinite(softness_texels) && softness_texels>=0.F && softness_texels<=3.F &&
        std::ranges::all_of(tint_linear,[](float x) {return std::isfinite(x) && x>=0.F && x<=1.F;});
}

bool NativeSceneMood::Valid() const
{
    const auto length=std::hypot(key[0],key[1],key[2]);
    const auto valid_tint=[](const auto& tint) {
        return std::ranges::all_of(tint,[](float v){ return std::isfinite(v) && v>=0.F && v<=2.F; });
    };
    return !id.empty() && std::isfinite(length) && length>=.001F &&
        valid_tint(environment_tint_linear) && valid_tint(sky_tint_linear) && shadows.Valid();
}
