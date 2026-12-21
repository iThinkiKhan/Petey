#include "services/RingCameraService.h"
#include "ServiceConfig.h"
#include "ArduinoJson.h"
#include "Mjpeg.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

namespace desktop {
namespace {
constexpr int closed=-2, catalog=-1;
constexpr size_t jpegCapacity=128*1024, frameSize=RingView::width*RingView::height*2;

struct RingRequest {
    esp_http_client_handle_t handle=nullptr;
    RingRequest(const char *path,int timeout) {
        char url[192],authorization[96];
        const int length=std::snprintf(url,sizeof(url),"%s%s",PETEY_RING_URL,path);
        if(length<0 || size_t(length)>=sizeof(url)) return;
        std::snprintf(authorization,sizeof(authorization),"Bearer %s",PETEY_RING_TOKEN);
        esp_http_client_config_t config{};
        config.url=url;
        config.cert_pem=PETEY_RING_CA;
        config.common_name="petey-ring.local";
        config.timeout_ms=timeout;
        config.disable_auto_redirect=true;
        handle=esp_http_client_init(&config);
        if(handle) esp_http_client_set_header(handle,"Authorization",authorization);
    }
    ~RingRequest() {if(handle) esp_http_client_cleanup(handle);}
    int start() {
        if(!handle || esp_http_client_open(handle,0)!=ESP_OK || esp_http_client_fetch_headers(handle)<0) return 0;
        return esp_http_client_get_status_code(handle);
    }
};

RingStatus httpStatus(int code) {
    if(code==503) return RingStatus::SignIn;
    if(code==401 || code==403) return RingStatus::Denied;
    return RingStatus::Unavailable;
}
}

void RingCameraService::begin() {
    configured_=!std::strncmp(PETEY_RING_URL,"https://",8) && std::strlen(PETEY_RING_TOKEN)==64 && PETEY_RING_CA[0];
    if(configured_) xTaskCreate([](void *self){static_cast<RingCameraService*>(self)->run();},"ring-view",7168,this,3,&worker_);
}

void RingCameraService::open(bool active) {
    portENTER_CRITICAL(&mux_);
    ++generation_;
    requested_=active?catalog:closed;
    count_=0;pending_=-1;
    status_=!configured_?RingStatus::Unconfigured:!worker_?RingStatus::Unavailable:RingStatus::Finding;
    portEXIT_CRITICAL(&mux_);
    if(worker_) xTaskNotifyGive(worker_);
}

void RingCameraService::select(unsigned index) {
    portENTER_CRITICAL(&mux_);
    const bool valid=requested_!=closed && index<count_;
    if(valid) {
        ++generation_;
        requested_=int(index);pending_=-1;status_=RingStatus::Connecting;
    }
    portEXIT_CRITICAL(&mux_);
    if(valid && worker_) xTaskNotifyGive(worker_);
}

RingView RingCameraService::view() {
    RingView result;
    const bool online=wifi_.deskOnline();
    portENTER_CRITICAL(&mux_);
    result.status=configured_ && !online?RingStatus::Offline:status_;
    result.count=count_;result.selected=requested_>=0?requested_:-1;
    if(result.selected>=0) std::memcpy(result.name,cameras_[result.selected].name,sizeof(result.name));
    if(result.status==RingStatus::Live) {
        if(pending_>=0) {displayed_=pending_;pending_=-1;}
        if(displayed_>=0) {result.pixels=frames_[displayed_];result.frame=serial_;}
    }
    portEXIT_CRITICAL(&mux_);
    return result;
}

bool RingCameraService::current(uint32_t generation) {
    portENTER_CRITICAL(&mux_);
    const bool same=generation==generation_;
    portEXIT_CRITICAL(&mux_);
    return same && wifi_.deskOnline();
}

void RingCameraService::status(uint32_t generation,RingStatus value) {
    portENTER_CRITICAL(&mux_);
    if(generation==generation_) status_=value;
    portEXIT_CRITICAL(&mux_);
}

void RingCameraService::run() {
    uint32_t handled=0;
    for(;;) {
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(300));
        if(!wifi_.deskOnline()) continue;
        portENTER_CRITICAL(&mux_);
        const auto generation=generation_;
        const int requested=requested_;
        const uint32_t id=requested>=0?cameras_[requested].id:0;
        portEXIT_CRITICAL(&mux_);
        if(generation==handled || requested==closed) continue;
        handled=generation;
        if(requested==catalog) findCameras(generation);
        else stream(generation,id);
    }
}

