#include "services/SfxTransfer.h"
#include "core/SoundCues.h"
#include <Arduino.h>
#include <mbedtls/base64.h>
#include <cerrno>
#include <cstring>
#include <sys/stat.h>
namespace petey {
SfxTransfer::~SfxTransfer() {if(file) fclose(file);}
bool SfxTransfer::validName(const char *name) {
    for(unsigned k=0;k<unsigned(Sfx::Count);++k) {
        if(!strcmp(name,sfxNames[k])) return true;
        for(unsigned v=2;v<=8;++v) {
            char candidate[20];snprintf(candidate,sizeof(candidate),"%s-%u",sfxNames[k],v);
            if(!strcmp(name,candidate)) return true;
        }
    }
    return false;
}
void SfxTransfer::begin(const char *line,bool cardReady) {
    if(file) {Serial.println("FX ERROR busy; finish or abort the current file");return;}
    char name[20]={},extra=0;unsigned bytes=0,checksum=0;
    if(sscanf(line,"fxbegin %19s %u %x %c",name,&bytes,&checksum,&extra)!=3 ||
       !validName(name) || bytes<44 || bytes>44+16000u*2u*6u) {
        Serial.println("FX ERROR use: fxbegin <effect[-2..-8]> <44..192044 bytes> <crc32 hex>");return;
    }
    if(!cardReady) {Serial.println("FX ERROR SD card is unavailable");return;}
    if((mkdir("/sdcard/petey",0755)!=0 && errno!=EEXIST) ||
       (mkdir("/sdcard/petey/sfx",0755)!=0 && errno!=EEXIST)) {
        Serial.println("FX ERROR cannot create /petey/sfx");return;
    }
    snprintf(target,sizeof(target),"/sdcard/petey/sfx/%s.wav",name);
    snprintf(partial,sizeof(partial),"%s.part",target);
    file=fopen(partial,"wb");
    if(!file) {Serial.println("FX ERROR cannot open partial file");return;}
    expectedBytes=bytes;expectedCrc=checksum;received=0;crc=0xFFFFFFFF;
    Serial.printf("FX READY %s %u\n",name,bytes);
}
void SfxTransfer::chunk(const char *encoded) {
    if(!file) {Serial.println("FX ERROR no active file");return;}
    uint8_t raw[128];size_t length=0;
    if(mbedtls_base64_decode(raw,sizeof(raw),&length,
        reinterpret_cast<const unsigned char*>(encoded),strlen(encoded))!=0 ||
       !length || length>expectedBytes-received || fwrite(raw,1,length,file)!=length) {
        Serial.println("FX ERROR invalid chunk or SD write failed; use fxabort");return;
    }
    for(size_t i=0;i<length;++i) {
        crc^=raw[i];for(unsigned bit=0;bit<8;++bit) crc=(crc>>1)^((crc&1)?0xEDB88320u:0);
    }
    received+=uint32_t(length);
    Serial.printf("FX NEXT %u\n",received);
}
static uint32_t little32(const uint8_t *p) {
    return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}
static bool validWav(const char *path,uint32_t bytes) {
    FILE *check=fopen(path,"rb");if(!check) return false;
    uint8_t h[44]={};const bool read=fread(h,1,44,check)==44 && !ferror(check);fclose(check);
    if(!read || memcmp(h,"RIFF",4) || memcmp(h+8,"WAVEfmt ",8) ||
       memcmp(h+36,"data",4)) return false;
    const unsigned format=unsigned(h[20])|(unsigned(h[21])<<8);
    const unsigned channels=unsigned(h[22])|(unsigned(h[23])<<8);
    const unsigned bits=unsigned(h[34])|(unsigned(h[35])<<8);
    return little32(h+4)==bytes-8 && little32(h+16)==16 && format==1 &&
           channels==1 && little32(h+24)==16000 && bits==16 &&
           little32(h+40)==bytes-44;
}
void SfxTransfer::end() {
    if(!file) {Serial.println("FX ERROR no active file");return;}
    const bool wrote=fflush(file)==0 && ferror(file)==0;
    const bool closed=fclose(file)==0;file=nullptr;
    if(!wrote || !closed || received!=expectedBytes || (crc^0xFFFFFFFFu)!=expectedCrc ||
       !validWav(partial,expectedBytes)) {
        Serial.printf("FX ERROR verification failed bytes=%u/%u crc=%08X/%08X; partial retained\n",
            received,expectedBytes,unsigned(crc^0xFFFFFFFFu),unsigned(expectedCrc));return;
    }
    char previous[80]={};
    struct stat old{};const bool exists=stat(target,&old)==0;
    if(exists) {
        struct stat saved{};
        for(unsigned version=1;version<=99;++version) {
            if(version==1) snprintf(previous,sizeof(previous),"%s.previous",target);
            else snprintf(previous,sizeof(previous),"%s.previous-%u",target,version);
            if(stat(previous,&saved)!=0 && errno==ENOENT) break;
            previous[0]=0;
        }
        if(!previous[0] || rename(target,previous)!=0) {
            Serial.println("FX ERROR prior effect could not be preserved; partial retained");return;
        }
    }
    if(rename(partial,target)!=0) {
        if(exists) rename(previous,target);
        Serial.println("FX ERROR final rename failed; prior effect restored");return;
    }
    Serial.printf("FX OK %s %u %08X\n",target,received,unsigned(expectedCrc));
}
void SfxTransfer::abort() {
    if(file) {fclose(file);file=nullptr;}
    // The partial is inert and retained for diagnosis; the active clip is safe.
    Serial.println("FX ABORT partial retained");
}
void SfxTransfer::command(const char *line,bool cardReady) {
    if(!strncmp(line,"fxbegin ",8)) begin(line,cardReady);
    else if(!strncmp(line,"fxchunk ",8)) chunk(line+8);
    else if(!strcmp(line,"fxend")) end();
    else if(!strcmp(line,"fxabort")) abort();
    else Serial.println("FX ERROR use fxbegin, fxchunk, fxend or fxabort");
}
}
