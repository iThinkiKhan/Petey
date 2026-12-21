#include "services/Ota.h"
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <esp_ota_ops.h>
namespace petey {
namespace {
const char *errorText(ota_error_t error) {
    switch(error) {
        case OTA_AUTH_ERROR: return "wrong update password";
        case OTA_BEGIN_ERROR: return "no room in the spare slot";
        case OTA_CONNECT_ERROR: return "workstation connection refused";
        case OTA_RECEIVE_ERROR: return "transfer interrupted";
        case OTA_END_ERROR: return "image failed verification";
    }
    return "unknown error";
}
}
void Ota::phase(OtaPhase next,const char *message,uint32_t now) {
    current.phase=next;current.changedAt=now;
    snprintf(current.message,sizeof(current.message),"%s",message);
    notify();
}
void Ota::begin(const char *hostname,const char *password,void *ctx,OtaObserver obs) {
    context=ctx;observer=obs;
    snprintf(current.host,sizeof(current.host),"%s",hostname && hostname[0]?hostname:"petey");
    // Which slot is running says whether the last update actually took. Both
    // are 6 MiB, so this is the only way to tell them apart from the outside.
    if(const esp_partition_t *running=esp_ota_get_running_partition())
        snprintf(current.slot,sizeof(current.slot),"%s",running->label);
    hasPassword=password && password[0];
    if(!hasPassword) {
        current.gate=OtaGate::NoPassword;
        snprintf(current.message,sizeof(current.message),"%s",otaGateText(current.gate));
        return;
    }
    ArduinoOTA.setHostname(current.host);
    ArduinoOTA.setPassword(password);
    ArduinoOTA.setPort(3232);
    ArduinoOTA.setRebootOnSuccess(true);
    ArduinoOTA.onStart([this]{
        current.percent=0;++current.attempts;
        phase(OtaPhase::Receiving,ArduinoOTA.getCommand()==U_FLASH?"Receiving firmware":"Receiving filesystem",millis());
        Serial.println("OTA: transfer started. Keep power on.");
    });
    ArduinoOTA.onProgress([this](unsigned progress,unsigned total){
        const uint8_t percent=total?uint8_t((uint64_t(progress)*100)/total):0;
        if(percent==current.percent) return;
        current.percent=percent;current.changedAt=millis();
        notify();
    });
    ArduinoOTA.onEnd([this]{
        current.percent=100;
        phase(OtaPhase::Applying,"Image verified",millis());
        Serial.println("OTA: image verified. Restarting into the new slot.");
    });
    ArduinoOTA.onError([this](ota_error_t error){
        // Only the first error of an attempt explains anything: a refused
        // connection is followed by an abort reported as failed verification.
        if(current.phase==OtaPhase::Failed) {
            Serial.printf("OTA: also reported %s.\n",errorText(error));return;
        }
        phase(OtaPhase::Failed,errorText(error),millis());
        Serial.printf("OTA: failed, %s. The running image is untouched.\n",errorText(error));
    });
    installed=true;
}
void Ota::tick(const OtaConditions &conditions,uint32_t now) {
    if(!installed) return;
    const OtaGate gate=otaGate(conditions);
    if(gate!=current.gate) {
        current.gate=gate;current.changedAt=now;
        // A failed attempt stays on the page until something else happens, so
        // the reason is still readable after walking back to the desk.
        if(current.phase!=OtaPhase::Failed) snprintf(current.message,sizeof(current.message),"%s",otaGateText(gate));
        notify();
    }
    const bool want=gate==OtaGate::Armed;
    if(want!=armed) {
        if(want) {ArduinoOTA.begin();Serial.printf("OTA: listening as %s.local:3232\n",current.host);}
        else {ArduinoOTA.end();Serial.printf("OTA: port closed, %s\n",otaGateText(gate));}
        armed=want;
    }
    if(armed) ArduinoOTA.handle();
}
}
