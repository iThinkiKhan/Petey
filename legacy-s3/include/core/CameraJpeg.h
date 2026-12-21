#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstring>
#include <algorithm>
#include "core/CamJpgd.h"
namespace petey {
namespace cameraJpeg {
struct Decode {const uint8_t *data;size_t size,pos=0;uint16_t *pixels;unsigned x=0,y=0;};
inline size_t input(CJDEC *jd,uint8_t *out,size_t n){auto &d=*static_cast<Decode*>(jd->device);n=std::min(n,d.size-d.pos);if(out)memcpy(out,d.data+d.pos,n);d.pos+=n;return n;}
// The decoder emits native RGB565; the panel (LV_COLOR_16_SWAP) wants it byte-swapped.
inline int output(CJDEC *jd,void *bitmap,CJRECT *r){auto &d=*static_cast<Decode*>(jd->device);auto *src=static_cast<const uint16_t*>(bitmap);
 for(unsigned y=r->top;y<=r->bottom;++y){uint16_t *row=(y+d.y<240)?d.pixels+(y+d.y)*320:nullptr;
  for(unsigned x=r->left;x<=r->right;++x){const uint16_t v=*src++;if(row&&x+d.x<320)row[x+d.x]=uint16_t((v>>8)|(v<<8));}}
 return 1;}
}
// JPEG and work memory belong to the caller. Output is fixed 320x240 panel-order RGB565.
inline bool decodeCameraJpeg(const uint8_t *data,size_t size,void *work,size_t workSize,uint16_t *pixels){
 if(!data||size<4||!work||!pixels)return false;
 cameraJpeg::Decode d{data,size,0,pixels};CJDEC jd{};
 if(cjd_prepare(&jd,cameraJpeg::input,work,workSize,&d)!=CJDR_OK)return false;
 uint8_t scale=0;while(scale<3&&((jd.width>>scale)>320||(jd.height>>scale)>240))++scale;
 if(!jd.width||!jd.height||(jd.width>>scale)>320||(jd.height>>scale)>240)return false;
 d.x=(320-(jd.width>>scale))/2;d.y=(240-(jd.height>>scale))/2;
 // A full-size frame covers every pixel; only letterboxed sizes need clearing.
 if((jd.width>>scale)<320||(jd.height>>scale)<240)memset(pixels,0,320*240*2);
 return cjd_decomp(&jd,cameraJpeg::output,scale)==CJDR_OK;
}
}
