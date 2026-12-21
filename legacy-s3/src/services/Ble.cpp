#include "services/Ble.h"
#include "services/RadioPolicy.h"
#include <NimBLEDevice.h>
// Arduino-ESP32 gives the BLE controller's reserved RAM to the heap at boot
// unless a library declares BLE in use, and NimBLE-Arduino does not. Heap
// objects then lived in that RAM until the ghost scan started the controller,
// which wrote its own data over them: the panic "assert failed:
// xQueueSemaphoreTake ... (pxQueue->uxItemSize == 0)" in the touch task's I2C
// write, twice in a row, each time right after the controller's "btdm:"
// start-up lines. This header is how Arduino's own BLE library declares it.
#include <esp32-hal-alloc-ble-mem.h>
#include <esp_heap_caps.h>
#include <algorithm>
namespace petey {
bool Ble::begin() {
    queue=xQueueCreate(1,sizeof(BleState));if(!queue) return false;
    BleState s;xQueueOverwrite(queue,&s);
    if(xTaskCreate(task,"petey-ble",5120,this,1,nullptr)!=pdPASS) {vQueueDelete(queue);queue=nullptr;return false;}
    return true;
}
void Ble::task(void *p) {static_cast<Ble*>(p)->run();}
void Ble::run() {
    BleState s;bool initialized=false;
    for(;;) {
        if(requested.load() && radio::acquire()) {
            requested=false;s.scanning=true;s.valid=false;s.total=0;s.count=0;
            strlcpy(s.message,"Listening for BLE advertisements...",sizeof(s.message));xQueueOverwrite(queue,&s);
            // The controller takes one ~31 KB block of internal RAM as it
            // starts, and asserts in ROM (then the watchdog resets the badge)
            // when it cannot have it. Refuse rather than crash.
            // It asked for 0x7800 and 0x7C00 bytes in the two asserts seen.
            constexpr size_t controllerBlock=0x7C00+256;
            const size_t largest=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
            if(!initialized && largest<controllerBlock) {
                s.scanning=false;s.available=false;
                snprintf(s.message,sizeof(s.message),"Bluetooth needs a %u byte block; %u is free.",unsigned(controllerBlock),unsigned(largest));
                xQueueOverwrite(queue,&s);radio::release();continue;
            }
            if(!initialized) initialized=NimBLEDevice::init("Petey");
            s.available=initialized;
            if(initialized) {
                auto *scan=NimBLEDevice::getScan();scan->setActiveScan(false);scan->setInterval(100);scan->setWindow(40);
                scan->setMaxResults(40);
                bool ok=scan->start(3500,false);const uint32_t started=millis();
                while(ok && scan->isScanning() && millis()-started<6000) vTaskDelay(pdMS_TO_TICKS(30));
                if(scan->isScanning()) {scan->stop();ok=false;}
                if(ok) {
                    auto results=scan->getResults();s.total=results.getCount();s.count=std::min(s.total,8u);
                    for(unsigned i=0;i<s.count;++i) {
                        const auto *d=results.getDevice(i);auto name=d->getName();
                        strlcpy(s.devices[i].name,name.empty()?"Unnamed advertiser":name.c_str(),sizeof(s.devices[i].name));
                        for(char *c=s.devices[i].name;*c;++c) if(uint8_t(*c)<32) *c='?';
                        s.devices[i].rssi=d->getRSSI();
                    }
                    s.at=millis();s.valid=true;
                    snprintf(s.message,sizeof(s.message),"%u advertisers sampled in 3.5 seconds",s.total);
                } else {
                    s.at=millis();strlcpy(s.message,"BLE scan failed. Tap to retry.",sizeof(s.message));
                }
                scan->clearResults();
                // Bluetooth stays up once started. Shutting it down after each
                // scan did return its ~60 KB, but left a small allocation in the
                // middle of the block the controller needs: every later start
                // was 12 bytes short (measured). Stacks moved to PSRAM pay for
                // keeping it.
            } else strlcpy(s.message,"BLE could not initialize",sizeof(s.message));
            s.scanning=false;radio::release();xQueueOverwrite(queue,&s);
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
}
