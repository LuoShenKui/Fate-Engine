#include "audio_engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace
{
constexpr ma_uint32 smoke_channels = 2;
constexpr ma_uint32 smoke_sample_rate = 48000;
constexpr ma_uint64 smoke_frames = 512;
}

AudioEngine::AudioEngine(bool offline) : offline_(offline)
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
        for (auto& cue : door_cues_)
        {
            if (!cue.loaded) continue;
            ma_sound_uninit(&cue.sound);
            ma_audio_buffer_uninit(&cue.buffer);
        }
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


bool AudioEngine::InitializeDoorCues()
{
    if (!Ready()) return false;
    for (std::size_t i = 0; i < door_cues_.size(); ++i)
    {
        auto& cue = door_cues_[i];
        if (cue.loaded) continue;
        // Finite original fallback: damped hinge/body partials and a transient
        // latch click, no dependency on a workstation file or outside asset.
        const bool opening = i == 1;
        constexpr float tau = 2.F * std::numbers::pi_v<float>;
        for (std::size_t n = 0; n < cue.pcm.size(); ++n)
        {
            const auto t = float(n) / smoke_sample_rate;
            const auto envelope = std::min(1.F,t * 1500.F) *
                std::min(1.F,float(cue.pcm.size()-1-n) / 200.F);
            const auto body = std::sin(tau * (opening ? 132.F : 98.F) * t) * std::exp(-t * 34.F);
            const auto latch = std::sin(tau * (opening ? 681.F : 448.F) * t) * std::exp(-t * 110.F);
            const auto hinge = std::sin(tau * (opening ? 311.F : 218.F) * t) * std::exp(-t * 53.F);
            cue.pcm[n] = envelope * (0.24F*body + 0.075F*latch + 0.045F*hinge);
        }
        auto config = ma_audio_buffer_config_init(ma_format_f32,1,cue_frames,cue.pcm.data(),nullptr);
        config.sampleRate = smoke_sample_rate;
        if (ma_audio_buffer_init(&config,&cue.buffer) != MA_SUCCESS) return false;
        if (ma_sound_init_from_data_source(&engine_, &cue.buffer, 0, nullptr, &cue.sound) != MA_SUCCESS)
        {
            ma_audio_buffer_uninit(&cue.buffer);
            return false;
        }
        cue.loaded = true;
        ma_sound_set_min_distance(&cue.sound,1.25F);
        ma_sound_set_max_distance(&cue.sound,12.F);
        ma_sound_set_doppler_factor(&cue.sound,0.F);
    }
    return true;
}

void AudioEngine::SetListener(const std::array<float,3>& position, const std::array<float,3>& forward)
{
    if (!Ready()) return;
    ma_engine_listener_set_position(&engine_,0,position[0],position[1],-position[2]);
    // Fate uses +Z forward; miniaudio defaults to a right-handed listener.
    ma_engine_listener_set_direction(&engine_,0,forward[0],forward[1],-forward[2]);
}

bool AudioEngine::PlayDoorCue(bool open, const std::array<float,3>& position)
{
    auto& cue = door_cues_[open ? 1 : 0];
    if (!cue.loaded || ma_sound_stop(&cue.sound) != MA_SUCCESS ||
        ma_sound_seek_to_pcm_frame(&cue.sound,0) != MA_SUCCESS) return false;
    ma_sound_set_position(&cue.sound,position[0],position[1],-position[2]);
    return ma_sound_start(&cue.sound) == MA_SUCCESS;
}

bool AudioEngine::VerifyDoorOutput(bool expect_cue)
{
    if (!Ready() || !offline_) return false;
    constexpr auto frames = cue_frames + 1024;
    std::array<float, frames * smoke_channels> samples{};
    ma_uint64 read{};
    if (ma_engine_read_pcm_frames(&engine_,samples.data(),frames,&read) != MA_SUCCESS || read != frames) return false;
    float peak{};
    for (const auto sample : samples)
    {
        if (!std::isfinite(sample)) return false;
        peak = std::max(peak,std::abs(sample));
    }
    if (std::any_of(samples.end()-1024,samples.end(),[](float sample) { return std::abs(sample) > 1e-5F; })) return false;
    return expect_cue ? peak > 0.01F && peak < 0.8F : peak < 1e-5F;
}
