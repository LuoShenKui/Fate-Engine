#pragma once
#include "native_character_motion.h"
#include "native_generic_rig_semantics.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct NativeSceneFeatureBindingFactory;
class NativeSceneFeatureMotionPlayer;

// The ordinary V1 display-only feature source, minted solely by the real
// decoder after exact source/semantic confinement. No editable raw source,
// physics, reviewed V2 authority, or arbitrary public constructor.
class NativeSceneFeatureBinding final
{
public:
    struct Track {std::string group,motion_sha256;float rate{},initial_seconds{};CharacterMotionClip clip;};
    struct Source {std::string group,motion_sha256;float rate{},initial_seconds{},duration_seconds{};};
    NativeSceneFeatureBinding(const NativeSceneFeatureBinding&)=delete;
    NativeSceneFeatureBinding& operator=(const NativeSceneFeatureBinding&)=delete;
    const std::string& Fingerprint()const noexcept{return fingerprint_;}
    const std::map<std::string,std::string>& Dependencies()const noexcept{return pins_;}
    std::span<const Source> Sources()const noexcept{return sources_;}
    bool MatchesAsset(const std::shared_ptr<const SkinnedCharacter>& asset)const noexcept{return asset&&asset_==asset;}
private:
    friend struct NativeSceneFeatureBindingFactory;
    friend class NativeSceneFeatureMotionPlayer;
    NativeSceneFeatureBinding(std::shared_ptr<const SkinnedCharacter>,NativeGenericRigSemantics,
        std::vector<Track>,std::map<std::string,std::string>,std::string);
    const std::shared_ptr<const SkinnedCharacter> asset_;
    const NativeGenericRigSemantics semantics_;
    const std::vector<Track> tracks_;
    const std::map<std::string,std::string> pins_;
    const std::string fingerprint_;
    const std::vector<Source> sources_;
};

// One scene-display playhead on one immutable actual actor. A failed sample
// or publication never advances clocks or changes the last accepted pose.
// No world placement, feet, collision, controller, cloth or primary clock.
class NativeSceneFeatureMotionPlayer final
{
public:
    using PublishPose=std::function<bool(std::span<const CharacterMatrix>)>;
    bool Initialize(std::shared_ptr<const NativeSceneFeatureBinding>,
                    const std::shared_ptr<const SkinnedCharacter>& exact_asset,std::string_view fingerprint);
    bool Publish(float delta,const PublishPose&);
    std::span<const CharacterMatrix> PublishedPose()const noexcept{return published_;}
    std::span<const double> PublishedSeconds()const noexcept{return std::span(published_seconds_).first(count_);}
    std::span<const double> NextSeconds()const noexcept{return std::span(next_seconds_).first(count_);}
    std::uint64_t Publications()const noexcept{return publications_;}
private:
    std::shared_ptr<const NativeSceneFeatureBinding> owner_;
    std::unique_ptr<NativeCharacterMotion> motion_;
    std::array<double,3> published_seconds_{},next_seconds_{};
    std::size_t count_{};
    std::vector<CharacterMatrix> published_;
    std::uint64_t publications_{};
};
