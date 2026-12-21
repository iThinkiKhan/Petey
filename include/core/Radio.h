#pragma once
#include "ClockAlarm.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace desktop {
enum class RadioMode : uint8_t { FM, Weather, Airband };
struct RadioChannel {
    uint32_t khz=91500;
    RadioMode mode=RadioMode::FM;
    bool operator==(const RadioChannel &other) const {return khz==other.khz && mode==other.mode;}
};
struct RadioBand {uint32_t low,high,step;const char *name;const char *wire;};
inline constexpr RadioBand radioBands[]={{87900,107900,200,"FM broadcast","wfm"},
    {162400,162550,25,"NOAA weather","nfm"},{118000,136975,25,"Airband AM","am"}};
inline bool validRadioChannel(RadioChannel channel) {
    const unsigned mode=unsigned(channel.mode);
    return mode<3 && channel.khz>=radioBands[mode].low && channel.khz<=radioBands[mode].high;
}
inline RadioChannel radioChannel(uint32_t khz) {
    for(unsigned i=0;i<3;++i) {
        const RadioChannel result{khz,RadioMode(i)};
        if(validRadioChannel(result)) return result;
    }
    return {0,RadioMode::FM};
}
struct RadioStation {RadioChannel channel;const char *name,*alias;};
inline constexpr RadioStation radioStations[]={{{91500,RadioMode::FM},"WBEZ","wbez"},
    {{93100,RadioMode::FM},"93XRT","wxrt"},{{95500,RadioMode::FM},"WCHI","wchi"},
    {{97100,RadioMode::FM},"The Drive","wdrv"},{{98700,RadioMode::FM},"WFMT","wfmt"},
    {{101100,RadioMode::FM},"Q101","wkqx"},{{103500,RadioMode::FM},"KISS FM","wksc"},
    {{162550,RadioMode::Weather},"NOAA Chicago","noaa"}};
