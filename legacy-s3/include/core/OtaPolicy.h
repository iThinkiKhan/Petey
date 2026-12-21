#pragma once
#include <stdint.h>
#include <stdio.h>
namespace petey {
// Why the Wi-Fi update port is open or shut, decided in this order. Every shut
// state names something the person holding the board can act on. An update
// that simply never arrives, with nothing on screen saying why, is the failure
// this enum exists to prevent.
enum class OtaGate : uint8_t { Armed, NoPassword, EventProfile, Offline, BatteryLow, Busy, PublicBadge };
enum class OtaPhase : uint8_t { Idle, Receiving, Applying, Failed };

// Off USB the write is paid for out of the cell. Losing power mid-transfer is
// survivable on its own, because the running slot is untouched until the new
// image verifies, but it leaves a board that needs a cable - which is the one
// thing a battery run is trying to avoid.
inline constexpr int otaMinimumBatteryPercent = 30;

struct OtaConditions {
    bool passwordSet=false,eventProfile=false,connected=false;
    bool usb=false,batteryKnown=false,busy=false;
    int batteryPercent=-1;
    bool publicBadge=false;
};

inline OtaGate otaGate(const OtaConditions &c) {
    if(!c.passwordSet) return OtaGate::NoPassword;
    if(c.publicBadge) return OtaGate::PublicBadge;
    // The event profile is a room full of strangers. A port that only ever
    // needs to be open on Jim's own network stays shut on the other one.
    if(c.eventProfile) return OtaGate::EventProfile;
    if(!c.connected) return OtaGate::Offline;
    // An unknown gauge reading is not a low one. Refusing on "unknown" would
    // make the board un-updatable exactly when its PMIC is the thing to fix.
    if(!c.usb && c.batteryKnown && c.batteryPercent>=0 && c.batteryPercent<otaMinimumBatteryPercent) return OtaGate::BatteryLow;
    if(c.busy) return OtaGate::Busy;
    return OtaGate::Armed;
}
inline bool otaArmed(const OtaConditions &c) { return otaGate(c)==OtaGate::Armed; }

inline const char *otaGateText(OtaGate gate) {
    switch(gate) {
        case OtaGate::Armed: return "Ready for a Wi-Fi update";
        case OtaGate::NoPassword: return "Set PETEY_OTA_PASSWORD in Secrets.h";
        case OtaGate::EventProfile: return "Updates stay off on the event profile";
        case OtaGate::PublicBadge: return "Updates stay off in Badge Mode";
        case OtaGate::Offline: return "Updates need Wi-Fi";
        case OtaGate::BatteryLow: return "Battery too low to update safely";
        case OtaGate::Busy: return "Finish the current request first";
    }
    return "Updates unavailable";
}

// The first error of an attempt is the one worth keeping. ArduinoOTA
// reports a refused connection and then immediately aborts the update, and
// the abort's "failed verification" says nothing about why it failed.
struct OtaState {
    OtaPhase phase=OtaPhase::Idle;
    OtaGate gate=OtaGate::NoPassword;
    uint8_t percent=0;
    uint32_t changedAt=0;
    unsigned attempts=0;
    char host[40]="petey";
    char slot[12]="?";
    char message[96]="Updates unavailable";
};

// One line for the desk diagnostics page and the serial console. A transfer in
// flight outranks the gate: by then the port is already open and what matters
// is that power stays on.
inline void otaSummary(const OtaState &s,char *out,unsigned size) {
    switch(s.phase) {
        case OtaPhase::Receiving: snprintf(out,size,"Receiving update %u%% / keep power on",s.percent);break;
        case OtaPhase::Applying: snprintf(out,size,"Update verified / restarting");break;
        case OtaPhase::Failed: snprintf(out,size,"Last attempt failed / %s",s.message);break;
        default:
            if(s.gate==OtaGate::Armed) snprintf(out,size,"Armed / %s.local:3232 / slot %s",s.host,s.slot);
            else snprintf(out,size,"Closed / %s",otaGateText(s.gate));
    }
}
}
