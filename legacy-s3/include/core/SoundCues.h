#pragma once
#include <cstdint>
namespace petey {
// Badge sound effects. The core only queues cues; the audio worker plays them
// from clips held in PSRAM, so a tap never waits on the SD card.
enum class Sfx : uint8_t {
    Pop, Party, Boo, Candy, Sparkle, Bats, Peek, Crank, Cackle, Takeover,
    Smash, Ghost, Buzz, Golden, Start, End, Best, Eek, Count
};
inline constexpr const char *sfxNames[]={"pop","party","boo","candy","sparkle","bats","peek","crank","cackle",
    "takeover","smash","ghost","buzz","golden","start","end","best","eek"};
static_assert(sizeof(sfxNames)/sizeof(sfxNames[0])==unsigned(Sfx::Count),"every effect has a file name");
// Pitch is a percentage; variant picks one of the effect's versions, taken
// modulo however many the audio worker holds.
struct SoundCue { Sfx sound=Sfx::Pop; uint8_t pitch=100,variant=0; uint32_t at=0; };
// A few cues are scheduled ahead (the finale's cackle follows its pop), so
// this is a small list rather than a single slot. When full, the newest cue
// is dropped: a missed sound is better than a late one.
struct SoundCues {
    SoundCue items[8];uint8_t count=0;
    void push(Sfx sound,uint32_t at,uint8_t pitch=100,uint8_t variant=0) {if(count<8) items[count++]={sound,pitch,variant,at};}
    // Removes and returns the first cue that is due.
    bool due(uint32_t now,SoundCue &out) {
        for(uint8_t i=0;i<count;++i) if(int32_t(now-items[i].at)>=0) {
            out=items[i];for(uint8_t j=i+1;j<count;++j) items[j-1]=items[j];--count;return true;
        }
        return false;
    }
    void clear() {count=0;}
};
}
