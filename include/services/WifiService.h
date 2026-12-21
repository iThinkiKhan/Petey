#pragma once
#include "core/ServiceState.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <atomic>
namespace desktop {
class WifiService {
public:
    bool begin();
    void selectField(bool selected){fieldWanted_=selected;}
    bool fieldOnline() const {return online() && fieldJoined_.load();}
    bool fieldConfigured() const;
    bool online() const {return online_.load();}
    bool deskOnline() const {return online() && !fieldWanted_.load();}
    bool poll(NetworkSnapshot &out){return snapshots_ && xQueueReceive(snapshots_,&out,0)==pdTRUE;}
private:
    QueueHandle_t snapshots_=nullptr;
    std::atomic<bool> online_{false},connect_{false};
    std::atomic<bool> fieldWanted_{false},fieldJoined_{false};
    esp_netif_t *netif_=nullptr;
    char radioVersion_[24]{};
    static void task(void *self);
    static void event(void *self,esp_event_base_t base,int32_t id,void *data);
    void run();void publish(NetworkPhase phase);
};
}
