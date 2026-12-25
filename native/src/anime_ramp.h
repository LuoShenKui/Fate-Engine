#pragma once

#include "actor_outline_style.h"
#include "actor_key_space.h"

#include <algorithm>
#include <array>
#include <cmath>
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

inline auto TintedCharacterShadowBands(const AnimeRamp& ramp,const std::array<float,3>& tint)
{
    auto colors=ramp.colors;
    // The last enabled band is the fully lit swatch.
    for (int band=0;band<ramp.count-1;++band)
        for (int channel=0;channel<3;++channel)
            colors[band][channel]*=tint[channel];
    return colors;
}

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

// Optional independent key for Face/Skin material shading. It uses the
// same coordinate convention as actor key lights, but never changes hair,
// eye, body, outline, scene or physical lighting.
struct NativeFaceKey
{
    std::array<float,3> direction;
    ActorKeySpace space=ActorKeySpace::World;
    // Optional base-grade color for this virtual key only, alpha unchanged.
    std::optional<std::array<float,3>> tint_linear;
    bool Valid() const
    {
        const auto length=std::hypot(direction[0],direction[1],direction[2]);
        return (space==ActorKeySpace::World || space==ActorKeySpace::Actor || space==ActorKeySpace::Camera) &&
            std::isfinite(length) && length>=.001F && (!tint_linear ||
            std::ranges::all_of(*tint_linear,[](float v){return std::isfinite(v) && v>=0.F && v<=2.F;}));
    }
    bool operator==(const NativeFaceKey&) const = default;
};

struct NativeActorMood
{
    std::string id;
    std::string label;
    std::array<float,3> key;
    ActorKeySpace space;
    std::array<float,3> shadow_tint_linear;
    std::optional<NativeFaceKey> face_key;
    std::array<float,3> exposure_linear{1.F,1.F,1.F};
};

// Directional occlusion multiplies environment color only. No actor shader
// consumes this style; omission keeps every prior signed preset unchanged.
struct NativeSceneShadowStyle
{
    float strength = 0.7F;
    float softness_texels = 1.0F;
    std::array<float,3> tint_linear{.56F,.68F,.86F};
    bool actor_cast=false; // independently opt into posed actor silhouette cast
    bool Valid() const;
    bool operator==(const NativeSceneShadowStyle&) const = default;
};

// An environment mood is paired by ID with an actor mood but has no control
// over character-facing light vectors or character material shadow colors.
struct NativeSceneMood
{
    std::string id;
    std::array<float,3> key;
    std::array<float,3> environment_tint_linear;
    std::array<float,3> sky_tint_linear;
    NativeSceneShadowStyle shadows;
    bool Valid() const;
};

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
    std::optional<std::array<float,3>> scene_key_light_override = std::nullopt;
    ActorKeySpace actor_key_space = ActorKeySpace::World;
    // RGB multiplier in linear color, consumed only by the character's shadow bands.
    std::optional<std::array<float,3>> actor_shadow_tint_linear = std::nullopt;
    std::vector<NativeActorMood> actor_moods;
    std::optional<NativeSceneShadowStyle> scene_shadows = std::nullopt;
    std::optional<NativeSceneShadowStyle> scene_shadow_override = std::nullopt;
    std::vector<NativeSceneMood> scene_moods;
    std::optional<NativeFaceKey> face_key;
    bool runtime_supersample = false;
    std::array<float,3> actor_exposure_linear{1.F,1.F,1.F};
    std::optional<NativeSceneShadowStyle> EffectiveSceneShadows() const
    {
        return scene_shadow_override ? scene_shadow_override : scene_shadows;
    }
    std::array<float,3> SceneKeyLight() const { return scene_key_light_override.value_or(key_light); }
    std::optional<std::array<float,3>> IndependentActorKeyLight() const
    {
        if (actor_key_light) return actor_key_light;
        // A Recipe's scene-light edit must not redirect a legacy actor
        // that originally inherited the signed preset's key vector.
        if (scene_key_light_override || EffectiveSceneShadows() || !scene_moods.empty()) return key_light;
        return std::nullopt;
    }
};
