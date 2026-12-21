#pragma once
#include <ArduinoJson.h>
#include <cstdint>
#include <cstring>

namespace desktop {
constexpr int16_t MissingReading=INT16_MIN;
inline int16_t sensorReading(JsonVariantConst value,int low,int high) {
    if(!value.is<int>()) return MissingReading;
    const int reading=value.as<int>();
    return reading>=low && reading<=high?int16_t(reading):MissingReading;
}

struct WeatherSnapshot {
    bool configured=false,radio=false;
    uint32_t at=0,observedAge=0,forecastAge=0;
    int16_t temperature=MissingReading,humidity=MissingReading;
    char observation[321]{},forecast[321]{};

    unsigned observationSeconds(uint32_t now) const {return observedAge+uint32_t(now-at)/1000;}
    bool hasObservation(uint32_t now) const {return observation[0] && observationSeconds(now)<(radio?3600u:10800u);}
    bool hasForecast(uint32_t now) const {return forecast[0] && forecastAge+uint32_t(now-at)/1000<43200;}
};

inline bool weatherText(JsonVariantConst text,char *dest,size_t size) {
    const auto value=text.as<JsonString>();
    if(value.isNull() || value.size()>=size || value.size()!=std::strlen(value.c_str())) return false;
    for(const unsigned char *c=reinterpret_cast<const unsigned char*>(value.c_str());*c;++c) if(*c<32 || *c>126) return false;
    std::memcpy(dest,value.c_str(),value.size()+1);return true;
}

inline bool parseWeather(const uint8_t *bytes,size_t length,uint32_t now,WeatherSnapshot &out) {
    JsonDocument doc;
    if(!bytes || length<2 || length>1536 || deserializeJson(doc,bytes,length,DeserializationOption::NestingLimit(2)) || doc["v"]!=1) return false;
    auto field=[](JsonVariantConst text,JsonVariantConst age,char *dest,size_t size,uint32_t &ageOut) {
        if(!age.is<uint32_t>() || !weatherText(text,dest,size)) return false;
        ageOut=age.as<uint32_t>();
        return ageOut<=86400;
    };
    WeatherSnapshot next;
    if(!field(doc["observation"],doc["observation_age"],next.observation,sizeof(next.observation),next.observedAge) ||
       !field(doc["forecast"],doc["forecast_age"],next.forecast,sizeof(next.forecast),next.forecastAge)) return false;
    next.temperature=sensorReading(doc["temperature_f"],-140,185);
    next.humidity=sensorReading(doc["humidity_pct"],0,100);
    next.configured=true;next.radio=doc["radio"]|false;next.at=now;out=next;return true;
}

enum class RadioSensorKind { Generic, Weather, Soil };
struct RadioSensor {
    char name[43]{},description[65]{},reading[65]{};
    uint32_t heard=0,age=0;
    RadioSensorKind kind=RadioSensorKind::Generic;
    int16_t temperature=MissingReading,moisture=MissingReading;
};
struct RadioSensors {
    static constexpr unsigned maxRows=16;
    static constexpr size_t maxBytes=6144;
    bool configured=false,checked=false,received=false;
    uint32_t at=0;
    unsigned total=0,count=0;
    RadioSensor rows[maxRows]{};
};

inline bool parseRadioSensors(const uint8_t *bytes,size_t length,uint32_t now,RadioSensors &out) {
    JsonDocument doc;
    if(!bytes || length<2 || length>RadioSensors::maxBytes ||
       deserializeJson(doc,bytes,length,DeserializationOption::NestingLimit(4)) || doc["v"]!=1 ||
       !doc["checked"].is<bool>() || !doc["total"].is<unsigned>()) return false;
    const auto sensors=doc["sensors"].as<JsonArrayConst>();
    const unsigned total=doc["total"].as<unsigned>();
    if(sensors.isNull() || sensors.size()>RadioSensors::maxRows || sensors.size()>total) return false;
    out=RadioSensors{};out.total=total;out.checked=doc["checked"].as<bool>();
    for(JsonObjectConst row:sensors) {
        if(row.isNull() || !row["heard"].is<uint32_t>() || !row["age"].is<uint32_t>()) return false;
        auto &item=out.rows[out.count++];
        item.heard=row["heard"].as<uint32_t>();item.age=row["age"].as<uint32_t>();
        if(item.heard<1704067200 || item.age>14*86400 ||
           !weatherText(row["name"],item.name,sizeof(item.name)) || !item.name[0] ||
           !weatherText(row["description"],item.description,sizeof(item.description)) ||
           !weatherText(row["reading"],item.reading,sizeof(item.reading))) return false;
        const char *kind=row["kind"].as<const char *>();
        if(kind && !std::strcmp(kind,"soil")) {
            item.kind=RadioSensorKind::Soil;
            item.temperature=sensorReading(row["temperature_f"],-76,185);
            item.moisture=sensorReading(row["moisture_pct"],0,100);
        }
        else if(kind && !std::strcmp(kind,"weather")) item.kind=RadioSensorKind::Weather;
    }
    out.configured=true;out.received=true;out.at=now;return true;
}
}
