#pragma once
// Fast camera JPEG decode (bitbank2 JPEGDEC, S3 SIMD colour conversion). Same
// contract as decodeCameraJpeg: fixed 320x240 panel-order (byte-swapped) RGB565,
// centred, descaled to fit. Returns false for anything it cannot decode, so the
// caller can fall back to the TJpgDec path.
#include <stdint.h>
#include <stddef.h>
#include <cstring>
#include <JPEGDEC.h>
namespace petey {
namespace cameraJpegFast {
struct Target {uint16_t *pixels;int ox,oy;};
inline int draw(JPEGDRAW *p){auto &t=*static_cast<Target*>(p->pUser);
 const int used=p->iWidthUsed>0?p->iWidthUsed:p->iWidth;
 for(int r=0;r<p->iHeight;++r){const int y=p->y+r+t.oy;if(y<0||y>=240)continue;
  int x0=p->x+t.ox,skip=0;if(x0<0){skip=-x0;x0=0;}
  int n=used-skip;if(x0+n>320)n=320-x0;if(n<=0)continue;
  memcpy(t.pixels+y*320+x0,p->pPixels+r*p->iWidth+skip,size_t(n)*2);}
 return 1;}
}
inline bool decodeCameraJpegFast(JPEGDEC &dec,const uint8_t *data,size_t size,uint16_t *pixels){
 if(!data||size<4||!pixels||size>0x7fffffff)return false;
 if(!dec.openRAM(const_cast<uint8_t*>(data),int(size),cameraJpegFast::draw))return false;
 const int w=dec.getWidth(),h=dec.getHeight();int scale=0;
 while(scale<3&&((w>>scale)>320||(h>>scale)>240))++scale;
 if(w<=0||h<=0||(w>>scale)>320||(h>>scale)>240){dec.close();return false;}
 const int option=scale==1?JPEG_SCALE_HALF:scale==2?JPEG_SCALE_QUARTER:scale==3?JPEG_SCALE_EIGHTH:0;
 cameraJpegFast::Target t{pixels,(320-(w>>scale))/2,(240-(h>>scale))/2};
 if((w>>scale)<320||(h>>scale)<240)memset(pixels,0,320*240*2);
 dec.setUserPointer(&t);dec.setPixelType(RGB565_BIG_ENDIAN);
 const int ok=dec.decode(0,0,option);dec.close();return ok==1;
}
// Device self-check: the two decoders use different IDCTs, so allow small
// per-pixel steps, but the picture must agree (>=99% of pixels within 2 steps).
inline bool cameraFramesAgree(const uint16_t *a,const uint16_t *b){
 if(!a||!b)return false;unsigned close=0;
 for(unsigned i=0;i<320u*240u;++i){const uint16_t x=uint16_t((a[i]>>8)|(a[i]<<8)),y=uint16_t((b[i]>>8)|(b[i]<<8));
  const int dr=int(x>>11)-int(y>>11),dg=int((x>>5)&63)-int((y>>5)&63),db=int(x&31)-int(y&31);
  if(dr<=2&&dr>=-2&&dg<=2&&dg>=-2&&db<=2&&db>=-2)++close;}
 return close*100u>=320u*240u*99u;
}
}
