#include "native_scene_feature_motion.h"
#include <cmath>
#include <limits>

NativeSceneFeatureBinding::NativeSceneFeatureBinding(std::shared_ptr<const SkinnedCharacter> asset,
    NativeGenericRigSemantics semantics,std::vector<Track> tracks,std::map<std::string,std::string> pins,std::string fingerprint):
    asset_(std::move(asset)),semantics_(std::move(semantics)),tracks_(std::move(tracks)),pins_(std::move(pins)),fingerprint_(std::move(fingerprint)),
    sources_([&]{std::vector<Source> rows;for(const auto& t:tracks_)rows.push_back({t.group,t.motion_sha256,t.rate,t.initial_seconds,t.clip.duration_seconds});return rows;}()){}

bool NativeSceneFeatureMotionPlayer::Initialize(std::shared_ptr<const NativeSceneFeatureBinding> owner,
    const std::shared_ptr<const SkinnedCharacter>& asset,std::string_view fingerprint)
{
    if(owner_||!owner||!owner->MatchesAsset(asset)||owner->Fingerprint()!=fingerprint||owner->tracks_.empty()||owner->tracks_.size()>3)return false;
    auto motion=std::make_unique<NativeCharacterMotion>();
    std::vector<CharacterMotionClip> clips;std::array<double,3> initial{};
    for(std::size_t i=0;i<owner->tracks_.size();++i){
        const auto& t=owner->tracks_[i];clips.push_back(t.clip);
        initial[i]=std::fmod(double(t.initial_seconds),double(t.clip.duration_seconds));
    }
    if(!motion->InitializeFeatureComposition(*asset,clips))return false;
    owner_=std::move(owner);motion_=std::move(motion);count_=clips.size();next_seconds_=initial;return true;
}
bool NativeSceneFeatureMotionPlayer::Publish(float delta,const PublishPose& publish)
{
    if(!owner_||!motion_||!publish||!std::isfinite(delta)||delta<0.F||delta>.1F||
        publications_==std::numeric_limits<std::uint64_t>::max())return false;
    std::array<float,3> sample{};auto next=next_seconds_;
    for(std::size_t i=0;i<count_;++i){
        const auto& t=owner_->tracks_[i];
        sample[i]=std::fmod(static_cast<float>(next_seconds_[i]),t.clip.duration_seconds);
        next[i]=std::fmod(next_seconds_[i]+double(t.rate)*double(delta),double(t.clip.duration_seconds));
        if(!std::isfinite(sample[i])||!std::isfinite(next[i])||next[i]<0.)return false;
    }
    if(!motion_->SampleFeatureComposition(std::span(sample).first(count_)))return false;
    const auto pose=motion_->WorldPose();
    if(pose.size()!=owner_->asset_->node_names.size())return false;
    std::vector<CharacterMatrix> candidate(pose.begin(),pose.end());
    if(!publish(candidate))return false;
    published_.swap(candidate);
    for(std::size_t i=0;i<count_;++i)published_seconds_[i]=sample[i];
    next_seconds_=next;++publications_;return true;
}
