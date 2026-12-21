#pragma once
// Petey as a desk companion: which mood his face shows, the face that mood
// makes, what he says under it, and the three glance tiles beside it. All of
// it is a function of the model, so the board and the host draw the same
// face at the same moment. The drawing is in src/ui/DeskFace.cpp.
#include "core/Experience.h"
#include "Config.h"
#include <cmath>
#include <cstdio>
namespace petey {
// Petey's face as numbers. Every field is whole, so easing toward a mood
// settles exactly and a face at rest stops repainting.
struct FacePose {
    int16_t open=100;       // top lids: 100 open, 0 shut
    int16_t tilt=0;         // lid slope; positive lifts the inner corners (worried)
    int16_t lower=0;        // lower lids raised: a smiling squint
    int16_t happy=0;        // at 50 and above the eyes are ^ ^ arcs
    int16_t smile=22;       // -100 frown .. 100 grin
    int16_t mouthOpen=0;    // 0 closed .. 100 wide
    int16_t mouthWidth=100; // percent of the resting width
    int16_t lookX=0,lookY=0;// -100 .. 100
    int16_t scale=100;      // eye height, percent
    int16_t bob=0;          // the whole face, pixels
    int16_t blush=0;        // 0 .. 100
    bool eyesDiffer(const FacePose &o) const {
        return open!=o.open || tilt!=o.tilt || lower!=o.lower || happy!=o.happy || lookX!=o.lookX || lookY!=o.lookY ||
               scale!=o.scale || bob!=o.bob || blush!=o.blush;
    }
    bool mouthDiffers(const FacePose &o) const {return smile!=o.smile || mouthOpen!=o.mouthOpen || mouthWidth!=o.mouthWidth || bob!=o.bob;}
};
inline bool nightTime(const Model &m) {return m.hour>=0 && (m.hour>=23 || m.hour<6);}
// The mood on the face now: what Petey is doing for Jim first, then a
// reaction he is still showing, then how things stand.
inline DeskMood deskMood(const Model &m) {
    const auto &v=m.voice;const auto state=m.interaction.state;
    if(v.state==VoiceState::Listening || state==Interaction::Listening) return DeskMood::Listening;
    if(v.state==VoiceState::Speaking) return DeskMood::Speaking;
    if(v.state==VoiceState::Recognizing || v.state==VoiceState::LocalProcessing || v.state==VoiceState::Processing ||
       state==Interaction::LocalProcessing || state==Interaction::AskingLocalAi) return DeskMood::Thinking;
    if(m.timers.alerts) return DeskMood::Delighted;
    const auto &c=m.companion;
    if(int32_t(m.now-c.until)<0) return c.mood;
    for(const auto &o:m.network.lab.items) if(o.received && o.health==Health::Failed) return DeskMood::Concerned;
    if(nightTime(m) && uint32_t(m.now-m.lastInput)>=60000) return DeskMood::Sleepy;
    return DeskMood::Content;
}
// Where each mood puts the face. Moving moods move with time; the rest hold.
inline FacePose moodPose(DeskMood mood,const Model &m) {
    FacePose p;const float t=float(m.now);
    p.lookX=int16_t(m.behavior.lookX*18);p.lookY=int16_t(m.behavior.lookY*30);
    switch(mood) {
        case DeskMood::Content:break;
        case DeskMood::Happy:p.smile=72;p.lower=30;p.mouthWidth=112;p.blush=40;break;
        case DeskMood::Delighted:p.happy=100;p.smile=90;p.mouthOpen=58;p.mouthWidth=118;p.blush=70;
            p.bob=int16_t(std::lround(3*std::sin(t/140.0f)));break;
        case DeskMood::Curious:p.scale=108;p.smile=8;p.mouthWidth=64;p.lookX=int16_t(m.behavior.lookX*30);break;
        case DeskMood::Listening:p.scale=110;p.smile=18;p.mouthWidth=70;p.lookX=0;p.lookY=-25;break;
        // Eyes up and to one side, as if looking for the answer.
        case DeskMood::Thinking:p.smile=-8;p.mouthWidth=46;p.lookX=65;p.lookY=-80;break;
        case DeskMood::Speaking:p.smile=30;p.mouthWidth=88;p.mouthOpen=int16_t(std::lround(18+22*(1+std::sin(t/85.0f))));break;
        case DeskMood::Concerned:p.open=88;p.tilt=30;p.smile=-42;p.mouthWidth=78;break;
        case DeskMood::Sleepy:p.open=24;p.smile=6;p.mouthWidth=56;p.lookX=0;p.lookY=45;
            p.bob=int16_t(std::lround(2*std::sin(t/900.0f)));break;
        case DeskMood::Surprised:p.scale=118;p.smile=0;p.mouthOpen=62;p.mouthWidth=44;p.lookX=0;p.lookY=0;break;
        case DeskMood::Oops:p.open=86;p.tilt=18;p.smile=-20;p.mouthWidth=70;break;
    }
    return p;
}
inline bool moodMoves(DeskMood mood) {
    return mood==DeskMood::Delighted || mood==DeskMood::Speaking || mood==DeskMood::Sleepy ||
           mood==DeskMood::Listening || mood==DeskMood::Thinking;
}
// Halfway there each step, and the last whole step taken outright.
inline void stepPose(FacePose &shown,const FacePose &target) {
    auto ease=[](int16_t &v,int16_t goal) {const int d=goal-v;v=int16_t(v+(d/2?d/2:d));};
    ease(shown.open,target.open);ease(shown.tilt,target.tilt);ease(shown.lower,target.lower);ease(shown.happy,target.happy);
    ease(shown.smile,target.smile);ease(shown.mouthOpen,target.mouthOpen);ease(shown.mouthWidth,target.mouthWidth);
    ease(shown.lookX,target.lookX);ease(shown.lookY,target.lookY);ease(shown.scale,target.scale);ease(shown.blush,target.blush);
    shown.bob=target.bob;
}
// "Jim" from "Jim".
inline const char *ownerFirstName() {
    static char first[24]="";
    if(!first[0]) {unsigned n=0;while(config::owner[n] && config::owner[n]!=' ' && n+1<sizeof(first)) {first[n]=config::owner[n];++n;}first[n]=0;}
    return first;
}
inline void shortDuration(uint32_t ms,char *out,size_t size) {
    const unsigned s=(ms+999)/1000;
    if(s>=3600) snprintf(out,size,"%u:%02u:%02u",s/3600,(s/60)%60,s%60);
    else snprintf(out,size,"%u:%02u",s/60,s%60);
}
inline unsigned openTasks(const Model &m) {unsigned n=0;for(const auto &t:m.utilities.notes) n+=t.used && !t.done;return n;}
inline unsigned doneTasks(const Model &m) {unsigned n=0;for(const auto &t:m.utilities.notes) n+=t.used && t.done;return n;}
struct LabRollup {unsigned known=0,warnings=0,failures=0;int worst=-1;bool stale=false;};
inline LabRollup labRollup(const Model &m) {
    LabRollup r;
    for(unsigned i=0;i<LabState::count;++i) {
        const auto &o=m.network.lab.items[i];if(!o.received) continue;
        ++r.known;r.stale|=o.freshness(m.now,m.network.connected)!=Freshness::Live;
        if(o.health==Health::Failed) {if(!r.failures) r.worst=int(i);++r.failures;}
        else if(o.health==Health::Warning) {if(!r.failures && !r.warnings) r.worst=int(i);++r.warnings;}
    }
    return r;
}
// The running countdown that ends soonest, or -1.
inline int soonestTimer(const Model &m) {
    int best=-1;
    for(int i=0;i<4;++i) {
        const auto &t=m.timers.timers[i];
        if((t.state==FocusTimer::Running || t.state==FocusTimer::Paused) && (best<0 || t.remaining<m.timers.timers[best].remaining)) best=i;
    }
    return best;
}
inline uint32_t reminderLeft(const Model &m,const Reminder &r) {
    if(r.delay) {const uint32_t elapsed=m.now-r.at;return elapsed>=r.delay?0:r.delay-elapsed;}
    return r.dueUnix && m.unixTime && r.dueUnix>m.unixTime?uint32_t((r.dueUnix-m.unixTime)*1000):0;
}
// The pending reminder due soonest, or -1.
inline int nextReminder(const Model &m) {
    int best=-1;uint32_t soonest=0;
    for(int i=0;i<4;++i) {
        const auto &r=m.utilities.reminders[i];
        if(!r.used || r.done || r.paused || (!r.delay && !(r.dueUnix && m.unixTime))) continue;
        const uint32_t left=reminderLeft(m,r);if(best<0 || left<soonest) {best=i;soonest=left;}
    }
    return best;
}
inline void timerName(const Model &m,int i,char *out,size_t size) {
    snprintf(out,size,"%s",m.timers.names[i][0]?m.timers.names[i]:"timer");
    if(out[0]>='a' && out[0]<='z') out[0]=char(out[0]-'a'+'A');
}
// What Petey says under his face, most pressing first.
inline void companionLine(const Model &m,char *out,size_t size) {
    const auto &c=m.companion;const auto state=m.interaction.state;
    const char *answer=m.interaction.answer[0]?m.interaction.answer:m.voice.answer;
    if(state==Interaction::Listening || m.voice.state==VoiceState::Listening) {snprintf(out,size,"I'm listening...");return;}
    if(state==Interaction::LocalProcessing || m.voice.state==VoiceState::Recognizing || m.voice.state==VoiceState::LocalProcessing) {snprintf(out,size,"Got it. One moment...");return;}
    if(state==Interaction::AskingLocalAi || m.voice.state==VoiceState::Processing) {
        snprintf(out,size,"%s",m.interaction.deferred?"Still thinking. That's a big one.":"Let me think about that...");return;
    }
    if(m.timers.alerts) {
        int i=0;while(i<4 && !(m.timers.alerts&(1u<<i))) ++i;
        char name[20];timerName(m,i,name,sizeof(name));
        if(!strcmp(m.timers.names[i],"focus")) snprintf(out,size,"Focus time's up. Nice work! Tap me to dismiss.");
        else snprintf(out,size,"%s timer is done! Tap me to dismiss.",name);
        return;
    }
    // A reaction with something to say outranks the plain answer that caused
    // it: "All done! Your list is clear." rather than "Done: call the bank".
    if(int32_t(m.now-c.until)<0 && c.line[0]) {snprintf(out,size,"%s",c.line);return;}
    if((state==Interaction::Speaking || state==Interaction::Reply || state==Interaction::Failed) && answer[0] && uint32_t(m.now-c.replyAt)<60000) {
        snprintf(out,size,"%s",answer);return;
    }
    if(m.notice[0] && uint32_t(m.now-m.noticeAt)<5000) {snprintf(out,size,"%s",m.notice);return;}
    if(deskMood(m)==DeskMood::Sleepy) {snprintf(out,size,"It's late. I'll keep an eye on things.");return;}
    // Otherwise a calm rotation of what is worth knowing, one line at a time.
    char lines[6][112];unsigned count=0;
    const char *first=ownerFirstName();
    if(m.hour<0) snprintf(lines[count++],112,"Hi, %s.",first);
    else if(m.hour>=5 && m.hour<12) snprintf(lines[count++],112,"Good morning, %s.",first);
    else if(m.hour>=12 && m.hour<17) snprintf(lines[count++],112,"Good afternoon, %s.",first);
    else if(m.hour>=17 && m.hour<22) snprintf(lines[count++],112,"Good evening, %s.",first);
    else snprintf(lines[count++],112,"Working late, %s?",first);
    const unsigned open=openTasks(m);
    if(open==1) {for(const auto &t:m.utilities.notes) if(t.used && !t.done) {snprintf(lines[count++],112,"On your list: %s",t.text);break;}}
    else if(open) snprintf(lines[count++],112,"%u things on your list.",open);
    else if(doneTasks(m)) snprintf(lines[count++],112,"Your list is all done. Nice work.");
    const auto lab=labRollup(m);
    if(lab.worst>=0) {const auto &o=m.network.lab.items[lab.worst];snprintf(lines[count++],112,"%s: %s",LabState::names[lab.worst],o.detail);}
    else if(lab.known==LabState::count) snprintf(lines[count++],112,"The homelab looks healthy.");
    else if(lab.known) snprintf(lines[count++],112,"Homelab: %u of %u areas reporting, all fine.",lab.known,LabState::count);
    const int r=nextReminder(m);
    if(r>=0) {char left[16];shortDuration(reminderLeft(m,m.utilities.reminders[r]),left,sizeof(left));snprintf(lines[count++],112,"In %s: %s",left,m.utilities.reminders[r].text);}
    snprintf(lines[count++],112,"%s",m.voice.configured?"Tap my face to talk to me.":"Tap the keyboard to type to me.");
    snprintf(out,size,"%s",lines[(m.now/15000)%count]);
}
// The glance tiles beside the face: tasks, homelab, and the next thing due.
enum class Tone : uint8_t { Quiet, Good, Warn, Bad };
struct GlanceTile {char caption[20]="",value[40]="";Tone tone=Tone::Quiet;Page page=Page::Home;};
inline void glance(const Model &m,GlanceTile (&tiles)[3]) {
    auto &tasks=tiles[0];const unsigned open=openTasks(m),done=doneTasks(m);
    snprintf(tasks.caption,sizeof(tasks.caption),"TASKS");tasks.page=Page::Tasks;
    if(open) {snprintf(tasks.value,sizeof(tasks.value),"%u to do",open);tasks.tone=Tone::Good;}
    else snprintf(tasks.value,sizeof(tasks.value),"%s",done?"All done":"Nothing yet");
    // "All healthy" only when every area reports; otherwise say how many do.
    auto &lab=tiles[1];const auto r=labRollup(m);lab.page=Page::System;
    if(r.known && r.stale) snprintf(lab.caption,sizeof(lab.caption),"HOMELAB / STALE");
    else if(r.known && r.known<LabState::count) snprintf(lab.caption,sizeof(lab.caption),"HOMELAB / %u OF %u",r.known,LabState::count);
    else snprintf(lab.caption,sizeof(lab.caption),"HOMELAB");
    if(!r.known) snprintf(lab.value,sizeof(lab.value),"No data yet");
    else if(r.failures) {snprintf(lab.value,sizeof(lab.value),r.failures==1?"1 needs a look":"%u need a look",r.failures);lab.tone=Tone::Bad;}
    else if(r.warnings) {snprintf(lab.value,sizeof(lab.value),r.warnings==1?"1 warning":"%u warnings",r.warnings);lab.tone=Tone::Warn;}
    else {snprintf(lab.value,sizeof(lab.value),r.known==LabState::count?"All healthy":"Healthy");lab.tone=Tone::Good;}
    auto &next=tiles[2];next.page=Page::Timers;char left[16];
    const int t=soonestTimer(m),rem=nextReminder(m);
    if(m.timers.alerts) {snprintf(next.caption,sizeof(next.caption),"TIMER");snprintf(next.value,sizeof(next.value),"Done!");next.tone=Tone::Warn;}
    else if(t>=0) {
        char name[20];timerName(m,t,name,sizeof(name));shortDuration(m.timers.timers[t].remaining,left,sizeof(left));
        snprintf(next.caption,sizeof(next.caption),m.timers.timers[t].state==FocusTimer::Paused?"TIMER / PAUSED":"TIMER");
        snprintf(next.value,sizeof(next.value),"%s  %s",name,left);next.tone=Tone::Good;
    } else if(rem>=0) {
        shortDuration(reminderLeft(m,m.utilities.reminders[rem]),left,sizeof(left));
        snprintf(next.caption,sizeof(next.caption),"REMINDER / %s",left);snprintf(next.value,sizeof(next.value),"%s",m.utilities.reminders[rem].text);
        next.page=Page::Tasks;next.tone=Tone::Good;
    } else if(m.stopwatch.running) {
        const unsigned s=unsigned(m.stopwatch.elapsed/1000);
        snprintf(next.caption,sizeof(next.caption),"STOPWATCH");snprintf(next.value,sizeof(next.value),"%02u:%02u:%02u",s/3600,(s/60)%60,s%60);next.tone=Tone::Good;
    } else {snprintf(next.caption,sizeof(next.caption),"TIMERS");snprintf(next.value,sizeof(next.value),"None running");}
}
// Watches for things worth reacting to that no single input causes: an
// answer arriving, a request failing, the homelab getting worse or better.
inline void tickCompanion(Model &m) {
    auto &c=m.companion;
    if(m.settings.mode!=Mode::Desk) {c.seen=m.interaction.state;return;}
    if(m.interaction.state!=c.seen) {
        if(m.interaction.state==Interaction::Reply || m.interaction.state==Interaction::Speaking || m.interaction.state==Interaction::Failed) c.replyAt=m.now;
        if(m.interaction.state==Interaction::Failed) companionReact(m,DeskMood::Oops,"",3000);
        else if(m.interaction.state==Interaction::Reply && c.seen==Interaction::AskingLocalAi) companionReact(m,DeskMood::Happy,"",2500);
        c.seen=m.interaction.state;
    }
    const auto r=labRollup(m);
    if(!r.known) return;
    if(c.labKnown && (r.failures>c.labFailures || (!r.failures && r.warnings>c.labWarnings)) && r.worst>=0) {
        char line[112];snprintf(line,sizeof(line),"%s: %s",LabState::names[r.worst],m.network.lab.items[r.worst].detail);
        companionReact(m,DeskMood::Concerned,line,9000);
    } else if(c.labKnown && (c.labFailures || c.labWarnings) && !r.failures && !r.warnings)
        companionReact(m,DeskMood::Happy,"The homelab is all clear again.",6000);
    c.labWarnings=uint8_t(r.warnings);c.labFailures=uint8_t(r.failures);c.labKnown=true;
}
}
