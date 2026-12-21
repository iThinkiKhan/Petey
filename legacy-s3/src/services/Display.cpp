#include "services/Display.h"
#include "Board.h"
#include "core/TouchPacket.h"
#include "core/PanelRotation.h"
#include <Arduino_GFX_Library.h>
#include "services/PanelFactoryInit.h"
#include <esp_heap_caps.h>
static void *guiPool=nullptr;
extern "C" void *petey_lv_pool_alloc(size_t) { return guiPool; }
namespace petey {
static_assert(board::width==panelNarrow && board::height==panelTall,"landscape rotation assumes the 3.5B panel");
static Arduino_ESP32QSPI qspi(board::lcdCs,board::lcdClock,board::lcdD0,board::lcdD1,board::lcdD2,board::lcdD3);
class RecoveryPanel : public Arduino_AXS15231B {
public:
    using Arduino_AXS15231B::Arduino_AXS15231B;
    void reinitialize(bool factory) {
        if(factory) {
            qspi.sendCommand(AXS15231B_SWRESET);delay(AXS15231B_RST_DELAY);
            qspi.batchOperation(peteyFactoryInit,sizeof(peteyFactoryInit));
            qspi.sendCommand(AXS15231B_DISPON);delay(100);
        } else tftInit();
        setRotation(0);
        _currentX=_currentY=-1;_currentW=_currentH=0;
    }
};
static RecoveryPanel panel(&qspi,-1,0,false,board::width,board::height);
bool Display::begin(I2cBus &bus) {
    i2c=&bus;
    pinMode(board::backlight,OUTPUT); digitalWrite(board::backlight,LOW);
    if(!bus.resetDisplay()) { faultText="LCD expander reset"; return false; }
    if(!panel.begin(board::lcdClockHz)) { faultText="LCD QSPI init"; return false; }
    if(!ledcAttach(board::backlight,5000,8)) { faultText="backlight PWM"; return false; }
    guiPool=heap_caps_malloc(LV_MEM_SIZE,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!guiPool) { faultText="LVGL PSRAM pool"; return false; }
    lv_init();
    // One 320x480 frame in PSRAM, and every flush writes the whole screen.
    //
    // Partial stripes in internal SRAM render about a thousand times cheaper
    // and were tried here, but this panel renders a torn top of screen on any
    // window that is not the entire display: as arbitrary rectangles, as
    // full-width row bands, at 80 MHz and at 32 MHz alike. Waveshare ships
    // their LVGL example with DIRECT_RENDER_MODE defined, so one full-screen
    // window is the only shape their QSPI driver is ever exercised with.
    // Measured on the board, not inferred. Do not reintroduce partial refresh
    // without a panel in front of you.
    auto *fb=static_cast<lv_color_t*>(heap_caps_malloc(board::width*board::height*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    rotated=static_cast<lv_color_t*>(heap_caps_malloc(board::width*board::height*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!fb || !rotated) { faultText="framebuffer PSRAM"; return false; }
    memset(rotated,0,board::width*board::height*2);
    panelBuffers[0]=fb;panelBuffers[1]=rotated;
    panelIdle=xSemaphoreCreateBinary();
    if(!panelIdle || xTaskCreatePinnedToCore(panelTask,"petey-panel",3072,this,1,&panelWorker,0)!=pdPASS) {
        faultText="panel worker"; return false;
    }
    xSemaphoreGive(panelIdle);
    lv_disp_drv_init(&driver); driver.hor_res=board::width; driver.ver_res=board::height;
    driver.draw_buf=&buffers; driver.flush_cb=flush; driver.render_start_cb=renderStart; driver.user_data=this;
    driver.monitor_cb=[](lv_disp_drv_t *d,uint32_t,uint32_t pixels) {static_cast<Display*>(d->user_data)->framePixels+=pixels;};
    useBuffers(false);
    if(!lv_disp_drv_register(&driver)) { faultText="LVGL display"; return false; }
    lv_indev_drv_init(&input); input.type=LV_INDEV_TYPE_POINTER; input.read_cb=touch; input.user_data=this;
    if(!lv_indev_drv_register(&input)) { faultText="LVGL touch"; return false; }
    { BusLock lock(bus,30,"touch-probe"); touchPresent=lock && bus.probe(board::touch); }
    touchEvents=xQueueCreate(64,sizeof(TouchEvent));
    if(!touchEvents || xTaskCreate(touchTask,"petey-touch",4096,this,2,&sampler)!=pdPASS) {
        faultText="touch sampler"; return false;
    }
    previous=millis(); return true;
}
void Display::panelTask(void *p) {
    auto &self=*static_cast<Display*>(p);
    for(;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        const uint32_t started=micros();
#if LV_COLOR_16_SWAP
        panel.draw16bitBeRGBBitmap(0,0,reinterpret_cast<uint16_t*>(self.sending),board::width,board::height);
#else
        panel.draw16bitRGBBitmap(0,0,reinterpret_cast<uint16_t*>(self.sending),board::width,board::height);
#endif
        const uint32_t spent=micros()-started;
        self.maxFlushUs=std::max(self.maxFlushUs.load(),spent);self.flushUs+=spent;
        xSemaphoreGive(self.panelIdle);
        // A 1 MHz diagnostic frame takes over half a second. Let IDLE0 run
        // even if a waiting UI has already queued the next frame.
        if(self.diagnosticClockHz.load() && self.diagnosticClockHz.load()<5000000) vTaskDelay(1);
    }
}
// Blocks until the panel has the last frame; the next write may then reuse
// either buffer.
void Display::waitForPanel() {
    if(!panelIdle) return;
    xSemaphoreTake(panelIdle,portMAX_DELAY);xSemaphoreGive(panelIdle);
}
// Portrait uses LVGL's direct mode over the two whole frames: it redraws only
// what changed, straight into the frame at its place, and before each frame
// copies across whatever the previous frame changed. A blink or a caption no
// longer costs a whole-screen render. Landscape uses direct mode too, over one
// logical frame in the first buffer that persists between frames; the changed
// areas are rotated into the second, which is the one the panel is sent.
void Display::useBuffers(bool landscape) {
    lv_disp_draw_buf_init(&buffers,panelBuffers[0],landscape?nullptr:panelBuffers[1],board::width*board::height);
    driver.direct_mode=1;driver.full_refresh=0;
    bufferRows=board::height;
}
void Display::renderStart(lv_disp_drv_t *d) {
    auto &self=*static_cast<Display*>(d->user_data);
    lv_disp_t *disp=_lv_refr_get_disp_refreshing();
    self.dirtyCount=0;
    if(!self.wide || !disp) return;
    for(uint16_t i=0;i<disp->inv_p;++i) if(!disp->inv_area_joined[i]) self.dirty[self.dirtyCount++]=disp->inv_areas[i];
}
void Display::setLandscape(bool enabled) {
    if(wide==enabled) return;
    // Landscape rotates into the second buffer, so no portrait frame may still
    // be on its way out of it, and LVGL goes back to drawing into the first.
    waitForPanel();
    useBuffers(enabled);
    // The AXS controller's MADCTL landscape path blanks this 3.5B panel in
    // practice. Keep its proven native 320x480 QSPI window, rotate the finished
    // frame in PSRAM, and change only LVGL's logical 480x320 geometry.
    currentPressed=false;wakeLatch=false;
    TouchEvent discarded{};
    while(touchEvents && xQueueReceive(touchEvents,&discarded,0)==pdTRUE) {}
    wide=enabled;
    driver.hor_res=enabled?board::height:board::width;
    driver.ver_res=enabled?board::width:board::height;
    lv_disp_drv_update(lv_disp_get_default(),&driver);
    // Areas still pending were measured against the old geometry. In direct
    // mode an area is drawn in place, so a 320-wide column left over from
    // portrait would be drawn off the end of a 320-row landscape frame.
    _lv_inv_area(lv_disp_get_default(),nullptr);
    lv_obj_invalidate(lv_scr_act());
}
void Display::flush(lv_disp_drv_t *d,const lv_area_t *a,lv_color_t *pixels) {
    const uint32_t started=micros();
    const int16_t w=a->x2-a->x1+1,h=a->y2-a->y1+1;
    auto &self=*static_cast<Display*>(d->user_data);
    if(self.wide) {
        // Each changed area is already drawn in the logical frame. After the
        // last, wait until the panel has the previous frame, rotate just those
        // areas into the panel frame, and hand it to the panel worker; LVGL
        // draws the next frame while it is sent.
        if(lv_disp_flush_is_last(d)) {
            const uint32_t waiting=micros();
            xSemaphoreTake(self.panelIdle,portMAX_DELAY);
            const uint32_t waited=micros()-waiting;self.waitUs+=waited;self.frameWaitUs+=waited;
            for(uint8_t i=0;i<self.dirtyCount;++i) rotateArea(pixels,self.rotated,self.dirty[i]);
            self.sending=self.rotated;xTaskNotifyGive(self.panelWorker);
            ++self.flushes;
        }
        lv_disp_flush_ready(d);return;
    } else if(d->direct_mode) {
        // Direct mode: each changed area is already in place in this frame.
        // After the last one, the whole frame goes to the panel worker and
        // LVGL moves on to the other frame; the panel only takes whole frames.
        if(lv_disp_flush_is_last(d)) {
            const uint32_t waiting=micros();
            xSemaphoreTake(self.panelIdle,portMAX_DELAY);
            const uint32_t waited=micros()-waiting;self.waitUs+=waited;self.frameWaitUs+=waited;
            self.sending=pixels;xTaskNotifyGive(self.panelWorker);
            ++self.flushes;
        }
        lv_disp_flush_ready(d);return;
    } else if(a->x1==0 && a->y1==0 && w==board::width && h==board::height &&
              (pixels==self.panelBuffers[0] || pixels==self.panelBuffers[1])) {
        // Hand the finished frame to the panel worker and let LVGL start the
        // next one in the other buffer at once. Every frame is a full redraw,
        // so the two buffers never need to agree with each other.
        xSemaphoreTake(self.panelIdle,portMAX_DELAY);
        self.sending=pixels;xTaskNotifyGive(self.panelWorker);
        lv_color_t *next=pixels==self.panelBuffers[0]?self.panelBuffers[1]:self.panelBuffers[0];
        d->draw_buf->buf1=d->draw_buf->buf_act=next;
    } else {
        xSemaphoreTake(self.panelIdle,portMAX_DELAY);
#if LV_COLOR_16_SWAP
        panel.draw16bitBeRGBBitmap(a->x1,a->y1,reinterpret_cast<uint16_t*>(pixels),w,h);
#else
        panel.draw16bitRGBBitmap(a->x1,a->y1,reinterpret_cast<uint16_t*>(pixels),w,h);
#endif
        const uint32_t spent=micros()-started;
        self.maxFlushUs=std::max(self.maxFlushUs.load(),spent);self.flushUs+=spent;
        xSemaphoreGive(self.panelIdle);
    }
    ++self.flushes;
    lv_disp_flush_ready(d);
}
void Display::touch(lv_indev_drv_t *d,lv_indev_data_t *out) {
    auto &self=*static_cast<Display*>(d->user_data);
    TouchEvent event{};
    if(xQueueReceive(self.touchEvents,&event,0)==pdTRUE) {
        if(event.pressed) {
            const auto point=orientTouch({true,event.x,event.y},self.wide);
            self.lastPoint={lv_coord_t(point.x),lv_coord_t(point.y)};
            self.touchedAt=event.at;
            if(self.light==0) self.wakeLatch=true;
            self.currentPressed=!self.wakeLatch;
        } else {
            self.wakeLatch=false;
            self.currentPressed=false;
        }
    }
    out->state=self.currentPressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
    out->point=self.lastPoint;
    out->continue_reading=uxQueueMessagesWaiting(self.touchEvents)>0;
}
void Display::touchTask(void *p) { static_cast<Display*>(p)->runTouch(); }
void Display::queueTouch(const TouchEvent &event) {
    if(xQueueSend(touchEvents,&event,0)!=pdTRUE) {
        // This should require a long UI stall; keep the newest physical state.
        TouchEvent discarded{};
        xQueueReceive(touchEvents,&discarded,0);
        xQueueSend(touchEvents,&event,0);
        ++queueDrops;
    }
}
void Display::runTouch() {
    static const uint8_t command[]={0xb5,0xab,0xa5,0x5a,0,0,0,0x0e,0,0,0};
    bool down=false;
    uint16_t lastX=0,lastY=0;
    uint32_t lastGood=millis(),lastQueued=0;
    for(;;) {
        if(diagnosticHold.load()) { vTaskDelay(pdMS_TO_TICKS(10));continue; }
        const uint32_t now=millis();
        ++samples;
        TouchPoint point{};
        bool good=false;
        {
            BusLock lock(*i2c,25,"touch");
            if(!lock) ++lockMisses;
            else {
                // Through I2cBus rather than Wire directly, so this shares the
                // one audited path: every step checked, failures counted, and
                // the settle time applied when the bus changes target address.
                uint8_t data[14];
                if(!i2c->writeRaw(board::touch,command,sizeof(command))) ++writeErrors;
                else if(!i2c->readRaw(board::touch,data,sizeof(data))) ++readErrors;
                else { point=decodeTouch(data,sizeof(data));good=true; }
            }
        }
        if(good) {
            // The gap between reads that actually reached the panel is what a
            // finger feels. Counting attempts that lost the bus would report
            // an 8 ms cadence the hardware never saw.
            if(lastReadAt) maxReadGapMs=std::max(maxReadGapMs.load(),now-lastReadAt);
            lastReadAt=now;
            lastGood=now;
            if(point.pressed) {
                ++pressed;
                const int movement=abs(int(point.x)-int(lastX))+abs(int(point.y)-int(lastY));
                if(!down || (movement>=3 && now-lastQueued>=20)) {
                    queueTouch({true,point.x,point.y,now});lastQueued=now;
                }
                down=true;lastX=point.x;lastY=point.y;
            } else if(down) {
                queueTouch({false,lastX,lastY,now});down=false;lastQueued=now;
            }
        } else if(down && now-lastGood>=70) {
            // Never leave an indefinite press if the I2C bus stops responding.
            queueTouch({false,lastX,lastY,now});down=false;lastQueued=now;
        }
        vTaskDelay(pdMS_TO_TICKS(pollMs.load()));
    }
}
Display::Diagnostics Display::diagnostics() const {
    // Where the sampler is parked is the difference between a slow screen and a
    // wedged bus: "Blocked" with a stale sampledAt means a Wire call never returned.
    static const char *const names[]={"Running","Ready","Blocked","Suspended","Deleted","Invalid"};
    const eTaskState state=sampler?eTaskGetState(sampler):eInvalid;
    return {samples.load(),lockMisses.load(),writeErrors.load(),readErrors.load(),
        pressed.load(),maxReadGapMs.load(),maxFlushUs.load(),queueDrops.load(),
        flushes.load(),maxHandlerUs.load(),bufferRows,i2c->recoveries(),
        lastReadAt,sampler?uxTaskGetStackHighWaterMark(sampler):0,
        names[state<=eInvalid?state:eInvalid],frames.load(),
        frames.load()?uint32_t(frameUs.load()/frames.load()):0,
        flushes.load()?uint32_t(flushUs.load()/std::max<uint32_t>(1,frames.load())):0,
        frames.load()?uint32_t(framePixels.load()/frames.load()):0,
        frames.load()?uint32_t(frameWaitUs.load()/frames.load()):0};
}
int Display::panelKHz() const { return qspi.actualKHz(); }
void Display::holdFrame(bool enabled) {
    diagnosticHold=enabled;
    waitForPanel();
    currentPressed=false;wakeLatch=false;
    TouchEvent discarded{};
    while(touchEvents && xQueueReceive(touchEvents,&discarded,0)==pdTRUE) {}
    if(!enabled) {
        // A test pattern may have replaced LVGL's pixels. Start with two clean
        // buffers and force a complete redraw before returning to direct mode.
        memset(panelBuffers[0],0,board::width*board::height*2);
        memset(panelBuffers[1],0,board::width*board::height*2);
        useBuffers(wide);
        lv_disp_drv_update(lv_disp_get_default(),&driver);
        _lv_inv_area(lv_disp_get_default(),nullptr);
        lv_obj_invalidate(lv_scr_act());
    }
}
void Display::testPattern() {
    holdFrame(true);
    auto *pixels=reinterpret_cast<uint16_t*>(panelBuffers[0]);
    for(int y=0;y<board::height;++y) for(int x=0;x<board::width;++x) {
        const bool grid=x%40==0 || y%40==0 || x==board::width-1 || y==board::height-1;
        pixels[y*board::width+x]=grid?0xffff:(y<160?0xf800:y<320?0x07e0:0x001f);
    }
    // Native RGB565 takes the vendor's original blocking writePixels route,
    // rather than Petey's pipelined big-endian writeBytes route.
    panel.draw16bitRGBBitmap(0,0,pixels,board::width,board::height);
}
void Display::brightness(uint8_t p) {
    if(diagnosticBrightness>=0) p=uint8_t(diagnosticBrightness);
    else if(diagnosticHold.load()) p=50;
    p=std::min(p,uint8_t(100)); if(p==light) return;
    light=p; ledcWrite(board::backlight,unsigned(p)*255/100);
}
bool Display::recoverPanel(bool factory,uint32_t hz) {
    if(wide || (hz!=1000000 && hz!=5000000 && hz!=10000000 && hz!=20000000 && hz!=40000000)) return false;
    holdFrame(true);ledcWrite(board::backlight,0);
    if(!i2c->resetDisplay()) {light=255;brightness(50);return false;}
    qspi.diagnosticFrequency(1000000);
    panel.reinitialize(factory);
    qspi.diagnosticFrequency(hz);diagnosticClockHz=hz;
    holdFrame(false);light=255;brightness(50);
    return true;
}
void Display::diagnosticLight(int percent) {
    diagnosticBrightness=percent<0?-1:std::min(percent,100);
    light=255;brightness(50);
}
void Display::powerRegisters(Print &out) {
    BusLock lock(*i2c,100,"lcd-power-read");
    if(!lock) {out.println("LCD power read: bus busy");return;}
    // Read-only: settings are not measurements of the physical rail voltage.
    const uint8_t regs[]={0x00,0x01,0x20,0x21,0x80,0x81,0x82};
    for(uint8_t reg:regs) {
        uint8_t value=0;
        if(i2c->read(board::pmic,reg,&value,1)) out.printf("LCD PMIC reg 0x%02X=0x%02X\n",reg,value);
        else out.printf("LCD PMIC reg 0x%02X read failed\n",reg);
    }
    for(uint8_t reg=0;reg<4;++reg) {
        uint8_t value=0;
        if(i2c->read(board::expander,reg,&value,1)) out.printf("LCD expander reg 0x%02X=0x%02X\n",reg,value);
    }
}
void Display::tick(uint32_t now) {
    lv_tick_inc(now-previous); previous=now;
    if(diagnosticHold.load()) return;
    // Render plus input handling for this pass. The worst case is the number a
    // laggy screen is actually made of, so keep it next to the touch counters.
    const uint32_t started=micros(),before=flushes.load();
    lv_timer_handler();
    const uint32_t spent=micros()-started;
    maxHandlerUs=std::max(maxHandlerUs.load(),spent);
    // A pass that painted is a frame; the rest are input polls and cost nothing.
    if(flushes.load()!=before) {++frames;frameUs+=spent;}
}
}
