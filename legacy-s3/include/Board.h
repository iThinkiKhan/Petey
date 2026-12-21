#pragma once
#include <stdint.h>
// Waveshare ESP32-S3-Touch-LCD-3.5B ONLY. See docs/HARDWARE.md.
namespace petey::board {
inline constexpr int width = 320, height = 480;
inline constexpr int lcdCs = 12, lcdClock = 5;
// Measured on the board: the 80 MHz driver default that Waveshare's examples
// use halves the flush, but this panel tears and speckles across the whole
// screen at that rate. The SPI clock is 80 MHz divided by a whole number, so
// the 32 MHz this used to ask for really ran at 26.7 MHz (27-29 ms a frame).
// 40 MHz is exact, 20.7 ms a frame, and Jim saw no speckle (2026-09-25).
// Verify against a panel before changing it; `status` prints panel_diag with
// the clock actually set, and render_diag with what it buys.
// A separate diagnostic build can test a more conservative transfer clock.
#ifndef PETEY_LCD_CLOCK_HZ
#define PETEY_LCD_CLOCK_HZ 40000000
#endif
inline constexpr int32_t lcdClockHz = PETEY_LCD_CLOCK_HZ;
inline constexpr int lcdD0 = 1, lcdD1 = 2, lcdD2 = 3, lcdD3 = 4;
inline constexpr int backlight = 6, sda = 8, scl = 7;
inline constexpr int audioMclk = 44, audioBclk = 13, audioWs = 15;
inline constexpr int audioDout = 16, audioDin = 14;
inline constexpr int sdClock = 11, sdCommand = 10, sdData = 9;
inline constexpr uint8_t expander = 0x20, lcdResetBit = 1;
inline constexpr uint8_t touch = 0x3b, pmic = 0x34, codec = 0x18;
inline constexpr uint8_t imu = 0x6b, rtc = 0x51;
constexpr bool uniquePins() {
    constexpr int pins[] = {lcdCs,lcdClock,lcdD0,lcdD1,lcdD2,lcdD3,backlight,
        sda,scl,audioMclk,audioBclk,audioWs,audioDout,audioDin,sdClock,sdCommand,sdData};
    for (unsigned i=0;i<sizeof(pins)/sizeof(*pins);++i)
        for (unsigned j=i+1;j<sizeof(pins)/sizeof(*pins);++j)
            if (pins[i]==pins[j]) return false;
    return true;
}
static_assert(uniquePins(), "3.5B peripheral pin collision");
}
