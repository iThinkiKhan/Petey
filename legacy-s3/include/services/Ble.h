#pragma once
#include "core/Model.h"
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
namespace petey {
class Ble {
public:
    bool begin();
    void scan() { requested=true; }
    void snapshot(BleState &out) { if(queue) xQueuePeek(queue,&out,0); }
private:
    std::atomic<bool> requested{false};QueueHandle_t queue=nullptr;
    static void task(void *p);void run();
};
}
