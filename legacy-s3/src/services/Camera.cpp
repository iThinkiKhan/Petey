#include "services/Camera.h"
#include "core/Mjpeg.h"
#include "core/CameraJpeg.h"
#include "core/CameraJpegFast.h"
#include <new>
#include <WiFi.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#include <lvgl.h>
#include <algorithm>
namespace petey {
namespace {
constexpr size_t jpegCapacity=96*1024,mailCapacity=64*1024,workCapacity=16*1024; // TJpgDec needs ~11 KB at QVGA
// The decoder hits its tables constantly; internal RAM is much faster than PSRAM.
// Borrow it only while the viewer is open, and only with ample headroom.
constexpr size_t internalHeadroom=64*1024;
// Decode no more often than this; the camera sends about 15 fps.
constexpr uint32_t minDecodeGapMs=50;
class Sink:public Stream {
 Mjpeg &parser;std::atomic<bool> &active;std::atomic<uint32_t> &generation;uint32_t expected;
public:
 Sink(Mjpeg &p,std::atomic<bool> &a,std::atomic<uint32_t> &g,uint32_t e):parser(p),active(a),generation(g),expected(e){}
 size_t write(uint8_t c) override{return write(&c,1);}
 size_t write(const uint8_t *p,size_t n) override{if(!active.load()||generation.load()!=expected||WiFi.status()!=WL_CONNECTED)return 0;parser.feed(p,n);return n;}
 int available() override{return 0;}int read() override{return -1;}int peek() override{return -1;}void flush() override{}
};
}
bool Camera::begin(){mutex=xSemaphoreCreateMutex();if(!mutex)return false;
 // Allocate on first view and retain the pool for quick re-entry.
 // Decode on core 1: core 0 carries Wi-Fi, lwIP and the stream reader, and a
 // decoder there starved IDLE0 into the task watchdog (2026-10-23).
 if(xTaskCreatePinnedToCore(decodeTask,"petey-camdec",8192,this,1,&decoder,1)!=pdPASS)return false;
 return xTaskCreatePinnedToCore(task,"petey-camera",8192,this,1,nullptr,0)==pdPASS;}
void Camera::view(bool active,const char *ip){if(!mutex)return;active=active&&gladiatorAddress(ip);
 xSemaphoreTake(mutex,portMAX_DELAY);if(strcmp(host,active?ip:"")){snprintf(host,sizeof(host),"%s",active?ip:"");wanted=false;++generation;stats.at=0;stats.http=0;pending=-1;mailLatest=-1;}xSemaphoreGive(mutex);wanted=active;}
void Camera::snapshot(Model::CameraFrame &out){if(!mutex)return;xSemaphoreTake(mutex,portMAX_DELAY);
 if(pending>=0){displayed=pending;pending=-1;stats.pixels=pixels[displayed];stats.at=ready.at;stats.sequence=ready.sequence;}
 out=stats;out.available=wanted.load()&&out.at&&out.pixels&&uint32_t(millis()-out.at)<600;xSemaphoreGive(mutex);}
void Camera::task(void *p){static_cast<Camera*>(p)->run();}
void Camera::frame(void *p,const uint8_t *data,size_t size){static_cast<Camera*>(p)->offer(data,size);}
// Reader side: copy the complete JPEG into the mailbox slot the decoder is not using.
void Camera::offer(const uint8_t *data,size_t size){if(!wanted.load()||streamGeneration!=generation.load())return;
 xSemaphoreTake(mutex,portMAX_DELAY);
 if(size>mailCapacity||!mail[0]||!mail[1]){++stats.errors;xSemaphoreGive(mutex);return;}
 const int slot=mailBusy==0?1:0;if(mailLatest==slot)mailLatest=-1;xSemaphoreGive(mutex);
 memcpy(mail[slot],data,size);
 xSemaphoreTake(mutex,portMAX_DELAY);if(mailLatest>=0)++stats.dropped; // an undecoded frame is superseded
 mailSize[slot]=size;mailGeneration[slot]=streamGeneration;mailLatest=slot;xSemaphoreGive(mutex);
 if(decoder)xTaskNotifyGive(decoder);
}
void Camera::decodeTask(void *p){static_cast<Camera*>(p)->decodeLoop();}
void Camera::decodeLoop(){for(;;){
 xSemaphoreTake(mutex,portMAX_DELAY);const bool waiting=mailLatest>=0;const uint32_t since=millis()-lastDecode;xSemaphoreGive(mutex);
 if(!waiting){ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(100));continue;}
 if(since<minDecodeGapMs){vTaskDelay(pdMS_TO_TICKS(minDecodeGapMs-since));continue;} // re-read: a newer frame may have landed
 int slot=-1;xSemaphoreTake(mutex,portMAX_DELAY);const int m=mailLatest;
 if(m<0||!wanted.load()||mailGeneration[m]!=generation.load()){mailLatest=-1;xSemaphoreGive(mutex);continue;}
 for(int i=0;i<3;++i)if(i!=displayed&&i!=pending){slot=i;break;}
 if(slot<0){xSemaphoreGive(mutex);vTaskDelay(1);continue;}
 if(!work){xSemaphoreGive(mutex);vTaskDelay(pdMS_TO_TICKS(10));continue;}
 mailLatest=-1;mailBusy=m;const uint32_t start=millis();lastDecode=start;const uint32_t gen=mailGeneration[m];uint8_t *pool=work;xSemaphoreGive(mutex);
 uint8_t used=0;const bool ok=decodeFrame(mail[m],mailSize[m],pool,pixels[slot],used);
 xSemaphoreTake(mutex,portMAX_DELAY);mailBusy=-1;
 if(ok&&wanted.load()&&gen==generation.load()){if(pending>=0)++stats.dropped;pending=slot;ready.at=millis();ready.sequence=++stats.frames;stats.decodeMs=millis()-start;stats.decoder=used;}else ++stats.errors;
 xSemaphoreGive(mutex);vTaskDelay(pdMS_TO_TICKS(5)); // always leave the UI and idle task a gap
}}
// JPEGDEC is much faster, but it is only trusted after it reproduces the
// TJpgDec picture on this board's first real frame; any doubt falls back.
bool Camera::decodeFrame(const uint8_t *data,size_t size,uint8_t *pool,uint16_t *out,uint8_t &used){
 used=0;
 if(!fast&&fastState!=2){void *mem=heap_caps_malloc(sizeof(JPEGDEC),MALLOC_CAP_SPIRAM);if(mem)fast=new(mem) JPEGDEC();else fastState=2;}
 if(fastState==1){if(decodeCameraJpegFast(*fast,data,size,out)){fastFails=0;used=1;return true;}
  if(++fastFails>=5)fastState=2; // repeated failures: stay on TJpgDec this boot
  return decodeCameraJpeg(data,size,pool,workCapacity,out);}
 if(fastState==0){auto *check=static_cast<uint16_t*>(heap_caps_malloc(320*240*2,MALLOC_CAP_SPIRAM));
  const bool slow=decodeCameraJpeg(data,size,pool,workCapacity,out);
  if(slow&&check){fastState=decodeCameraJpegFast(*fast,data,size,check)&&cameraFramesAgree(out,check)?1:2;
   Serial.printf("camera_decoder self-check: %s\n",fastState==1?"JPEGDEC verified":"JPEGDEC rejected, using TJpgDec");}
  if(check)heap_caps_free(check);return slow;}
 return decodeCameraJpeg(data,size,pool,workCapacity,out);
}
void Camera::run(){for(;;){if(!wanted.load()||WiFi.status()!=WL_CONNECTED){
  // Give borrowed internal RAM back once the viewer closes and no decode is running.
  xSemaphoreTake(mutex,portMAX_DELAY);if(work&&workInternal&&mailBusy<0){heap_caps_free(work);work=nullptr;workInternal=false;}xSemaphoreGive(mutex);
  vTaskDelay(pdMS_TO_TICKS(100));continue;}
 if(!work){uint8_t *w=nullptr;bool internal=false;
  if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>internalHeadroom+workCapacity){w=static_cast<uint8_t*>(heap_caps_malloc(workCapacity,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));internal=w!=nullptr;}
  if(!w)w=static_cast<uint8_t*>(heap_caps_malloc(workCapacity,MALLOC_CAP_SPIRAM));
  xSemaphoreTake(mutex,portMAX_DELAY);work=w;workInternal=internal;stats.workInternal=internal;xSemaphoreGive(mutex);}
 if(!jpeg)jpeg=static_cast<uint8_t*>(heap_caps_malloc(jpegCapacity,MALLOC_CAP_SPIRAM));
 for(auto &p:pixels)if(!p)p=static_cast<uint16_t*>(heap_caps_malloc(320*240*2,MALLOC_CAP_SPIRAM));
 for(auto &b:mail)if(!b)b=static_cast<uint8_t*>(heap_caps_malloc(mailCapacity,MALLOC_CAP_SPIRAM));
 if(!jpeg||!work||!pixels[0]||!pixels[1]||!pixels[2]||!mail[0]||!mail[1]){xSemaphoreTake(mutex,portMAX_DELAY);++stats.errors;xSemaphoreGive(mutex);wanted=false;vTaskDelay(pdMS_TO_TICKS(2000));continue;}
 char ip[16];xSemaphoreTake(mutex,portMAX_DELAY);memcpy(ip,host,sizeof(ip));streamGeneration=generation.load();xSemaphoreGive(mutex);
 WiFiClient client;HTTPClient http;http.setConnectTimeout(350);http.setTimeout(400);http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);http.setReuse(false);
 Mjpeg parser(jpeg,jpegCapacity,frame,this);Sink sink(parser,wanted,generation,streamGeneration);
 const int code=http.begin(client,String("http://")+ip+":81/stream")?http.GET():-1;
 xSemaphoreTake(mutex,portMAX_DELAY);++stats.attempts;stats.http=code;if(code!=200&&wanted.load())++stats.errors;xSemaphoreGive(mutex);
 if(code==200){client.setNoDelay(true);http.writeToStream(&sink);}
 http.end();xSemaphoreTake(mutex,portMAX_DELAY);stats.errors+=parser.errors;xSemaphoreGive(mutex);vTaskDelay(pdMS_TO_TICKS(500));
}}
}
