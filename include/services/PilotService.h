#pragma once
#include "core/FieldController.h"
#include "services/WifiService.h"
#include "driver/jpeg_decode.h"
#include <atomic>

namespace desktop {
class PilotService final:public PilotActions {
public:
    explicit PilotService(WifiService &wifi):wifi_(wifi){}
    bool begin();
    void open(bool active) override;
    void arm() override;
    void stop() override;
    void armMast() override;
    void aim(int x,int y) override;
    PilotView update(int left,int right,int power) override;
private:
    WifiService &wifi_;
    portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
    FieldController drive_;
    std::atomic<uint32_t> generation_{0};
    std::atomic<bool> streaming_{false};
    bool initialized_=false;
    TaskHandle_t fieldTask_=nullptr;
    bool mastWanted_=false,mastArmed_=false;
    uint32_t aimGeneration_=0,mastClient_=1;
    std::atomic<bool> mastRemote_{false};
    int aimX_=0,aimY_=0;
    int aimPanRate_=0,aimTiltRate_=0;
    const char *mastStatus_="Mast off";
    struct Frame {uint8_t *pixels=nullptr;unsigned width=0,height=0,stride=0;};
    Frame buffers_[3]{};
    int displayed_=-1,pending_=-1;
    uint32_t serial_=0,streamToken_=0;
    uint8_t *jpeg_=nullptr;
    jpeg_decoder_handle_t decoder_=nullptr;
    static void frame(void *self,const uint8_t *jpeg,size_t bytes);
    void decode(const uint8_t *jpeg,size_t bytes);
    void cameraLoop();
    void fieldLoop();
    void mastLoop();
    void stopMastLocked();
};
}
