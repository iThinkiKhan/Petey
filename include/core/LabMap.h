#pragma once
#include "LabState.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Lab Command model: the jumpbox labwatch feed (a LAN status feed) or, when that
// is not configured, the Uptime Kuma status page folded into the same shape.
namespace desktop {
enum class HostState : uint8_t { Unknown, Up, Warn, Down, Asleep };
inline const char *hostStateName(HostState s) {
    switch(s) {
    case HostState::Up:return "ONLINE";
    case HostState::Warn:return "DEGRADED";
    case HostState::Down:return "DOWN";
    case HostState::Asleep:return "ASLEEP";
    default:return "UNKNOWN";
    }
}
inline HostState hostStateFrom(const char *s) {
    if(!s) return HostState::Unknown;
    if(!std::strcmp(s,"up")) return HostState::Up;
    if(!std::strcmp(s,"warn")) return HostState::Warn;
    if(!std::strcmp(s,"down")) return HostState::Down;
    if(!std::strcmp(s,"sleep")) return HostState::Asleep;
    return HostState::Unknown;
}
struct LabCheck {char name[11]{};bool ok=false;};
struct LabHost {
    static constexpr unsigned maxChecks=6,historySize=24;
    char name[15]{},ip[16]{},role[33]{},history[historySize+1]{};
    uint8_t group=0,checkCount=0;
    HostState state=HostState::Unknown;
    bool critical=false;
    float ms=-1,kuma=-1;
    int64_t since=0;
    LabCheck checks[maxChecks];
    // Proxmox guest (vmid>=0) or node (nodeCpu>=0) details, when labwatch has a token.
    int vmid=-1;char vtype[5]{},vnode[13]{},vstate[9]{},vbackup[13]{};
    float vcpu=-1,vmem=-1,nodeCpu=-1,nodeMem=-1;uint32_t nodeUptime=0;
};
struct LabGroup {char name[17]{};uint8_t up=0,warn=0,down=0,total=0;};
struct LabEvent {int64_t ts=0;HostState state=HostState::Unknown;char host[15]{},text[65]{};};
struct LabAi {bool ok=false;char model[25]{},state[12]{};uint8_t models=0;bool received=false;uint32_t at=0;};
struct LabUps {bool ok=false,charging=false,onBattery=false;char name[17]{},status[11]{},note[61]{};float volts=0,watts=0,temp=-1,health=-1;};
struct PveNode {char name[13]{};bool online=false;float cpu=0,mem=0;uint32_t uptime=0;};
struct PveStore {char name[21]{};float pct=0;};
struct LabPve {
    bool ok=false,quorate=false,lastOk=false;
    char name[17]{},lastNode[13]{},miss[8][15]{},skipped[8][15]{};
    PveNode nodes[4];PveStore storage[4];
    uint8_t nodeCount=0,storageCount=0,jobs=0,missCount=0,skipCount=0;
    uint16_t guests=0,running=0,covered=0,missing=0,skip=0;  // skip: excluded from backups on purpose
    int64_t last=0,next=0;uint32_t lastDuration=0;
};
struct LabMap {
    static constexpr unsigned maxHosts=48,maxGroups=8,maxEvents=8;
    LabHost hosts[maxHosts];
    LabGroup groups[maxGroups];
    LabEvent events[maxEvents];
    unsigned hostCount=0,groupCount=0,eventCount=0;
    unsigned up=0,warn=0,down=0,asleep=0,total=0,kumaUp=0,kumaTotal=0;
    LabAi ai;LabUps ups;LabPve pve;
    int64_t ts=0;uint32_t seq=0,interval=30,at=0;
    bool received=false,available=false,fromKuma=false,kumaOk=false;
    // Live: LAN up and a sweep newer than three collector intervals.
    bool fresh(uint32_t now,bool connected) const {
        return received && available && connected && uint32_t(now-at)<std::max<uint32_t>(45000,interval*3000);
    }
    // Collector-clock seconds, advanced by local elapsed time since arrival.
    int64_t clock(uint32_t now) const {return ts+int64_t(uint32_t(now-at)/1000);}
    unsigned attention() const {return warn+down;}
    // Reset in place: a LabMap{} temporary would put ~10 KB on a task stack.
    void clear() {
        for(auto &h:hosts) h=LabHost{};
        for(auto &g:groups) g=LabGroup{};
        for(auto &e:events) e=LabEvent{};
        hostCount=groupCount=eventCount=up=warn=down=asleep=total=kumaUp=kumaTotal=0;
        ai=LabAi{};ups=LabUps{};pve=LabPve{};ts=0;seq=0;interval=30;at=0;
        received=available=fromKuma=kumaOk=false;
    }
};
namespace labmap {
inline void copy(JsonVariantConst v,char *out,size_t n) {
    const char *s=v.as<const char*>();size_t i=0;
    if(s) for(;s[i] && i<n-1;++i) out[i]=(s[i]>=32 && s[i]<=126)?s[i]:'?';
    out[i]=0;
}
template<size_t N> void copy(JsonVariantConst v,char (&out)[N]){copy(v,out,N);}
// Parses into `out` (overwritten even on failure): callers parse into a staging
// copy and publish it only when this returns true.
inline bool parse(const uint8_t *body,size_t bytes,LabMap &out,uint32_t now,
                  ArduinoJson::Allocator *allocator=ArduinoJson::detail::DefaultAllocator::instance()) {
    if(!body || !bytes || bytes>65536) return false;
    JsonDocument doc(allocator);
    if(deserializeJson(doc,body,bytes,DeserializationOption::NestingLimit(6)) || doc["v"]!=1) return false;
    auto hosts=doc["hosts"].as<JsonArrayConst>(),groups=doc["groups"].as<JsonArrayConst>();
    if(hosts.isNull() || groups.isNull() || hosts.size()>LabMap::maxHosts || groups.size()>LabMap::maxGroups || !groups.size()) return false;
    auto &next=out;next.clear();
    next.received=next.available=true;next.at=now;
    next.ts=doc["ts"]|int64_t(0);next.seq=doc["seq"]|0u;next.interval=std::clamp(doc["interval"]|30u,10u,600u);
    for(auto g:groups) {
        auto &group=next.groups[next.groupCount++];
        copy(g["name"],group.name);
        group.up=g["up"]|0;group.warn=g["warn"]|0;group.down=g["down"]|0;group.total=g["total"]|0;
    }
    for(auto h:hosts) {
        if(!h["n"].is<const char*>()) return false;
        auto &host=next.hosts[next.hostCount++];
        copy(h["n"],host.name);copy(h["ip"],host.ip);copy(h["r"],host.role);copy(h["h"],host.history);
        if(!host.name[0]) return false;
        const unsigned g=h["g"]|0u;if(g>=next.groupCount) return false;
        host.group=uint8_t(g);host.state=hostStateFrom(h["s"].as<const char*>());
        host.critical=(h["c"]|0)!=0;host.ms=h["ms"].is<float>()?h["ms"].as<float>():-1;
        host.kuma=h["k"].is<float>()?h["k"].as<float>():-1;host.since=h["since"]|int64_t(0);
        host.vmid=h["vid"]|-1;copy(h["vt"],host.vtype);copy(h["vn"],host.vnode);copy(h["vs"],host.vstate);copy(h["vb"],host.vbackup);
        host.vcpu=h["vc"]|-1.f;host.vmem=h["vm"]|-1.f;host.nodeCpu=h["nc"]|-1.f;host.nodeMem=h["nm"]|-1.f;host.nodeUptime=h["nu"]|0u;
        for(auto c:h["svc"].as<JsonArrayConst>()) {
            if(host.checkCount>=LabHost::maxChecks) break;
            auto &check=host.checks[host.checkCount++];copy(c[0],check.name);check.ok=(c[1]|0)!=0;
        }
        switch(host.state) {
        case HostState::Up:++next.up;break;case HostState::Warn:++next.warn;break;
        case HostState::Down:++next.down;break;case HostState::Asleep:++next.asleep;break;default:break;
        }
    }
    next.total=next.hostCount;
    for(auto e:doc["events"].as<JsonArrayConst>()) {
        if(next.eventCount>=LabMap::maxEvents) break;
        auto &event=next.events[next.eventCount++];
        event.ts=e["ts"]|int64_t(0);event.state=hostStateFrom(e["s"].as<const char*>());
        copy(e["n"],event.host);copy(e["t"],event.text);
    }
    auto ai=doc["ai"];next.ai.ok=(ai["ok"]|0)!=0;copy(ai["model"],next.ai.model);copy(ai["state"],next.ai.state);next.ai.models=ai["n"]|0;
    auto ups=doc["ups"];next.ups.ok=(ups["ok"]|0)!=0;copy(ups["name"],next.ups.name);copy(ups["status"],next.ups.status);copy(ups["note"],next.ups.note);
    next.ups.volts=ups["v"]|0.f;next.ups.watts=ups["w"]|0.f;next.ups.temp=ups["temp"]|-1.f;next.ups.health=ups["health"]|-1.f;
    next.ups.charging=(ups["chg"]|0)!=0;next.ups.onBattery=(ups["batt"]|0)!=0;
    auto pve=doc["pve"];auto &px=next.pve;
    px.ok=(pve["ok"]|0)!=0;px.quorate=(pve["quorate"]|0)!=0;copy(pve["name"],px.name);
    px.guests=pve["guests"]|0;px.running=pve["run"]|0;
    for(auto n:pve["nodes"].as<JsonArrayConst>()) {
        if(px.nodeCount>=4) break;
        auto &node=px.nodes[px.nodeCount++];copy(n["n"],node.name);node.online=(n["on"]|0)!=0;
        node.cpu=n["cpu"]|0.f;node.mem=n["mem"]|0.f;node.uptime=n["up"]|0u;
    }
    for(auto st:pve["storage"].as<JsonArrayConst>()) {
        if(px.storageCount>=4) break;
        auto &store=px.storage[px.storageCount++];copy(st["n"],store.name);store.pct=st["pct"]|0.f;
    }
    auto bk=pve["bk"];px.jobs=bk["jobs"]|0;px.covered=bk["covered"]|0;px.missing=bk["missing"]|0;
    px.last=bk["last"]|int64_t(0);px.next=bk["next"]|int64_t(0);px.lastOk=(bk["lastok"]|0)!=0;
    px.lastDuration=bk["lastdur"]|0u;copy(bk["lastnode"],px.lastNode);
    for(auto m:bk["miss"].as<JsonArrayConst>()) {if(px.missCount>=8) break;copy(m,px.miss[px.missCount++]);}
    px.skip=bk["skip"]|0;
    for(auto m:bk["skipped"].as<JsonArrayConst>()) {if(px.skipCount>=8) break;copy(m,px.skipped[px.skipCount++]);}
    auto kuma=doc["kuma"];next.kumaOk=(kuma["ok"]|0)!=0;next.kumaUp=kuma["up"]|0;next.kumaTotal=kuma["total"]|0;
    return true;
}
// Fallback: present Uptime Kuma monitors as one "Uptime Kuma" zone.
inline void fromKuma(const LabSnapshot &kuma,LabMap &out) {
    out.clear();out.fromKuma=true;out.received=kuma.received;out.available=kuma.available;out.at=kuma.at;
    out.groupCount=1;std::snprintf(out.groups[0].name,sizeof(out.groups[0].name),"Uptime Kuma");
    for(unsigned i=0;i<kuma.count && i<LabMap::maxHosts;++i) {
        const auto &m=kuma.machines[i];auto &h=out.hosts[out.hostCount++];
        std::snprintf(h.name,sizeof(h.name),"%s",m.name);std::snprintf(h.role,sizeof(h.role),"%s monitor",m.role);
        h.critical=i<12;h.ms=m.latency;h.kuma=m.uptime;
        switch(m.health) {
        case LabHealth::Reachable:h.state=HostState::Up;++out.up;break;
        case LabHealth::Pending:h.state=HostState::Warn;++out.warn;break;
        case LabHealth::Unreachable:h.state=HostState::Down;++out.down;break;
        case LabHealth::Maintenance:h.state=HostState::Asleep;++out.asleep;break;
        default:break;
        }
        for(unsigned k=0;k<m.historyCount && k<LabHost::historySize;++k) {
            const auto s=m.history[k];
            h.history[k]=s==LabHealth::Reachable?'u':s==LabHealth::Unreachable?'d':s==LabHealth::Pending?'w':s==LabHealth::Maintenance?'s':'?';
        }
        h.checkCount=1;std::snprintf(h.checks[0].name,sizeof(h.checks[0].name),"Kuma");h.checks[0].ok=m.health==LabHealth::Reachable;
    }
    out.total=out.hostCount;out.groups[0].up=uint8_t(out.up);out.groups[0].warn=uint8_t(out.warn);
    out.groups[0].down=uint8_t(out.down);out.groups[0].total=uint8_t(out.total);
    out.kumaOk=kuma.available;out.kumaUp=out.up;out.kumaTotal=out.total;
}
}
}
