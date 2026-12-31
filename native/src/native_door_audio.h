#pragma once
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// Native v1 short, nonmusic SFX. Deliberately small canonical PCM WAV slice:
// exactly RIFF/WAVE, 16-byte PCM fmt, one data chunk; no multichannel,
// compression, streaming, metadata chunks or frequency conversion.
struct NativeDoorAudioCue
{
    static constexpr unsigned sample_rate=48000;
    static constexpr unsigned max_frames=2*sample_rate;
    static constexpr unsigned max_bound_doors=16;
    static constexpr unsigned max_bytes=44+2*max_frames;
    std::vector<float> pcm;
};
inline std::optional<NativeDoorAudioCue> DecodeNativeDoorAudioWav(std::string_view bytes)
{
    if(bytes.size()<46||bytes.size()>NativeDoorAudioCue::max_bytes)return std::nullopt;
    const auto get=[&](std::size_t at,unsigned count){
        std::uint32_t out=0;
        for(unsigned i=0;i<count;++i)out|=std::uint32_t(static_cast<unsigned char>(bytes[at+i]))<<(8*i);
        return out;
    };
    if(bytes.substr(0,4)!="RIFF"||get(4,4)!=bytes.size()-8||bytes.substr(8,8)!="WAVEfmt "||
        get(16,4)!=16||get(20,2)!=1||get(22,2)!=1||get(24,4)!=NativeDoorAudioCue::sample_rate||
        get(28,4)!=2*NativeDoorAudioCue::sample_rate||get(32,2)!=2||get(34,2)!=16||bytes.substr(36,4)!="data"||
        get(40,4)!=bytes.size()-44||get(40,4)%2)return std::nullopt;
    NativeDoorAudioCue cue;cue.pcm.reserve((bytes.size()-44)/2);
    for(std::size_t i=44;i<bytes.size();i+=2)
    {
        const auto raw=get(i,2);
        const auto sample=raw<32768U?static_cast<int>(raw):static_cast<int>(raw)-65536;
        cue.pcm.push_back(static_cast<float>(sample)/32768.F);
    }
    return cue;
}
