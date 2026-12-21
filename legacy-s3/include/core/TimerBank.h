#pragma once
#include "FocusTimer.h"
#include <cstring>

// Four independent countdowns; all continue while another page is displayed.
class TimerBank {
public:
    FocusTimer timers[4];
    char names[4][17] = {"focus", "", "", ""};
    unsigned selected=0;
    unsigned alerts=0;
    FocusTimer &current() { return timers[selected]; }
    const FocusTimer &current() const { return timers[selected]; }
    int find(const char *name) const {
        if(!*name) return selected;
        for(int i=0;i<4;++i) if(!strcmp(names[i],name)) return i;
        return -1;
    }
    bool choose(const char *name) {
        int index=find(name); if(index<0) return false; selected=index;return true;
    }
    bool start(const char *name,uint32_t seconds,uint32_t now) {
        if(strlen(name)>16 || !seconds || seconds>86400) return false;
        int index=find(name);
        if(index<0) for(int i=0;i<4;++i) if(!names[i][0]) { index=i;break; }
        if(index<0) return false;
        auto &timer=timers[index];
        if(timer.state==FocusTimer::Running || timer.state==FocusTimer::Paused) return false;
        if(*name) strcpy(names[index],name);
        selected=index;alerts&=~(1u<<index);
        return timer.start(seconds,now);
    }
    void cancel(uint32_t now) {
        current().reset(now);alerts&=~(1u<<selected);
        if(selected) { names[selected][0]=0;selected=0; }
    }
    bool add(uint32_t seconds,uint32_t now) {
        auto &t=current();t.tick(now);
        if((t.state!=FocusTimer::Running && t.state!=FocusTimer::Paused) || seconds>86400 || t.remaining>86400000-seconds*1000) return false;
        t.remaining+=seconds*1000;t.duration=t.remaining;return true;
    }
    void next() { for(unsigned n=1;n<=4;++n) { unsigned i=(selected+n)%4;if(names[i][0]) {selected=i;break;} } }
    void tick(uint32_t now) {
        for(unsigned i=0;i<4;++i) {
            auto prior=timers[i].state;timers[i].tick(now);
            if(prior==FocusTimer::Running && timers[i].state==FocusTimer::Done) alerts|=1u<<i;
        }
    }
};

class Stopwatch {
public:
    bool running=false;
    uint64_t elapsed=0;
    void tick(uint32_t now) { if(running) elapsed+=uint32_t(now-last);last=now; }
    void start(uint32_t now) { tick(now);running=true; }
    void pause(uint32_t now) { tick(now);running=false; }
    void reset(uint32_t now) { running=false;elapsed=0;last=now; }
private:
    uint32_t last=0;
};
