#pragma once
#include <lvgl.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include "services/I2cBus.h"
namespace petey {
class Display {
public:
    struct Diagnostics {
        uint32_t samples=0, lockMisses=0, writeErrors=0, readErrors=0;
        uint32_t pressed=0, maxReadGapMs=0, maxFlushUs=0, queueDrops=0;
        uint32_t flushes=0, maxHandlerUs=0, bufferRows=0, recoveries=0;
        uint32_t sampledAt=0, samplerStack=0; const char *samplerState="absent";
        // Since the last resetPeak: passes that actually drew, and their mean
        // cost with and without the panel transfer.
        uint32_t frames=0, meanFrameUs=0, meanFlushUs=0;
        // Of each frame: pixels LVGL repainted, and time spent waiting for
        // the panel to take the previous frame rather than drawing.
        uint32_t meanPixels=0, meanWaitUs=0;
    };
    bool begin(I2cBus &bus);
    void setLandscape(bool enabled);
    bool landscape() const { return wide; }
    void brightness(uint8_t percent);
    // The panel needs about 65 ms for a whole-screen repaint, so sampling much
    // faster than that cannot be shown. Adjustable to trade bus load for latency.
    void pollInterval(uint32_t ms) { pollMs=ms<4?4:(ms>100?100:ms); }
    uint32_t pollInterval() const { return pollMs.load(); }
    void tick(uint32_t now);
    uint32_t lastTouch() const { return touchedAt; }
    const char *fault() const { return faultText; }
    Diagnostics diagnostics() const;
    // Clears the render peak so a reading covers the interval just measured
    // rather than the one-time full-screen paint at boot.
    void resetPeak() { maxHandlerUs=0; maxFlushUs=0; maxReadGapMs=0; frames=0; frameUs=0; flushUs=0; framePixels=0; frameWaitUs=0; }
    uint64_t flushTime() const { return flushUs.load(); }
    // Time the render loop spent waiting for the panel to finish the previous
    // frame: a frame minus this is what drawing itself cost.
    uint64_t waitTime() const { return waitUs.load(); }
    // The panel clock the SPI driver actually runs, in kHz.
    int panelKHz() const;
    // USB diagnosis: stop refreshes, or send one static frame through the
    // vendor's synchronous pixel path, bypassing LVGL and the panel worker.
    void holdFrame(bool enabled);
    void testPattern();
    bool recoverPanel(bool factory,uint32_t hz);
    void diagnosticLight(int percent);
    void powerRegisters(Print &out);
    bool frameHeld() const { return diagnosticHold.load(); }
    bool touchPresent=false;
private:
    static void flush(lv_disp_drv_t*,const lv_area_t*,lv_color_t*);
    // Landscape draws only what changed into one logical 480x320 frame, like
    // portrait's direct mode. LVGL names the changed areas only as rendering
    // starts; each flush reports the whole screen. Those areas, and only
    // those, are rotated into the panel's native frame (core/PanelRotation.h).
    static void renderStart(lv_disp_drv_t*);
    lv_area_t dirty[LV_INV_BUF_SIZE]={};uint8_t dirtyCount=0;
    static void touch(lv_indev_drv_t*,lv_indev_data_t*);
    static void touchTask(void*);
    // Portrait frames alternate between two whole-screen buffers. This worker,
    // on the other core, sends one to the panel while LVGL draws the next.
    static void panelTask(void*);
    void waitForPanel();
    SemaphoreHandle_t panelIdle=nullptr;TaskHandle_t panelWorker=nullptr;
    lv_color_t *panelBuffers[2]={};lv_color_t *volatile sending=nullptr;
    void useBuffers(bool landscape);
    void runTouch();
    struct TouchEvent { bool pressed; uint16_t x,y; uint32_t at; };
    void queueTouch(const TouchEvent &event);
    I2cBus *i2c=nullptr;
    lv_disp_draw_buf_t buffers{};
    lv_color_t *rotated=nullptr;
    lv_disp_drv_t driver{};
    lv_indev_drv_t input{};
    lv_point_t lastPoint{};
    QueueHandle_t touchEvents=nullptr;
    TaskHandle_t sampler=nullptr;
    std::atomic<uint32_t> samples{0},lockMisses{0},writeErrors{0},readErrors{0};
    std::atomic<uint32_t> pressed{0},maxReadGapMs{0},maxFlushUs{0},queueDrops{0};
    std::atomic<uint32_t> flushes{0},maxHandlerUs{0},frames{0};
    std::atomic<uint64_t> frameUs{0},flushUs{0},waitUs{0},framePixels{0},frameWaitUs{0};
    std::atomic<uint32_t> pollMs{8};
    uint16_t bufferRows=0;
    uint32_t lastReadAt=0;
    bool currentPressed=false;
    uint32_t previous=0,touchedAt=0;
    uint8_t light=255;
    bool wakeLatch=false;
    bool wide=false;
    std::atomic<bool> diagnosticHold{false};
    std::atomic<uint32_t> diagnosticClockHz{0};
    int diagnosticBrightness=-1;
    const char *faultText="none";
};
}
