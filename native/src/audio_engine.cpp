#include "audio_engine.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr ma_uint32 smoke_channels = 2;
constexpr ma_uint32 smoke_sample_rate = 48000;
constexpr ma_uint64 smoke_frames = 512;
}

AudioEngine::AudioEngine(bool offline)
{
    auto config = ma_engine_config_init();
    if (offline)
    {
        config.noDevice = MA_TRUE;
        config.channels = smoke_channels;
        config.sampleRate = smoke_sample_rate;
    }
    status_ = ma_engine_init(&config, &engine_);
}

AudioEngine::~AudioEngine()
{
    if (Ready())
    {
        ma_engine_uninit(&engine_);
    }
}

bool AudioEngine::Ready() const
{
    return status_ == MA_SUCCESS;
}

bool AudioEngine::VerifyOfflineMix()
{
    if (!Ready())
    {
        return false;
    }

    const auto wave_config = ma_waveform_config_init(
        ma_format_f32, 1, smoke_sample_rate, ma_waveform_type_sine, 0.25, 440.0);
    ma_waveform wave;
    if (ma_waveform_init(&wave_config, &wave) != MA_SUCCESS)
    {
        return false;
    }

    ma_sound sound;
    if (ma_sound_init_from_data_source(&engine_, &wave, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &sound)
        != MA_SUCCESS)
    {
        ma_waveform_uninit(&wave);
        return false;
    }

    std::array<float, smoke_frames * smoke_channels> pcm{};
    ma_uint64 frames_read = 0;
    const bool read_ok = ma_sound_start(&sound) == MA_SUCCESS &&
        ma_engine_read_pcm_frames(&engine_, pcm.data(), smoke_frames, &frames_read) == MA_SUCCESS;
    ma_sound_uninit(&sound);
    ma_waveform_uninit(&wave);
    if (!read_ok || frames_read != smoke_frames)
    {
        return false;
    }

    std::array<float, smoke_channels> peaks{};
    for (std::size_t i = 0; i < pcm.size(); ++i)
    {
        if (!std::isfinite(pcm[i]))
        {
            return false;
        }
        auto& peak = peaks[i % smoke_channels];
        peak = std::max(peak, std::abs(pcm[i]));
    }
    return std::ranges::all_of(peaks, [](float peak) { return peak > 0.05F && peak < 0.5F; });
}
