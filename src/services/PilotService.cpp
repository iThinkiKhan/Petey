#include "services/PilotService.h"
#include "ServiceConfig.h"
#include "Mjpeg.h"
#include "Gladiator.h"
#include "ArduinoJson.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace desktop {
namespace {
uint32_t nowMs(){return static_cast<uint32_t>(esp_timer_get_time()/1000);}
constexpr size_t maxJpeg=192*1024,maxPixels=800*608;
struct Http {
    esp_http_client_handle_t handle;
    explicit Http(const char *url,int timeout) {
        esp_http_client_config_t config{};
        config.url=url;config.timeout_ms=timeout;config.disable_auto_redirect=true;config.buffer_size=4096;
        handle=esp_http_client_init(&config);
    }
    ~Http(){if(handle) esp_http_client_cleanup(handle);}
    bool start(const char *body=nullptr) {
        if(!handle) return false;
        int length=body?std::strlen(body):0;
        if(body) {
            esp_http_client_set_method(handle,HTTP_METHOD_POST);
            esp_http_client_set_header(handle,"Content-Type","application/json");
        }
        if(esp_http_client_open(handle,length)!=ESP_OK) return false;
        if(length && esp_http_client_write(handle,body,length)!=length) return false;
        return esp_http_client_fetch_headers(handle)>=0;
    }
};
bool gateway(const char *path,JsonDocument &doc,const char *body=nullptr) {
    char url[96];std::snprintf(url,sizeof(url),"http://%s%s",PETEY_FIELD_GATEWAY,path);
    Http request(url,180);
    if(!request.start(body)) return false;
    int status=esp_http_client_get_status_code(request.handle);
    if(status!=(body?202:200)) return false;
    const int64_t size=esp_http_client_get_content_length(request.handle);
    if(size<2 || size>49152) return false;
    auto *data=static_cast<char*>(std::malloc(size));
    if(!data) return false;
    const auto bytes=esp_http_client_read_response(request.handle,data,size);
    const bool ok=bytes==size && !deserializeJson(doc,data,bytes);
    std::free(data);return ok;
}
FieldReport readField() {
    JsonDocument doc;
    FieldReport report;
    uint32_t started=nowMs();
    if(!gateway("/api/field",doc)) return report;
    auto c=doc["controller"];
    if(doc["connected"]!=true || !c["epoch"].is<uint32_t>() || !c["s3Ms"].is<uint32_t>() ||
       !c["client"].is<uint32_t>() || !c["batteryLockout"].is<bool>() || !c["armed"].is<bool>()) return report;
    unsigned age=std::max(doc["telemetryAgeMs"] | 250U,c["transportAgeMs"] | 250U);
    if(age>=250 || nowMs()-started>=250-age) return report;
    report.connected=true;report.at=started-age;
    report.epoch=c["epoch"];report.owner=c["client"];report.robotMs=c["s3Ms"];
    report.armed=c["armed"];report.lockout=c["batteryLockout"];
    auto result=doc["lastResult"];
    if((result["result"] | 0)!=0) {
        report.rejectedClient=result["client"];report.rejectedSequence=result["sequence"];
    }
    return report;
}
bool send(const TrackCommand &cmd) {
    char body[220];
    std::snprintf(body,sizeof(body),
        "{\"epoch\":%lu,\"client\":%lu,\"sequence\":%lu,\"observedMs\":%lu,"
        "\"operation\":%d,\"deadman\":%d,\"overdrive\":0,\"power\":%d,\"left\":%d,\"right\":%d}",
        (unsigned long)cmd.epoch,(unsigned long)cmd.client,(unsigned long)cmd.sequence,(unsigned long)cmd.observedMs,
        cmd.operation,int(cmd.left!=0 || cmd.right!=0),cmd.power,cmd.left,cmd.right);
    JsonDocument receipt;
    return gateway("/api/control",receipt,body) && receipt["queued"]==true;
}
bool sendMast(uint32_t token,uint32_t &sequence,int operation,int pan=0,int tilt=0) {
    char body[140];
    std::snprintf(body,sizeof(body),"{\"session\":%lu,\"sequence\":%lu,\"operation\":%d,\"pan\":%d,\"tilt\":%d}",
        (unsigned long)token,(unsigned long)++sequence,operation,pan,tilt);
    JsonDocument receipt;
    return gateway("/api/mast",receipt,body) && receipt["queued"]==true;
}
enum MastOperation {MastStop=0,MastHold=1,MastMove=2,MastRenew=4,MastJog=6,MastArm=7,MastArmPositions=8,MastRateJog=9};
bool mastOutputsReady(const JsonDocument &m) {
    const int hz=m["pwmFrequencyHz"]|0;
    return m["gpio10OutputEnabled"]==true && m["gpio13OutputEnabled"]==true && hz>=50 && hz<=100;
}
bool readNudge(const JsonDocument &m,const char *angle,const char *low,const char *high,
               int direction,int step,int limit,int &target) {
    if(!m[angle].is<float>() || !m[low].is<float>() || !m[high].is<float>()) return false;
    return mastNudge(m[angle].as<float>(),m[low].as<float>(),m[high].as<float>(),direction,step,limit,target);
}
}

