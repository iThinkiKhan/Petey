#pragma once
#include <stddef.h>
#include <stdint.h>
namespace petey {
struct TouchPoint { bool pressed=false; uint16_t x=0,y=0; };
// Based on the official 3.5B 14-byte AXS15231B packet; never retain a stale press.
inline TouchPoint decodeTouch(const uint8_t *p,size_t n) {
    if(!p || n!=14 || p[0]==0xff || p[1]==0 || p[1]>2 || (p[2]>>6)==1) return {};
    const uint16_t x=uint16_t(((p[2]&15)<<8)|p[3]);
    const uint16_t y=uint16_t(((p[4]&15)<<8)|p[5]);
    if(x>=320 || y>=480) return {};
    return {true,x,y};
}
inline TouchPoint orientTouch(TouchPoint point,bool landscape) {
    if(!point.pressed || !landscape) return point;
    // Arduino_AXS15231B rotation 1: controller portrait (x,y) -> 480x320.
    return {true,uint16_t(479-point.y),point.x};
}
}
