#pragma once
#include "core/Model.h"
#include "core/Action.h"
#include "services/I2cBus.h"
#include "services/Display.h"
#include "services/Peripherals.h"
#include "services/Network.h"
#include "services/Camera.h"
#include "services/Ble.h"
#include "services/Voice.h"
#include "services/SettingsStore.h"
#include "ui/Ui.h"
#include "services/LocalAi.h"
#include "services/StorageService.h"
#include "core/InteractionPipeline.h"
#include "services/Ota.h"
#include "services/SfxTransfer.h"
namespace petey {
class App {
public:
    void begin();void tick();
private:
    Model m;I2cBus bus;Display display;Peripherals hardware;Network network;Camera camera;Ble ble;Voice voice;
    SettingsStore preferences;Ui ui;
    Local AI local_ai;Ota ota;SfxTransfer sfxTransfer;
    uint32_t notificationRevision=0;
    StorageService storage;bool storageStarted=false;uint32_t cacheAt=0,cacheRevision=0;LabState cachedLab;
    StorageSnapshot storageResult;
    bool storageLoaded=false,durableDirty=false,settingsTouched=false,durableBlocked=false;
    uint32_t voiceCompleted=0;
    // The Local AI request whose answer should be spoken: one asked out loud.
    uint32_t speakGeneration=0;
    uint32_t durableRevision=0,durableAt=0;
    Action actions[12];unsigned head=0,tail=0;
    bool ready=false,settingsDirty=false;uint32_t saveAt=0,lastResult=0,lastClock=0,loops=0;
    char serialLine[192]={};unsigned serialUsed=0;bool serialOverflow=false;
    uint32_t batteryLogAt=0,batteryRows=0,batteryDrops=0;
    uint32_t tallySaved=0,tallySavedAt=0,ghostScanAt=0,scaresSeen=0;bool ghostBle=false;
    static void receive(void*,Action);
    static void receiveText(void*,const char*);
    char pendingText[192]="";
    // Runs while ArduinoOTA has the loop task blocked mid-transfer.
    static void otaChanged(void*,const OtaState&);
    void dispatch(Action);void perform(Action);void mode(Mode);void notice(const char*);void save();
    InteractionOutcome interact(const InteractionInput&,bool escalate=true);
    void command(const char*,bool escalate=true);void serial();void status();void bench(bool party);void benchFinale();
};
}
