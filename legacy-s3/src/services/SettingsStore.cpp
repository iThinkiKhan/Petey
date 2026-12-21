#include "services/SettingsStore.h"
#include <Preferences.h>
namespace petey {
Settings SettingsStore::load() {
    Settings s;Preferences p;
    if(!p.begin("petey-v1",true)) return s;
    available=p.isKey("desk-light");
    s.mode=p.getBool("badge",false)?Mode::Badge:Mode::Desk;
    s.deskBrightness=constrain(p.getUChar("desk-light",80),10,100);
    s.badgeBrightness=constrain(p.getUChar("badge-light",50),10,100);
    s.volume=constrain(p.getUChar("volume",55),0,100);
    s.autoDim=p.getBool("auto-dim",true);s.muted=p.getBool("mute",false);s.eventNetwork=p.getBool("event-net",false);
    s.deskLandscape=p.getBool("desk-land",false);s.badgeSounds=p.getBool("badge-sfx",true);
    s.badgeVolume=constrain(p.getUChar("badge-vol",45),0,100);
    s.badgeListen=p.getBool("badge-boo",false);
    for(unsigned i=0;i<2;++i) {char key[16];snprintf(key,sizeof(key),"shortcut-%u",i);String v=p.getString(key,s.shortcuts[i]);if(v.length()<65 && v.indexOf("shortcut")<0) snprintf(s.shortcuts[i],65,"%s",v.c_str());}
    p.end();return s;
}
bool SettingsStore::save(const Settings &s) {
    Preferences p;if(!p.begin("petey-v1",false)) return false;
    bool ok=p.putBool("badge",s.mode==Mode::Badge)>0;
    ok=(p.putUChar("desk-light",s.deskBrightness)>0)&&ok;
    ok=(p.putUChar("badge-light",s.badgeBrightness)>0)&&ok;
    ok=(p.putUChar("volume",s.volume)>0)&&ok;
    ok=(p.putBool("auto-dim",s.autoDim)>0)&&ok;ok=(p.putBool("mute",s.muted)>0)&&ok;
    ok=(p.putBool("event-net",s.eventNetwork)>0)&&ok;
    ok=(p.putBool("desk-land",s.deskLandscape)>0)&&ok;
    ok=(p.putBool("badge-sfx",s.badgeSounds)>0)&&ok;
    ok=(p.putUChar("badge-vol",s.badgeVolume)>0)&&ok;
    ok=(p.putBool("badge-boo",s.badgeListen)>0)&&ok;
    for(unsigned i=0;i<2;++i) {char key[16];snprintf(key,sizeof(key),"shortcut-%u",i);ok=(p.putString(key,s.shortcuts[i])>0)&&ok;}
    p.end();return ok;
}
void SettingsStore::loadTally(BadgeTally &t) {
    Preferences p;if(!p.begin("petey-tally",true)) return;
    t.popped=p.getULong("popped",0);t.best=p.getUShort("best",0);t.bestAt=p.getULong64("best-at",0);
    p.end();
}
bool SettingsStore::saveTally(const BadgeTally &t) {
    Preferences p;if(!p.begin("petey-tally",false)) return false;
    bool ok=p.putULong("popped",t.popped)>0;
    ok=(p.putUShort("best",t.best)>0)&&ok;ok=(p.putULong64("best-at",t.bestAt)>0)&&ok;
    p.end();return ok;
}
}
