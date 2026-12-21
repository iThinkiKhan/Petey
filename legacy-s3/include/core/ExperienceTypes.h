#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace petey {
enum class Health : uint8_t { Unknown, Healthy, Warning, Failed };
enum class Freshness : uint8_t { Unavailable, Live, Stale };
struct Observation {
    bool received=false,cachedOnly=false;
    Health health=Health::Unknown;
    uint32_t at=0;
    uint64_t observedUnix=0;
    int percent=-1;
    char detail[72]="No observation yet";
    Freshness freshness(uint32_t now,bool connected) const {
        return !received?Freshness::Unavailable:!cachedOnly && connected && uint32_t(now-at)<15000?Freshness::Live:Freshness::Stale;
    }
};
struct LabState {
    // Fixed categories; Local AI describes health, never screen coordinates.
    static constexpr unsigned count=8;
    Observation items[count];
    uint32_t revision=0;
    bool fixture=false;
    inline static constexpr const char *names[count]={"Proxmox nodes","LXCs / VMs","Storage / NAS","Internet","LAN","Core services","Backups","Local AI"};
};
enum class Interaction : uint8_t { Idle, Listening, LocalProcessing, AskingLocalAi, Speaking, Reply, Failed };
enum class Expression : uint8_t { Curious, Happy, Concern, PickedUp, Playful, Charging };
enum class BehaviorEvent : uint8_t { Touch, Tilt, Shake, Pickup, Charging, NetworkUp, NetworkDown, Success, Error, Kid };
struct BehaviorState {
    Expression expression=Expression::Curious;
    uint8_t badgeMood=0;
    uint32_t until=0,nextBlink=2500,blinkUntil=0,nextLook=0,lastEvent=0;
    uint32_t random=0x70657465;
    bool initialized=false,wasCharging=false,wasNetwork=false,wasLifted=false;
    int lookX=0,lookY=0;
    char caption[48]="OFFLINE TOOLS, ALWAYS READY";
    // Badge celebration; a zero seed means nothing has burst yet.
    uint32_t burstAt=0,burstSeed=0;
    uint8_t burstKind=0,combo=0;
    // Taps left before the jack-in-the-box finale; zero means not yet drawn.
    uint8_t finaleIn=0;
};
// The Treats: a pumpkin to carve and a crystal ball. The carved face is a
// choice per part; tab is the part the picker shows, and carvedAt/part mark
// the last cut for its splat. lastValue/lastAt drop an accidental double tap.
struct TreatState {
    uint8_t eyes=0,nose=0,mouth=0,part=0,tab=0,fortune=0;bool dark=false;
    int16_t lastValue=-1;uint32_t lastAt=0;
    uint32_t carvedAt=0,askedAt=0,revision=0;
};
inline constexpr uint8_t carveEyes=8,carveNoses=8,carveMouths=8,fortuneCount=20;
// Visitor totals for the event badge, kept in NVS so they survive a battery
// swap. Only visitors' pumpkins count, not the idle attract bursts. The best
// game score counts for one evening: 12 hours from when it was set.
struct BadgeTally {
    uint32_t popped=0;uint16_t best=0;uint64_t bestAt=0;
    uint32_t revision=0,changedAt=0;
};
struct InteractionState {
    Interaction state=Interaction::Idle;
    bool externalVoice=false,deferred=false;
    uint32_t generation=0,started=0;
    char answer[769]="";
    bool expired(uint32_t now) const {return uint32_t(now-started)>=(deferred?120000u:15000u);}
};
// The Desk companion: Petey's face is the Desk home. A reaction (a timer
// finishing, a task ticked off, a homelab warning) holds a mood and a line
// for a few seconds; otherwise both follow what is happening now.
enum class DeskMood : uint8_t { Content, Happy, Delighted, Curious, Listening, Thinking, Speaking, Concerned, Sleepy, Surprised, Oops };
struct CompanionState {
    DeskMood mood=DeskMood::Content;
    uint32_t until=0,since=0,replyAt=0;
    char line[112]="";
    Interaction seen=Interaction::Idle;
    uint8_t labWarnings=0,labFailures=0;bool labKnown=false;
};
enum class Privacy : uint8_t { Public, Private };
struct Notification {
    char id[33]="",source[33]="",text[113]="";
    uint64_t timestamp=0,expires=0;
    uint32_t receivedAt=0,ttlMs=0;
    Health severity=Health::Unknown;
    Privacy privacy=Privacy::Private;
    bool read=false,used=false;
};
struct NotificationStore {
    Notification items[8];
    bool put(const Notification &n) {
        if(!n.id[0] || !n.source[0] || !n.text[0] || !n.timestamp || n.expires<=n.timestamp ||
           n.expires-n.timestamp>604800 || !n.ttlMs || n.ttlMs>604800000) return false;
        unsigned slot=8;
        for(unsigned i=0;i<8;++i) if(items[i].used && !strcmp(items[i].id,n.id)) {slot=i;break;}
        if(slot==8) for(unsigned i=0;i<8;++i) if(!items[i].used) {slot=i;break;}
        if(slot==8) return false; // Never silently replace an unread notification.
        bool read=items[slot].used && items[slot].read;
        items[slot]=n;items[slot].used=true;items[slot].read=n.read||read;return true;
    }
    bool visible(const Notification &n,bool badge,uint32_t now,uint64_t unixNow) const {
        return n.used && (!badge || n.privacy==Privacy::Public) && uint32_t(now-n.receivedAt)<n.ttlMs &&
            (!unixNow || unixNow<n.expires);
    }
    void expire(uint32_t now,uint64_t unixNow) {
        for(auto &n:items) if(n.used && (uint32_t(now-n.receivedAt)>=n.ttlMs || (unixNow && unixNow>=n.expires))) n={};
    }
};
struct Reminder {bool used=false,done=false,paused=false;uint32_t at=0,delay=0;uint64_t dueUnix=0;char text[65]="";};
struct Note {bool used=false,done=false;char text[65]="";};
struct UtilityState {Reminder reminders[4];Note notes[16];};
enum class StorageHealth : uint8_t { Missing, Ready, Full, Error };
struct StorageState {
    StorageHealth health=StorageHealth::Missing;
    uint64_t used=0,quota=100ull*1024*1024;
    unsigned files=0,evictions=0;
    uint32_t at=0;
    char message[64]="SD missing - built-in tools ready";
};
}
