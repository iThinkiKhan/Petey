#pragma once
#include <cstdint>
#include <cstddef>
#include <algorithm>

namespace desktop::samples {
// Piper speech is hotter than the local check tone. Halve signed PCM amplitude
// (-6 dB) before playback, preserving the user's master speaker setting.
inline void trimSpeech(uint8_t *pcm,size_t bytes) {
    for(size_t i=0;i+1<bytes;i+=2) {
        const int16_t sample=static_cast<int16_t>(unsigned(pcm[i])|(unsigned(pcm[i+1])<<8));
        const uint16_t scaled=static_cast<uint16_t>(sample/2);
        pcm[i]=static_cast<uint8_t>(scaled);
        pcm[i+1]=static_cast<uint8_t>(scaled>>8);
    }
}
inline unsigned mono(const int16_t *stereo,size_t frames,unsigned channel,int16_t *output) {
    uint64_t energy=0;
    for(size_t i=0;i<frames;++i) {const int32_t value=stereo[2*i+channel];output[i]=int16_t(value);energy+=value<0?-value:value;}
    return frames?static_cast<unsigned>(energy/frames):0;
}
inline void stereo(const uint8_t *pcm,size_t frames,int16_t *out) {
    for(size_t i=0;i<frames;++i) {const int16_t value=int16_t(unsigned(pcm[2*i])|(unsigned(pcm[2*i+1])<<8));out[2*i]=out[2*i+1]=value;}
}
struct CaptureGate {
    unsigned totalFrames=0,quietFrames=0,activeFrames=0;
    unsigned noiseFloor=32768,thresholdUsed=0;
    bool speech=false;
    bool add(unsigned frames,unsigned level,unsigned threshold) {
        totalFrames+=frames;
        // Track quiet periods before confirmed speech. Keep the configured
        // ceiling for immediate speech and a minimum for near-silent rooms.
        if(!useful()) noiseFloor=std::min(noiseFloor,level);
        thresholdUsed=std::min(threshold,std::max(60u,noiseFloor*3));
        if(level>=thresholdUsed) {speech=true;quietFrames=0;activeFrames+=frames;}else quietFrames+=frames;
        return totalFrames>=128000 || (useful() && totalFrames>=8000 && quietFrames>=16000);
    }
    bool useful() const{return speech && activeFrames>=1600;}
};
}
