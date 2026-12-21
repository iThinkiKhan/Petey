#pragma once
#include "lvgl.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace desktop::art {
struct Point {float x,y;};
// Procedural artwork goes straight into an image. A high-resolution playfield
// uses scale=2; small shared ARGB sprites use scale=1 and transparent pixels.
struct Paint {
    lv_draw_buf_t *buf;int scale=1;
    static uint16_t rgb(uint32_t c){return uint16_t(((c>>8)&0xF800)|((c>>5)&0x7E0)|((c>>3)&31));}
    void native(int x,int y,int w,uint32_t c,uint8_t a=255){
        if(y<0 || y>=int(buf->header.h) || w<=0)return;
        const int end=std::min(int(buf->header.w),x+w);x=std::max(0,x);if(end<=x)return;
        auto *row=buf->data+y*buf->header.stride;
        if(buf->header.cf==LV_COLOR_FORMAT_ARGB8888)std::fill(reinterpret_cast<uint32_t*>(row)+x,reinterpret_cast<uint32_t*>(row)+end,(uint32_t(a)<<24)|c);
        else std::fill(reinterpret_cast<uint16_t*>(row)+x,reinterpret_cast<uint16_t*>(row)+end,rgb(c));
    }
    void span(int x,int y,int w,uint32_t c){for(int yy=0;yy<scale;++yy)native(x*scale,y*scale+yy,w*scale,c);}
    void rect(float x,float y,float w,float h,uint32_t c,uint8_t a=255){
        for(int yy=std::max(0,int(y*scale));yy<std::min(int(buf->header.h),int((y+h)*scale));++yy)native(int(x*scale),yy,int((x+w)*scale)-int(x*scale),c,a);
    }
    void ellipse(float x,float y,float rx,float ry,uint32_t c,uint8_t a=255){
        if(rx<=0 || ry<=0)return;
        x*=scale;y*=scale;rx*=scale;ry*=scale;
        for(int yy=std::max(0,int(y-ry));yy<std::min(int(buf->header.h),int(y+ry)+1);++yy){float k=(yy+.5f-y)/ry;if(std::abs(k)>1)continue;float dx=rx*std::sqrt(1-k*k);native(int(x-dx),yy,std::max(1,int(2*dx)),c,a);}
    }
    void dot(int x,int y,int r,uint32_t c){ellipse(float(x),float(y),float(r),float(r),c);}
    void line(float x,float y,float xx,float yy,uint32_t c,int thickness=1,uint8_t a=255){
        int ax=int(x*scale),ay=int(y*scale),bx=int(xx*scale),by=int(yy*scale);
        int dx=std::abs(bx-ax),sx=ax<bx?1:-1,dy=-std::abs(by-ay),sy=ay<by?1:-1,err=dx+dy;
        for(;;){for(int row=0;row<thickness;++row)native(ax,ay+row,thickness,c,a);if(ax==bx && ay==by)break;int e=err*2;if(e>=dy){err+=dy;ax+=sx;}if(e<=dx){err+=dx;ay+=sy;}}
    }
    void poly(std::initializer_list<Point> points,uint32_t c,uint8_t a=255){
        if(points.size()<3 || points.size()>16)return;
        float lo=1e6f,hi=-1e6f;for(auto pt:points){lo=std::min(lo,pt.y*scale);hi=std::max(hi,pt.y*scale);}
        for(int y=std::max(0,int(lo));y<std::min(int(buf->header.h),int(hi)+1);++y){
            float cuts[16];int n=0;auto previous=*(points.end()-1);
            for(auto pt:points){float py=(y+.5f)/scale;if((pt.y<=py && previous.y>py) || (previous.y<=py && pt.y>py))cuts[n++]=(pt.x+(py-pt.y)*(previous.x-pt.x)/(previous.y-pt.y))*scale;previous=pt;}
            std::sort(cuts,cuts+n);for(int k=0;k+1<n;k+=2)native(int(cuts[k]),y,int(cuts[k+1]-cuts[k])+1,c,a);
        }
    }
    void bevel(int x,int y,int w,int h,uint32_t c){rect(x,y,w,h,0x080B18);rect(x+1,y+1,w-2,h-2,c);line(x+2,y+1,x+w-3,y+1,0xD6ECFF);line(x+1,y+2,x+1,y+h-3,0x6594AA);line(x+2,y+h-2,x+w-2,y+h-2,0x11131E);}
};
}
