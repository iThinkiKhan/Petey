#pragma once
#include "core/Storage.h"
#include "core/PersistentState.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <atomic>
namespace petey {
// One row of a battery run. The cable that carries the serial console is
// the same cable whose absence is being measured, so these go to the card.
struct BatterySample {
    uint32_t uptimeSeconds=0,freeHeap=0;uint64_t unixTime=0;
    int percent=-1,millivolts=0;
    uint8_t brightness=0;bool usb=false,charging=false,badge=false;
};
struct StorageSnapshot {uint32_t batteryRows=0,batteryDrops=0;StorageState state;LabState cached;AssetTile art;PersistentState saved;LocalLibrary library;bool ready=false,hasSaved=false,saveOk=false;uint32_t savedRevision=0;};
class StorageService {
public:
    bool begin();
    void cache(const LabState &lab) {if(requests) xQueueOverwrite(requests,&lab);}
    void persist(const PersistentState &state,uint32_t revision) {if(saves) {Save request{state,revision};xQueueOverwrite(saves,&request);}}
    // Dropped rather than queued if the card is busy: a missing row costs a
    // gap in a curve, a blocked UI task costs the thing being measured.
    void sample(const BatterySample &s) {if(samples) xQueueSend(samples,&s,0);}
    // Printed by the worker that owns the card, not from the UI task.
    void dumpBattery() {dumpRequested=true;}
    bool take(StorageSnapshot &s) {return results && xQueueReceive(results,&s,0)==pdTRUE;}
private:
    struct Save {PersistentState state;uint32_t revision;};
    QueueHandle_t requests=nullptr,results=nullptr,saves=nullptr,samples=nullptr;
    bool appendSample(const BatterySample &s);
    void printBattery();
    std::atomic<bool> dumpRequested{false};
    static void task(void*);void run();
};
}
