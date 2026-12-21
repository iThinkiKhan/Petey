#pragma once
#include "core/LocalAiProtocol.h"
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
namespace petey {
struct LocalAiResult {uint32_t generation=0;bool ok=false,pending=false;LocalAiReply reply;};
class Local AI {
public:
    bool begin();bool configured() const;
    uint32_t request(const char *text);
    void cancel() {++generation;}
    bool take(LocalAiResult &out) {return results && xQueueReceive(results,&out,0)==pdTRUE && out.generation==generation.load();}
private:
    struct Request {uint32_t generation;char text[192];};
    std::atomic<uint32_t> generation{0};
    QueueHandle_t requests=nullptr,results=nullptr;
    static void task(void*);void run();
};
}
