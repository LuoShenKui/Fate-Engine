#pragma once

#include <miniaudio.h>

class AudioEngine
{
public:
    explicit AudioEngine(bool offline);
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool Ready() const;
    bool VerifyOfflineMix();

private:
    ma_engine engine_{};
    ma_result status_;
};
