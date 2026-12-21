#pragma once
#include "core/Model.h"
#include <ArduinoJson.h>
#include <string.h>
namespace petey {
inline bool bridgeText(const char *p,size_t cap) {
    if(!p || strlen(p)>=cap) return false;
    for(const unsigned char *c=reinterpret_cast<const unsigned char*>(p);*c;++c)
        if(*c<32 && *c!='\n' && *c!='\t') return false;
    return true;
}
inline void screenText(char *out,size_t cap,const char *p) {
    size_t n=0;
    for(const unsigned char *c=reinterpret_cast<const unsigned char*>(p);*c && n+1<cap;++c) {
        if(*c<128) out[n++]=*c=='\t'?' ':*c;
        else if((*c&0xc0)!=0x80) out[n++]='?';
    }
    out[n]=0;
}
inline bool speechPath(const char *path) {
    if(!path || strncmp(path,"/speech/",8) || strlen(path)<13 || strlen(path)>100 || strstr(path,"..")) return false;
    for(const char *p=path+8;*p;++p)
        if(!((*p>='a'&&*p<='z') || (*p>='A'&&*p<='Z') || (*p>='0'&&*p<='9') || *p=='-' || *p=='_' || *p=='.')) return false;
    return !strcmp(path+strlen(path)-4,".wav");
}
inline bool bridgeReply(const char *body,size_t n,VoiceSnapshot &out,char *audioPath,size_t pathCap) {
    if(!body || !n || n>2048) return false;
    JsonDocument d;
    if(deserializeJson(d,body,n,DeserializationOption::NestingLimit(4))) return false;
    if(!d["activation"].isNull() && (!d["activation"].is<const char*>() || strcmp(d["activation"],"reply"))) return false;
    const char *transcript=d["transcript"].is<const char*>()?d["transcript"].as<const char*>():nullptr;
    const char *answer=d["answer"].is<const char*>()?d["answer"].as<const char*>():nullptr;
    if(!bridgeText(transcript,sizeof(out.transcript)) || !bridgeText(answer,sizeof(out.answer))) return false;
    if(!d["audio_path"].isNull() && (!d["audio_path"].is<const char*>() || !speechPath(d["audio_path"]))) return false;
    const char *path=d["audio_path"]|"";
    if(strlen(path)>=pathCap) return false;
    screenText(out.transcript,sizeof(out.transcript),transcript);screenText(out.answer,sizeof(out.answer),answer);
    strcpy(audioPath,path);return true;
}
}
