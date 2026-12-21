#pragma once
#include "Gladiator.h"
#include <ArduinoJson.h>
namespace petey {
inline bool parseGladiator(const char *body,size_t length,GladiatorState &out,uint32_t now) {
 if(!body||!length||length>1536)return false;
 JsonDocument d;if(deserializeJson(d,body,length)||!d.is<JsonObject>()||d["schema"]!=1||!d["fresh"].is<bool>())return false;
 const char *mode=d["mode"],*state=d["state"],*battery=d["battery"];if(!mode||!state||!battery)return false;
 bool valid=false;for(auto name:{"ready","scanning","active","alert","greeting","offline"})if(!strcmp(mode,name))valid=true;
 if(!valid||strlen(state)>11||strlen(battery)>11)return false;
 for(const char *p=state;*p;++p)if(*p<'A'||*p>'Z')return false;
 for(const char *p=battery;*p;++p)if(*p<'A'||*p>'Z')return false;
 GladiatorState s;s.received=true;s.at=now;s.fresh=d["fresh"].as<bool>();
 snprintf(s.mode,sizeof(s.mode),"%s",s.fresh?mode:"offline");snprintf(s.state,sizeof(s.state),"%s",s.fresh?state:"UNKNOWN");snprintf(s.battery,sizeof(s.battery),"%s",s.fresh?battery:"UNKNOWN");
 if(s.fresh&&d["nearestMm"].is<int>()){int mm=d["nearestMm"];s.rangeValid=mm>=20&&mm<4000;if(s.rangeValid)s.nearestMm=mm;}
 s.presenceValid=s.fresh&&d["present"].is<bool>();s.present=s.presenceValid&&d["present"].as<bool>();
 if(s.fresh&&d["volts"].is<float>()){s.volts=d["volts"];s.voltsValid=std::isfinite(s.volts)&&s.volts>0&&s.volts<60;}
 const char *camera=d["cameraIp"];if(gladiatorAddress(camera))snprintf(s.cameraIp,sizeof(s.cameraIp),"%s",camera);
 auto grid=d["grid"];auto values=grid["mm"].as<JsonArrayConst>();
 if(s.fresh&&grid["fresh"].is<bool>()&&grid["fresh"].as<bool>()&&grid["ageMs"].is<unsigned>()&&grid["ageMs"].as<unsigned>()<2500&&values.size()==64&&grid["order"]=="sensor-native") {
  s.gridValid=true;s.gridAt=now-grid["ageMs"].as<unsigned>();
  for(unsigned i=0;i<64;++i)if(values[i].is<int>()){int v=values[i];if(v>=20&&v<4000)s.zones[i]=uint16_t(v);}
 }
 out=s;return true;
}
}
