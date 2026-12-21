#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include <new>
#include <cstdio>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/DesktopUi.h"
#include "services/AssistantRuntime.h"
#include "services/PilotService.h"
#include "services/RingCameraService.h"
#include "services/LabService.h"
#include "services/SystemVitals.h"
#include "services/BatteryMonitor.h"
#include "driver/i2c_master.h"
#include "ui/Theme.h"

extern "C" bsp_display_cfg_t desktop_board_config(void);
extern "C" void petey_lv_hot_alloc(bool on);
extern "C" void petey_lv_small_alloc(bool on);
// Log every device answering on the board's I2C bus (touch, audio codecs and
// anything Jim adds to the header), so new sensors show up in the boot log.
static void scanI2c() {
    i2c_master_bus_handle_t bus=bsp_i2c_get_handle();
    if(!bus) {ESP_LOGW("petey","I2C scan: bus not initialised");return;}
    char found[160];size_t at=0;found[0]=0;
    for(uint16_t address=0x08;address<0x78;++address)
        if(i2c_master_probe(bus,address,20)==ESP_OK && at<sizeof(found)-6) at+=size_t(std::snprintf(found+at,sizeof(found)-at,"%s0x%02X",at?" ":"",address));
    ESP_LOGI("petey","I2C devices: %s",at?found:"none");
}
extern "C" void app_main() {
    esp_chip_info_t chip{};esp_chip_info(&chip);
    ESP_LOGI("petey", "Desktop Assistant V2; P4 revision %d; hosted Wi-Fi and LAN voice",chip.revision);
    auto cfg=desktop_board_config();
    // Board configuration maps each GT911 contact to the rotated display.
    auto *display=bsp_display_start_with_config(&cfg);
    if(!display) {ESP_LOGE("petey","Display start failed");return;}
    // Model holds the lab map (~10 KB); keep it in PSRAM, not internal SRAM.
    auto &model=*new(heap_caps_malloc(sizeof(desktop::Model),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)) desktop::Model;
    static desktop::DesktopUi ui;
    static desktop::AssistantRuntime assistant;
    if(bsp_display_lock(1000)!=ESP_OK) {ESP_LOGE("petey","Display lock failed");return;}
    static desktop::PilotService pilot(assistant.wifi());
    static desktop::RingCameraService ring(assistant.wifi());
    static desktop::LabService lab(assistant.wifi());
    static desktop::SystemVitals vitals;
    static desktop::BatteryMonitor battery;
    desktop::theme::hotAlloc=petey_lv_hot_alloc;
    ui.begin(model,&assistant,&pilot,&ring);
    ui.arcade().setSound(&assistant.arcadeSound());
    petey_lv_small_alloc(true);
    vitals.begin(display,chip.revision);
    scanI2c();
    battery.begin();
    if(!assistant.begin(model)) ESP_LOGE("petey","Assistant worker startup failed; local tools remain available");
    if(!pilot.begin()) ESP_LOGE("petey","Gladiator controller startup failed");
    ring.begin();
    if(!lab.begin()) ESP_LOGE("petey","Homelab worker startup failed");
    bsp_display_unlock();
    ESP_LOGI("petey","Internal heap free %u, largest %u; PSRAM free %u",unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
        unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA)),unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    // The assistant eases the backlight up to Jim's saved level on its first polls.
    // Freeze guard: the LVGL task holds this lock only while it renders. If it is
    // held for 8 s, rendering is wedged (2026-11-15: froze mid-speech). Log the
    // evidence and restart instead of leaving a dead screen.
    int64_t lastLock=esp_timer_get_time();
    // One UI tick per display frame: the panel refreshes at 59.9 Hz.
    TickType_t wake=xTaskGetTickCount();
    while(true) {
        if(bsp_display_lock(100)==ESP_OK) {
            lastLock=esp_timer_get_time();
            assistant.poll();
            lab.poll(model.lab,model.weather,model.sensors,model.aircraft,model.selectedAircraft,ui.sensorsOpen(),ui.aircraftOpen(),ui.radioOpen());
            ui.tick(static_cast<uint32_t>(lastLock/1000));
            vitals.poll(model.vitals,static_cast<uint32_t>(esp_timer_get_time()-lastLock));
            battery.poll(model.battery,static_cast<uint32_t>(lastLock/1000));
            bsp_display_unlock();
        } else if(esp_timer_get_time()-lastLock>8000000) {
            ESP_LOGE("petey","Display lock held for 8 s; rendering is wedged. Restarting.");
            vTaskDelay(pdMS_TO_TICKS(200));
            esp_restart();
        }
        if(xTaskDelayUntil(&wake,pdMS_TO_TICKS(16))==pdFALSE) wake=xTaskGetTickCount();
    }
}
