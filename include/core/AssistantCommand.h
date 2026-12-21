#pragma once
#include "Radio.h"
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

namespace AssistantCommand {
enum Kind { Unknown, Help, Home, Ip, Status, Lab, Robot, Time, Date, Timer,
    SetTimer, PauseTimer, ResumeTimer, CancelTimer, Dismiss, AddTimer, NextTimer, StopwatchShow, StopwatchStart, StopwatchPause, StopwatchReset,
    TimerDuration, SetAlarm, AlarmStatus, CancelAlarm, DismissAlarm, AlarmTimePrompt, OpenAircraft, Weather, Forecast,
    Temperature, Humidity, SoilMoisture, RadioOpen, RadioPlay, RadioStop, RadioTune, RadioStatus,
    RadioNext, RadioPrevious, RadioSave, RadioRemove, RadioFavorite, RadioSchedule, RadioCancel,
    ChangeTimer, SubtractTimer, ListTimers, ChangeAlarm, SnoozeAlarm, OpenCameras };
struct Result {
    Kind kind; uint32_t seconds; char name[17]={};
    uint32_t radioKhz=0;bool daily=false;
    Result(Kind k=Unknown,uint32_t s=0):kind(k),seconds(s) {}
};


inline int number(const char *text) {
    if(text[0]>='0' && text[0]<='9') {
        int amount=0;
        for(const char *c=text;*c;++c) {
            if(*c<'0' || *c>'9' || amount>8640) return -1;
            amount=amount*10+(*c-'0');
        }
        return amount;
    }
    static const char *const ones[]={"zero","one","two","three","four","five","six","seven","eight","nine",
        "ten","eleven","twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen"};
    for(int i=0;i<20;++i) if(!strcmp(text,ones[i])) return i;
    static const char *const tens[]={"twenty","thirty","forty","fifty","sixty","seventy","eighty","ninety"};
    for(int i=0;i<8;++i) {
        const size_t len=strlen(tens[i]);
        if(!strcmp(text,tens[i])) return (i+2)*10;
        if(!strncmp(text,tens[i],len) && text[len]==' ') {
            for(int j=1;j<10;++j) if(!strcmp(text+len+1,ones[j])) return (i+2)*10+j;
        }
    }
    return -1;
}
inline uint32_t component(const char *p) {
    char duration[80]; if(strlen(p)>=sizeof(duration)) return 0;
    strcpy(duration,p);
    char *unit=strrchr(duration,' '); if(!unit) return 0; *unit++=0;
    uint32_t factor=0;
    if(!strcmp(unit,"second") || !strcmp(unit,"seconds")) factor=1;
    if(!strcmp(unit,"minute") || !strcmp(unit,"minutes")) factor=60;
    if(!strcmp(unit,"hour") || !strcmp(unit,"hours")) factor=3600;
    if(!factor) return 0;
    const int amount=(!strcmp(duration,"a") || !strcmp(duration,"an"))?1:number(duration);
    return amount>0 && uint32_t(amount)<=86400/factor?uint32_t(amount)*factor:0;
}
inline uint32_t duration(const char *input) {
    char text[96]; if(strlen(input)>=sizeof(text)) return 0;strcpy(text,input);
    uint32_t total=0,lastFactor=86401;
    char *p=text;
    while(*p) {
        char *end=p;uint32_t factor=0;
        while(*end) {
            if(!strncmp(end,"second",6) && (!end[6] || end[6]=='s' || end[6]==' ')) {factor=1;end+=6;break;}
            if(!strncmp(end,"minute",6) && (!end[6] || end[6]=='s' || end[6]==' ')) {factor=60;end+=6;break;}
            if(!strncmp(end,"hour",4) && (!end[4] || end[4]=='s' || end[4]==' ')) {factor=3600;end+=4;break;}
            ++end;
        }
        if(!factor || factor>=lastFactor) return 0;
        if(*end=='s') ++end;
        if(*end && *end!=' ') return 0;
        bool more=*end; if(more) *end++=0;
        uint32_t amount=component(p);if(!amount || amount>86400-total) return 0;
        total+=amount;lastFactor=factor;
        if(!more) break;
        if(!strncmp(end,"and ",4)) end+=4;
        if(!*end) return 0;
        p=end;
    }
    return total;
}

inline const char *afterArticle(const char *text) {
    for(const char *article:{"the ","my ","a ","an "}) {
        const size_t length=strlen(article);
        if(!strncmp(text,article,length)) return text+length;
    }
    return text;
}

inline int alarmMinute(const char *text) {
    char time[64];size_t length=strlen(text);
    if(!length || length>=sizeof(time)) return -1;
    memcpy(time,text,length+1);
    const bool am=length>=2 && !strcmp(time+length-2,"am");
    const bool pm=length>=2 && !strcmp(time+length-2,"pm");
    if(am || pm) {
        length-=2;
        if(length && time[length-1]==' ') --length;
        time[length]=0;
    }
    if(!am && !pm && !strcmp(time,"noon")) return 720;
    if(!am && !pm && !strcmp(time,"midnight")) return 0;
    int hour=-1,minute=0;
    if(char *colon=strchr(time,':')) {
        *colon=0;hour=number(time);minute=number(colon+1);
    } else {
        hour=number(time);
        if(hour>=0 && time[0]>='0' && time[0]<='9' && length>=3) {
            if(length>4) return -1;
            minute=hour%100;hour/=100;
        } else if(hour<0) {
            for(char *space=strchr(time,' ');space;space=strchr(space+1,' ')) {
                *space=0;const int candidate=number(time);*space=' ';
                if(candidate<0 || candidate>23) continue;
                const char *minutes=space+1;
                minute=number(minutes);
                if(minute<0) {
                    if(char *second=strchr(space+1,' ')) {
                        *second=0;const int tens=!strcmp(minutes,"oh")?0:number(minutes);*second=' ';
                        const int digit=number(second+1);
                        if(tens>=0 && tens<=5 && digit>=0 && digit<=9) minute=tens*10+digit;
                    }
                }
                if(minute>=0 && minute<60) {hour=candidate;break;}
            }
        }
    }
    if(hour<0 || hour>23 || minute<0 || minute>59 || ((am || pm) && (hour<1 || hour>12))) return -1;
    if(hour>=1 && hour<=12) hour=hour%12+(am?0:12);
    return hour*60+minute;
}

inline int radioDigits(char *words,unsigned limit) {
    const int numeric=number(words);
    if(numeric>=0 && words[0]>='0' && words[0]<='9') return numeric;
    int amount=0;
    for(unsigned i=0;i<limit;++i) {
        char *space=std::strchr(words,' ');
        if(space) *space=0;
        const int digit=std::strcmp(words,"oh")==0?0:number(words);
        if(digit<0 || digit>9) return -1;
        amount=amount*10+digit;
        if(!space) return amount;
        words=space+1;
    }
    return -1;
}

inline uint32_t parseRadioFrequency(const char *input) {
    if(!std::strcmp(input,"the drive") || !std::strcmp(input,"drive")) return 97100;
    if(!std::strcmp(input,"93xrt") || !std::strcmp(input,"93 xrt") || !std::strcmp(input,"xrt")) return 93100;
    if(!std::strcmp(input,"q101") || !std::strcmp(input,"q 101")) return 101100;
    if(!std::strcmp(input,"kiss fm")) return 103500;
    if(!std::strcmp(input,"noaa chicago") || !std::strcmp(input,"weather radio")) return 162550;
    for(const auto &station:desktop::radioStations) if(!std::strcmp(input,station.alias)) return station.channel.khz;
    char words[68];
    const size_t length=std::strlen(input);
    if(!length || length>=sizeof(words)) return 0;
    std::memcpy(words,input,length+1);
    for(const char *suffix:{" megahertz"," mhz"," fm"}) {
        const size_t size=std::strlen(suffix);
        if(length>size && !std::strcmp(words+length-size,suffix)) {words[length-size]=0;break;}
    }
    char *point=std::strchr(words,':'); // Normalizer preserves a decimal point between digits as a colon.
    unsigned separator=1;
    if(!point) {point=std::strstr(words," point ");separator=7;}
    int fraction=0;
    if(point) {
        *point=0;
        char *part=point+separator;
        if(!*part) return 0;
        unsigned digits=1;
        if(part[0]>='0' && part[0]<='9') digits=std::strlen(part);
        else for(const char *p=part;*p;++p) if(*p==' ') ++digits;
        if(digits>3) return 0;
        fraction=radioDigits(part,3);
        if(fraction<0) return 0;
        while(digits++<3) fraction*=10;
    }
    int whole=number(words);
    if(whole<0 && !std::strncmp(words,"one hundred",11)) {
        if(!words[11]) whole=100;
        else if(words[11]==' ') {
            const char *remainder=words+12;
            if(!std::strncmp(remainder,"and ",4)) remainder+=4;
            const int rest=number(remainder);
            if(rest>=0 && rest<100) whole=100+rest;
        }
    }
    if(whole<0) whole=radioDigits(words,3);
    if(whole<0 || whole>999) return 0;
    const uint32_t khz=uint32_t(whole*1000+fraction);
    return desktop::validRadioChannel(desktop::radioChannel(khz))?khz:0;
}

inline Result parseRadio(char *words) {
    struct Fixed {const char *words;Kind kind;};
    static constexpr Fixed fixed[]={{"radio",RadioOpen},{"open radio",RadioOpen},{"show radio",RadioOpen},
        {"play radio",RadioPlay},{"start radio",RadioPlay},{"turn on radio",RadioPlay},{"turn on the radio",RadioPlay},
        {"stop radio",RadioStop},{"turn off radio",RadioStop},{"turn off the radio",RadioStop},
        {"radio status",RadioStatus},{"next station",RadioNext},{"previous station",RadioPrevious},
        {"save station",RadioSave},{"save this station",RadioSave},{"save radio favorite",RadioSave},{"favorite this station",RadioSave},
        {"remove radio favorite",RadioRemove}};
    for(const auto &entry:fixed) if(!std::strcmp(words,entry.words)) return {entry.kind};
    for(const char *prefix:{"play favorite ","cancel radio schedule "}) {
        const size_t n=std::strlen(prefix);
        if(std::strncmp(words,prefix,n)) continue;
        const int index=number(words+n);
        if(index>0) return {prefix[0]=='p'?RadioFavorite:RadioCancel,uint32_t(index)};
    }
    for(const char *prefix:{"schedule radio ","play ","tune to ","tune radio to ","listen to ","turn on "}) {
        const size_t n=std::strlen(prefix);
        if(std::strncmp(words,prefix,n)) continue;
        char *station=words+n;
        char *at=std::strstr(station," at ");
        const bool current=prefix[0]=='s' && !std::strncmp(station,"at ",3);
        if(at || current) {
            char *time=current?station+3:at+4;
            char *daily=std::strstr(time," every day");
            if(!daily) daily=std::strstr(time," daily");
            if(daily && std::strcmp(daily," every day") && std::strcmp(daily," daily")) return {};
            if(daily) *daily=0;
            const int clock=desktop::radioLocalMinute(time);
            const int minute=clock>=0?clock:alarmMinute(time);
            if(at) *at=0;
            const bool currentStation=current || !std::strcmp(station,"radio") || !std::strcmp(station,"the radio");
            const uint32_t frequency=currentStation?0:parseRadioFrequency(station);
            if(minute>=0 && (frequency || currentStation)) {
                Result result{RadioSchedule,uint32_t(minute)};result.radioKhz=frequency;result.daily=daily!=nullptr;return result;
            }
            return {};
        }
        if(const uint32_t frequency=parseRadioFrequency(station)) {
            Result result{RadioTune};result.radioKhz=frequency;return result;
        }
    }
    return {};
}

// Whole-phrase allowlist: transcripts never reach the maintenance console.
inline Result parse(const char *input) {
    char line[192]; size_t used=0; bool space=false;
    for(;*input;++input) {
        unsigned char c=*input;
        if(c==' ' || c=='\t') { space=used>0; continue; }
        if(c=='.' || c=='?' || c=='!' || c==',') {
            if(used && line[used-1]>='0' && line[used-1]<='9' && input[1]>='0' && input[1]<='9') {
                // The transcription service can emit clock times like 2.43am.
                // A colon still fails the timer-duration and timer-name grammar.
                if(c!='.' || space) return {};
                c=':';
            } else continue;
        }
        if(c=='\'') continue;
        if(c=='-' && !space && used &&
            ((line[used-1]>='a' && line[used-1]<='z') || (line[used-1]>='0' && line[used-1]<='9')) &&
            ((input[1]>='a' && input[1]<='z') || (input[1]>='A' && input[1]<='Z'))) {space=true;continue;}
        if(space) { if(used>=sizeof(line)-1) return {}; line[used++]=' ';space=false; }
        if(c>='A' && c<='Z') c+=32;
        if((c<'a' || c>'z') && (c<'0' || c>'9') && c!=':') return {};
        if(used>=sizeof(line)-1) return {};
        line[used++]=c;
    }
    line[used]=0;
    char *p=line;
    if(!strncmp(p,"please ",7)) p+=7;
    if(!strncmp(p,"can you ",8)) p+=8;
    else if(!strncmp(p,"could you ",10) || !strncmp(p,"would you ",10)) p+=10;
    if(!strncmp(p,"please ",7)) p+=7;
    char radio[192];std::strcpy(radio,p);
    const auto radioRequest=parseRadio(radio);
    if(radioRequest.kind!=Unknown) return radioRequest;
    // Strip articles only inside the fixed desktop-control grammar.
    for(const char *verb:{"set ","start ","pause ","resume ","cancel ","stop ","show ","reset ","dismiss ","change ","move ","snooze ","open "}) {
        const size_t length=strlen(verb);
        if(strncmp(p,verb,length)) continue;
        char *target=p+length;
        const char *rest=afterArticle(target);
        if(rest!=target) memmove(target,rest,strlen(rest)+1);
        break;
    }
    struct Alias { const char *text; Kind kind; };
    static const Alias aliases[]={
        {"show stopwatch",StopwatchShow},{"start stopwatch",StopwatchStart},{"resume stopwatch",StopwatchStart},
        {"pause stopwatch",StopwatchPause},{"stop stopwatch",StopwatchPause},{"reset stopwatch",StopwatchReset},
        {"next timer",NextTimer},{"list timers",ListTimers},{"show timers",ListTimers},{"open timers",ListTimers},
        {"show cameras",OpenCameras},{"open cameras",OpenCameras},{"show ring cameras",OpenCameras},
        {"open ring cameras",OpenCameras},{"show me my cameras",OpenCameras},{"show me the cameras",OpenCameras},
        {"help",Help},{"what can you do",Help},{"show commands",Help},
        {"home",Home},{"go home",Home},{"show desk",Home},
        {"show me the planes",OpenAircraft},{"show me planes",OpenAircraft},{"show planes",OpenAircraft},
        {"show me the aircraft",OpenAircraft},{"show aircraft",OpenAircraft},{"open aircraft",OpenAircraft},
        {"weather",Weather},{"what is the weather",Weather},{"whats the weather",Weather},
        {"hows the weather",Weather},{"how is the weather",Weather},{"weather report",Weather},
        {"show weather",Weather},{"tell me the weather",Weather},{"what is it like outside",Weather},{"whats it like outside",Weather},
        {"whats the weather outside",Weather},{"what is the weather outside",Weather},
        {"temperature",Temperature},{"temp",Temperature},{"outside temperature",Temperature},
        {"whats the temp",Temperature},{"what is the temp",Temperature},{"whats the temp outside",Temperature},{"what is the temp outside",Temperature},
        {"whats the temperature",Temperature},{"what is the temperature",Temperature},
        {"whats the temperature outside",Temperature},{"what is the temperature outside",Temperature},
        {"whats the outside temperature",Temperature},{"what is the outside temperature",Temperature},
        {"humidity",Humidity},{"outside humidity",Humidity},{"whats the humidity",Humidity},{"what is the humidity",Humidity},
        {"whats the humidity outside",Humidity},{"what is the humidity outside",Humidity},{"how humid is it",Humidity},{"how humid is it outside",Humidity},
        {"soil moisture",SoilMoisture},{"whats the soil moisture",SoilMoisture},{"what is the soil moisture",SoilMoisture},
        {"how wet is the soil",SoilMoisture},{"check soil moisture",SoilMoisture},{"check the soil moisture",SoilMoisture},
        {"forecast",Forecast},{"weather forecast",Forecast},{"whats the forecast",Forecast},{"what is the forecast",Forecast},
        {"show forecast",Forecast},{"tell me the forecast",Forecast},{"whats the weather forecast",Forecast},
        {"what is my ip",Ip},{"whats my ip",Ip},{"show my ip",Ip},{"ip address",Ip},
        {"check status",Status},{"show status",Status},{"system status",Status},{"network status",Status},
        {"homelab status",Lab},{"show homelab",Lab},{"lab status",Lab},{"how is the lab",Lab},{"hows the lab",Lab},
        {"how is my lab",Lab},{"hows my lab",Lab},{"is everything up",Lab},{"is anything down",Lab},{"whats down",Lab},{"what is down",Lab},{"robot status",Robot},{"show robot",Robot},
        {"what time is it",Time},{"show time",Time},{"what is the date",Date},{"show date",Date},
        {"show timer",Timer},{"timer status",Timer},{"how much time is left",Timer},
        {"set timer",TimerDuration},
        {"set alarm",AlarmTimePrompt},{"change alarm",AlarmTimePrompt},{"move alarm",AlarmTimePrompt},
        {"show alarm",AlarmStatus},{"alarm status",AlarmStatus},{"when is my alarm",AlarmStatus},
        {"snooze alarm",SnoozeAlarm},{"snooze",SnoozeAlarm},
        {"cancel alarm",CancelAlarm},{"stop alarm",DismissAlarm},{"dismiss alarm",DismissAlarm},
        {"pause timer",PauseTimer},{"resume timer",ResumeTimer},{"start timer",ResumeTimer},
        {"cancel timer",CancelTimer},{"stop timer",CancelTimer},{"dismiss",Dismiss},{"dismiss timer",Dismiss},
    };
    for(const auto &a:aliases) if(!strcmp(p,a.text)) return {a.kind,0};
    for(const char *prefix:{"set alarm for ","set alarm at ","alarm for ","alarm at ","change alarm to ","move alarm to "}) {
        const size_t length=strlen(prefix);
        if(!strncmp(p,prefix,length)) {
            const int minute=alarmMinute(p+length);
            return minute>=0?Result(prefix[0]=='c' || prefix[0]=='m'?ChangeAlarm:SetAlarm,uint32_t(minute)):Result(AlarmTimePrompt);
        }
    }
    if(!strncmp(p,"snooze alarm for ",17)) {
        const auto seconds=duration(p+17);
        return {SnoozeAlarm,seconds?seconds:86401};
    }
    for(const char *verb:{"change timer to ","change timer for "}) {
        if(!strncmp(p,verb,strlen(verb))) return {ChangeTimer,duration(p+strlen(verb))};
    }
    // Named timers use a bounded single-word name, e.g. set tea timer for five minutes.
    const char *marker=strstr(p," timer");
    if(marker) {
        struct Prefix { const char *text;Kind kind; };
        const Prefix prefixes[]={{"set ",SetTimer},{"start ",SetTimer},{"change ",ChangeTimer},{"pause ",PauseTimer},{"resume ",ResumeTimer},{"cancel ",CancelTimer},{"stop ",CancelTimer},{"show ",Timer}};
        for(const auto &a:prefixes) if(!strncmp(p,a.text,strlen(a.text))) {
            const char *name=p+strlen(a.text),*tail=marker+6;
            if(marker<=name) break;
            const size_t n=marker-name;
            if(a.kind==SetTimer && !*tail && n<96) {
                char amount[96];memcpy(amount,name,n);amount[n]=0;
                if(const auto seconds=duration(amount)) return {SetTimer,seconds};
            }
            if(n<=16) {
                Result r(a.kind);
                for(size_t i=0;i<n;++i) { if(name[i]<'a'||name[i]>'z') return {};r.name[i]=name[i]; }
                if(a.kind==SetTimer) {
                    if(!*tail) {
                        r.kind=!strcmp(a.text,"start ")?ResumeTimer:TimerDuration;
                        return r;
                    }
                    if(strncmp(tail," for ",5)) return {};
                    r.seconds=duration(tail+5);if(!r.seconds) return {};
                }
                else if(a.kind==ChangeTimer) {
                    if(!strncmp(tail," to ",4)) r.seconds=duration(tail+4);
                    else if(!strncmp(tail," for ",5)) r.seconds=duration(tail+5);
                    else if(*tail) return {};
                } else if(*tail) return {};
                return r;
            }
        }
    }
    const bool adding=!strncmp(p,"add ",4);
    const bool subtracting=!strncmp(p,"subtract ",9) || !strncmp(p,"take ",5) || !strncmp(p,"remove ",7);
    if(adding || subtracting) {
        char part[128];const char *amount=strchr(p,' ')+1;
        const char *separator=strstr(amount,adding?" to ":" from ");
        if(!separator || size_t(separator-amount)>=sizeof(part)) return {};
        memcpy(part,amount,separator-amount);part[separator-amount]=0;
        Result r(adding?AddTimer:SubtractTimer,duration(part));if(!r.seconds) return {};
        const char *target=afterArticle(separator+(adding?4:6));
        if(strcmp(target,"timer")) {
            size_t n=strlen(target);if(n<7 || strcmp(target+n-6," timer") || n-6>16) return {};
            for(size_t i=0;i<n-6;++i) {if(target[i]<'a'||target[i]>'z') return {};r.name[i]=target[i];}
        }
        return r;
    }
    if(!strncmp(p,"set timer for ",14)) p+=14;
    else if(!strncmp(p,"start timer for ",16)) p+=16;
    else if(!strncmp(p,"set timer ",10)) p+=10;
    else if(!strncmp(p,"timer for ",10)) p+=10;
    else if(!strncmp(p,"timer ",6)) p+=6;
    else return {};
    uint32_t seconds=duration(p);
    return seconds?Result(SetTimer,seconds):Result();
}
}
