#pragma once
#define LV_COLOR_DEPTH 32
#define LV_USE_OS LV_OS_NONE
// Native UI includes all screens, snapshot art and arcade animation objects.
// The P4 uses its separate PSRAM allocator; keep the preview pool large enough.
#define LV_MEM_SIZE (6 * 1024 * 1024)
#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
#define LV_USE_LOG 0
#define LV_USE_SYSMON 0
#define LV_USE_PERF_MONITOR 0
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_USE_THORVG_INTERNAL 0
#define LV_BUILD_EXAMPLES 0
#define LV_FONT_UNSCII_16 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_USE_SNAPSHOT 1
