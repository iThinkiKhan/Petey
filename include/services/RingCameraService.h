#pragma once
#include "core/RingCameras.h"
#include "services/WifiService.h"
#include "driver/jpeg_decode.h"

namespace desktop {
class RingCameraService final:public RingActions {
public:
    explicit RingCameraService(WifiService &wifi):wifi_(wifi){}
    void begin();
    void open(bool active) override;
    void select(unsigned index) override;
    RingView view() override;
private:
    struct Camera {uint32_t id;char name[64];};
    WifiService &wifi_;
    TaskHandle_t worker_=nullptr;
    portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
    Camera cameras_[RingView::maxCameras]{};
    unsigned count_=0;
    int requested_=-2,displayed_=-1,pending_=-1;
    RingStatus status_=RingStatus::Unconfigured;
    bool configured_=false;
    uint32_t generation_=0,streamGeneration_=0,serial_=0;
    uint8_t *frames_[3]{},*jpeg_=nullptr;
    jpeg_decoder_handle_t decoder_=nullptr;
    void run();
    void findCameras(uint32_t generation);
    void stream(uint32_t generation,uint32_t id);
    bool current(uint32_t generation);
    void status(uint32_t generation,RingStatus value);
    static void jpegFrame(void *self,const uint8_t *data,size_t length);
    void decode(const uint8_t *data,size_t length);
};
}
