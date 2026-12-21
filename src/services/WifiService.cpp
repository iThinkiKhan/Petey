#include "services/WifiService.h"
#include "ServiceConfig.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "services/C6Maintenance.h"
#include <cstring>
#include <cstdio>

// Fail compilation if the radio defaults drift to another coprocessor/board.
static_assert(CONFIG_ESP_HOSTED_SDIO_SLOT==1 && CONFIG_ESP_HOSTED_SDIO_PIN_CLK==18 &&
    CONFIG_ESP_HOSTED_SDIO_PIN_CMD==19 && CONFIG_ESP_HOSTED_SDIO_PIN_D0==14 &&
    CONFIG_ESP_HOSTED_SDIO_PIN_D1==15 && CONFIG_ESP_HOSTED_SDIO_PIN_D2==16 &&
    CONFIG_ESP_HOSTED_SDIO_PIN_D3==17 && CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE==54,
    "Hosted SDIO mapping must match the Waveshare P4 4.3 schematic");
#if !CONFIG_ESP_HOSTED_CP_TARGET_ESP32C6
#error "Select ESP32-C6 for the Waveshare wireless coprocessor"
#endif
namespace desktop {
bool WifiService::begin() {
    snapshots_=xQueueCreate(1,sizeof(NetworkSnapshot));
    if(!snapshots_) return false;
    if(xTaskCreate(task,"petey-wifi",6144,this,3,nullptr)!=pdPASS) {vQueueDelete(snapshots_);snapshots_=nullptr;return false;}
    return true;
}
void WifiService::task(void *self){static_cast<WifiService*>(self)->run();vTaskDelete(nullptr);}
void WifiService::event(void *self,esp_event_base_t base,int32_t id,void *) {
    auto &wifi=*static_cast<WifiService*>(self);
    if(base==WIFI_EVENT && (id==WIFI_EVENT_STA_START || id==WIFI_EVENT_STA_DISCONNECTED)) {wifi.fieldJoined_=false;wifi.online_=false;wifi.connect_=true;}
    if(base==IP_EVENT && id==IP_EVENT_STA_GOT_IP) {wifi.online_=true;wifi.connect_=false;}
    if(base==IP_EVENT && id==IP_EVENT_STA_LOST_IP) {wifi.fieldJoined_=false;wifi.online_=false;wifi.connect_=true;}
}
void WifiService::publish(NetworkPhase phase) {
    NetworkSnapshot next;next.phase=phase;next.connected=online();
    std::snprintf(next.radioVersion,sizeof(next.radioVersion),"%s",radioVersion_);
    if(next.connected) {
        esp_netif_ip_info_t ip{};if(esp_netif_get_ip_info(netif_,&ip)==ESP_OK) std::snprintf(next.ip,sizeof(next.ip),IPSTR,IP2STR(&ip.ip));
        wifi_ap_record_t ap{};if(esp_wifi_sta_get_ap_info(&ap)==ESP_OK) next.rssi=ap.rssi;
    }
    xQueueOverwrite(snapshots_,&next);
}
bool WifiService::fieldConfigured() const {
    return PETEY_FIELD_PASSWORD[0] && std::strlen(PETEY_FIELD_SSID)>0 &&
        std::strlen(PETEY_FIELD_SSID)<=32 && std::strlen(PETEY_FIELD_PASSWORD)<=63;
}
void WifiService::run() {
    if(!PETEY_DESK_SSID[0] && !fieldConfigured()) {publish(NetworkPhase::Unconfigured);return;}
    if(std::strlen(PETEY_DESK_SSID)>32 || std::strlen(PETEY_DESK_PASSWORD)>63) {publish(NetworkPhase::Failed);return;}
    publish(NetworkPhase::Starting);
    if(esp_netif_init()!=ESP_OK) {publish(NetworkPhase::Failed);return;}
    const auto eventLoop=esp_event_loop_create_default();
    if(eventLoop!=ESP_OK && eventLoop!=ESP_ERR_INVALID_STATE) {publish(NetworkPhase::Failed);return;}
    netif_=esp_netif_create_default_wifi_sta();
    if(!netif_) {publish(NetworkPhase::Failed);return;}
    wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
    if(esp_wifi_init(&init)!=ESP_OK) {publish(NetworkPhase::Failed);return;}
    inspectC6(radioVersion_,sizeof(radioVersion_));
    esp_event_handler_instance_t wifiHandler{},ipHandler{};
    if(esp_event_handler_instance_register(WIFI_EVENT,ESP_EVENT_ANY_ID,event,this,&wifiHandler)!=ESP_OK ||
       esp_event_handler_instance_register(IP_EVENT,ESP_EVENT_ANY_ID,event,this,&ipHandler)!=ESP_OK) {publish(NetworkPhase::Failed);return;}
    if(esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK || esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK ||
       esp_wifi_start()!=ESP_OK) {publish(NetworkPhase::Failed);return;}
    int selected=-1;
    bool clockStarted=false;
    unsigned failures=0;uint32_t retryAt=0,lastReport=0;bool wasOnline=false;
    for(;;) {
        const uint32_t now=static_cast<uint32_t>(esp_timer_get_time()/1000);
        const bool field=fieldWanted_.load();
        if(selected!=int(field)) {
            esp_wifi_disconnect();
            fieldJoined_=false;online_=false;wasOnline=false;failures=0;retryAt=0;
            const char *ssid=field?PETEY_FIELD_SSID:PETEY_DESK_SSID;
            const char *password=field?PETEY_FIELD_PASSWORD:PETEY_DESK_PASSWORD;
            if(!ssid[0] || (field && !fieldConfigured())) {
                publish(NetworkPhase::Unconfigured);
                while(fieldWanted_.load()==field) vTaskDelay(pdMS_TO_TICKS(250));
                selected=-1;continue;
            }
            wifi_config_t credentials{};
            std::memcpy(credentials.sta.ssid,ssid,std::strlen(ssid));
            std::memcpy(credentials.sta.password,password,std::strlen(password));
            credentials.sta.threshold.authmode=password[0]?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN;
            if(esp_wifi_set_config(WIFI_IF_STA,&credentials)!=ESP_OK) {
                publish(NetworkPhase::Failed);vTaskDelay(pdMS_TO_TICKS(500));continue;
            }
            selected=field;connect_=true;
        }
        if(online() && field && !fieldJoined_) {
            wifi_ap_record_t ap{};
            fieldJoined_=esp_wifi_sta_get_ap_info(&ap)==ESP_OK &&
                std::strcmp(reinterpret_cast<const char*>(ap.ssid),PETEY_FIELD_SSID)==0;
        }
        if(online() && !field && !clockStarted && !wasOnline) {
            esp_sntp_config_t clockConfig=ESP_NETIF_SNTP_DEFAULT_CONFIG(PETEY_NTP_SERVER);
            clockStarted=esp_netif_sntp_init(&clockConfig)==ESP_OK;
        }
        if(online()) {failures=0;retryAt=0;if(!wasOnline || uint32_t(now-lastReport)>=10000) {publish(NetworkPhase::Online);lastReport=now;}}
        else if(connect_.load() && (retryAt==0 || int32_t(now-retryAt)>=0)) {
            connect_=false;publish(failures?NetworkPhase::Retry:NetworkPhase::Joining);
            if(esp_wifi_connect()!=ESP_OK) connect_=true;
            retryAt=now+reconnectDelay(failures++);
        }
        wasOnline=online();vTaskDelay(pdMS_TO_TICKS(250));
    }
}
}
