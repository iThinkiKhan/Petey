#pragma once
#include "core/LabState.h"
#include <cassert>
#include <string>
namespace lab_checks {
inline desktop::LabSnapshot fixture() {
    using namespace desktop;
    const char *page=R"({"publicGroupList":[{"monitorList":[{"id":9,"name":"AdGuard Main","type":"ping"},{"id":7,"name":"Joplin Notes","type":"ping"},{"id":8,"name":"Kali","type":"ping"},{"id":3,"name":"NAS","type":"ping"},{"id":5,"name":"Vaultwarden","type":"ping"},{"id":4,"name":"Wireguard","type":"ping"}]}]})";
    JsonDocument doc;
    for(unsigned id:{9u,7u,8u,3u,5u,4u}) {
        const auto key=std::to_string(id);
        for(int n=0;n<30;++n) {
            auto beat=doc["heartbeatList"][key].add<JsonObject>();
            beat["status"]=id==8 && n==16?0:1;
            char time[32];std::snprintf(time,sizeof(time),"2026-11-15 19:%02d:00.000",n);
            beat["time"]=time;beat["ping"]=3.4;beat["msg"]="";
        }
        doc["uptimeList"][key+"_24"]=id==8?0.9986:1.;
    }
    std::string body;serializeJson(doc,body);LabSnapshot state;
    const auto utc=lab::timestamp("2026-11-15 19:29:10");
    assert(utc==1794770950);
    auto parse=[&](){body.clear();serializeJson(doc,body);return lab::parse(reinterpret_cast<const uint8_t*>(page),std::strlen(page),reinterpret_cast<const uint8_t*>(body.data()),body.size(),state,250,utc);};
    assert(parse() && state.count==6 && state.reachable(250)==6);
    assert(state.machines[0].historyCount==24 && state.machines[0].sourceAge==10000);
    assert(state.fresh(30249,true) && !state.fresh(30250,true) && !state.fresh(250,false));
    assert(!state.machines[0].fresh(170000));
    const auto good=state;
    doc["heartbeatList"]["9"][29]["status"]=3;assert(parse() && state.machines[0].health==LabHealth::Maintenance && state.reachable(250)==5);
    doc["heartbeatList"]["9"][29]["status"]=2;assert(parse() && state.machines[0].health==LabHealth::Pending);
    doc["heartbeatList"]["9"][29]["status"]=0;assert(parse() && state.machines[0].health==LabHealth::Unreachable);
    doc["heartbeatList"]["9"][29]["status"]=99;assert(parse() && state.machines[0].health==LabHealth::Unknown);
    doc["heartbeatList"].remove("9");assert(parse() && state.machines[0].health==LabHealth::Unknown && state.machines[0].sourceAge==UINT32_MAX);
    doc["heartbeatList"]["7"][29]["time"]="bad";const auto before=state;
    assert(!parse() && state.count==before.count && state.at==before.at);
    assert(!lab::parse(reinterpret_cast<const uint8_t*>(page),std::strlen(page),reinterpret_cast<const uint8_t*>(body.data()),body.size()-1,state,250,utc));
    std::puts("PASS: Kuma UTC/monitor mapping/history caps, status variants, stale/disconnected/missing checks, malformed atomic rejection");
    return good;
}
}
