#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>

namespace desktop {
enum class LabHealth : uint8_t { Unknown, Reachable, Pending, Unreachable, Maintenance };
inline const char *healthName(LabHealth h) {
    switch(h) {
    case LabHealth::Reachable:return "UP";
    case LabHealth::Pending:return "PENDING";
    case LabHealth::Unreachable:return "DOWN";
    case LabHealth::Maintenance:return "MAINTENANCE";
    default:return "UNKNOWN";
    }
}
struct LabMachine {
    static constexpr unsigned historySize=24;
    unsigned id=0;
    char name[49]{},role[25]{},detail[97]{};
    LabHealth health=LabHealth::Unknown,history[historySize]{};
    unsigned historyCount=0;
    float latency=-1,uptime=-1;
    uint32_t sourceAge=UINT32_MAX;
    bool fresh(uint32_t elapsed) const {return sourceAge<180000 && elapsed<180000-sourceAge;}
};
struct LabSnapshot {
    static constexpr unsigned capacity=12;
    LabMachine machines[capacity];
    unsigned count=0;
    uint32_t at=0;
    bool received=false,available=false;
    bool fresh(uint32_t now,bool connected) const {
        return received && available && connected && uint32_t(now-at)<30000;
    }
    unsigned reachable(uint32_t now) const {
        unsigned up=0;
        for(unsigned i=0;i<count;++i) if(machines[i].health==LabHealth::Reachable && machines[i].fresh(now-at)) ++up;
        return up;
    }
};
namespace lab {
template<size_t N> void string(JsonVariantConst value,char (&out)[N]) {
    const char *input=value.as<const char*>();
    if(!input) {out[0]=0;return;}
    size_t i=0;
    for(;input[i] && i<N-1;++i) out[i]=(input[i]>=32 && input[i]<=126)?input[i]:'?';
    out[i]=0;
}
// Kuma publishes UTC timestamps; independent of the desk's Central timezone.
inline int64_t timestamp(const char *s) {
    int y=0,m=0,d=0,h=0,n=0,sec=0;
    if(!s || std::sscanf(s,"%d-%d-%d %d:%d:%d",&y,&m,&d,&h,&n,&sec)!=6 ||
       y<2020 || y>2100 || m<1 || m>12 || d<1 || d>31 || h<0 || h>23 || n<0 || n>59 || sec<0 || sec>59) return 0;
    y-=m<=2;const int era=y/400,yoe=y-era*400;
    const int doy=(153*(m+(m>2?-3:9))+2)/5+d-1;
    const int days=era*146097+yoe*365+yoe/4-yoe/100+doy-719468;
    return int64_t(days)*86400+h*3600+n*60+sec;
}
inline LabHealth health(JsonVariantConst value) {
    if(!value.is<int>()) return LabHealth::Unknown;
    switch(value.as<int>()) {
    case 0:return LabHealth::Unreachable;
    case 1:return LabHealth::Reachable;
    case 2:return LabHealth::Pending;
    case 3:return LabHealth::Maintenance;
    default:return LabHealth::Unknown;
    }
}
inline bool parse(const uint8_t *page,size_t pageBytes,const uint8_t *body,size_t bytes,
                  LabSnapshot &out,uint32_t now,int64_t utc) {
    if(!page || !pageBytes || pageBytes>16384 || !body || !bytes || bytes>98304) return false;
    JsonDocument metadata,beats;
    if(deserializeJson(metadata,page,pageBytes,DeserializationOption::NestingLimit(8)) ||
       deserializeJson(beats,body,bytes,DeserializationOption::NestingLimit(5)) ||
       !metadata["publicGroupList"].is<JsonArray>() || !beats["heartbeatList"].is<JsonObject>()) return false;
    LabSnapshot next;next.at=now;next.received=next.available=true;
    for(auto group:metadata["publicGroupList"].as<JsonArrayConst>()) {
        if(!group["monitorList"].is<JsonArrayConst>()) return false;
        for(auto item:group["monitorList"].as<JsonArrayConst>()) {
            if(next.count>=LabSnapshot::capacity || !item["id"].is<unsigned>() || !item["name"].is<const char*>()) return false;
            auto &m=next.machines[next.count++];m.id=item["id"];
            if(!m.id) return false;
            for(unsigned j=0;j+1<next.count;++j) if(next.machines[j].id==m.id) return false;
            string(item["name"],m.name);string(item["type"],m.role);
            if(!m.name[0]) return false;
            char id[24];std::snprintf(id,sizeof(id),"%u",m.id);
            auto samples=beats["heartbeatList"][id].as<JsonArrayConst>();
            if(!samples.isNull() && samples.size()>200) return false;
            int64_t latest=0;unsigned index=0;
            for(auto sample:samples) {
                const int64_t when=timestamp(sample["time"].as<const char*>());
                if(!when || when<latest) return false;
                latest=when;
                if(index++ + LabMachine::historySize>=samples.size()) m.history[m.historyCount++]=health(sample["status"]);
                m.health=health(sample["status"]);string(sample["msg"],m.detail);m.latency=-1;
                if(sample["ping"].is<float>()) {
                    const float ping=sample["ping"];
                    if(std::isfinite(ping) && ping>=0 && ping<=600000) m.latency=ping;
                }
            }
            if(latest && utc>=latest && utc-latest<4294967) m.sourceAge=uint32_t(utc-latest)*1000;
            std::snprintf(id,sizeof(id),"%u_24",m.id);
            if(beats["uptimeList"][id].is<float>()) {
                const float uptime=beats["uptimeList"][id];
                if(std::isfinite(uptime) && uptime>=0 && uptime<=1) m.uptime=uptime*100;
            }
        }
    }
    out=next;return true;
}
}
}
