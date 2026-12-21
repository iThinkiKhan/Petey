#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace petey::wav {
inline uint32_t u32(const uint8_t *p) { return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24); }
inline unsigned u16(const uint8_t *p) { return p[0]|(unsigned(p[1])<<8); }
inline void put32(uint8_t *p,uint32_t v) { for(int i=0;i<4;++i) p[i]=uint8_t(v>>(8*i)); }
inline void header(uint8_t *p,uint32_t bytes) {
    memset(p,0,44); memcpy(p,"RIFF",4); put32(p+4,bytes+36); memcpy(p+8,"WAVEfmt ",8);
    put32(p+16,16); p[20]=1; p[22]=1; put32(p+24,16000); put32(p+28,32000);
    p[32]=2; p[34]=16; memcpy(p+36,"data",4); put32(p+40,bytes);
}
struct Pcm { const uint8_t *data=nullptr; size_t bytes=0; };
// Bounded RIFF parsing: accepts ancillary chunks and padding, never compressed audio.
inline Pcm parse(const uint8_t *p,size_t n) {
    if(!p || n<44 || memcmp(p,"RIFF",4) || memcmp(p+8,"WAVE",4) || u32(p+4)!=n-8) return {};
    bool format=false; Pcm pcm;
    for(size_t at=12;at+8<=n;) {
        const size_t size=u32(p+at+4),body=at+8;
        if(size>n-body) return {};
        if(!memcmp(p+at,"fmt ",4)) {
            if(format || size<16 || u16(p+body)!=1 || u16(p+body+2)!=1 || u32(p+body+4)!=16000 ||
               u32(p+body+8)!=32000 || u16(p+body+12)!=2 || u16(p+body+14)!=16) return {};
            format=true;
        } else if(!memcmp(p+at,"data",4)) {
            if(pcm.data || !size || (size&1)) return {};
            pcm={p+body,size};
        }
        if((size&1) && body+size>=n) return {};
        at=body+size+(size&1);
        if(at==n) return format?pcm:Pcm{};
    }
    return {};
}
}
