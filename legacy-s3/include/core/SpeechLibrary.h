#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
// Names the WAV that speaks a given answer. The firmware derives the name from
// the answer text at runtime; tools/render_speech.py derives it from the same
// text at provisioning time. There is deliberately no phrase table to drift out
// of step with the router: the answer string itself is the only key.
namespace petey::speech {
// Alongside srmodels.bin and facts.json: provisioned, durable, and never
// touched by the cache quota that manages /sdcard/petey/cache.
inline constexpr char directory[]="/sdcard/petey/library/speech";
// Two answers that differ only in case, punctuation or spacing are one
// recording. "Sound off" and "Sound off." should not be two files.
inline size_t slugText(const char *text,char *out,size_t capacity) {
    if(!text || !out || capacity<2) return 0;
    size_t n=0;bool separator=false;
    for(const unsigned char *p=reinterpret_cast<const unsigned char*>(text);*p;++p) {
        unsigned char c=*p;
        if(c>='A' && c<='Z') c+=32;
        if((c>='a' && c<='z') || (c>='0' && c<='9')) {
            if(separator && n) {if(n+1>=capacity) return 0;out[n++]='-';}
            separator=false;
            if(n+1>=capacity) return 0;out[n++]=char(c);
        } else separator=n>0;
    }
    out[n]=0;return n;
}
inline uint32_t fingerprint(const char *normalized,size_t length) {
    uint32_t crc=~0u;
    for(size_t i=0;i<length;++i) {
        crc^=uint8_t(normalized[i]);
        for(unsigned b=0;b<8;++b) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1)));
    }
    return ~crc;
}
// Readable so the card can be inspected by hand, truncated so it stays inside a
// FAT name, and fingerprinted over the whole phrase so truncation cannot make
// two different answers share one recording.
inline constexpr size_t readableLimit=40;
inline bool fileName(const char *text,char *out,size_t capacity) {
    char normalized[256];
    const size_t length=slugText(text,normalized,sizeof(normalized));
    if(!length || capacity<readableLimit+15) return false;
    size_t keep=length<readableLimit?length:readableLimit;
    while(keep && normalized[keep-1]=='-') --keep;
    if(!keep) return false;
    memcpy(out,normalized,keep);
    snprintf(out+keep,capacity-keep,"-%08lx.wav",(unsigned long)fingerprint(normalized,length));
    return true;
}
inline bool path(const char *text,char *out,size_t capacity) {
    char name[readableLimit+16];
    if(!fileName(text,name,sizeof(name))) return false;
    const int written=snprintf(out,capacity,"%s/%s",directory,name);
    return written>0 && size_t(written)<capacity;
}
}
