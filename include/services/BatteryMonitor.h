#pragma once
#include "core/Battery.h"
#include <cstdint>
namespace desktop {
// Reads the cell through GPIO20 (ADC1 channel 4) once a second from the main
// loop and logs it every 15 s. Sixteen conversions take well under a millisecond.
class BatteryMonitor {
public:
    bool begin();
    void poll(BatterySnapshot &out,uint32_t now);
private:
    void *unit_=nullptr,*cali_=nullptr;
    int channel_=-1;
    uint32_t lastSample_=0,lastLog_=0;
    int lastPinMv_=0,lastRaw_=0;
    bool sampled_=false;
    BatteryGauge gauge_;
};
}
