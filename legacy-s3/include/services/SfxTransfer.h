#pragma once
#include <cstdint>
#include <cstdio>
namespace petey {
// Line-based, acknowledged transfer for prepared SD effects over the USB
// console. A partial file never becomes an active effect.
class SfxTransfer {
public:
    void command(const char *line,bool cardReady);
    ~SfxTransfer();
private:
    FILE *file=nullptr;
    char target[64]={},partial[72]={};
    uint32_t expectedBytes=0,received=0,expectedCrc=0,crc=0xFFFFFFFF;
    static bool validName(const char *name);
    void begin(const char *line,bool cardReady);
    void chunk(const char *encoded);
    void end();
    void abort();
};
}
