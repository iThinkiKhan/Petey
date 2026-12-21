#pragma once
#include <cstdint>

class FocusTimer {
public:
    enum State { Ready,Running,Paused,Done };
    State state=Ready;
    uint32_t duration=25*60000u, remaining=duration;
    void tick(uint32_t now) {
        if(state==Running) {
            uint32_t elapsed=now-last;
            if(elapsed>=remaining) { remaining=0; state=Done; }
            else remaining-=elapsed;
        }
        last=now;
    }
    void toggle(uint32_t now) {
        tick(now);
        if(state==Running) state=Paused;
        else { if(state==Done) remaining=duration; state=Running; }
    }
    void reset(uint32_t now) { state=Ready; remaining=duration; last=now; }
    bool start(uint32_t seconds,uint32_t now) {
        if(seconds==0 || seconds>86400) return false;
        duration=seconds*1000u;remaining=duration;last=now;state=Running;return true;
    }
    void pause(uint32_t now) { tick(now);if(state==Running) state=Paused; }
    void resume(uint32_t now) { tick(now);if(state==Paused || state==Ready) state=Running; }
    void preset(uint32_t now) { duration=duration==25*60000u?50*60000u:25*60000u; reset(now); }
private:
    uint32_t last=0;
};
