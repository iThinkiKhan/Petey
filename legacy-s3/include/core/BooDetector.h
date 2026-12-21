#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace petey {
// Hears a shouted "BOO!" without recognizing any words. It measures only how
// loud each 16 ms block is and how often the signal crosses zero; nothing is
// kept beyond those two numbers.
//
// A BOO is a sudden, voiced shout: clearly louder than the room has been, low
// and vowel-like rather than hissy, and lasting between a clap and a song.
// Claps are too short and noisy, chatter too quiet, music and crowds too long.
class BooDetector {
public:
    static constexpr size_t block=256;                       // 16 ms at 16 kHz
    static constexpr float startRise=4.0f,holdRise=2.2f;     // about 12 dB to start, 7 dB to hold
    static constexpr float minimumLevel=300,minimumPeak=600;  // raw RMS on this microphone at 24 dB gain
    static constexpr unsigned shortestBlocks=9,longestBlocks=62,quietBlocks=5;   // 140 ms to 1 s; 80 ms of quiet ends it
    static constexpr float voicedCrossings=0.14f;             // per sample; a low vowel sits far below this
    struct Stats {uint32_t heard=0,tooShort=0,tooLong=0,notVoiced=0,tooQuiet=0;float floor=0,lastPeak=0;};
    // One block in; true when a BOO has just ended.
    bool feed(const int16_t *pcm,size_t n) {
        if(!n) return false;
        double squares=0;unsigned crossings=0;
        for(size_t i=0;i<n;++i) {squares+=double(pcm[i])*pcm[i];if(i && (pcm[i]>=0)!=(pcm[i-1]>=0)) ++crossings;}
        const float level=float(std::sqrt(squares/n)),rate=float(crossings)/float(n);
        if(!floorSet) {floor=level;floorSet=true;}
        if(!inEvent) {
            if(level>std::fmax(floor*startRise,minimumLevel)) {inEvent=true;blocks=1;voiced=rate<voicedCrossings;quiet=0;peak=level;return false;}
            // The room's level, followed slowly, and only between shouts.
            floor+=(level-floor)*(level>floor?0.01f:0.05f);if(floor<20) floor=20;
            stats.floor=floor;return false;
        }
        if(level>std::fmax(floor*holdRise,minimumLevel*0.6f)) {++blocks;voiced+=rate<voicedCrossings;quiet=0;peak=std::fmax(peak,level);}
        else ++quiet;
        if(blocks>longestBlocks) {
            // Too long for a shout: music or a crowd. Let the floor catch up.
            ++stats.tooLong;inEvent=false;floor=std::fmax(floor,level);return false;
        }
        if(quiet<quietBlocks) return false;
        inEvent=false;stats.lastPeak=peak;
        if(blocks<shortestBlocks) {++stats.tooShort;return false;}
        if(voiced*10<blocks*6) {++stats.notVoiced;return false;}
        if(peak<std::fmax(floor*6,minimumPeak)) {++stats.tooQuiet;return false;}
        ++stats.heard;return true;
    }
    void reset() {inEvent=false;floorSet=false;}
    Stats stats;
private:
    float floor=0,peak=0;bool floorSet=false,inEvent=false;
    unsigned blocks=0,voiced=0,quiet=0;
};
}
