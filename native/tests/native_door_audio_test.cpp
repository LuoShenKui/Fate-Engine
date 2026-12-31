#include "audio_engine.h"
#include "native_door_audio.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void Append(std::string& s,unsigned value,unsigned bytes){for(unsigned i=0;i<bytes;++i)s.push_back(static_cast<char>((value>>(8*i))&255U));}
std::string Click()
{
    constexpr unsigned frames=2048;
    std::string s="RIFF";Append(s,36+frames*2,4);s+="WAVEfmt ";Append(s,16,4);Append(s,1,2);Append(s,1,2);
    Append(s,48000,4);Append(s,96000,4);Append(s,2,2);Append(s,16,2);s+="data";Append(s,frames*2,4);
    // Short deterministic original nonmusic click with finite decay.
    for(unsigned i=0;i<frames;++i){const int level=static_cast<int>((frames-i)*4U);Append(s,static_cast<unsigned>(i%11<5?level:-level)&65535U,2);}
    return s;
}
}
int main()
{
    try{
        auto raw=Click();const auto decoded=DecodeNativeDoorAudioWav(raw);
        Need(decoded&&decoded->pcm.size()==2048&&std::abs(decoded->pcm[0]-.25F)<1e-6F,"Exact bounded PCM16 mono decode");
        auto bad=raw;bad[22]=2;Need(!DecodeNativeDoorAudioWav(bad),"Stereo reject");
        bad=raw;bad[24]=0;Need(!DecodeNativeDoorAudioWav(bad),"Wrong sample rate reject");
        bad=raw;bad[20]=3;Need(!DecodeNativeDoorAudioWav(bad),"Compressed/nonPCM reject");
        bad=raw;bad[40]=3;Need(!DecodeNativeDoorAudioWav(bad),"Broken chunk reject");
        bad=raw;bad.pop_back();Need(!DecodeNativeDoorAudioWav(bad),"Truncated reject");
        bad=raw;bad.append(NativeDoorAudioCue::max_bytes,'x');Need(!DecodeNativeDoorAudioWav(bad),"Over budget reject");
        AudioEngine stock(true),custom(true);
        Need(stock.Ready()&&custom.Ready()&&stock.InitializeDoorCues()&&custom.InitializeDoorCues(),"Actual miniaudio no-device setup");
        Need(custom.InitializeReviewedDoorCue(1,decoded->pcm)&&custom.HasReviewedDoorCue(1)&&!custom.HasReviewedDoorCue(0)&&
            !custom.InitializeReviewedDoorCue(1,decoded->pcm),"Explicit reviewed cue ownership and duplicate reject");
        const std::array<float,3> origin{0,0,1};
        Need(stock.VerifyDoorOutput(false)&&custom.VerifyDoorOutput(false),"No event no sound");
        Need(stock.PlayDoorCue(true,origin)&&custom.PlayDoorCue(true,origin,0),"Default cue unchanged by another reviewed Door");
        const auto old=stock.ReadOfflineDoorFrames(9664),legacy=custom.ReadOfflineDoorFrames(9664);
        Need(old&&legacy&&*old==*legacy,"Actual fallback stereo PCM byte-equivalent");
        Need(custom.PlayDoorCue(true,origin,1),"Explicit reviewed open");
        const auto pcm=custom.ReadOfflineDoorFrames(9664);
        Need(pcm&&*pcm!=*old&&std::ranges::any_of(*pcm,[](float x){return std::abs(x)>.01F;}),"Actual reviewed PCM distinctive and audible");
        Need(custom.VerifyDoorOutput(false),"No repeated event, finite tail silent");
        Need(custom.PlayDoorCue(false,origin,1),"Explicit reviewed close");
        const auto closed=custom.ReadOfflineDoorFrames(9664);
        Need(closed&&*closed==*pcm,"Same explicit slot cue used for close in v1");
        Need(custom.PlayDoorCue(true,origin,1)&&custom.StopReviewedDoorCues()&&custom.VerifyDoorOutput(false),"Restore stop without new playback");
        std::cout<<"Actual bounded PCM16 WAV/miniaudio custom cue differs from fallback, legacy PCM exact, no event/hold and restored cue silent. Rust event gate in shipping fixture separate.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
