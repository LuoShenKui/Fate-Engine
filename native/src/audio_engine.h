#pragma once

#include <miniaudio.h>

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>
#include "native_door_audio.h"

class AudioEngine
{
public:
    explicit AudioEngine(bool offline);
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool Ready() const;
    bool VerifyOfflineMix();
    void SetListener(const std::array<float,3>& position, const std::array<float,3>& forward);
    // Built-in fallback for the existing Brick slot audio.open_close.
    bool InitializeDoorCues();
    bool InitializeReviewedDoorCue(std::size_t door,std::span<const float> pcm);
    bool HasReviewedDoorCue(std::size_t door) const { return reviewed_door_cues_.contains(door); }
    bool StopReviewedDoorCues();
    bool PlayDoorCue(bool open, const std::array<float,3>& position,std::size_t door=0);
    // Only a real authoritative Door event OnUsed may start a cue.
    bool PlayDoorEvent(std::string_view event,bool open,const std::array<float,3>& position,std::size_t door=0)
    { return event!="OnUsed"||PlayDoorCue(open,position,door); }
    // Device-free diagnostic only; exact rendered finite stereo PCM.
    std::optional<std::vector<float>> ReadOfflineDoorFrames(std::size_t frames);
    // Drains the finite cue. Only legal with a device-free engine.
    bool VerifyDoorOutput(bool expect_cue);


private:
    static constexpr std::size_t cue_frames = 8640;
    struct DoorCue
    {
        std::array<float, cue_frames> pcm{};
        ma_audio_buffer buffer{};
        ma_sound sound{};
        bool loaded = false;
    };
    struct ReviewedDoorCue
    {
        std::vector<float> pcm;
        ma_audio_buffer buffer{};
        ma_sound sound{};
    };
    std::array<DoorCue, 2> door_cues_;
    // Heap-stable data sources, at most one voice per explicitly bound Door.
    std::map<std::size_t,std::unique_ptr<ReviewedDoorCue>> reviewed_door_cues_;
    bool offline_;
    ma_engine engine_{};
    ma_result status_;
};
