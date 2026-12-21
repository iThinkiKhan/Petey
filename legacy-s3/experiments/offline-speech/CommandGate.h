#pragma once
#include <cstdint>
namespace petey::offline {
struct Command {int id;const char *spoken;const char *local;};
inline constexpr Command vocabulary[]={
    {1,"start five minute timer","set timer five minutes"},
    {2,"start focus timer","set timer twenty five minutes"},
    {3,"start stopwatch","start stopwatch"},{4,"pause stopwatch","pause stopwatch"},
    {5,"reset stopwatch","reset stopwatch"},{6,"go home","home"},
    {7,"show status","status"},{8,"dim screen","brightness 50"},
    {9,"bright screen","brightness 100"},{10,"mute sound","mute"},
    {11,"enable sound","unmute"},{12,"who are you","who are you"}
};
class CommandGate {
    bool armed=false,emitted=false;uint32_t armedAt=0,last=0;
public:
    void wake(uint32_t now,bool badge,bool speaking) {armed=!badge && !speaking;armedAt=now;}
    void cancel() {armed=false;}
    const char *result(int id,float confidence,uint32_t now,bool badge,bool speaking) {
        if(badge || speaking) {armed=false;return nullptr;}
        if(!armed || uint32_t(now-armedAt)>=6000 || !(confidence>=.8f) || (emitted && uint32_t(now-last)<800)) return nullptr;
        for(const auto &c:vocabulary) if(c.id==id) {armed=false;emitted=true;last=now;return c.local;}
        return nullptr;
    }
};
}