void RingCameraService::findCameras(uint32_t generation) {
    RingRequest request("/cameras",7500);
    const int code=request.start();
    if(code!=200) {ESP_LOGW("petey-ring","Camera list returned %d",code);status(generation,httpStatus(code));return;}
    constexpr size_t capacity=4096;
    const std::unique_ptr<char[]> content(new(std::nothrow) char[capacity]);
    if(!content) {status(generation,RingStatus::Unavailable);return;}
    const int length=esp_http_client_read_response(request.handle,content.get(),capacity);
    JsonDocument document;
    if(length<=0 || !esp_http_client_is_complete_data_received(request.handle) ||
       deserializeJson(document,static_cast<const char*>(content.get()),length) || !document.is<JsonArray>()) {
        status(generation,RingStatus::Unavailable);return;
    }
    Camera discovered[RingView::maxCameras]{};
    unsigned count=0;
    for(JsonObjectConst row:document.as<JsonArrayConst>()) {
        const uint32_t id=row["id"]|0U;
        const char *name=row["name"]|"Ring camera";
        if(!id) continue;
        discovered[count].id=id;
        std::snprintf(discovered[count].name,sizeof(discovered[count].name),"%s",name);
        if(++count==RingView::maxCameras) break;
    }
    portENTER_CRITICAL(&mux_);
    if(generation==generation_) {
        count_=count;std::memcpy(cameras_,discovered,count*sizeof(Camera));
        status_=count?RingStatus::Connecting:RingStatus::Empty;
    }
    portEXIT_CRITICAL(&mux_);
    ESP_LOGI("petey-ring","Camera list available (%u)",count);
}

void RingCameraService::stream(uint32_t generation,uint32_t id) {
    jpeg_decode_engine_cfg_t engine{};engine.timeout_ms=120;
    if(!decoder_ && jpeg_new_decoder_engine(&engine,&decoder_)!=ESP_OK) {status(generation,RingStatus::Unavailable);return;}
    jpeg_decode_memory_alloc_cfg_t memory{JPEG_DEC_ALLOC_INPUT_BUFFER};
    size_t allocated=0;
    if(!jpeg_) jpeg_=static_cast<uint8_t*>(jpeg_alloc_decoder_mem(jpegCapacity,&memory,&allocated));
    if(!jpeg_) {status(generation,RingStatus::Unavailable);return;}
    char path[40];std::snprintf(path,sizeof(path),"/live/%lu",static_cast<unsigned long>(id));
    RingRequest request(path,4500);
    const int code=request.start();
    if(code!=200) {ESP_LOGW("petey-ring","Live View returned %d",code);status(generation,httpStatus(code));return;}
    streamGeneration_=generation;
    petey::Mjpeg parser(jpeg_,jpegCapacity,jpegFrame,this);
    uint8_t chunk[2048];
    while(current(generation)) {
        const int length=esp_http_client_read(request.handle,reinterpret_cast<char*>(chunk),sizeof(chunk));
        if(length<=0) break;
        parser.feed(chunk,length);
    }
    status(generation,RingStatus::Ended);
}

void RingCameraService::jpegFrame(void *self,const uint8_t *data,size_t length) {
    static_cast<RingCameraService*>(self)->decode(data,length);
}

void RingCameraService::decode(const uint8_t *data,size_t length) {
    if(!current(streamGeneration_)) return;
    jpeg_decode_picture_info_t info{};
    if(jpeg_decoder_get_info(data,length,&info)!=ESP_OK || info.width!=RingView::width || info.height!=RingView::height) return;
    portENTER_CRITICAL(&mux_);
    int slot=0;
    while(slot==displayed_ || slot==pending_) ++slot;
    portEXIT_CRITICAL(&mux_);
    jpeg_decode_memory_alloc_cfg_t memory{JPEG_DEC_ALLOC_OUTPUT_BUFFER};
    size_t allocated=0;
    if(!frames_[slot]) frames_[slot]=static_cast<uint8_t*>(jpeg_alloc_decoder_mem(frameSize,&memory,&allocated));
    const jpeg_decode_cfg_t config{JPEG_DECODE_OUT_FORMAT_RGB565,JPEG_DEC_RGB_ELEMENT_ORDER_BGR,JPEG_YUV_RGB_CONV_STD_BT601};
    uint32_t written=0;
    if(!frames_[slot] || jpeg_decoder_process(decoder_,&config,data,length,frames_[slot],frameSize,&written)!=ESP_OK || written<frameSize) return;
    portENTER_CRITICAL(&mux_);
    const bool first=streamGeneration_==generation_ && status_!=RingStatus::Live;
    if(streamGeneration_==generation_) {pending_=slot;++serial_;status_=RingStatus::Live;}
    portEXIT_CRITICAL(&mux_);
    if(first) ESP_LOGI("petey-ring","Decoded the first Live View frame");
}
}
