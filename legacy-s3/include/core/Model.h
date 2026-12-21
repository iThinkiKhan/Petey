#pragma once
#include <stdint.h>
#include <stddef.h>
#include "TimerBank.h"
#include "ExperienceTypes.h"
#include "PlayTypes.h"
#include "OtaPolicy.h"
#include "Patch.h"
#include "SoundCues.h"
#include "Gladiator.h"

namespace petey {
enum class Mode : uint8_t { Desk, Badge };
enum class Page : uint8_t { Home, Timers, Radio, Projects, Settings, Voice, Website, Moods, System, Utilities, Play, Patch,
                            Treats, Carve, Crystal, Tasks, Gladiator, Camera };
inline constexpr Page lastPage=Page::Camera;
enum class VoiceState : uint8_t { Disabled, Idle, Listening, Processing, Speaking, Reply, Error, Routing, LocalProcessing, Recognizing };
inline bool voiceBusy(VoiceState state) {return state==VoiceState::Listening || state==VoiceState::Processing || state==VoiceState::Speaking || state==VoiceState::Routing || state==VoiceState::LocalProcessing || state==VoiceState::Recognizing;}
struct PowerState {
    bool present=false, battery=false, usb=false, charging=false;
    int percent=-1, millivolts=0;
    bool buttonOffReady=false;
};
struct MotionState { bool present=false, valid=false; float x=0,y=0,z=0,gx=0,gy=0,gz=0; uint32_t at=0; };
struct HardwareState {
    PowerState power;
    MotionState motion;
    bool rtc=false, rtcValid=false, sd=false;
    uint32_t sdMegabytes=0;
};
struct AccessPoint { char ssid[33]=""; int rssi=-100,channel=0; bool secure=false; };
struct TelemetryState {
    bool received=false, ports=false, robotAvailable=false;
    uint32_t at=0;
    int up=0,total=0;
    float cpu=0,voltage=0;
    bool robotOnline=false;
    char robot[24]="";
};
struct NetworkState {
    bool configured=false,connected=false,scanning=false,scanValid=false,probeRunning=false;
    int rssi=-100,channel=0;
    char ssid[33]="",ip[16]="--",gateway[16]="--",dns[16]="--",mask[16]="--";
    char message[64]="Offline tools ready",probe[80]="Run a gateway / DNS check";
    AccessPoint aps[12];
    unsigned count=0;
    uint32_t scanAt=0;
    GladiatorState gladiator;
    char gladiatorIp[16]="";
    TelemetryState telemetry;
    LabState lab;
    NotificationStore notifications;
};
struct BleDevice { char name[33]=""; int rssi=-100; };
struct BleState {
    bool available=false,scanning=false,valid=false;
    unsigned total=0,count=0; uint32_t at=0;
    BleDevice devices[8];
    char message[64]="Tap BLE to sample advertisements";
};
struct VoiceSnapshot {
    VoiceState state=VoiceState::Disabled;
    bool audio=false,configured=false,offline=false,localTranscript=false;
    unsigned rms=0,samples=0;
    uint32_t generation=0,result=0;
    char message[96]="Local voice bridge not configured";
    char transcript[192]="",answer[769]="";
};
struct Settings {
    Mode mode=Mode::Desk;
    uint8_t deskBrightness=80,badgeBrightness=50,volume=55;
    bool autoDim=true,muted=false,eventNetwork=false,deskLandscape=false;
    // Event badge effects. Separate from Desk mute: a quiet desk and a noisy
    // trunk-or-treat are both the normal case.
    bool badgeSounds=true;
    // Its own level: the Desk voice needs the loud end of the codec to be heard
    // at all, where pops and cackles at that level are too much at a badge.
    uint8_t badgeVolume=45;
    // Listening for a shouted BOO. Off unless Jim turns it on: it opens the
    // microphone on a public badge, if only to measure how loud it is.
    bool badgeListen=false;
    char shortcuts[2][65]={"set timer five minutes","who are you"};
};
struct Model {
    Settings settings;
    Page page=Page::Home;
    TimerBank timers;
    Stopwatch stopwatch;
    HardwareState hardware;
    NetworkState network;
    struct CameraFrame {const uint16_t *pixels=nullptr;uint32_t at=0,sequence=0,frames=0,dropped=0,errors=0,decodeMs=0,attempts=0;int http=0;bool available=false,workInternal=false;uint8_t decoder=0;} camera; // decoder: 0 TJpgDec, 1 JPEGDEC (self-checked)
    BleState ble;
    VoiceSnapshot voice;
    BehaviorState behavior;
    CompanionState companion;
    BadgeTally tally;
    PatchState patch;
    TreatState treats;
    SoundCues cues;
    InteractionState interaction;
    NotificationStore notifications;
    UtilityState utilities;
    PlayState play;
    LocalLibrary library;
    bool durableReady=false,durableSaved=false;
    StorageState storage;
    OtaState ota;
    uint64_t unixTime=0;
    uint32_t now=0,freeHeap=0,freePsram=0,lastInput=0;
    uint8_t brightness=80;
    bool sleeping=false,displayReady=false,touchReady=false;
    unsigned selectedProject=0;
    char clock[16]="--:--",date[40]="Time will sync when connected";
    // Local wall-clock hour and minute, or -1 until the clock is known.
    int8_t hour=-1,minute=-1;
    char notice[112]="";
    uint32_t noticeAt=0;
};
inline bool telemetryFresh(const Model &m) {
    return m.network.connected && m.network.telemetry.received &&
        uint32_t(m.now-m.network.telemetry.at)<15000;
}
inline bool deskOnly(Page page) { return page==Page::Timers || page==Page::Voice || page==Page::System || page==Page::Utilities || page==Page::Tasks; }
inline uint8_t targetBrightness(const Model &m) {
    unsigned level=m.settings.mode==Mode::Desk?m.settings.deskBrightness:m.settings.badgeBrightness;
    const auto &p=m.hardware.power;
    if(p.present && p.battery && !p.usb && p.percent>=0 && p.percent<=10 && level>20) level=20;
    const uint32_t idle=m.now-m.lastInput;
    // A wearable stays visible at low brightness. Desk timers keep counting with the screen off.
    if(m.settings.autoDim && !voiceBusy(m.voice.state) && !(m.settings.mode==Mode::Desk && m.timers.alerts)) {
        if(idle>=180000 && m.settings.mode==Mode::Desk) return 0;
        if(idle>=45000 && level>12) level=12;
    }
    return uint8_t(level);
}
}
