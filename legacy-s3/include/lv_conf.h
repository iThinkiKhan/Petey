#ifndef LV_CONF_H
#define LV_CONF_H
#include <stdint.h>
#define LV_COLOR_DEPTH 16
// The panel and the QSPI driver both want big-endian RGB565.  Producing it
// here lets the flush hand the draw buffer straight to DMA instead of
// byte-swapping every pixel through the CPU first.
#define LV_COLOR_16_SWAP 1
#define LV_MEM_CUSTOM 0
#define LV_MEM_SIZE (128U * 1024U)
#if defined(ARDUINO_ARCH_ESP32)
#define LV_MEM_POOL_INCLUDE "LvPool.h"
#define LV_MEM_POOL_ALLOC petey_lv_pool_alloc
#include <esp_attr.h>
// The panel only accepts whole-screen writes, so every change repaints all
// 153,600 pixels and these blend and fill loops are the frame time. Running
// them from flash pays a cache miss per span; pin them in internal memory.
#define LV_ATTRIBUTE_FAST_MEM IRAM_ATTR
#endif
#define LV_DISP_DEF_REFR_PERIOD 20
#define LV_INDEV_DEF_READ_PERIOD 8
#define LV_TICK_CUSTOM 0
#define LV_DPI_DEF 130
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14
#define LV_USE_QRCODE 1
#define LV_USE_SJPG 1
#define LV_USE_LOG 0
#define LV_USE_PERF_MONITOR 0
#define LV_USE_MEM_MONITOR 0
#define LV_BUILD_EXAMPLES 0
#define LV_USE_DEMO_WIDGETS 0
#define LV_USE_DEMO_BENCHMARK 0
#endif
