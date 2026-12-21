#pragma once
#include "esp_hosted.h"
#include "esp_log.h"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_system.h"
#include "nvs.h"
#include "freertos/task.h"
#include <algorithm>
#include <cstring>
#include <cstdio>

// Explicit, one-shot maintenance build only. Normal Petey firmware contains
// neither a radio image nor an automatic radio update path.
namespace desktop {
inline void inspectC6(char *version,size_t capacity) {
    esp_hosted_coprocessor_fwver_t current{};
    if(esp_hosted_get_coprocessor_fwversion(&current)==ESP_OK) {
        std::snprintf(version,capacity,"%lu.%lu.%lu",(unsigned long)current.major1,(unsigned long)current.minor1,(unsigned long)current.patch1);
        ESP_LOGI("petey","C6 firmware %s (P4 host 2.13.1)",version);
    } else {std::snprintf(version,capacity,"unknown");ESP_LOGW("petey","C6 firmware version query unsupported");}
#ifdef PETEY_C6_MAINTENANCE
    extern const uint8_t start[] asm("_binary_petey_c6_image_start");
    extern const uint8_t end[] asm("_binary_petey_c6_image_end");
    const size_t bytes=end-start;
    if(!std::strcmp(version,"2.13.1")) {ESP_LOGI("petey","C6 update verified: matching firmware already running");return;}
    if(bytes<sizeof(esp_image_header_t)+sizeof(esp_image_segment_header_t)+sizeof(esp_app_desc_t) || bytes>0x1e0000) {
        ESP_LOGE("petey","C6 update rejected: image size");return;
    }
    esp_image_header_t header;std::memcpy(&header,start,sizeof(header));
    esp_app_desc_t desc;std::memcpy(&desc,start+sizeof(header)+sizeof(esp_image_segment_header_t),sizeof(desc));
    if(header.magic!=ESP_IMAGE_HEADER_MAGIC || header.chip_id!=ESP_CHIP_ID_ESP32C6 || header.spi_mode!=2 ||
       desc.magic_word!=ESP_APP_DESC_MAGIC_WORD || std::strcmp(desc.version,"2.13.1") || std::strcmp(desc.project_name,"network_adapter")) {
        ESP_LOGE("petey","C6 update rejected: target, DIO mode or app identity");return;
    }
    nvs_handle_t prefs;
    if(nvs_open("petey",NVS_READWRITE,&prefs)!=ESP_OK) {ESP_LOGE("petey","C6 update needs NVS attempt guard");return;}
    uint8_t attempted=0;nvs_get_u8(prefs,"c6ota2131",&attempted);
    if(attempted) {nvs_close(prefs);ESP_LOGW("petey","C6 update already attempted; no automatic retry");return;}
    esp_err_t status=nvs_set_u8(prefs,"c6ota2131",1);
    if(status==ESP_OK) status=nvs_commit(prefs);
    nvs_close(prefs);
    if(status!=ESP_OK) return;
    ESP_LOGI("petey","C6 update: %s -> 2.13.1, %u bytes via SDIO to inactive OTA slot",version,unsigned(bytes));
    status=esp_hosted_slave_ota_begin();
    uint8_t chunk[1400];unsigned lastPercent=0;
    for(size_t offset=0;status==ESP_OK && offset<bytes;) {
        const size_t n=std::min(sizeof(chunk),bytes-offset);std::memcpy(chunk,start+offset,n);
        status=esp_hosted_slave_ota_write(chunk,uint32_t(n));offset+=n;
        const unsigned percent=unsigned(offset*100/bytes);
        if(percent>=lastPercent+10) {ESP_LOGI("petey","C6 update %u%%",percent);lastPercent=percent;}
        vTaskDelay(1);
    }
    if(status==ESP_OK) status=esp_hosted_slave_ota_end();
    if(status!=ESP_OK) {ESP_LOGE("petey","C6 update stopped: %s; activation not requested",esp_err_to_name(status));return;}
    // Older firmware activates at OTA_END; >=2.6 uses the explicit API.
    if(current.major1>2 || (current.major1==2 && current.minor1>=6)) status=esp_hosted_slave_ota_activate();
    if(status!=ESP_OK) {ESP_LOGE("petey","C6 activation failed: %s",esp_err_to_name(status));return;}
    ESP_LOGI("petey","C6 image accepted; restarting P4 to verify the running C6 version");
    vTaskDelay(pdMS_TO_TICKS(1500));esp_restart();
#endif
}
}
