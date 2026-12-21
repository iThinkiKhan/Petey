#pragma once
#include "core/Model.h"
#include "core/LabProtocol.h"
#include "core/Experience.h"
namespace petey {
struct PersistentState {Settings settings;UtilityState utilities;PlayProgress play;};
inline PersistentState persistentSnapshot(const Model &m) {
    PersistentState s;s.settings=m.settings;s.utilities=m.utilities;s.play=m.play.progress;
    for(auto &r:s.utilities.reminders) if(r.used && !r.done && !r.dueUnix) {
        if(!r.paused) {const auto elapsed=uint32_t(m.now-r.at);r.delay=elapsed>=r.delay?0:r.delay-elapsed;}
        if(m.unixTime && !r.paused) r.dueUnix=m.unixTime+(r.delay+999)/1000;r.at=0;
    }
    return s;
}
inline void restorePersistent(Model &m,const PersistentState &s,bool restoreSettings) {
    if(restoreSettings) m.settings=s.settings;m.utilities=s.utilities;m.play.progress=s.play;++m.play.revision;
    for(auto &r:m.utilities.reminders) {r.at=m.now;r.paused=r.used && !r.done && !r.dueUnix;if(r.dueUnix) r.delay=0;}
}
inline uint32_t stateCrc(const uint8_t *data,size_t size) {
    uint32_t crc=~0u;for(size_t i=0;i<size;++i) {crc^=data[i];for(unsigned b=0;b<8;++b) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1)));}return ~crc;
}
inline size_t encodeState(const PersistentState &s,uint8_t *bytes,size_t capacity) {
    JsonDocument d;d["version"]=1;
    auto prefs=d["settings"].to<JsonObject>();prefs["badge"]=s.settings.mode==Mode::Badge;
    prefs["desk"]=s.settings.deskBrightness;prefs["public"]=s.settings.badgeBrightness;prefs["volume"]=s.settings.volume;
    prefs["dim"]=s.settings.autoDim;prefs["mute"]=s.settings.muted;prefs["event"]=s.settings.eventNetwork;
    prefs["landscape"]=s.settings.deskLandscape;prefs["sfx"]=s.settings.badgeSounds;prefs["sfx_volume"]=s.settings.badgeVolume;prefs["boo"]=s.settings.badgeListen;
    auto shortcuts=prefs["shortcuts"].to<JsonArray>();for(const auto &v:s.settings.shortcuts) shortcuts.add(v);
    auto notes=d["notes"].to<JsonArray>();for(const auto &n:s.utilities.notes) {auto row=notes.add<JsonObject>();row["used"]=n.used;row["done"]=n.done;row["text"]=n.text;}
    auto reminders=d["reminders"].to<JsonArray>();for(const auto &r:s.utilities.reminders) {
        auto row=reminders.add<JsonObject>();row["used"]=r.used;row["done"]=r.done;row["remaining_ms"]=r.delay;row["due"]=r.dueUnix;row["text"]=r.text;
    }
    auto play=d["play"].to<JsonObject>();play["rounds"]=s.play.rounds;play["stars"]=s.play.stars;play["level"]=s.play.level;
    if(measureJson(d)>=capacity) return 0;return serializeJson(d,bytes,capacity);
}
inline bool decodeState(const uint8_t *bytes,size_t size,PersistentState &out) {
    if(!bytes || !size || size>4096) return false;JsonDocument d;
    if(deserializeJson(d,bytes,size,DeserializationOption::NestingLimit(5)) || d["version"]!=1) return false;
    PersistentState s;auto p=d["settings"].as<JsonObjectConst>();
    if(!p["badge"].is<bool>() || !p["desk"].is<unsigned>() || !p["public"].is<unsigned>() || !p["volume"].is<unsigned>() ||
       p["desk"].as<unsigned>()<10 || p["desk"].as<unsigned>()>100 || p["public"].as<unsigned>()<10 || p["public"].as<unsigned>()>100 || p["volume"].as<unsigned>()>100 ||
       !p["dim"].is<bool>() || !p["mute"].is<bool>() || !p["event"].is<bool>()) return false;
    s.settings.mode=p["badge"].as<bool>()?Mode::Badge:Mode::Desk;s.settings.deskBrightness=p["desk"];s.settings.badgeBrightness=p["public"];s.settings.volume=p["volume"];
    s.settings.autoDim=p["dim"];s.settings.muted=p["mute"];s.settings.eventNetwork=p["event"];
    // Older saved cards have no orientation field; their Desk layout was portrait.
    if(!p["landscape"].isNull() && !p["landscape"].is<bool>()) return false;
    s.settings.deskLandscape=p["landscape"].is<bool>()?p["landscape"].as<bool>():false;
    // Cards saved before badge sounds existed keep the default: on.
    if(!p["sfx"].isNull() && !p["sfx"].is<bool>()) return false;
    s.settings.badgeSounds=p["sfx"].is<bool>()?p["sfx"].as<bool>():true;
    if(!p["sfx_volume"].isNull() && (!p["sfx_volume"].is<unsigned>() || p["sfx_volume"].as<unsigned>()>100)) return false;
    s.settings.badgeVolume=p["sfx_volume"].is<unsigned>()?uint8_t(p["sfx_volume"].as<unsigned>()):45;
    if(!p["boo"].isNull() && !p["boo"].is<bool>()) return false;
    s.settings.badgeListen=p["boo"].is<bool>() && p["boo"].as<bool>();
    auto shortcuts=p["shortcuts"].as<JsonArrayConst>();if(shortcuts.size()!=2) return false;
    for(unsigned i=0;i<2;++i) if(!safeText(shortcuts[i],s.settings.shortcuts[i],65) || strstr(s.settings.shortcuts[i],"shortcut")) return false;
    // Cards saved before the task list grew hold eight; the rest start empty.
    auto notes=d["notes"].as<JsonArrayConst>();auto reminders=d["reminders"].as<JsonArrayConst>();
    if((notes.size()!=8 && notes.size()!=taskSlots) || reminders.size()!=4) return false;
    for(unsigned i=0;i<notes.size();++i) {auto n=notes[i];auto &v=s.utilities.notes[i];if(!n["used"].is<bool>() || !n["done"].is<bool>() || !safeText(n["text"],v.text,65)) return false;v.used=n["used"];v.done=n["done"];if(v.used && !v.text[0]) return false;}
    for(unsigned i=0;i<4;++i) {auto r=reminders[i];auto &v=s.utilities.reminders[i];
        if(!r["used"].is<bool>() || !r["done"].is<bool>() || !r["remaining_ms"].is<uint32_t>() || r["remaining_ms"].as<uint32_t>()>86400000 ||
           !r["due"].is<uint64_t>() || r["due"].as<uint64_t>()>4102444800ull || !safeText(r["text"],v.text,65)) return false;
        v.used=r["used"];v.done=r["done"];v.delay=r["remaining_ms"];v.dueUnix=r["due"];if(v.used && !v.text[0]) return false;
    }
    auto play=d["play"].as<JsonObjectConst>();if(!play["rounds"].is<uint32_t>() || !play["stars"].is<uint32_t>() || !play["level"].is<unsigned>() || play["level"].as<unsigned>()<1 || play["level"].as<unsigned>()>3) return false;
    s.play.rounds=play["rounds"];s.play.stars=play["stars"];s.play.level=play["level"];out=s;return true;
}
inline bool decodeLibrary(const uint8_t *bytes,size_t size,LocalLibrary &out) {
    if(!bytes || !size || size>4096) return false;JsonDocument d;
    if(deserializeJson(d,bytes,size,DeserializationOption::NestingLimit(4)) || d["version"]!=1 || !d["facts"].is<JsonArray>()) return false;
    auto facts=d["facts"].as<JsonArrayConst>();if(facts.size()>8) return false;LocalLibrary next;
    for(auto row:facts) {auto &f=next.facts[next.count];char text[192];
        if(!safeText(row["question"],f.question,sizeof(f.question)) || !normalize(f.question,text) || !safeText(row["answer"],f.answer,sizeof(f.answer),true) || !f.answer[0]) return false;
        snprintf(f.question,sizeof(f.question),"%s",text);
        for(unsigned i=0;i<next.count;++i) if(!strcmp(next.facts[i].question,f.question)) return false;++next.count;
    }
    out=next;return true;
}
}
