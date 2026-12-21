#include "services/StorageService.h"
#include "services/FileCache.h"
#include "services/StateFiles.h"
#include "core/LabProtocol.h"
#include <Arduino.h>
#include <cerrno>
#include <memory>
namespace petey {
bool StorageService::begin() {
    requests=xQueueCreate(1,sizeof(LabState));results=xQueueCreate(1,sizeof(StorageSnapshot));saves=xQueueCreate(1,sizeof(Save));
    samples=xQueueCreate(8,sizeof(BatterySample));
    // Stack in PSRAM, to leave internal RAM for Bluetooth (see Voice::begin).
    // The card is SD, not flash, and its driver copies through DMA buffers.
    // The on-device high-water mark was only 64 bytes with a 24 KiB stack.
    // Keep 8 KiB more headroom for persisted-state parsing and SD writes.
    if(!requests || !results || !saves || !samples ||
       xTaskCreateWithCaps(task,"petey-storage",32768,this,1,nullptr,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)!=pdPASS) {
        if(requests) vQueueDelete(requests);if(results) vQueueDelete(results);if(saves) vQueueDelete(saves);
        if(samples) vQueueDelete(samples);requests=results=saves=samples=nullptr;return false;
    }
    return true;
}
bool StorageService::appendSample(const BatterySample &s) {
    // Bounded so an unattended run cannot fill the card. A minute per row makes
    // this roughly a week of samples before it stops (row lengths vary).
    struct stat st{};
    if(!stat("/sdcard/petey/battery.csv",&st) && st.st_size>=512*1024) return false;
    const bool fresh=st.st_size==0;
    FILE *f=fopen("/sdcard/petey/battery.csv","ab");if(!f) return false;
    if(fresh) fprintf(f,"uptime_s,unix,percent,millivolts,usb,charging,brightness,free_heap,mode\n");
    fprintf(f,"%lu,%llu,%d,%d,%d,%d,%u,%lu,%s\n",
        (unsigned long)s.uptimeSeconds,(unsigned long long)s.unixTime,s.percent,s.millivolts,
        s.usb?1:0,s.charging?1:0,s.brightness,(unsigned long)s.freeHeap,s.badge?"badge":"desk");
    const bool ok=!ferror(f) && !fflush(f);
    return !fclose(f) && ok;
}
void StorageService::printBattery() {
    // The run being measured is the one with no cable, so the card is where the
    // rows are. This reads them back after the cable returns.
    FILE *f=fopen("/sdcard/petey/battery.csv","rb");
    if(!f) {Serial.println("battery_csv: no rows recorded");return;}
    Serial.println("battery_csv begin");
    char line[160];unsigned rows=0;uint32_t crc=~0u;
    while(fgets(line,sizeof(line),f)) {
        const size_t size=strlen(line);
        for(size_t i=0;i<size;++i) {
            crc^=uint8_t(line[i]);
            for(unsigned bit=0;bit<8;++bit) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1)));
        }
        Serial.write(reinterpret_cast<const uint8_t*>(line),size);++rows;
        // Let native USB drain between rows; an unpaced multi-thousand-row
        // dump lost bytes on the event workstation. The CRC detects any loss.
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    const bool ok=!ferror(f);fclose(f);
    Serial.printf("battery_csv end rows=%u crc32=%08lx%s\n",rows,(unsigned long)~crc,ok?"":" (read error; rows above may be incomplete)");
}
void StorageService::task(void *p) {static_cast<StorageService*>(p)->run();}
void StorageService::run() {
    // Peripherals has already mounted SD_MMC without formatting. This worker
    // owns file IO so LVGL, I2C and audio are never blocked by card operations.
    auto snapshot=std::unique_ptr<StorageSnapshot>(new(std::nothrow) StorageSnapshot);
    auto manager=std::unique_ptr<StorageManager>(new(std::nothrow) StorageManager);
    auto bytes=std::unique_ptr<uint8_t[]>(new(std::nothrow) uint8_t[6144]);
    if(!snapshot || !manager || !bytes) {
        StorageSnapshot failure;failure.state.health=StorageHealth::Error;snprintf(failure.state.message,sizeof(failure.state.message),"Storage worker out of memory");xQueueOverwrite(results,&failure);vTaskDelete(nullptr);return;
    }
    FileCache files;
    StateFiles states;
    const bool directories=(mkdir("/sdcard/petey",0755)==0 || errno==EEXIST) && (mkdir("/sdcard/petey/cache",0755)==0 || errno==EEXIST);
    if(directories && files.directory("/sdcard/petey/cache")) manager->mount(files.backend());
    else {manager->state.health=StorageHealth::Error;snprintf(manager->state.message,sizeof(manager->state.message),"SD cache directory unavailable");}
    if((mkdir("/sdcard/petey/state",0755)==0 || errno==EEXIST) && states.begin("/sdcard/petey/state")) {
        snapshot->ready=true;snapshot->hasSaved=states.load(snapshot->saved);
        if(states.damaged()) {snapshot->ready=false;manager->state.health=StorageHealth::Error;snprintf(manager->state.message,sizeof(manager->state.message),"Saved state unreadable; records retained");}
    }
    mkdir("/sdcard/petey/library",0755);
    if(FILE *f=fopen("/sdcard/petey/library/facts.json","rb")) {
        size_t count=fread(bytes.get(),1,4097,f);const bool ok=!ferror(f);fclose(f);
        if(!ok || !decodeLibrary(bytes.get(),count,snapshot->library)) snprintf(manager->state.message,sizeof(manager->state.message),"Local library invalid; built-in facts ready");
    }
    size_t n=manager->get("c-lab.bin",bytes.get(),6144);
    if(n && parseLab(reinterpret_cast<char*>(bytes.get()),n,snapshot->cached,millis())) for(auto &o:snapshot->cached.items) {o.cachedOnly=true;o.at=millis()-15000;}
    n=manager->get("c-art.bin",bytes.get(),6144);if(n) snapshot->art.load(bytes.get(),n);
    snapshot->state=manager->state;snapshot->state.at=millis();xQueueOverwrite(results,snapshot.get());
    LabState lab;
    for(;;) {
        Save save;
        if(xQueueReceive(saves,&save,0)==pdTRUE) {
            snapshot->saveOk=snapshot->ready && states.save(save.state);snapshot->savedRevision=save.revision;
            snapshot->state=manager->state;snapshot->state.at=millis();
            if(!snapshot->saveOk) {snapshot->state.health=StorageHealth::Error;snprintf(snapshot->state.message,sizeof(snapshot->state.message),"SD save failed; previous record retained");}
            xQueueOverwrite(results,snapshot.get());
        }
        if(dumpRequested.exchange(false)) printBattery();
        BatterySample reading;
        while(xQueueReceive(samples,&reading,0)==pdTRUE) {
            if(appendSample(reading)) ++snapshot->batteryRows; else ++snapshot->batteryDrops;
            snapshot->state=manager->state;snapshot->state.at=millis();xQueueOverwrite(results,snapshot.get());
        }
        if(xQueueReceive(requests,&lab,pdMS_TO_TICKS(100))!=pdTRUE) continue;
        JsonDocument d;d["version"]=3;auto items=d["items"].to<JsonArray>();
        const char *health[]={"unknown","healthy","warning","failed"};
        for(unsigned i=0;i<8;++i) if(lab.items[i].received && !lab.items[i].cachedOnly) {
            const auto &o=lab.items[i];auto item=items.add<JsonObject>();item["id"]=i;item["health"]=health[unsigned(o.health)];item["detail"]=o.detail;
            item["age_ms"]=uint32_t(millis()-o.at);item["observed_at"]=o.observedUnix;if(o.percent>=0) item["percent"]=o.percent;
        }
        size_t size=serializeJson(d,bytes.get(),6144);if(size<6144) manager->put("c-lab.bin",bytes.get(),size);
        snapshot->state=manager->state;snapshot->state.at=millis();xQueueOverwrite(results,snapshot.get());
    }
}
}
