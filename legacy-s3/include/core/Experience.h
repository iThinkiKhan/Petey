#pragma once
#include "core/Model.h"
#include "core/Action.h"
#include "core/AssistantCommand.h"
#include "core/Projects.h"
#include "core/Play.h"
#include "core/Burst.h"
#include "Config.h"
#include <cmath>
#include <cstdlib>
#include <cctype>
#include <algorithm>
#include <initializer_list>
#include <iterator>
namespace petey {
inline uint32_t behaviorRandom(BehaviorState &b) {b.random^=b.random<<13;b.random^=b.random>>17;b.random^=b.random<<5;return b.random;}
// A Desk companion reaction: the face holds this mood, and says this line if
// it has one, for a few seconds. See core/Companion.h.
inline void companionReact(Model &m,DeskMood mood,const char *line,uint32_t ms) {
    auto &c=m.companion;c.mood=mood;c.since=m.now;c.until=m.now+ms;snprintf(c.line,sizeof(c.line),"%s",line?line:"");
}
inline void react(Model &m,BehaviorEvent event) {
    auto &b=m.behavior;
    if(b.initialized && uint32_t(m.now-b.lastEvent)<700 && event!=BehaviorEvent::Error && event!=BehaviorEvent::Success) return;
    b.lastEvent=m.now;b.until=m.now+2400;
    const char *caption="HELLO AGAIN";
    switch(event) {
        case BehaviorEvent::Error:case BehaviorEvent::NetworkDown:b.expression=Expression::Concern;caption="STILL HERE. TOOLS ARE READY.";break;
        case BehaviorEvent::Pickup:b.expression=Expression::PickedUp;caption="OH, WE'RE GOING SOMEWHERE?";break;
        case BehaviorEvent::Charging:b.expression=Expression::Charging;caption="A LITTLE RECHARGE";break;
        case BehaviorEvent::Shake:case BehaviorEvent::Kid:b.expression=Expression::Playful;caption=behaviorRandom(b)%2?"ROBOT WIGGLE!":"BEEP? JUST KIDDING. SILENT BEEP.";break;
        case BehaviorEvent::Tilt:b.expression=Expression::Curious;caption="A NEW PERSPECTIVE";break;
        default:b.expression=Expression::Happy;caption=behaviorRandom(b)%2?"WE MAKE A GOOD TEAM":"RIGHT HERE WITH YOU";break;
    }
    snprintf(b.caption,sizeof(b.caption),"%s",caption);
    if(m.settings.mode!=Mode::Desk) return;
    switch(event) {
        case BehaviorEvent::Error:companionReact(m,DeskMood::Oops,"",2500);break;
        case BehaviorEvent::NetworkDown:companionReact(m,DeskMood::Concerned,"Lost Wi-Fi. My own tools still work.",6000);break;
        case BehaviorEvent::NetworkUp:companionReact(m,DeskMood::Happy,"Back online.",3000);break;
        case BehaviorEvent::Pickup:companionReact(m,DeskMood::Surprised,"Whoa! Where are we going?",3000);break;
        case BehaviorEvent::Charging:companionReact(m,DeskMood::Happy,m.hardware.power.charging?"Ahh. Charging.":"",2500);break;
        case BehaviorEvent::Shake:case BehaviorEvent::Kid:companionReact(m,DeskMood::Delighted,event==BehaviorEvent::Shake?"Wheee!":"",2500);break;
        case BehaviorEvent::Tilt:companionReact(m,DeskMood::Curious,"",2000);break;
        default:companionReact(m,DeskMood::Happy,"",2000);break;
    }
}
inline bool eventBadge(const Model &m) {return m.settings.mode==Mode::Badge && config::halloweenBadge;}
inline bool badgeBursting(const Model &m) {
    const auto &b=m.behavior;
    return b.burstSeed && uint32_t(m.now-b.burstAt)<burstPlan(BurstKind(b.burstKind)).duration;
}
inline bool badgeFinale(const Model &m) {return badgeBursting(m) && BurstKind(m.behavior.burstKind)==BurstKind::Finale;}
inline void tallyChanged(Model &m) {++m.tally.revision;m.tally.changedAt=m.now;}
// Every burst answers the tap with sound at once; the finale spreads its
// cues over the show. The idle peek is silent: every 20 seconds for a whole
// evening would wear on Jim long before it charmed anyone.
// A pitch on a musical step, so random pitches still sound as if they belong
// together; doubled 100 keeps the original the most common.
inline uint8_t musicalPitch(BehaviorState &b) {
    static constexpr uint8_t steps[]={75,84,89,100,112,126,133};return steps[behaviorRandom(b)%7];
}
// Which variant plays is left to the audio worker, which knows how many it
// holds and deals them from a shuffled bag.
inline constexpr uint8_t shuffledVariant=255;
inline uint8_t anyVariant(BehaviorState &) {return shuffledVariant;}
inline void cueBurst(Model &m,BurstKind kind) {
    auto &c=m.cues;auto &b=m.behavior;const uint32_t t=m.now;
    auto play=[&](Sfx sound,uint32_t at) {c.push(sound,at,musicalPitch(b),anyVariant(b));};
    switch(kind) {
        case BurstKind::Pumpkins:play(Sfx::Pop,t);break;
        case BurstKind::Combo:play(Sfx::Pop,t);if(behaviorRandom(b)%2) play(Sfx::Sparkle,t+120);break;
        case BurstKind::Party:play(Sfx::Party,t);break;
        case BurstKind::Bats:play(Sfx::Pop,t);play(Sfx::Bats,t+60);break;
        case BurstKind::Ghosts:play(Sfx::Boo,t);break;
        case BurstKind::Candy:play(Sfx::Candy,t);break;
        case BurstKind::Sparkle:play(Sfx::Sparkle,t);break;
        case BurstKind::Peek:break;
        case BurstKind::Scared:c.push(Sfx::Eek,t,uint8_t(95+behaviorRandom(b)%20),anyVariant(b));break;
        case BurstKind::Finale:
            c.push(Sfx::Crank,t);c.push(Sfx::Pop,t+finalePopMs,84,1);
            c.push(Sfx::Cackle,t+finalePopMs+90,uint8_t(92+behaviorRandom(b)%18),anyVariant(b));
            c.push(Sfx::Takeover,t+finaleTakeoverMs,100,anyVariant(b));play(Sfx::Candy,t+finaleReturnMs);break;
    }
    // The surprise second wave arrives with a boing of its own.
    if(burstEchoes(kind,b.burstSeed)) play(Sfx::Peek,t+burstEchoDelay(b.burstSeed));
}
// Taps inside this window chain into a combo; every fifth is a party.
inline constexpr uint32_t comboWindowMs=1600;
inline void badgeBurst(Model &m,BurstKind kind,bool visitor) {
    auto &b=m.behavior;
    if(visitor) {
        const bool chained=b.combo && b.burstSeed && uint32_t(m.now-b.burstAt)<comboWindowMs;
        b.combo=chained?uint8_t(b.combo<99?b.combo+1:99):1;
        if(kind!=BurstKind::Finale && kind!=BurstKind::Scared)
            kind=b.combo%5==0?BurstKind::Party:b.combo>=3 && kind==BurstKind::Pumpkins?BurstKind::Combo:kind;
    } else b.combo=0;
    b.burstAt=m.now;b.burstSeed=behaviorRandom(b)|1;b.burstKind=uint8_t(kind);
    cueBurst(m,kind);
    if(visitor && burstPlan(kind).pumpkins) {m.tally.popped+=burstPlan(kind).pumpkins;tallyChanged(m);}
}
// A tap on Petey's face, or a shake. Every tap answers at once, but what it
// sets off is drawn at random, and a hidden countdown ends in the
// jack-in-the-box finale: nobody can tell which tap it will be.
inline void badgeTap(Model &m) {
    auto &b=m.behavior;
    if(badgeFinale(m)) return;   // the finale owns the screen until it ends
    if(!b.finaleIn) b.finaleIn=uint8_t(9+behaviorRandom(b)%12);
    if(--b.finaleIn==0) {b.finaleIn=uint8_t(14+behaviorRandom(b)%16);badgeBurst(m,BurstKind::Finale,true);return;}
    const unsigned roll=behaviorRandom(b)%100;
    badgeBurst(m,roll<44?BurstKind::Pumpkins:roll<62?BurstKind::Bats:roll<76?BurstKind::Ghosts:
                 roll<90?BurstKind::Candy:BurstKind::Sparkle,true);
}
// Someone shouted BOO. Only Petey's own pages react, and never over the finale.
inline void badgeScared(Model &m) {
    if(!eventBadge(m) || badgeFinale(m) || (m.page!=Page::Home && m.page!=Page::Moods)) return;
    auto &b=m.behavior;badgeBurst(m,BurstKind::Scared,true);
    b.expression=Expression::Playful;b.lastEvent=m.now;b.until=m.now+burstPlan(BurstKind::Scared).duration+500;
    static const char *const moods[]={"EEK! YOU SCARED ME!","AAH! MY SEEDS!","DON'T DO THAT!","BOO TO YOU TOO!"};
    snprintf(b.caption,sizeof(b.caption),"%s",moods[(b.burstSeed>>3)%4]);
}
// What Petey says when a visitor sets off a burst from his face.
inline const char *burstCaption(const BehaviorState &b) {
    static const char *const pumpkins[]={"BOO!","Oh my gourd!","Gourd-geous!","Seeds everywhere!","That tickles!","Pumpkin power!"};
    static const char *const bats[]={"Going batty!","Bat attack!","Flap flap flap!"};
    static const char *const ghosts[]={"BOO!","Spooky!","Ghost party!"};
    static const char *const candy[]={"Sweet!","Treats for you!","Candy corn!"};
    static const char *const sparkle[]={"Magic!","Ooh, shiny!","Sparkle-boo!"};
    static const char *const scared[]={"EEK!","AAH! You got me!","Don't DO that!","My seeds jumped!"};
    const uint32_t pick=b.burstSeed>>3;
    switch(BurstKind(b.burstKind)) {
        case BurstKind::Party:return b.combo>=10?"Un-BOO-lievable!":"PUMPKIN PARTY!";
        case BurstKind::Finale:return "Hee hee hee!";
        case BurstKind::Bats:return bats[pick%3];
        case BurstKind::Ghosts:return ghosts[pick%3];
        case BurstKind::Candy:return candy[pick%3];
        case BurstKind::Sparkle:return sparkle[pick%3];
        case BurstKind::Scared:return scared[pick%4];
        default:break;
    }
    if(b.combo==2) return "Again! Again!";
    if(b.combo>=3) return "Combo!";
    return pumpkins[pick%6];
}
// Pumpkin Patch. "Tonight's" best lapses 12 hours after it was set; without
// a clock it simply stands.
inline uint16_t tonightBest(const Model &m) {
    const auto &t=m.tally;
    return !t.best || !m.unixTime || !t.bestAt || m.unixTime<t.bestAt+43200?t.best:0;
}
inline void patchStart(Model &m) {
    auto &p=m.patch;const uint32_t revision=p.revision+1,seed=behaviorRandom(m.behavior)|1;
    p=PatchState{};p.revision=revision;p.phase=PatchPhase::Playing;p.seed=seed;p.startedAt=m.now+patchLeadMs;
    planPatch(p,seed);m.cues.push(Sfx::Start,m.now);
}
inline void patchHit(Model &m,int cell) {
    auto &p=m.patch;const int32_t t=p.elapsed(m.now);
    if(p.phase!=PatchPhase::Playing || t<0 || cell<0 || cell>=int(patchCells)) return;
    for(unsigned i=0;i<p.count;++i) {
        const auto &s=p.spawns[i];
        if(int(s.cell())!=cell || p.hit(i) || !s.showing(uint32_t(t))) continue;
        p.mark(i);const PatchKind kind=s.kind();const int value=patchValue(kind);
        p.score=p.score+value<0?0:p.score+value;p.lastValue=int8_t(value);p.lastCell=uint8_t(cell);p.lastHitAt=m.now;
        m.cues.push(kind==PatchKind::Bat?Sfx::Buzz:kind==PatchKind::Ghost?Sfx::Ghost:kind==PatchKind::Golden?Sfx::Golden:Sfx::Smash,m.now,
                    kind==PatchKind::Bat?100:musicalPitch(m.behavior),anyVariant(m.behavior));
        if(kind==PatchKind::Pumpkin || kind==PatchKind::Golden) {++p.smashed;++m.tally.popped;tallyChanged(m);}
        return;
    }
}
// Carve a pumpkin. Tapping a feature on the face, or its tab, only chooses
// which part the picker shows; carving is choosing a swatch, so a tap lands
// on exactly the shape it touched, never the next one round a cycle.
enum CarveCut : int {CarveEyes,CarveNose,CarveMouth,CarveLights,CarveSurprise};
inline constexpr int carvePick(int part,int option) {return 100+part*10+option;}
inline void carve(Model &m,int value) {
    auto &c=m.treats;auto &b=m.behavior;
    // A second touch of the same thing within a moment is a bounce, not a choice.
    if(value==c.lastValue && uint32_t(m.now-c.lastAt)<350) return;
    c.lastValue=int16_t(value);c.lastAt=m.now;
    if(value>=100) {
        const int part=(value-100)/10,option=(value-100)%10;
        const uint8_t count=part==0?carveEyes:part==1?carveNoses:carveMouths;
        if(part>2 || option>=count) return;
        (part==0?c.eyes:part==1?c.nose:c.mouth)=uint8_t(option);
        c.part=uint8_t(part);c.tab=uint8_t(part);c.carvedAt=m.now;++c.revision;
        m.cues.push(Sfx::Smash,m.now,musicalPitch(b),anyVariant(b));return;
    }
    switch(value) {
        case CarveEyes:case CarveNose:case CarveMouth:c.tab=uint8_t(value);++c.revision;return;
        case CarveLights:c.dark=!c.dark;m.cues.push(Sfx::Crank,m.now,70);++c.revision;return;
        case CarveSurprise:{
            const uint8_t eyes=c.eyes,nose=c.nose,mouth=c.mouth;
            // Always a different face.
            while(c.eyes==eyes && c.nose==nose && c.mouth==mouth) {
                c.eyes=uint8_t(behaviorRandom(b)%carveEyes);c.nose=uint8_t(behaviorRandom(b)%carveNoses);c.mouth=uint8_t(behaviorRandom(b)%carveMouths);
            }
            c.carvedAt=m.now;c.part=3;++c.revision;
            m.cues.push(Sfx::Sparkle,m.now,musicalPitch(b),anyVariant(b));return;}
        default:return;
    }
}
// The crystal ball gazes for a moment before it answers, and never gives the
// same fortune twice running.
inline constexpr uint32_t crystalGazeMs=1400;
inline void askCrystal(Model &m) {
    auto &c=m.treats;auto &b=m.behavior;
    if(c.askedAt && m.now-c.askedAt<crystalGazeMs) return;
    const uint8_t last=c.fortune;
    while(c.fortune==last && fortuneCount>1) c.fortune=uint8_t(behaviorRandom(b)%fortuneCount);
    c.askedAt=m.now;++c.revision;
    m.cues.push(Sfx::Boo,m.now,112,2);m.cues.push(Sfx::Sparkle,m.now+crystalGazeMs,musicalPitch(b),anyVariant(b));
}
inline void tickPatch(Model &m) {
    auto &p=m.patch;
    if(p.phase!=PatchPhase::Playing || p.elapsed(m.now)<int32_t(patchRoundMs)) return;
    p.phase=PatchPhase::Over;++p.revision;
    if(p.score>0 && p.score>tonightBest(m)) {
        m.tally.best=uint16_t(p.score>65535?65535:p.score);m.tally.bestAt=m.unixTime;p.newBest=true;tallyChanged(m);
        m.cues.push(Sfx::Best,m.now);
    } else m.cues.push(Sfx::End,m.now);
}
inline void tickBehavior(Model &m) {
    auto &b=m.behavior;const auto &h=m.hardware;
    if(!b.initialized) {b.wasCharging=h.power.charging;b.wasNetwork=m.network.connected;b.initialized=true;}
    if(b.wasCharging!=h.power.charging) {react(m,BehaviorEvent::Charging);b.wasCharging=h.power.charging;}
    if(b.wasNetwork!=m.network.connected) {react(m,m.network.connected?BehaviorEvent::NetworkUp:BehaviorEvent::NetworkDown);b.wasNetwork=m.network.connected;}
    if(h.motion.valid) {
        const bool lifted=std::fabs(h.motion.gx)+std::fabs(h.motion.gy)>90;
        if(lifted && !b.wasLifted) react(m,BehaviorEvent::Pickup);
        b.wasLifted=lifted;
        if(std::fabs(h.motion.x)+std::fabs(h.motion.y)+std::fabs(h.motion.z)>3.3f) {
            // A shaken event badge throws pumpkins; Jim can set it off hands-free.
            if(eventBadge(m) && m.page==Page::Home) {if(!badgeBursting(m)) badgeTap(m);}
            else react(m,BehaviorEvent::Shake);
        }
    }
    // With nobody touching it, the badge peeks every 20 seconds to catch the
    // eye of people walking past. These pumpkins are not counted as popped.
    if(eventBadge(m) && m.page==Page::Home && !m.sleeping && uint32_t(m.now-m.lastInput)>=20000 &&
       (!b.burstSeed || uint32_t(m.now-b.burstAt)>=20000)) badgeBurst(m,BurstKind::Peek,false);
    if(int32_t(m.now-b.until)>=0) {b.expression=Expression::Curious;snprintf(b.caption,sizeof(b.caption),"OFFLINE TOOLS, ALWAYS READY");}
    if(int32_t(m.now-b.nextBlink)>=0) {b.blinkUntil=m.now+120;b.nextBlink=m.now+2800+behaviorRandom(b)%3000;}
    if(int32_t(m.now-b.nextLook)>=0) {b.lookX=int(behaviorRandom(b)%11)-5;b.lookY=int(behaviorRandom(b)%5)-2;b.nextLook=m.now+900+behaviorRandom(b)%2200;}
    tickPatch(m);
    // Left alone for 45 s, an event badge goes back to Petey's face: it is
    // what draws people in, and it never leaves Settings open on the chest.
    if(eventBadge(m) && m.page!=Page::Home && uint32_t(m.now-m.lastInput)>=45000 &&
       !(m.page==Page::Patch && m.patch.phase==PatchPhase::Playing)) m.page=Page::Home;
}
enum class Route : uint8_t { Reflex, LocalSkill, Local AI, Unavailable, Suppressed };
struct Routing {Route route=Route::LocalSkill;AssistantCommand::Result command;bool handled=false;};
inline Route routeAction(Action) {return Route::Reflex;}
inline const char *interactionLabel(Interaction state) {
    switch(state) {case Interaction::Listening:return "Listening";case Interaction::LocalProcessing:return "Local processing";
    case Interaction::AskingLocalAi:return "Asking Local AI";case Interaction::Speaking:return "Speaking";case Interaction::Reply:return "Reply";
    case Interaction::Failed:return "Local AI unavailable";default:return "Local tools ready";}
}
inline void localAnswer(Model &m,const char *answer) {
    snprintf(m.interaction.answer,sizeof(m.interaction.answer),"%s",answer);m.interaction.state=Interaction::Reply;react(m,BehaviorEvent::Success);
}
inline bool normalize(const char *input,char (&out)[192]) {
    if(!input || strlen(input)>=sizeof(out)) return false;
    unsigned n=0;bool space=false;
    for(const unsigned char *p=reinterpret_cast<const unsigned char*>(input);*p;++p) {
        if(*p<32 || *p>126) return false;
        if(*p==' ') {space=n>0;continue;}
        if(space) out[n++]=' ';space=false;out[n++]=char(std::tolower(*p));
    }
    out[n]=0;return n>0;
}
// Route known grammar before any network work. Original PCM remains owned by the
// caller; this function only borrows text and cannot destroy a recording.
// normalize() without the lower-casing, so a task keeps the capitals it was
// typed with. Its spacing, and so every offset, matches normalize()'s.
inline bool tidy(const char *input,char (&out)[192]) {
    if(!normalize(input,out)) return false;
    unsigned n=0;bool space=false;
    for(const unsigned char *p=reinterpret_cast<const unsigned char*>(input);*p;++p) {
        if(*p==' ') {space=n>0;continue;}
        if(space) out[n++]=' ';space=false;out[n++]=char(*p);
    }
    out[n]=0;return true;
}
inline constexpr unsigned taskSlots=sizeof(UtilityState::notes)/sizeof(Note);
// "3" or "12" as a slot index, or -1.
inline int taskNumber(const char *s) {
    char *end=nullptr;const long n=strtol(s,&end,10);
    return end!=s && !*end && n>=1 && n<=long(taskSlots)?int(n-1):-1;
}
// The task a phrase names: its number, or the task whose text contains it.
// An open task wins over a finished one; two open matches are -2, ambiguous.
inline int findTask(const Model &m,const char *s) {
    const int n=taskNumber(s);if(n>=0) return m.utilities.notes[n].used?n:-1;
    int found=-1;
    for(unsigned i=0;i<taskSlots;++i) {
        const auto &t=m.utilities.notes[i];char text[192];
        if(!t.used || !normalize(t.text,text) || !strstr(text,s)) continue;
        if(found>=0 && !t.done && !m.utilities.notes[found].done) return -2;
        if(found<0 || (m.utilities.notes[found].done && !t.done)) found=int(i);
    }
    return found;
}
inline void finishTask(Model &m,unsigned i) {
    auto &n=m.utilities.notes[i];if(!n.used || n.done) return;
    n.done=true;unsigned open=0;for(const auto &t:m.utilities.notes) open+=t.used && !t.done;
    if(m.settings.mode==Mode::Desk) companionReact(m,open?DeskMood::Happy:DeskMood::Delighted,open?"Nice! One down.":"All done! Your list is clear.",open?3000:4500);
}
// Tasks by voice or keyboard: add, list, finish, remove, clear.
inline bool taskCommand(Model &m,const char *text,const char *original) {
    static const char *const adds[]={"add task ","add note ","note ","task ","todo ","to do "};
    const char *item=nullptr;char phrase[192]="";
    for(const char *prefix:adds) if(!strncmp(text,prefix,strlen(prefix))) {item=original+strlen(prefix);break;}
    // "add buy solder to my list"
    const size_t length=strlen(text);
    for(const char *tail:{" to my list"," to the list"," to my tasks"," on my list"})
        if(!item && (!strncmp(text,"add ",4) || !strncmp(text,"put ",4)) && length>4+strlen(tail) && !strcmp(text+length-strlen(tail),tail)) {
            snprintf(phrase,sizeof(phrase),"%.*s",int(length-4-strlen(tail)),original+4);item=phrase;
        }
    if(item) {
        if(!item[0] || strlen(item)>64) {localAnswer(m,"Tasks need 1 to 64 characters.");return true;}
        for(auto &n:m.utilities.notes) if(!n.used) {
            n={};n.used=true;snprintf(n.text,sizeof(n.text),"%s",item);
            localAnswer(m,m.durableReady?"Added to your list.":"Added. Insert an SD card to keep it after a restart.");return true;
        }
        localAnswer(m,"Your list is full. Clear some finished tasks first.");return true;
    }
    if(!strcmp(text,"what's on my list") || !strcmp(text,"what is on my list") || !strcmp(text,"read my list") ||
       !strcmp(text,"list tasks") || !strcmp(text,"my list") || !strcmp(text,"list notes")) {
        char answer[769];unsigned open=0;size_t used=0;answer[0]=0;
        for(const auto &n:m.utilities.notes) if(n.used && !n.done) {
            used+=snprintf(answer+used,sizeof(answer)-used,"%s%s",open?"; ":"",n.text);++open;if(used>=sizeof(answer)) break;
        }
        char reply[769];
        if(!open) snprintf(reply,sizeof(reply),"%s",std::any_of(std::begin(m.utilities.notes),std::end(m.utilities.notes),[](const Note &n) {return n.used && n.done;})?"Everything on your list is done.":"Your list is empty.");
        else if(open==1) snprintf(reply,sizeof(reply),"Just one thing: %s.",answer);
        else snprintf(reply,sizeof(reply),"%u things: %s.",open,answer);
        localAnswer(m,reply);return true;
    }
    if(!strcmp(text,"clear completed notes") || !strcmp(text,"clear completed tasks") || !strcmp(text,"clear done") ||
       !strcmp(text,"clear completed") || !strcmp(text,"clear done tasks")) {
        for(auto &n:m.utilities.notes) if(n.used && n.done) n={};
        localAnswer(m,"Finished tasks cleared.");return true;
    }
    const char *target=nullptr;bool remove=false;
    for(const char *prefix:{"delete note ","delete task ","remove task ","remove note "}) if(!strncmp(text,prefix,strlen(prefix))) {target=text+strlen(prefix);remove=true;}
    for(const char *prefix:{"done ","finished ","check off ","complete "}) if(!target && !strncmp(text,prefix,strlen(prefix))) target=text+strlen(prefix);
    // "mark solder done", "mark 2 as done"
    if(!target && !strncmp(text,"mark ",5)) for(const char *tail:{" as done"," done"," complete"})
        if(length>5+strlen(tail) && !strcmp(text+length-strlen(tail),tail)) {snprintf(phrase,sizeof(phrase),"%.*s",int(length-5-strlen(tail)),text+5);target=phrase;break;}
    if(!target) return false;
    const int i=target[0]?findTask(m,target):-1;
    if(i==-2) {localAnswer(m,"More than one task matches. Try its number.");return true;}
    if(i<0) {localAnswer(m,"I couldn't find that task.");return true;}
    if(remove) {m.utilities.notes[i]={};localAnswer(m,"Task removed.");return true;}
    if(m.utilities.notes[i].done) {localAnswer(m,"That one's already done.");return true;}
    finishTask(m,unsigned(i));
    snprintf(m.interaction.answer,sizeof(m.interaction.answer),"Done: %s",m.utilities.notes[i].text);m.interaction.state=Interaction::Reply;
    return true;
}
inline Routing routeText(Model &m,const char *input,bool localAiAvailable) {
    char text[192],original[192];Routing result;
    if(!normalize(input,text) || !tidy(input,original)) {result.handled=true;localAnswer(m,"Please use a shorter command.");return result;}
    m.interaction.state=Interaction::LocalProcessing;m.interaction.started=m.now;m.interaction.externalVoice=false;m.interaction.deferred=false;
    result.command=AssistantCommand::parse(text);
    if(m.settings.mode==Mode::Badge && !AssistantCommand::publicAllowed(result.command.kind) && strcmp(text,"who are you") && strcmp(text,"play")) {
        result.route=Route::Suppressed;result.handled=true;m.interaction={};return result;
    }
    if(result.command.kind!=AssistantCommand::Unknown) return result;
    result.handled=true;
    if(!strcmp(text,"who are you") || !strcmp(text,"what is petey")) localAnswer(m,"I'm Petey: Portable Display, your SOIT desk companion. My tools work offline.");
    else if(!strcmp(text,"what can you do") || !strcmp(text,"tools")) localAnswer(m,"Timers, stopwatch, reminders, notes, calculations, network checks and local project facts. Try: calculate 12 * 8.");
    else if(!strcmp(text,"homelab topology")) localAnswer(m,"The dashboard tracks Proxmox, guests, NAS, LAN, services and backups. Your exact host names and topology have not been configured.");
    else if(!strncmp(text,"project ",8)) {
        for(const auto &project:projects) {char name[192];if(normalize(project.name,name) && !strcmp(text+8,name)) {localAnswer(m,project.description);return result;}}
        localAnswer(m,"Local projects: Gladiator, Nightrider, Frank -> Petey, Connected things, Make it work.");
    }
    else if(playText(m,text)) {react(m,BehaviorEvent::Kid);localAnswer(m,m.play.prompt);}
    else if(!strcmp(text,"resume reminders")) {for(auto &r:m.utilities.reminders) if(r.used && r.paused && !r.done) {r.paused=false;r.at=m.now;if(m.unixTime) r.dueUnix=m.unixTime+(r.delay+999)/1000;}localAnswer(m,"Paused reminders resumed.");}
    else if(!strcmp(text,"mute") || !strcmp(text,"unmute")) {m.settings.muted=!strcmp(text,"mute");localAnswer(m,m.settings.muted?"Sound off":"Sound on");}
    else if(!strncmp(text,"brightness ",11)) {
        char *end=nullptr;long value=strtol(text+11,&end,10);
        if(!*end && value>=10 && value<=100) {m.settings.deskBrightness=uint8_t(value);localAnswer(m,"Brightness updated");}
        else localAnswer(m,"Use brightness 10 through 100.");
    } else if(!strncmp(text,"calculate ",10)) {
        char *end=nullptr;const double a=strtod(text+10,&end);const char *afterA=end;
        while(*end==' ') ++end;const char op=*end;if(*end) ++end;const char *startB=end;const double b=strtod(startB,&end);while(*end==' ') ++end;
        double v=0;bool valid=afterA!=text+10 && end!=startB && *startB && !*end && std::isfinite(a) && std::isfinite(b);
        if(op=='+') v=a+b;else if(op=='-') v=a-b;else if(op=='*') v=a*b;else if(op=='/' && b!=0) v=a/b;else valid=false;
        char answer[100];if(valid && std::isfinite(v)) snprintf(answer,sizeof(answer),"%.10g",v);else snprintf(answer,sizeof(answer),"Use calculate NUMBER +, -, *, / NUMBER. No division by zero.");localAnswer(m,answer);
    } else if(!strncmp(text,"shortcut ",9)) {
        if((text[9]!='1' && text[9]!='2') || text[10]!=' ' || !text[11] || strlen(text+11)>64 || strstr(text+11,"shortcut")) {localAnswer(m,"Use shortcut 1 or 2 followed by a local command (64 characters).");return result;}
        // Only a grammar already implemented locally may become a shortcut.
        const char *c=text+11;
        if(AssistantCommand::parse(c).kind==AssistantCommand::Unknown && strncmp(c,"calculate ",10) && strncmp(c,"remind ",7) && strcmp(c,"who are you") && strcmp(c,"mute") && strcmp(c,"unmute")) {localAnswer(m,"Choose a known local command for the shortcut.");return result;}
        snprintf(m.settings.shortcuts[text[9]-'1'],65,"%s",c);localAnswer(m,"Shortcut saved.");
    } else if(!strncmp(text,"run shortcut ",13)) {
        if(strlen(text)!=14 || (text[13]!='1' && text[13]!='2')) {localAnswer(m,"Use run shortcut 1 or 2.");return result;}
        const char *command=m.settings.shortcuts[text[13]-'1'];
        if(strstr(command,"shortcut")) {localAnswer(m,"Invalid shortcut.");return result;}
        return routeText(m,command,false);
    } else if(taskCommand(m,text,original)) {
    } else if(!strncmp(text,"cancel reminder ",16)) {
        if(strlen(text)!=17 || text[16]<'1' || text[16]>'4') {localAnswer(m,"Use cancel reminder 1 through 4.");return result;}
        m.utilities.reminders[text[16]-'1']={};localAnswer(m,"Reminder removed.");
    } else if(!strncmp(text,"alarm ",6)) {
        if(strlen(text)!=15 || text[8]!=':' || strcmp(text+11," utc") || text[6]<'0' || text[6]>'9' || text[7]<'0' || text[7]>'9' || text[9]<'0' || text[9]>'9' || text[10]<'0' || text[10]>'9') {localAnswer(m,"Use alarm HH:MM UTC with a synchronized clock.");return result;}
        const unsigned hour=(text[6]-'0')*10+text[7]-'0',minute=(text[9]-'0')*10+text[10]-'0';
        if(hour>23 || minute>59 || !m.unixTime) {localAnswer(m,"Use alarm HH:MM UTC with a synchronized clock.");return result;}
        for(auto &r:m.utilities.reminders) if(!r.used || r.done) {
            r={};r.used=true;r.dueUnix=m.unixTime/86400*86400+hour*3600+minute*60;if(r.dueUnix<=m.unixTime) r.dueUnix+=86400;
            snprintf(r.text,sizeof(r.text),"Alarm %02u:%02u UTC",hour,minute);localAnswer(m,"One-shot UTC alarm set.");return result;
        }
        localAnswer(m,"All four reminder and alarm slots are full.");
    } else if(!strncmp(text,"remind ",7)) {
        // "remind five minutes to stretch", "remind me in five minutes to
        // stretch", or "remind me to stretch in five minutes".
        char *spec=text+7;if(!strncmp(spec,"me ",3)) spec+=3;
        uint32_t seconds=0;const char *what=nullptr;
        if(!strncmp(spec,"to ",3)) {
            char *in=nullptr;for(char *at=strstr(spec," in ");at;at=strstr(at+1," in ")) in=at;
            if(in) {*in=0;seconds=AssistantCommand::duration(in+4);what=spec+3;}
        } else {
            if(!strncmp(spec,"in ",3)) spec+=3;
            char *separator=strstr(spec," to ");
            if(separator) {*separator=0;seconds=AssistantCommand::duration(spec);what=separator+4;}
        }
        if(!seconds || !what || !what[0] || strlen(what)>64) {localAnswer(m,"Try remind me in five minutes to stretch (up to 24 hours).");return result;}
        // Keep the reminder's words as they were typed.
        const char *words=original+(what-text);
        for(auto &r:m.utilities.reminders) if(!r.used || r.done) {r={};r.used=true;r.at=m.now;r.delay=seconds*1000;r.dueUnix=m.unixTime?m.unixTime+seconds:0;snprintf(r.text,sizeof(r.text),"%.*s",int(strlen(what)),words);localAnswer(m,"Reminder set.");return result;}
        localAnswer(m,"All four reminder slots are full.");
    } else {
        for(unsigned i=0;i<m.library.count && i<8;++i) if(!strcmp(text,m.library.facts[i].question)) {localAnswer(m,m.library.facts[i].answer);return result;}
        result.route=localAiAvailable?Route::Local AI:Route::Unavailable;
        m.interaction.state=localAiAvailable?Interaction::AskingLocalAi:Interaction::Failed;
        ++m.interaction.generation;
        snprintf(m.interaction.answer,sizeof(m.interaction.answer),"%s",localAiAvailable?"Let me ask Local AI. Your desk tools are still ready.":"That needs Local AI. Local tools are still ready.");
    }
    return result;
}
inline void tickUtilities(Model &m) {
    m.notifications.expire(m.now,m.unixTime);
    for(auto &r:m.utilities.reminders) if(r.used && !r.done && !r.paused && (r.delay?uint32_t(m.now-r.at)>=r.delay:r.dueUnix?m.unixTime && m.unixTime>=r.dueUnix:true)) {
        r.done=true;
        // Reminder state persists across pages; private text is never put in the badge notice.
        if(m.settings.mode==Mode::Desk) {
            snprintf(m.notice,sizeof(m.notice),"Reminder: %s",r.text);m.noticeAt=m.now;react(m,BehaviorEvent::Success);
            char line[112];snprintf(line,sizeof(line),"Reminder: %s",r.text);companionReact(m,DeskMood::Surprised,line,12000);
        }
    }
    if(!m.interaction.externalVoice && m.interaction.state==Interaction::AskingLocalAi && m.interaction.expired(m.now)) {
        m.interaction.state=Interaction::Failed;snprintf(m.interaction.answer,sizeof(m.interaction.answer),"Local AI is taking too long. Your local tools are ready.");
    }
}
}
