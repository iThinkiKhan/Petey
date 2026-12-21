#pragma once
#include "core/Model.h"
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
class JPEGDEC;
namespace petey {
// Two tasks: the reader drains the MJPEG socket and keeps only the newest frame
// in a two-slot mailbox; the decoder always starts on that newest frame. Frames
// never queue behind a decode, so what is shown is as fresh as decoding allows.
class Camera {
public:
 bool begin();void view(bool active,const char *ip);void snapshot(Model::CameraFrame &out);
private:
 std::atomic<bool> wanted{false};std::atomic<uint32_t> generation{0};uint32_t streamGeneration=0;SemaphoreHandle_t mutex=nullptr;char host[16]="";
 uint16_t *pixels[3]={};uint8_t *jpeg=nullptr,*work=nullptr,*mail[2]={};size_t mailSize[2]={};uint32_t mailGeneration[2]={};
 int displayed=-1,pending=-1,mailLatest=-1,mailBusy=-1;Model::CameraFrame stats,ready;uint32_t lastDecode=0;TaskHandle_t decoder=nullptr;bool workInternal=false;
 JPEGDEC *fast=nullptr;uint8_t fastState=0;uint8_t fastFails=0; // 0 unchecked, 1 verified, 2 disabled
 bool decodeFrame(const uint8_t*,size_t,uint8_t*,uint16_t*,uint8_t &used);
 static void task(void*);void run();static void frame(void*,const uint8_t*,size_t);void offer(const uint8_t*,size_t);
 static void decodeTask(void*);void decodeLoop();
};
}
