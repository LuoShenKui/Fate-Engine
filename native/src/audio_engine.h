#pragma once

#include <miniaudio.h>

#include <array>
#include <cstddef>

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
    bool PlayDoorCue(bool open, const std::array<float,3>& position);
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
    std::array<DoorCue, 2> door_cues_;
    bool offline_;
    ma_engine engine_{};
    ma_result status_;
};
