#pragma once
#include "lvgl.h"
#include "core/DesktopModel.h"

namespace desktop {
// P4 Core: full-screen live view of the chip doing its work. Frame rate and
// render time, load on each RISC-V core, memory, die temperature and the state
// of the radio, microphones and wake word. Opened from Settings.
class SystemPanel {
public:
    static constexpr int history=60; // one sample a second
    void build(lv_obj_t *screen);
    void open();
    void close();
    bool visible() const {return visible_;}
    void tick(const Model &model);
private:
    bool visible_=false;
    uint32_t sampled_=UINT32_MAX,lastText_=UINT32_MAX;
    uint8_t frames_[history]{},load_[2][history]{};
    unsigned head_=0;
    lv_obj_t *layer_=nullptr,*chip_=nullptr,*uptime_=nullptr,*big_[4]{},*sub_[4]{},*meter_[2]{};
    lv_obj_t *charts_[2]{},*memoryText_[2]{},*memoryBar_[2]{},*lowWater_=nullptr;
    lv_obj_t *senseText_[4]{},*senseDot_[4]{},*micBar_=nullptr;
    static void onBack(lv_event_t *event);
    static void drawChart(lv_event_t *event);
};
}
