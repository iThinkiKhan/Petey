#include "services/SystemVitals.h"
#include "esp_lv_adapter.h"
#include "driver/temperature_sensor.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace desktop {
namespace {
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
// Which tasks used the processor since the last report: the six busiest, as a
// percentage of one core. Idle tasks are left out.
void logBusiest(uint32_t elapsedMicros) {
    constexpr unsigned capacity=48;
    static TaskHandle_t handles[capacity];static uint32_t counters[capacity];static unsigned known=0;
    TaskStatus_t tasks[capacity];
    const unsigned count=uxTaskGetSystemState(tasks,capacity,nullptr);
    struct Use {const char *name;uint32_t micros;} top[6]{};
    TaskHandle_t nextHandles[capacity];uint32_t nextCounters[capacity];
    for(unsigned i=0;i<count;++i) {
        const uint32_t now=uint32_t(tasks[i].ulRunTimeCounter);uint32_t before=now;bool seen=false;
        for(unsigned k=0;k<known;++k) if(handles[k]==tasks[i].xHandle) {before=counters[k];seen=true;break;}
        nextHandles[i]=tasks[i].xHandle;nextCounters[i]=now;
        if(!seen || !std::strncmp(tasks[i].pcTaskName,"IDLE",4)) continue;
        Use use{tasks[i].pcTaskName,now-before};
        for(auto &slot:top) if(use.micros>slot.micros) std::swap(use,slot);
    }
    known=count;std::memcpy(handles,nextHandles,sizeof(TaskHandle_t)*count);std::memcpy(counters,nextCounters,sizeof(uint32_t)*count);
    char line[200];size_t at=0;
    for(const auto &use:top) if(use.name && use.micros && at<sizeof(line)-24)
        at+=size_t(std::snprintf(line+at,sizeof(line)-at,"%s%s %u%%",at?", ":"",use.name,unsigned(uint64_t(use.micros)*100/elapsedMicros)));
    if(at) ESP_LOGI("petey","Busiest tasks: %s",line);
}
#endif
}
void SystemVitals::onRender(lv_event_t *event) {
    // Runs in the LVGL task around each rendered frame.
    auto *self=static_cast<SystemVitals*>(lv_event_get_user_data(event));
    const auto code=lv_event_get_code(event);
    if(code==LV_EVENT_FLUSH_START) {self->flushStart_=esp_timer_get_time();return;}
    if(code==LV_EVENT_FLUSH_FINISH) {
        if(self->flushStart_) self->flushMicros_.fetch_add(uint32_t(esp_timer_get_time()-self->flushStart_),std::memory_order_relaxed);
        return;
    }
    if(code==LV_EVENT_RENDER_START) self->renderStart_=esp_timer_get_time();
    else if(self->renderStart_) {
        self->renderMicros_.fetch_add(uint32_t(esp_timer_get_time()-self->renderStart_),std::memory_order_relaxed);
        self->renders_.fetch_add(1,std::memory_order_relaxed);
    }
}
void SystemVitals::begin(lv_display_t *display,uint16_t revision) {
    display_=display;revision_=revision;
    if(display_) {
        lv_display_add_event_cb(display_,onRender,LV_EVENT_RENDER_START,this);
        lv_display_add_event_cb(display_,onRender,LV_EVENT_RENDER_READY,this);
        lv_display_add_event_cb(display_,onRender,LV_EVENT_FLUSH_START,this);
        lv_display_add_event_cb(display_,onRender,LV_EVENT_FLUSH_FINISH,this);
#if CONFIG_ESP_LVGL_ADAPTER_ENABLE_FPS_STATS
        esp_lv_adapter_fps_stats_enable(display_,true);
#endif
    }
    temperature_sensor_config_t config=TEMPERATURE_SENSOR_CONFIG_DEFAULT(20,100);
    temperature_sensor_handle_t sensor=nullptr;
    if(temperature_sensor_install(&config,&sensor)==ESP_OK && temperature_sensor_enable(sensor)==ESP_OK) sensor_=sensor;
    else ESP_LOGW("petey","Die temperature sensor unavailable");
    lastAt_=esp_timer_get_time();lastLog_=lastAt_;
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    for(int core=0;core<2;++core) idle_[core]=uint32_t(ulTaskGetIdleRunTimeCounterForCore(core));
#endif
}
void SystemVitals::poll(VitalsSnapshot &out,uint32_t uiMicros) {
    worstUi_=std::max(worstUi_,uiMicros);
    const int64_t now=esp_timer_get_time();
    const uint32_t elapsed=uint32_t(now-lastAt_);
    if(elapsed<1000000) return;
    lastAt_=now;
    VitalsSnapshot next;next.valid=true;next.revision=revision_;next.uptime=uint32_t(now/1000000);
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    // The idle task's run time is in microseconds (esp_timer); the rest is load.
    for(int core=0;core<2;++core) {
        const uint32_t counter=uint32_t(ulTaskGetIdleRunTimeCounterForCore(core));
        const uint32_t idle=counter-idle_[core];idle_[core]=counter;
        next.load[core]=uint8_t(100-std::min<uint32_t>(100,uint64_t(idle)*100/elapsed));
    }
#endif
    const uint32_t frames=renders_.exchange(0,std::memory_order_relaxed);
    const uint32_t micros=renderMicros_.exchange(0,std::memory_order_relaxed);
    const uint32_t flushed=flushMicros_.exchange(0,std::memory_order_relaxed);
    next.flushTenths=uint16_t(frames?std::min<uint32_t>(65535,flushed/frames/100):0);
    next.renderTenths=uint16_t(frames?std::min<uint32_t>(65535,micros/frames/100):0);
    next.fps=uint16_t(std::min<uint64_t>(999,uint64_t(frames)*1000000/elapsed));
#if CONFIG_ESP_LVGL_ADAPTER_ENABLE_FPS_STATS
    // Prefer the display bridge's count of frames actually handed to the panel.
    uint32_t presented=0;
    if(display_ && esp_lv_adapter_get_fps(display_,&presented)==ESP_OK && presented) next.fps=uint16_t(std::min<uint32_t>(999,presented));
#endif
    next.uiTenths=uint16_t(std::min<uint32_t>(65535,worstUi_/100));worstUi_=0;
    next.internalFree=uint32_t(heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    next.internalTotal=uint32_t(heap_caps_get_total_size(MALLOC_CAP_INTERNAL));
    next.internalLow=uint32_t(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    next.psramFree=uint32_t(heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    next.psramTotal=uint32_t(heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    float celsius=0;
    if(sensor_ && temperature_sensor_get_celsius(static_cast<temperature_sensor_handle_t>(sensor_),&celsius)==ESP_OK)
        next.tempTenths=int16_t(celsius*10);
    out=next;
    if(now-lastLog_>=15000000) {
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
        logBusiest(uint32_t(now-lastLog_));
#endif
        lastLog_=now;
        ESP_LOGI("petey","Vitals: %u fps, render %u.%u ms (driver %u.%u), ui %u.%u ms, cores %u%%/%u%%, heap %uK (low %uK), psram %uK free, %d.%d C",
            next.fps,next.renderTenths/10,next.renderTenths%10,next.flushTenths/10,next.flushTenths%10,next.uiTenths/10,next.uiTenths%10,next.load[0],next.load[1],
            unsigned(next.internalFree/1024),unsigned(next.internalLow/1024),unsigned(next.psramFree/1024),
            next.tempTenths==INT16_MIN?0:next.tempTenths/10,next.tempTenths==INT16_MIN?0:std::abs(next.tempTenths%10));
    }
}
}
