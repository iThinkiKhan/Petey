#pragma once
#include <stdint.h>
#include <cstring>
#include <cmath>
namespace petey {
struct GladiatorState {
 bool received=false,fresh=false,rangeValid=false,presenceValid=false,present=false,voltsValid=false;
 uint32_t at=0,gridAt=0;int nearestMm=0;float volts=0;
 bool gridValid=false;uint16_t zones[64]={};
 char cameraIp[16]="";
 char mode[12]="offline",state[12]="UNKNOWN",battery[12]="UNKNOWN";
};
inline bool gladiatorAddress(const char *s) {
 unsigned o[4]={},i=0,n=0,digits=0;if(!s||!*s)return false;
 for(const char *p=s;;++p){if(*p>='0'&&*p<='9'){if(++digits>3)return false;n=n*10+unsigned(*p-'0');if(n>255)return false;}
 else if(*p=='.'||!*p){if(!digits||i>=4)return false;o[i++]=n;n=digits=0;if(!*p)break;}else return false;}
 if(i!=4||!o[3]||o[3]==255)return false;
 return o[0]==10||(o[0]==172&&o[1]>=16&&o[1]<=31)||(o[0]==192&&o[1]==168);
}
inline bool gladiatorGridFresh(const GladiatorState &s,bool connected,uint32_t now){return connected&&s.received&&s.fresh&&s.gridValid&&uint32_t(now-s.at)<1500&&uint32_t(now-s.gridAt)<2500;}
inline bool gladiatorFresh(const GladiatorState &s,bool connected,uint32_t now){return connected&&s.received&&s.fresh&&uint32_t(now-s.at)<1500;}
}
