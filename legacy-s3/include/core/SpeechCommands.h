#pragma once
#include <stddef.h>
#include <stdint.h>
#include <cstring>
namespace petey {
struct SpeechCommand {const char *spoken,*command;};
inline constexpr SpeechCommand speechCommands[]={
    {"start five minute timer","set timer five minutes"},{"start focus timer","set timer twenty five minutes"},
    {"start stopwatch","start stopwatch"},{"pause stopwatch","pause stopwatch"},{"reset stopwatch","reset stopwatch"},
    {"go home","home"},{"show status","status"},{"dim screen","brightness 50"},{"bright screen","brightness 100"},
    {"mute sound","mute"},{"enable sound","unmute"},{"who are you","who are you"},
    {"let us play","play"},{"play numbers","play numbers"},{"play memory","play memory"},{"play story","play story"},
    {"choose one","choose one"},{"choose two","choose two"},{"choose three","choose three"},
    {"next please","next"},{"replay please","replay"},{"stop playing","stop play"}
};
inline const char *speechCommand(unsigned id,float confidence) {
    return id>0 && id<=sizeof(speechCommands)/sizeof(*speechCommands) && confidence>=.80f && confidence<=1.0f?speechCommands[id-1].command:nullptr;
}
// Validate all offsets before passing an SD binary to the ESP-SR loader,
// whose native API does not accept a byte count.
inline bool speechModelPack(const uint8_t *data,size_t size) {
    if(!data || size<4 || size>4*1024*1024) return false;
    auto number=[](const uint8_t *p) {return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);};
    const uint32_t count=number(data);if(!count || count>8) return false;size_t at=4;
    for(unsigned i=0;i<count;++i) {
        if(at+36>size || !memchr(data+at,0,32) || !data[at]) return false;
        const auto files=number(data+at+32);at+=36;if(!files || files>32) return false;
        for(unsigned j=0;j<files;++j) {
            if(at+40>size || !memchr(data+at,0,32) || !data[at]) return false;
            const size_t offset=number(data+at+32),bytes=number(data+at+36);
            if(!bytes || offset>size || bytes>size-offset) return false;at+=40;
        }
    }
    return true;
}
inline bool supportedSpeechModelPack(const uint8_t *data,size_t size) {
    if(size!=3340296 || !speechModelPack(data,size)) return false;
    uint32_t crc=~0u;for(size_t i=0;i<size;++i) {crc^=data[i];for(unsigned b=0;b<8;++b) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1)));}
    return ~crc==0xdaee6f9bu; // Shipped ESP32-S3 models in pinned pioarduino 55.03.311.
}
}
