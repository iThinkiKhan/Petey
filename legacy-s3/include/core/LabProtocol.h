#pragma once
#include "ExperienceTypes.h"
#include <ArduinoJson.h>
namespace petey {
inline bool safeText(JsonVariantConst v,char *out,size_t capacity,bool multiline=false) {
    if(!v.is<const char*>()) return false;const char *s=v.as<const char*>();
    if(strlen(s)>=capacity) return false;
    for(const unsigned char *p=reinterpret_cast<const unsigned char*>(s);*p;++p) if((*p<32 && !(multiline && *p=='\n')) || *p>126) return false;
    snprintf(out,capacity,"%s",s);return true;
}
inline bool parseHealth(JsonVariantConst v,Health &out) {
    if(!v.is<const char*>()) return false;
    const char *s=v.as<const char*>();
    if(!strcmp(s,"healthy")) out=Health::Healthy;else if(!strcmp(s,"warning")) out=Health::Warning;
    else if(!strcmp(s,"failed")) out=Health::Failed;else if(!strcmp(s,"unknown")) out=Health::Unknown;else return false;return true;
}
inline bool parseLab(const char *body,size_t size,LabState &out,uint32_t now) {
    if(!body || !size || size>6144) return false;JsonDocument d;
    if(deserializeJson(d,body,size,DeserializationOption::NestingLimit(5)) || !d["version"].is<int>() || d["version"].as<int>()!=3 || !d["items"].is<JsonArray>()) return false;
    const auto rows=d["items"].as<JsonArrayConst>();if(rows.size()>LabState::count) return false;
    LabState next=out;bool seen[LabState::count]={};
    next.fixture=d["fixture"].is<bool>() && d["fixture"].as<bool>();
    for(JsonObjectConst item:rows) {
        if(!item["id"].is<unsigned>() || item["id"].as<unsigned>()>=LabState::count || !item["age_ms"].is<uint32_t>() || item["age_ms"].as<uint32_t>()>604800000 ||
           !item["observed_at"].is<uint64_t>() || !item["observed_at"].as<uint64_t>()) return false;
        const unsigned id=item["id"].as<unsigned>();if(seen[id]) return false;seen[id]=true;
        Observation o;o.received=true;o.at=now-item["age_ms"].as<uint32_t>();o.observedUnix=item["observed_at"].as<uint64_t>();
        if(!parseHealth(item["health"],o.health) || !safeText(item["detail"],o.detail,sizeof(o.detail))) return false;
        if(!item["percent"].isNull()) {if(!item["percent"].is<int>()) return false;o.percent=item["percent"].as<int>();if(o.percent<0 || o.percent>100) return false;}
        // Reject replays instead of making older data appear newly live.
        if(next.items[id].received && o.observedUnix<next.items[id].observedUnix) return false;
        if(next.items[id].received && o.observedUnix==next.items[id].observedUnix && int32_t(o.at-next.items[id].at)>0) o.at=next.items[id].at;
        next.items[id]=o;
    }
    ++next.revision;out=next;return true;
}
inline bool parseNotifications(const char *body,size_t size,NotificationStore &out,uint32_t now,uint64_t unixNow) {
    if(!body || !size || size>6144 || !unixNow) return false;JsonDocument d;
    if(deserializeJson(d,body,size,DeserializationOption::NestingLimit(4)) || !d["notifications"].is<JsonArray>()) return false;
    auto rows=d["notifications"].as<JsonArrayConst>();if(rows.size()>8) return false;NotificationStore next=out;next.expire(now,unixNow);
    for(JsonObjectConst row:rows) {
        Notification n;n.receivedAt=now;
        if(!safeText(row["id"],n.id,sizeof(n.id)) || !safeText(row["source"],n.source,sizeof(n.source)) || !safeText(row["text"],n.text,sizeof(n.text)) ||
           !row["timestamp"].is<uint64_t>() || !row["expires"].is<uint64_t>() || !parseHealth(row["severity"],n.severity) || !row["privacy"].is<const char*>() || !row["read"].is<bool>()) return false;
        n.timestamp=row["timestamp"].as<uint64_t>();n.expires=row["expires"].as<uint64_t>();n.read=row["read"].as<bool>();
        const char *privacy=row["privacy"];if(!strcmp(privacy,"public")) n.privacy=Privacy::Public;else if(strcmp(privacy,"private")) return false;
        if(n.timestamp>unixNow || n.expires<=n.timestamp || n.expires-n.timestamp>604800) return false;
        if(n.expires<=unixNow) continue;n.ttlMs=uint32_t((n.expires-unixNow)*1000);
        if(!next.put(n)) return false;
    }
    out=next;return true;
}
}
