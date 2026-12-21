#pragma once
#include "TimerBank.h"
#include <cstdint>
#include <cstring>

// Timers and the stopwatch survive a restart. A running timer is stored as a
// wall-clock deadline, so time that passes while Petey is off still counts; a
// timer that ran out in the meantime comes back as a ringing alert. Portable:
// the firmware only reads and writes the blob.
namespace desktop {
struct SavedTimers {
    static constexpr uint32_t magicValue=0x31545450; // "PTT1"
    struct Slot {
        char name[17]{};
        uint8_t state=0;
        uint32_t remainingMs=0,durationMs=0;
        int64_t deadline=0;   // epoch seconds while running with a synced clock, else 0
    };
    uint32_t magic=magicValue;
    Slot slots[4];
    uint8_t selected=0,stopwatchRunning=0;
    uint64_t stopwatchMs=0;
    int64_t stopwatchAt=0;    // epoch seconds when stopwatchMs was sampled, if running
};
// epoch: wall-clock seconds, or 0 while the clock has not synced.
inline SavedTimers saveTimers(const TimerBank &bank,const Stopwatch &watch,int64_t epoch) {
    SavedTimers out;
    for(int i=0;i<4;++i) {
        auto &slot=out.slots[i];const auto &timer=bank.timers[i];
        std::memcpy(slot.name,bank.names[i],sizeof(slot.name));slot.name[sizeof(slot.name)-1]=0;
        slot.state=uint8_t(timer.state);slot.remainingMs=timer.remaining;slot.durationMs=timer.duration;
        slot.deadline=timer.state==FocusTimer::Running && epoch?epoch+int64_t((timer.remaining+999)/1000):0;
    }
    out.selected=uint8_t(bank.selected);
    out.stopwatchRunning=watch.running;out.stopwatchMs=watch.elapsed;out.stopwatchAt=watch.running?epoch:0;
    return out;
}
// Is `next` different enough from what is in flash to be worth a write? A
// running countdown moves every second but its deadline does not, so a second
// or two of jitter is ignored. Without a clock, a running timer is written
// once when it starts.
inline bool timersChanged(const SavedTimers &last,const SavedTimers &next) {
    auto near=[](int64_t a,int64_t b){return a-b<=2 && b-a<=2;};
    for(int i=0;i<4;++i) {
        const auto &a=last.slots[i],&b=next.slots[i];
        if(std::strcmp(a.name,b.name) || a.state!=b.state || a.durationMs!=b.durationMs) return true;
        if(b.state==FocusTimer::Running) {
            if((a.deadline==0)!=(b.deadline==0) || !near(a.deadline,b.deadline)) return true;
        } else if(a.remainingMs!=b.remainingMs) return true;
    }
    if(last.selected!=next.selected || last.stopwatchRunning!=next.stopwatchRunning) return true;
    if(!next.stopwatchRunning) return last.stopwatchMs!=next.stopwatchMs;
    if((last.stopwatchAt==0)!=(next.stopwatchAt==0)) return true;
    // Running: the moment it started is what stays constant.
    return !near(last.stopwatchAt-int64_t(last.stopwatchMs/1000),next.stopwatchAt-int64_t(next.stopwatchMs/1000));
}
inline bool timersPristine(const TimerBank &bank,const Stopwatch &watch) {
    for(int i=0;i<4;++i) if(bank.timers[i].state!=FocusTimer::Ready || (i && bank.names[i][0])) return false;
    return !watch.running && !watch.elapsed && !bank.alerts;
}
// Rebuilds the timers at `now` (the UI clock, ms). Returns one alert bit for
// each timer that ran out while Petey was off.
inline unsigned restoreTimers(TimerBank &bank,Stopwatch &watch,const SavedTimers &saved,int64_t epoch,uint32_t now) {
    unsigned finished=0;
    if(saved.magic!=SavedTimers::magicValue) return 0;
    for(int i=0;i<4;++i) {
        const auto &slot=saved.slots[i];auto &timer=bank.timers[i];
        if(i) {std::memcpy(bank.names[i],slot.name,sizeof(bank.names[i]));bank.names[i][sizeof(bank.names[i])-1]=0;}
        if(slot.durationMs==0 || slot.durationMs>86400000u || slot.remainingMs>86400000u) continue;
        uint32_t remaining=slot.remainingMs;
        auto state=FocusTimer::State(slot.state<=FocusTimer::Done?slot.state:0);
        if(state==FocusTimer::Running && slot.deadline && epoch) {
            const int64_t left=slot.deadline-epoch;
            if(left<=0) state=FocusTimer::Done;
            else remaining=uint32_t(left>86400?86400000:left*1000);
        }
        if(state==FocusTimer::Running || state==FocusTimer::Paused) {
            if(!remaining) state=FocusTimer::Done;
            else {
                timer.start((remaining+999)/1000,now);
                timer.duration=slot.durationMs;timer.remaining=remaining;
                if(state==FocusTimer::Paused) timer.state=FocusTimer::Paused;
            }
        }
        if(state==FocusTimer::Done) {
            timer.reset(now);timer.duration=slot.durationMs;timer.remaining=0;timer.state=FocusTimer::Done;
            // A timer already dismissed before the restart stays quiet.
            if(slot.state==FocusTimer::Running) finished|=1u<<i;
        }
    }
    bank.selected=saved.selected<4 && (saved.selected==0 || bank.names[saved.selected][0])?saved.selected:0;
    watch.reset(now);
    uint64_t elapsed=saved.stopwatchMs;
    if(saved.stopwatchRunning) {
        if(saved.stopwatchAt && epoch>saved.stopwatchAt) elapsed+=uint64_t(epoch-saved.stopwatchAt)*1000;
        watch.start(now);
    }
    watch.elapsed=elapsed;
    return finished;
}
}