inline const char *radioName(RadioChannel channel) {
    for(const auto &station:radioStations) if(station.channel==channel) return station.name;
    return radioBands[unsigned(channel.mode)].name;
}
inline void radioFrequency(char *out,size_t capacity,RadioChannel channel) {
    if(channel.mode==RadioMode::FM && channel.khz%100==0)
        std::snprintf(out,capacity,"%lu.%lu",(unsigned long)(channel.khz/1000),(unsigned long)(channel.khz%1000/100));
    else std::snprintf(out,capacity,"%lu.%03lu",(unsigned long)(channel.khz/1000),(unsigned long)(channel.khz%1000));
}
inline int radioLocalMinute(const char *input) {
    const size_t size=std::strlen(input);
    if(size<3 || size>5) return -1;
    const size_t hourLength=size-2-(input[size-3]==':');
    if(hourLength<1 || hourLength>2) return -1;
    int hour=0;
    for(size_t i=0;i<hourLength;++i) {
        if(input[i]<'0' || input[i]>'9') return -1;
        hour=hour*10+input[i]-'0';
    }
    const char tens=input[size-2],ones=input[size-1];
    if(hour>=24 || tens<'0' || tens>'5' || ones<'0' || ones>'9') return -1;
    return hour*60+(tens-'0')*10+ones-'0';
}
struct RadioSchedule {
    RadioChannel channel{};
    uint16_t minute=0;
    uint8_t duration=30,daily=0;
    int64_t next=0;
};
inline constexpr int64_t radioMissGrace=90;
struct RadioPrefs {
    static constexpr unsigned favoriteLimit=12,scheduleLimit=4;
    uint32_t version=1;
    RadioChannel current{};
    RadioChannel favorites[favoriteLimit]{};
    RadioSchedule schedules[scheduleLimit]{};
    uint8_t favoriteCount=0;
    bool valid() const {
        if(version!=1 || !validRadioChannel(current) || favoriteCount>favoriteLimit) return false;
        for(unsigned i=0;i<favoriteCount;++i) if(!validRadioChannel(favorites[i])) return false;
        for(const auto &slot:schedules) if(slot.next && (!validRadioChannel(slot.channel) || slot.minute>=1440 ||
            slot.next<0 || slot.daily>1 || (slot.duration!=15 && slot.duration!=30 && slot.duration!=60))) return false;
        return true;
    }
};
enum class RadioStatus : uint8_t { Stopped, Connecting, Playing, Busy, Offline, NoReceiver, NoSignal, Paused, Configuration };
struct RadioSignal {static constexpr unsigned bins=64; std::array<uint8_t,bins> levels{};uint32_t serial=0;};
struct Radio {
    RadioPrefs prefs{};
    RadioSignal signal{};
    RadioStatus status=RadioStatus::Stopped;
    bool active=false;
    uint32_t endAt=0,changed=0;
    int favorite(RadioChannel channel) const {
        for(unsigned i=0;i<prefs.favoriteCount;++i) if(prefs.favorites[i]==channel) return int(i);
        return -1;
    }
    bool toggleFavorite() {
        const int found=favorite(prefs.current);
        if(found>=0) {
            for(unsigned i=unsigned(found)+1;i<prefs.favoriteCount;++i) prefs.favorites[i-1]=prefs.favorites[i];
            --prefs.favoriteCount;
        } else {
            if(prefs.favoriteCount>=RadioPrefs::favoriteLimit) return false;
            prefs.favorites[prefs.favoriteCount++]=prefs.current;
        }
        ++changed;return true;
    }
    void tune(RadioChannel channel) {
        if(!validRadioChannel(channel) || channel==prefs.current) return;
        prefs.current=channel;
        signal={};
        status=active?RadioStatus::Connecting:RadioStatus::Stopped;
        ++changed;
    }
    void step(int direction) {
        const auto &band=radioBands[unsigned(prefs.current.mode)];
        int32_t khz=int32_t(prefs.current.khz)+direction*int32_t(band.step);
        if(khz>int32_t(band.high)) khz=int32_t(band.low);
        if(khz<int32_t(band.low)) khz=int32_t(band.high);
        tune({uint32_t(khz),prefs.current.mode});
    }
    void browse(int direction) {
        RadioChannel nearest{},wrapped{};bool haveNearest=false,haveWrapped=false;
        for(const auto &station:radioStations) {
            const auto channel=station.channel;
            if(channel.mode!=prefs.current.mode) continue;
            const auto ahead=[direction](uint32_t a,uint32_t b){return direction>0?a>b:a<b;};
            if(!haveWrapped || ahead(wrapped.khz,channel.khz)) {wrapped=channel;haveWrapped=true;}
            if(ahead(channel.khz,prefs.current.khz) && (!haveNearest || ahead(nearest.khz,channel.khz))) {
                nearest=channel;haveNearest=true;
            }
        }
        if(haveNearest) tune(nearest);
        else if(haveWrapped && !(wrapped==prefs.current)) tune(wrapped);
        else step(direction);
    }
    void play(uint32_t now,unsigned duration=30) {active=true;endAt=now+duration*60000;status=RadioStatus::Connecting;}
    void stop() {active=false;status=RadioStatus::Stopped;signal={};}
    bool schedule(int64_t wall,unsigned minute,unsigned duration,bool daily,RadioChannel channel) {
        ClockAlarm clock;
        if(!validRadioChannel(channel) || (duration!=15 && duration!=30 && duration!=60) || !clock.set(wall,minute)) return false;
        for(auto &slot:prefs.schedules) if(!slot.next) {
            slot={channel,uint16_t(minute),uint8_t(duration),uint8_t(daily),clock.deadline};
            ++changed;return true;
        }
        return false;
    }
    void cancel(unsigned index) {
        if(index>=RadioPrefs::scheduleLimit || !prefs.schedules[index].next) return;
        prefs.schedules[index]={};++changed;
    }
    bool tick(uint32_t now,int64_t wall,bool mayStart) {
        if(active && int32_t(now-endAt)>=0) stop();
        if(wall<=0) return false;
        RadioSchedule *due=nullptr;
        for(auto &slot:prefs.schedules) {
            if(!slot.next || slot.next>wall) continue;
            if(wall-slot.next<=radioMissGrace) {
                if(!mayStart) continue;
                if(!due || slot.next<due->next) due=&slot;
            } else advance(slot,wall);
        }
        if(!due) return false;
        tune(due->channel);play(now,due->duration);
        // Simultaneous schedules share one tuner. The earliest slot wins.
        for(auto &slot:prefs.schedules) if(slot.next && slot.next<=wall) advance(slot,wall);
        return true;
    }
private:
    void advance(RadioSchedule &slot,int64_t wall) {
        ClockAlarm clock;
        // Skip the second occurrence of the same daily slot after a fall-back.
        const auto next=std::max(wall,slot.next+3*3600);
        if(slot.daily && clock.set(next,slot.minute)) slot.next=clock.deadline;
        else slot={};
        ++changed;
    }
};
}
