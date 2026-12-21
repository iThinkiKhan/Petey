#pragma once
#include <stdint.h>
namespace petey {
// RTC-to-Unix conversion independent of process-wide TZ, including post-2038 dates.
inline int64_t utcEpoch(int year,int month,int day,int hour,int minute,int second) {
    if(year<2024 || year>2099 || month<1 || month>12 || day<1 || hour<0 || hour>23 ||
       minute<0 || minute>59 || second<0 || second>59) return 0;
    const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    const bool leap=year%4==0 && (year%100!=0 || year%400==0);
    if(day>lengths[month-1]+(month==2 && leap?1:0)) return 0;
    const int y=year-(month<=2),era=y/400,yoe=y-era*400;
    const int doy=(153*(month+(month>2?-3:9))+2)/5+day-1;
    const int days=era*146097+yoe*365+yoe/4-yoe/100+doy-719468;
    return int64_t(days)*86400+hour*3600+minute*60+second;
}
}
