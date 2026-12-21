#pragma once
#include "Model.h"
#include "Config.h"
#include <string.h>
namespace petey {
// Wearing the badge is a public boundary even if Desk last used home Wi-Fi.
// Keep the saved Desk selection so returning home does not change that choice.
inline bool usesEventNetwork(const Settings &s) { return s.mode==Mode::Badge || s.eventNetwork; }
inline void applyEventBuild(Settings &s) {
    if(config::eventOnly) {
        s.mode=Mode::Badge;s.eventNetwork=true;s.autoDim=true;
        if(s.badgeBrightness>50) s.badgeBrightness=50;
    }
}
inline bool privateServicesAllowed(bool badge,bool eventNetwork) { return !badge && !eventNetwork; }
inline bool eventCredentialsValid(const char *ssid,const char *password) {
    if(!ssid || !password || !ssid[0] || strlen(ssid)>32) return false;
    const size_t length=strlen(password);
    if(length>=8 && length<=63) return true;
    if(length!=64) return false;
    for(const char *p=password;*p;++p)
        if(!(*p>='0' && *p<='9') && !(*p>='a' && *p<='f') && !(*p>='A' && *p<='F')) return false;
    return true;
}
inline bool lowEventBattery(const PowerState &p) {
    return p.present && p.battery && !p.usb && p.percent>=0 && p.percent<=10;
}
inline bool badgeListeningAllowed(const Model &m) {
    return m.settings.mode==Mode::Badge && m.settings.badgeListen && !m.sleeping &&
        !lowEventBattery(m.hardware.power) && (m.page==Page::Home || m.page==Page::Moods);
}
inline uint32_t ghostScanInterval(const PowerState &p) { return p.usb?8000:20000; }

// A missing event AP should not keep the station searching all evening. Each
// finite join attempt is followed by a radio-off pause, capped at two minutes.
// Subtraction keeps both phases correct across millis() rollover.
struct EventJoinBackoff {
    static constexpr uint32_t attemptMs=15000;
    uint32_t since=0,pauseMs=30000;
    bool resting=false;
    void reset(uint32_t now) { since=now;pauseMs=30000;resting=false; }
    bool exhausted(uint32_t now) const { return !resting && uint32_t(now-since)>=attemptMs; }
    void rest(uint32_t now) { since=now;resting=true; }
    bool retryDue(uint32_t now) const { return resting && uint32_t(now-since)>=pauseMs; }
    void retry(uint32_t now) { since=now;resting=false;pauseMs=pauseMs<120000?pauseMs*2:120000; }
};
}
