#pragma once
#include "core/Model.h"
#include <ArduinoJson.h>
#include <cmath>
#include <cstring>
namespace petey {
// Adapted from DeskDisplay: preserve upstream age and reject invalid samples atomically.
inline bool parseTelemetry(const char *body,size_t size,TelemetryState &out,uint32_t now) {
    if(!body || size==0 || size>1536) return false;
    JsonDocument d;
    if(deserializeJson(d,body,size,DeserializationOption::NestingLimit(4)) ||
       !d["version"].is<int>() || !d["age_ms"].is<unsigned>() || d["age_ms"].as<unsigned>()>10000) return false;
    TelemetryState s;s.at=now-d["age_ms"].as<unsigned>();s.received=true;
    if(d["version"].as<int>()==2) {
        if(!d["services"]["up"].is<int>() || !d["services"]["total"].is<int>() ||
           !d["services"]["check"].is<const char*>() || strcmp(d["services"]["check"],"tcp_connect")) return false;
        s.up=d["services"]["up"];s.total=d["services"]["total"];s.ports=true;
        if(s.total<1 || s.total>32 || s.up<0 || s.up>s.total) return false;
    } else if(d["version"].as<int>()==1) {
        if(!d["homelab"]["up"].is<int>() || !d["homelab"]["total"].is<int>() ||
           !d["homelab"]["cpu_pct"].is<float>() || !d["robot"]["online"].is<bool>() ||
           !d["robot"]["battery_v"].is<float>() || !d["robot"]["state"].is<const char*>()) return false;
        s.up=d["homelab"]["up"];s.total=d["homelab"]["total"];s.cpu=d["homelab"]["cpu_pct"];
        s.voltage=d["robot"]["battery_v"];s.robotOnline=d["robot"]["online"];s.robotAvailable=true;
        const char *state=d["robot"]["state"];
        if(strlen(state)>=sizeof(s.robot) || s.up<0 || s.total<s.up || s.total>10000 ||
           !std::isfinite(s.cpu) || s.cpu<0 || s.cpu>100 || !std::isfinite(s.voltage) || s.voltage<0 || s.voltage>100) return false;
        for(const char *p=state;*p;++p) if(*p<32 || *p>126) return false;
        strcpy(s.robot,state);
    } else return false;
    out=s;return true;
}
}
