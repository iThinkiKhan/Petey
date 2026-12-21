#pragma once
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <initializer_list>

namespace desktop {
struct ClockAlarm {
    int64_t deadline=0;
    bool ringing=false;

    bool set(int64_t now,unsigned minuteOfDay) {
        if(now<=0 || minuteOfDay>=1440) return false;
        const std::time_t epoch=static_cast<std::time_t>(now);
        const auto *current=std::localtime(&epoch);
        if(!current) return false;
        auto day=*current;
        day.tm_hour=12;day.tm_min=0;day.tm_sec=0;
        const int hour=minuteOfDay/60,minute=minuteOfDay%60;
        // Resolve calendar days in the configured TZ. If a DST transition
        // skips a time, use the next day it exists. During a repeated hour,
        // prefer the first matching occurrence that is still ahead.
        for(int offset=0;offset<3;++offset,++day.tm_mday) {
            day.tm_isdst=-1;
            if(std::mktime(&day)==std::time_t(-1)) return false;
            int64_t earliest=0;
            for(int dst:{-1,0,1}) {
                auto candidate=day;
                candidate.tm_hour=hour;candidate.tm_min=minute;candidate.tm_isdst=dst;
                const int64_t at=std::mktime(&candidate);
                if(at<=now || candidate.tm_mday!=day.tm_mday || candidate.tm_hour!=hour || candidate.tm_min!=minute) continue;
                if(!earliest || at<earliest) earliest=at;
            }
            if(earliest) {deadline=earliest;ringing=false;return true;}
        }
        return false;
    }

    bool tick(int64_t now) {
        if(!deadline || now<deadline) return false;
        deadline=0;ringing=true;return true;
    }

    void cancel() {deadline=0;ringing=false;}

    bool snooze(int64_t now,unsigned seconds) {
        if(!ringing || now<=0 || !seconds || seconds>86400) return false;
        deadline=now+seconds;ringing=false;return true;
    }

    bool describe(char *out,std::size_t capacity) const {
        if(!deadline) return false;
        const auto epoch=static_cast<std::time_t>(deadline);
        const auto *local=std::localtime(&epoch);
        if(!local) return false;
        char date[16];
        if(!std::strftime(date,sizeof(date),"%a, %b %d",local)) return false;
        std::snprintf(out,capacity,"%d:%02d %s on %s",(local->tm_hour+11)%12+1,local->tm_min,
                      local->tm_hour<12?"AM":"PM",date);
        return true;
    }
};
}
