#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>

namespace AssistantCommand {
enum Kind { Unknown, Help, Home, Ip, Status, Lab, Robot, Time, Date, Timer,
    SetTimer, PauseTimer, ResumeTimer, CancelTimer, Dismiss, Booth, Exhibit, Website, AddTimer, NextTimer, StopwatchShow, StopwatchStart, StopwatchPause, StopwatchReset, WakeOff, WakeOn };
struct Result { Kind kind; uint32_t seconds; char name[17]={}; Result(Kind k=Unknown,uint32_t s=0):kind(k),seconds(s) {} };


inline uint32_t component(const char *p) {
    char duration[80]; if(strlen(p)>=sizeof(duration)) return 0;
    strcpy(duration,p);
    char *unit=strrchr(duration,' '); if(!unit) return 0; *unit++=0;
    uint32_t factor=0;
    if(!strcmp(unit,"second") || !strcmp(unit,"seconds")) factor=1;
    if(!strcmp(unit,"minute") || !strcmp(unit,"minutes")) factor=60;
    if(!strcmp(unit,"hour") || !strcmp(unit,"hours")) factor=3600;
    if(!factor) return 0;
    uint32_t amount=0;
    if(duration[0]>='0' && duration[0]<='9') {
        for(const char *c=duration;*c;++c) {
            if(*c<'0' || *c>'9' || amount>86400) return 0;
            amount=amount*10+(*c-'0');
        }
    } else {
        const char *ones[]={"zero","one","two","three","four","five","six","seven","eight","nine",
            "ten","eleven","twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen"};
        bool found=false;
        for(unsigned i=1;i<20;++i) if(!strcmp(duration,ones[i])) { amount=i;found=true; }
        const char *tens[]={"twenty","thirty","forty","fifty"};
        for(unsigned i=0;i<4 && !found;++i) {
            size_t len=strlen(tens[i]);
            if(!strcmp(duration,tens[i])) { amount=(i+2)*10;found=true; }
            else if(!strncmp(duration,tens[i],len) && duration[len]==' ') {
                for(unsigned j=1;j<10;++j) if(!strcmp(duration+len+1,ones[j])) { amount=(i+2)*10+j;found=true; }
            }
        }
        if(!found) return 0;
    }
    if(amount==0 || amount>86400/factor) return 0;
    return amount*factor;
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
        if(!*end) return 0;p=end;
    }
    return total;
}

// Whole-phrase allowlist: transcripts never reach the maintenance console.
inline Result parse(const char *input) {
    char line[192]; size_t used=0; bool space=false;
    for(;*input;++input) {
        unsigned char c=*input;
        if(c==' ' || c=='\t') { space=used>0; continue; }
        if(c=='.' || c=='?' || c=='!' || c==',') {
            if(used && line[used-1]>='0' && line[used-1]<='9' && input[1]>='0' && input[1]<='9') return {};
            continue;
        }
        if(c=='\'') continue;
        if(space) { if(used>=sizeof(line)-1) return {}; line[used++]=' ';space=false; }
        if(c>='A' && c<='Z') c+=32;
        if((c<'a' || c>'z') && (c<'0' || c>'9')) return {};
        if(used>=sizeof(line)-1) return {};
        line[used++]=c;
    }
    line[used]=0;
    const char *p=line;
    if(!strncmp(p,"please ",7)) p+=7;
    struct Alias { const char *text; Kind kind; };
    static const Alias aliases[]={
        {"show stopwatch",StopwatchShow},{"start stopwatch",StopwatchStart},{"resume stopwatch",StopwatchStart},
        {"pause stopwatch",StopwatchPause},{"stop stopwatch",StopwatchPause},{"reset stopwatch",StopwatchReset},
        {"next timer",NextTimer},{"list timers",NextTimer},{"show timers",NextTimer},
        {"stop listening",WakeOff},{"wake off",WakeOff},{"wake on",WakeOn},
        {"help",Help},{"what can you do",Help},{"show commands",Help},
        {"home",Home},{"go home",Home},{"show desk",Home},
        {"what is my ip",Ip},{"whats my ip",Ip},{"show my ip",Ip},{"ip address",Ip},
        {"check status",Status},{"show status",Status},{"system status",Status},{"network status",Status},
        {"homelab status",Lab},{"show homelab",Lab},{"robot status",Robot},{"show robot",Robot},
        {"what time is it",Time},{"show time",Time},{"what is the date",Date},{"show date",Date},
        {"show timer",Timer},{"timer status",Timer},{"how much time is left",Timer},
        {"pause timer",PauseTimer},{"resume timer",ResumeTimer},{"start timer",ResumeTimer},
        {"cancel timer",CancelTimer},{"stop timer",CancelTimer},{"dismiss",Dismiss},{"dismiss timer",Dismiss},
        {"booth mode",Booth},{"public mode",Booth},{"show business",Booth},
        {"show demo",Exhibit},{"show exhibit",Exhibit},{"show website",Website},{"show qr code",Website}
    };
    for(const auto &a:aliases) if(!strcmp(p,a.text)) return {a.kind,0};
    // Named timers use a bounded single-word name, e.g. set tea timer for five minutes.
    const char *marker=strstr(p," timer");
    if(marker) {
        struct Prefix { const char *text;Kind kind; };
        const Prefix prefixes[]={{"set ",SetTimer},{"pause ",PauseTimer},{"resume ",ResumeTimer},{"cancel ",CancelTimer},{"stop ",CancelTimer},{"show ",Timer}};
        for(const auto &a:prefixes) if(!strncmp(p,a.text,strlen(a.text))) {
            const char *name=p+strlen(a.text);size_t n=marker-name;
            if(n>=1 && n<=16 && !(n==1 && *name=='a')) {
                Result r(a.kind);
                for(size_t i=0;i<n;++i) { if(name[i]<'a'||name[i]>'z') return {};r.name[i]=name[i]; }
                const char *tail=marker+6;
                if(a.kind==SetTimer) { if(strncmp(tail," for ",5)) break;r.seconds=duration(tail+5);if(!r.seconds) return {}; }
                else if(*tail) return {};
                return r;
            }
        }
    }
    if(!strncmp(p,"add ",4)) {
        char part[128];const char *to=strstr(p+4," to ");
        if(!to || size_t(to-p-4)>=sizeof(part)) return {};
        memcpy(part,p+4,to-p-4);part[to-p-4]=0;
        Result r(AddTimer,duration(part));if(!r.seconds) return {};
        const char *target=to+4;
        if(strcmp(target,"timer")) {
            size_t n=strlen(target);if(n<7 || strcmp(target+n-6," timer") || n-6>16) return {};
            for(size_t i=0;i<n-6;++i) {if(target[i]<'a'||target[i]>'z') return {};r.name[i]=target[i];}
        }
        return r;
    }
    if(!strncmp(p,"set a timer for ",16)) p+=16;
    else if(!strncmp(p,"set timer for ",14)) p+=14;
    else if(!strncmp(p,"set timer ",10)) p+=10;
    else if(!strncmp(p,"timer ",6)) p+=6;
    else return {};
    uint32_t seconds=duration(p);
    return seconds?Result(SetTimer,seconds):Result();
}
inline bool publicAllowed(Kind kind) {
    return kind==Help || kind==Booth || kind==Exhibit || kind==Website || kind==Home || kind==Dismiss;
}
}
