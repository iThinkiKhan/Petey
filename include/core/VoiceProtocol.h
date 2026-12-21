#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>
#include <cstdio>

namespace desktop::protocol {
inline bool printable(const char *value,size_t capacity,bool newline=false) {
    if(!value || !*value || std::strlen(value)>=capacity) return false;
    for(const auto *p=reinterpret_cast<const unsigned char*>(value);*p;++p)
        if((*p<32 || *p>126) && !(newline && *p=='\n')) return false;
    return true;
}
inline bool field(JsonVariantConst v,char *out,size_t capacity,bool newline=false) {
    if(!v.is<const char*>()) return false;
    const auto *value=v.as<const char*>();
    if(!printable(value,capacity,newline) || v.as<JsonString>().size()!=std::strlen(value)) return false;
    std::memcpy(out,value,std::strlen(value)+1);return true;
}
inline bool common(const JsonDocument &doc,uint32_t id,const char *kind) {
    return id && doc.is<JsonObjectConst>() && doc["version"].is<unsigned>() && doc["version"].as<unsigned>()==1 &&
        doc["request_id"].is<uint32_t>() && doc["request_id"].as<uint32_t>()==id &&
        doc["kind"].is<const char*>() && !std::strcmp(doc["kind"].as<const char*>(),kind);
}
struct Pending {char job[33]{};uint32_t retryMs=0;};
inline bool transcript(const uint8_t *body,size_t size,uint32_t id,char (&out)[192]) {
    if(!body || !size || size>2048) return false;
    JsonDocument doc;
    if(deserializeJson(doc,body,size,DeserializationOption::NestingLimit(3)) || !common(doc,id,"transcript") ||
       doc.as<JsonObject>().size()!=4) return false;
    char next[192]{};if(!field(doc["text"],next,sizeof(next))) return false;
    std::memcpy(out,next,sizeof(next));return true;
}
inline bool answer(const uint8_t *body,size_t size,uint32_t id,char (&out)[769]) {
    if(!body || !size || size>2048) return false;
    JsonDocument doc;
    if(deserializeJson(doc,body,size,DeserializationOption::NestingLimit(4)) || !common(doc,id,"answer") ||
       !doc["privacy"].is<const char*>() || std::strcmp(doc["privacy"].as<const char*>(),"private") ||
       doc.as<JsonObject>().size()!=5) return false;
    char next[769]{};if(!field(doc["text"],next,sizeof(next),true)) return false;
    std::memcpy(out,next,sizeof(next));return true;
}
inline bool pending(const uint8_t *body,size_t size,uint32_t id,Pending &out) {
    if(!body || !size || size>512) return false;
    JsonDocument doc;
    if(deserializeJson(doc,body,size,DeserializationOption::NestingLimit(2)) || !common(doc,id,"pending") ||
       doc.as<JsonObject>().size()!=6 || !doc["privacy"].is<const char*>() ||
       std::strcmp(doc["privacy"].as<const char*>(),"private") || !doc["retry_after_ms"].is<uint32_t>()) return false;
    Pending next;
    if(!field(doc["job_id"],next.job,sizeof(next.job)) || std::strlen(next.job)!=32) return false;
    for(char c:next.job) if(c && !(c>='0' && c<='9') && !(c>='a' && c<='f')) return false;
    next.retryMs=doc["retry_after_ms"].as<uint32_t>();
    if(next.retryMs<500 || next.retryMs>5000) return false;
    out=next;return true;
}
inline size_t request(const char *text,uint32_t id,char (&out)[1024]) {
    if(!id || !printable(text,192)) return 0;
    JsonDocument doc;doc["version"]=1;doc["request_id"]=id;doc["text"]=text;doc["capabilities"]="text.reply";
    if(measureJson(doc)>=sizeof(out)) return 0;
    return serializeJson(doc,out,sizeof(out));
}
// Derive polling only from the configured origin and a validated opaque ID.
inline bool jobUrl(const char *base,const char *job,char (&out)[384]) {
    if(!base || !job || std::strlen(job)!=32) return false;
    for(const char *p=job;*p;++p) if(!(*p>='0' && *p<='9') && !(*p>='a' && *p<='f')) return false;
    size_t size=std::strcspn(base,"?#");while(size && base[size-1]=='/') --size;
    if(size+6+32>=sizeof(out)) return false;
    std::memcpy(out,base,size);std::snprintf(out+size,sizeof(out)-size,"/jobs/%s",job);return true;
}
}
