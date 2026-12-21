#pragma once
#include <cstdint>
namespace desktop {
inline constexpr int defaultSpeakerVolume=70;
inline constexpr int minSpeakerVolume=10,maxSpeakerVolume=100;
enum class NetworkPhase {Unconfigured, Starting, Joining, Online, Retry, Failed};
struct NetworkSnapshot {NetworkPhase phase=NetworkPhase::Starting;bool connected=false;int rssi=-127;char ip[16]{};char radioVersion[24]{};};
struct AudioSnapshot {bool initialized=false,speaker=false,microphone=false;};
// Backlight percent Jim can choose in Settings; Petey dims below it while napping.
inline constexpr int defaultBrightness=80,minBrightness=20,maxBrightness=100;
// Live measurements from the P4 itself (firmware only; host checks use fixtures).
struct VitalsSnapshot {
    bool valid=false;
    uint16_t fps=0;                 // frames presented in the last second
    uint16_t renderTenths=0;        // mean LVGL render time per frame, 0.1 ms
    uint16_t flushTenths=0;         // of that, time in the display driver (copy, rotate, buffer swap)
    uint16_t uiTenths=0;            // worst UI tick in the last second, 0.1 ms
    uint8_t load[2]{};              // percent busy, per core
    uint32_t internalFree=0,internalTotal=0,internalLow=0,psramFree=0,psramTotal=0,uptime=0;
    int16_t tempTenths=INT16_MIN;   // die temperature, 0.1 C; INT16_MIN when unavailable
    uint16_t revision=0;            // chip revision, e.g. 302 for v3.2
};
inline unsigned reconnectDelay(unsigned failures) {return failures>=5?30000u:(1000u<<failures);}
}
