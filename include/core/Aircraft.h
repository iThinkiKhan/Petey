#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>

namespace desktop {
enum class AircraftState { Unavailable, Starting, Busy, Stale, NoLocation, Live };
enum class AircraftKind { Unknown, Plane, Helicopter };
struct AircraftIcon {
    AircraftKind kind=AircraftKind::Unknown;
    int16_t course=-1;
};
struct AircraftTrack {
    char id[9]{};
    char address[8]{},callsign[9]{};
    float distance=0;
    uint16_t bearing=0;
    int altitude=0;
    bool hasAltitude=false;
    int16_t groundSpeed=-1,heading=-1;
    bool magneticHeading=false;
    AircraftIcon icon;
};
enum class RouteState { Loading, Ready, Missing, Unavailable, Stale };
struct FlightAirport {
    char code[5]{},place[49]{};
};
struct AircraftRoute {
    RouteState state=RouteState::Loading;
    char flight[9]{},carrier[49]{};
    FlightAirport origin,destination;
};
struct AircraftSelection {
    bool open=false;
    uint32_t sequence=0;
    AircraftTrack track;
    AircraftRoute route;
};
struct AircraftFeed {
    static constexpr unsigned maxTracks=8;
    AircraftState state=AircraftState::Unavailable;
    bool configured=false,attempted=false,received=false;
    uint32_t at=0;
    unsigned range=30,total=0,count=0;
    AircraftTrack tracks[maxTracks]{};
    bool fresh(uint32_t now,bool connected) const {return received && connected && uint32_t(now-at)<15000;}
};

inline bool aircraftText(JsonVariantConst value,char *out,size_t capacity,bool identifier) {
    const auto str=value.as<JsonString>();
    if(str.isNull() || str.size()>=capacity || str.size()!=strlen(str.c_str())) return false;
    for(const unsigned char *c=reinterpret_cast<const unsigned char*>(str.c_str());*c;++c) {
        if(identifier) {if(!(*c>='A' && *c<='Z') && !(*c>='0' && *c<='9')) return false;}
        else if(*c<32 || *c>126) return false;
    }
    memcpy(out,str.c_str(),str.size()+1);return true;
}

inline bool parseAircraftRoute(const uint8_t *bytes,size_t length,AircraftRoute &out) {
    JsonDocument doc;
    if(!bytes || length<2 || length>2048 || deserializeJson(doc,bytes,length,DeserializationOption::NestingLimit(3))) return false;
    const char *state=doc["state"].as<const char *>();
    if(doc["v"]!=1 || !state) return false;
    AircraftRoute next;
    if(!strcmp(state,"missing")) next.state=RouteState::Missing;
    else if(!strcmp(state,"unavailable")) next.state=RouteState::Unavailable;
    else if(!strcmp(state,"stale")) next.state=RouteState::Stale;
    else if(!strcmp(state,"ready")) {
        auto airport=[](JsonObjectConst row,FlightAirport &airport) {
            return aircraftText(row["code"],airport.code,sizeof(airport.code),true) && strlen(airport.code)>=3 &&
                   aircraftText(row["place"],airport.place,sizeof(airport.place),false);
        };
        if(!aircraftText(doc["flight"],next.flight,sizeof(next.flight),true) || !next.flight[0] ||
           !aircraftText(doc["carrier"],next.carrier,sizeof(next.carrier),false) ||
           !airport(doc["origin"].as<JsonObjectConst>(),next.origin) ||
           !airport(doc["destination"].as<JsonObjectConst>(),next.destination)) return false;
        next.state=RouteState::Ready;
    } else return false;
    out=next;return true;
}

inline bool parseAircraft(const uint8_t *bytes,size_t length,uint32_t now,AircraftFeed &out) {
    JsonDocument doc;
    if(!bytes || length<2 || length>4096 || deserializeJson(doc,bytes,length,DeserializationOption::NestingLimit(4))) return false;
    const char *state=doc["state"].as<const char *>();
    const auto list=doc["aircraft"].as<JsonArrayConst>();
    if(doc["v"]!=1 || !state || list.isNull() || list.size()>AircraftFeed::maxTracks ||
       !doc["total"].is<unsigned>() || !doc["range_nm"].is<unsigned>()) return false;
    AircraftFeed next;
    if(!strcmp(state,"live")) next.state=AircraftState::Live;
    else if(!strcmp(state,"starting")) next.state=AircraftState::Starting;
    else if(!strcmp(state,"busy")) next.state=AircraftState::Busy;
    else if(!strcmp(state,"stale")) next.state=AircraftState::Stale;
    else if(!strcmp(state,"location")) next.state=AircraftState::NoLocation;
    else if(strcmp(state,"unavailable")) return false;
    next.total=doc["total"].as<unsigned>();
    next.range=doc["range_nm"].as<unsigned>();
    if(next.range<5 || next.range>80 || next.total<list.size() ||
       (next.state!=AircraftState::Live && (next.total || list.size()))) return false;
    for(JsonObjectConst row:list) {
        if(row.isNull() || !row["bearing"].is<unsigned>() || !row["nm"].is<float>()) return false;
        const float distance=row["nm"].as<float>();const unsigned bearing=row["bearing"].as<unsigned>();
        if(!(distance>=0 && distance<=next.range) || bearing>=360) return false;
        auto &track=next.tracks[next.count++];
        if(!aircraftText(row["id"],track.id,sizeof(track.id),true) || !track.id[0]) return false;
        const auto address=row["hex"].as<JsonString>();
        if(!address.isNull() && address.size()) {
            const char *hex=address.c_str();const size_t prefix=hex[0]=='~'?1:0;
            if(address.size()!=6+prefix || strspn(hex+prefix,"0123456789ABCDEF")!=6) return false;
            memcpy(track.address,hex,address.size());
        }
        if(!row["callsign"].isNull() && !aircraftText(row["callsign"],track.callsign,sizeof(track.callsign),true)) return false;
        track.distance=distance;track.bearing=bearing;
        if(row["alt_ft"].is<int>()) {
            const int altitude=row["alt_ft"].as<int>();
            if(altitude<-2000 || altitude>65000) return false;
            track.altitude=altitude;track.hasAltitude=true;
        } else if(!row["alt_ft"].isNull()) return false;
        if(const char *kind=row["kind"].as<const char *>()) {
            if(!strcmp(kind,"plane")) track.icon.kind=AircraftKind::Plane;
            else if(!strcmp(kind,"helicopter")) track.icon.kind=AircraftKind::Helicopter;
        }
        if(row["course"].is<unsigned>() && row["course"].as<unsigned>()<360)
            track.icon.course=row["course"].as<int16_t>();
        if(row["gs_kt"].is<unsigned>() && row["gs_kt"].as<unsigned>()<=2000)
            track.groundSpeed=row["gs_kt"].as<int16_t>();
        if(row["heading"].is<unsigned>() && row["heading"].as<unsigned>()<360 && row["heading_magnetic"].is<bool>()) {
            track.heading=row["heading"].as<int16_t>();track.magneticHeading=row["heading_magnetic"].as<bool>();
        }
    }
    next.configured=true;next.attempted=true;next.received=true;next.at=now;out=next;
    return true;
}
}