bool PilotService::begin() {
    drive_.client=esp_random();if(!drive_.client) drive_.client=1;
    mastClient_=esp_random()|1;
    if(xTaskCreate([](void *p){static_cast<PilotService*>(p)->fieldLoop();},"petey-field",10240,this,3,&fieldTask_)!=pdPASS) return false;
    if(xTaskCreate([](void *p){static_cast<PilotService*>(p)->mastLoop();},"petey-mast",8192,this,2,nullptr)!=pdPASS) return false;
    initialized_=xTaskCreate([](void *p){static_cast<PilotService*>(p)->cameraLoop();},"petey-video",10240,this,2,nullptr)==pdPASS;
    return initialized_;
}
void PilotService::open(bool active) {
    portENTER_CRITICAL(&mux_);
    drive_.stop();drive_.open=active;drive_.hasFrame=false;pending_=-1;
    stopMastLocked();
    if(active) {drive_.field={};drive_.power=25;}
    ++generation_;streaming_=active;
    portEXIT_CRITICAL(&mux_);
    if(active && initialized_ && wifi_.fieldConfigured()) wifi_.selectField(true);
    if(fieldTask_) xTaskNotifyGive(fieldTask_);
}
void PilotService::arm() {
    portENTER_CRITICAL(&mux_);drive_.arm(nowMs());portEXIT_CRITICAL(&mux_);
    if(fieldTask_) xTaskNotifyGive(fieldTask_);
}
void PilotService::stop() {
    portENTER_CRITICAL(&mux_);drive_.stop();stopMastLocked();portEXIT_CRITICAL(&mux_);
    if(fieldTask_) xTaskNotifyGive(fieldTask_);
}
void PilotService::stopMastLocked() {
    if(mastWanted_) ++aimGeneration_;
    mastWanted_=mastArmed_=false;aimX_=aimY_=aimPanRate_=aimTiltRate_=0;mastStatus_="Mast off";
}
void PilotService::armMast() {
    portENTER_CRITICAL(&mux_);
    if(mastWanted_) stopMastLocked();
    else if(drive_.live(nowMs()) && drive_.linked(nowMs()) && !drive_.field.lockout) {
        mastWanted_=true;++aimGeneration_;mastStatus_="Arming mast";
    }
    portEXIT_CRITICAL(&mux_);
}
void PilotService::aim(int x,int y) {
    portENTER_CRITICAL(&mux_);
    aimX_=mastArmed_?mastDirection(x,aimX_):0;
    aimY_=mastArmed_?mastDirection(y,aimY_):0;
    aimPanRate_=aimX_*std::min(100,std::abs(x));
    aimTiltRate_=aimY_*std::min(100,std::abs(y));
    portEXIT_CRITICAL(&mux_);
}
PilotView PilotService::update(int left,int right,int power) {
    uint32_t now=nowMs();
    PilotView view;
    const bool online=wifi_.fieldOnline();
    portENTER_CRITICAL(&mux_);
    if(drive_.phase==DrivePhase::Driving && (!online || now-drive_.touchAt>=250 || !drive_.live(now) || !drive_.linked(now))) drive_.stop();
    drive_.touchAt=now;drive_.power=power;
    drive_.left=drive_.phase==DrivePhase::Driving?left:0;drive_.right=drive_.phase==DrivePhase::Driving?right:0;
    if(pending_>=0){displayed_=pending_;pending_=-1;}
    if(displayed_>=0) {
        const auto &f=buffers_[displayed_];view.pixels=f.pixels;view.frame=serial_;view.width=f.width;view.height=f.height;view.stride=f.stride;
    }
    const bool linked=drive_.linked(now);
    view.live=drive_.live(now) && online;view.ready=drive_.ready(now) && view.live;
    view.driving=drive_.phase==DrivePhase::Driving && view.live;
    view.mastReady=view.live && linked && !drive_.field.lockout;
    view.mastArmed=mastArmed_;view.mastStatus=mastStatus_;
    view.status=!initialized_?"Controller unavailable":!wifi_.fieldConfigured()?"Set field Wi-Fi password":
        !online?"Joining robot Wi-Fi":!linked?"Waiting for robot":
        !view.live?"Waiting for camera":drive_.field.lockout?"Battery lockout":view.driving?"Tracks armed":
        drive_.phase==DrivePhase::Stopping?"Stopping":drive_.phase!=DrivePhase::Idle?"Arming":
        drive_.field.armed?"Tracks in use":"Tracks disarmed";
    portEXIT_CRITICAL(&mux_);
    return view;
}
void PilotService::fieldLoop() {
    for(;;) {
        const uint32_t generation=generation_.load();
        const bool online=wifi_.fieldOnline();
        portENTER_CRITICAL(&mux_);
        const bool stopping=drive_.phase==DrivePhase::Stopping;
        portEXIT_CRITICAL(&mux_);
        if(streaming_ && online && !stopping) {
            const auto field=readField();
            portENTER_CRITICAL(&mux_);
            if(generation==generation_) drive_.observe(field,nowMs());
            portEXIT_CRITICAL(&mux_);
        }
        TrackCommand cmd;
        portENTER_CRITICAL(&mux_);
        if(!online) drive_.stop();
        const bool transmit=drive_.next(nowMs(),cmd);
        portEXIT_CRITICAL(&mux_);
        if(transmit && wifi_.fieldOnline() && (cmd.operation==0 || generation==generation_) && !send(cmd)) stop();
        portENTER_CRITICAL(&mux_);
        if(!drive_.open && drive_.phase==DrivePhase::Idle && !mastRemote_) wifi_.selectField(false);
        portEXIT_CRITICAL(&mux_);
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(streaming_ && online?50:180));
    }
}
void PilotService::mastLoop() {
    bool remote=false;
    uint32_t remoteGeneration=0,token=0,sequence=0,enabledAt=0;
    uint32_t firstRenewal=0,pendingSequence=0,pendingAt=0;
    int previousX=0,previousY=0;
    for(;;) {
        const uint32_t now=nowMs();
        const bool online=wifi_.fieldOnline();
        const char *interrupted=nullptr;
        portENTER_CRITICAL(&mux_);
        if(mastWanted_) {
            if(!online || !drive_.linked(now)) interrupted="Mast lost robot link";
            else if(drive_.field.lockout) interrupted="Mast battery lockout";
            else if(!drive_.live(now)) interrupted="Mast lost camera";
            else if(now-drive_.touchAt>=250) interrupted="Mast input stalled";
            if(interrupted) {stopMastLocked();mastStatus_=interrupted;}
        }
        const bool requested=mastWanted_;
        const auto generation=aimGeneration_;
        portEXIT_CRITICAL(&mux_);
        if(interrupted) ESP_LOGW("petey","%s",interrupted);

        if(remote && (generation!=remoteGeneration || !requested)) {
            if(online) {
                JsonDocument m;
                if(gateway("/api/mast",m) && m["enabled"]==true && m["owner"]==mastClient_)
                    sendMast(m["session"]|mastClient_,sequence,MastStop);
            }
            remote=false;mastRemote_=false;token=sequence=0;
        }

        bool fail=false;
        const char *notice="Arming mast";
        bool active=false;
        if(requested && !remote) {
            mastRemote_=true;remote=true;remoteGeneration=generation;enabledAt=now;
            previousX=previousY=0;
            firstRenewal=pendingSequence=0;
            JsonDocument m;
            if(!gateway("/api/mast",m) || m["fresh"]!=true) notice="Mast status unavailable";
            else if(m["safe"]!=true) notice="Mast safety inhibit";
            else if(m["enabled"]!=false || m["testActive"]!=false) notice="Mast in use";
            else if(m["calibrated"]!=true && m["positionsReady"]!=true) notice="Mast needs calibration";
            else if(!sendMast(mastClient_,sequence,m["positionsReady"]==true?MastArmPositions:MastArm)) notice="Mast arm send failed";
            else notice=nullptr;
            fail=notice!=nullptr;
            if(!fail) notice="Arming mast";
        } else if(remote) {
            JsonDocument m;
            fail=!gateway("/api/mast",m) || m["fresh"]!=true || m["safe"]!=true;
            const uint32_t session=m["session"]|0U;
            const uint32_t acknowledged=m["sequence"]|0U;
            const bool positions=m["positionsReady"]==true;
            const bool owned=!fail && m["enabled"]==true && m["owner"]==mastClient_ && session;
            if(fail) notice="Mast status unavailable";
            else if(!owned) {
                if(token || now-enabledAt>=650 || (m["enabled"]==true && m["owner"]!=mastClient_)) {
                    fail=true;notice=token?"Mast session ended":"Mast arm unconfirmed";
                }
            } else if(!mastOutputsReady(m) || (token && session!=token)) {
                fail=true;notice="Mast outputs unconfirmed";
            } else if(!firstRenewal) {
                if(!positions && (m["commandedPanDeg"]!=0 || m["commandedTiltDeg"]!=0)) {
                    fail=true;notice="Mast neutral unconfirmed";
                }
                else {
                    token=session;sequence=acknowledged;
                    fail=!sendMast(token,sequence,MastRenew);
                    if(fail) notice="Mast renew send failed";
                    firstRenewal=sequence;
                }
            } else if(acknowledged<firstRenewal) {
                fail=now-enabledAt>=650;
                if(fail) notice="Mast renew unconfirmed";
            } else {
                active=true;notice="Mast armed";
                // Read the current touch after the HTTP read. A release or
                // mode change during the read takes priority over motion.
                portENTER_CRITICAL(&mux_);
                const bool current=mastWanted_ && generation==aimGeneration_;
                const int x=aimX_,y=aimY_;
                const int panRate=aimPanRate_,tiltRate=aimTiltRate_;
                portEXIT_CRITICAL(&mux_);
                if(current) {
                    const bool held=x||y,changed=x!=previousX || y!=previousY;
                    int op=MastRenew,pan=0,tilt=0;
                    const bool leasedJog=!positions && m["leasedRateJog"]==true;
                    if(leasedJog && (held || changed)) {op=MastRateJog;pan=panRate;tilt=tiltRate;}
                    else if(changed && !held) op=MastHold;
                    else if(positions && held && changed) {op=MastJog;pan=x;tilt=y;}
                    else if(!positions && held) {
                        fail=!readNudge(m,"commandedPanDeg","panMinDeg","panMaxDeg",x,5,45,pan) ||
                             !readNudge(m,"commandedTiltDeg","tiltMinDeg","tiltMaxDeg",y,2,20,tilt);
                        if(!fail && (pan!=std::lround(m["commandedPanDeg"].as<float>()*10) ||
                                     tilt!=std::lround(m["commandedTiltDeg"].as<float>()*10))) op=MastMove;
                    }
                    if(acknowledged>=pendingSequence) pendingSequence=0;
                    if(fail) notice="Mast position invalid";
                    if(pendingSequence && now-pendingAt>=300) {fail=true;notice="Mast command unconfirmed";}
                    // Release either axis even if the last jog is awaiting acknowledgement.
                    const bool release=op==MastHold || (op==MastRateJog && ((!x && previousX) || (!y && previousY)));
                    if(!fail && (!pendingSequence || release)) {
                        fail=!sendMast(token,sequence,op,pan,tilt);
                        if(fail) notice="Mast command send failed";
                        if(op!=MastRenew) {
                            if(!pendingSequence) pendingAt=now;
                            pendingSequence=sequence;
                        }
                        previousX=x;previousY=y;
                    }
                }
            }
        }
        portENTER_CRITICAL(&mux_);
        const bool current=generation==aimGeneration_ && requested;
        const bool newlyArmed=current && !fail && active && !mastArmed_;
        if(current) {
            if(fail) {stopMastLocked();mastStatus_=notice;}
            else {mastArmed_=active;mastStatus_=notice;}
        }
        portEXIT_CRITICAL(&mux_);
        if(current && fail) ESP_LOGW("petey","%s",notice);
        if(newlyArmed) ESP_LOGI("petey","Mast armed; left stick pan and tilt ready");
        vTaskDelay(pdMS_TO_TICKS(remote?75:120));
    }
}
void PilotService::frame(void *self,const uint8_t *jpeg,size_t bytes){static_cast<PilotService*>(self)->decode(jpeg,bytes);}
void PilotService::decode(const uint8_t *data,size_t bytes) {
    if(!streaming_ || streamToken_!=generation_) return;
    jpeg_decode_picture_info_t info{};
    if(jpeg_decoder_get_info(data,bytes,&info)!=ESP_OK || !info.width || !info.height || info.width>800 || info.height>600) return;
    const unsigned stride=(info.width+15)&~15U;
    // All supported CAM widths (160, 320, 640, 800) are MCU aligned.
    if(stride!=info.width) return;
    portENTER_CRITICAL(&mux_);
    int slot=0;while(slot==displayed_ || slot==pending_) ++slot;
    portEXIT_CRITICAL(&mux_);
    auto &f=buffers_[slot];
    jpeg_decode_memory_alloc_cfg_t memory{JPEG_DEC_ALLOC_OUTPUT_BUFFER};
    size_t allocated=0;
    if(!f.pixels) f.pixels=static_cast<uint8_t*>(jpeg_alloc_decoder_mem(maxPixels*2,&memory,&allocated));
    const jpeg_decode_cfg_t cfg{JPEG_DECODE_OUT_FORMAT_RGB565,JPEG_DEC_RGB_ELEMENT_ORDER_BGR,JPEG_YUV_RGB_CONV_STD_BT601};
    uint32_t count=0;
    if(!f.pixels || jpeg_decoder_process(decoder_,&cfg,data,bytes,f.pixels,maxPixels*2,&count)!=ESP_OK || count<stride*info.height*2) return;
    f.width=info.width;f.height=info.height;f.stride=stride*2;
    portENTER_CRITICAL(&mux_);
    if(streaming_ && streamToken_==generation_) {
        pending_=slot;++serial_;drive_.frameAt=nowMs();drive_.hasFrame=true;
    }
    portEXIT_CRITICAL(&mux_);
}
void PilotService::cameraLoop() {
    for(;;) {
        vTaskDelay(pdMS_TO_TICKS(200));
        if(!streaming_ || !wifi_.fieldOnline()) continue;
        streamToken_=generation_;
        JsonDocument visual;
        if(!gateway("/api/visual",visual)) continue;
        const char *ip=visual["cameraIp"];
        if(!petey::gladiatorAddress(ip)) continue;
        jpeg_decode_engine_cfg_t engine{};engine.timeout_ms=120;
        if(!decoder_ && jpeg_new_decoder_engine(&engine,&decoder_)!=ESP_OK) continue;
        jpeg_decode_memory_alloc_cfg_t memory{JPEG_DEC_ALLOC_INPUT_BUFFER};
        size_t allocated=0;
        if(!jpeg_) jpeg_=static_cast<uint8_t*>(jpeg_alloc_decoder_mem(maxJpeg,&memory,&allocated));
        if(!jpeg_) continue;
        char url[64];std::snprintf(url,sizeof(url),"http://%s:81/stream",ip);
        Http stream(url,400);
        if(!stream.start() || esp_http_client_get_status_code(stream.handle)!=200) continue;
        petey::Mjpeg parser(jpeg_,maxJpeg,frame,this);
        uint8_t chunk[2048];
        while(streaming_ && streamToken_==generation_ && wifi_.fieldOnline()) {
            int size=esp_http_client_read(stream.handle,reinterpret_cast<char*>(chunk),sizeof(chunk));
            if(size<=0) break;
            parser.feed(chunk,size);
        }
        portENTER_CRITICAL(&mux_);
        if(streamToken_==generation_) {drive_.hasFrame=false;drive_.stop();}
        portEXIT_CRITICAL(&mux_);
    }
}
}
