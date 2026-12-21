#pragma once
#include "core/Model.h"
#include "services/I2cBus.h"
#include <freertos/queue.h>
#include <atomic>
namespace petey {
// One worker owns PMIC/IMU/RTC/SD. Optional failures do not stop the UI.
class Peripherals {
public:
    bool begin(I2cBus &bus);
    // Stops all sensor bus traffic, leaving touch as the only device polled.
    // Isolates whether faults come from switching target addresses.
    void busEnabled(bool on) { busWanted=on; }
    // Sensor loop period. The face only uses tilt for a subtle eye drift, so
    // this trades IMU freshness against how often the bus changes target.
    void interval(uint32_t ms) { periodMs=ms<20?20:(ms>2000?2000:ms); }
    uint32_t interval() const { return periodMs.load(); }
    void snapshot(HardwareState &out) { if(queue) xQueuePeek(queue,&out,0); }
private:
    I2cBus *bus=nullptr;
    std::atomic<bool> busWanted{true};
    std::atomic<uint32_t> periodMs{100};
    QueueHandle_t queue=nullptr;
    static void task(void *p);
    void run();
};
}
