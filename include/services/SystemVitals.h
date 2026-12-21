#pragma once
#include "core/ServiceState.h"
#include "lvgl.h"
#include <atomic>
#include <cstdint>
namespace desktop {
// Measures the P4 while it works: frames presented, LVGL render time, load on
// each RISC-V core, memory and die temperature. Sampled once a second from the
// main loop; nothing here blocks.
class SystemVitals {
public:
    void begin(lv_display_t *display,uint16_t revision);
    // uiMicros: how long the last UI tick took. Call every loop; publishes once a second.
    void poll(VitalsSnapshot &out,uint32_t uiMicros);
private:
    lv_display_t *display_=nullptr;
    void *sensor_=nullptr;
    uint16_t revision_=0;
    int64_t lastAt_=0,lastLog_=0;
    uint32_t idle_[2]{},worstUi_=0;
    std::atomic<uint32_t> renderMicros_{0},renders_{0},flushMicros_{0};
    int64_t renderStart_=0,flushStart_=0;
    static void onRender(lv_event_t *event);
};
}
