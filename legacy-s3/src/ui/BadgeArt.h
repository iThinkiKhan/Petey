#pragma once
// Drawing shared by the event badge pages: the painter over LVGL's draw
// context, the jack-o'-lantern, and the sprites its bursts and the Pumpkin
// Patch game are made of. Internal to src/ui.
#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Experience.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
namespace petey::art {
using namespace theme;
// Carved pumpkin palette. Skin runs dark at the sides to light at the middle
// rib so the head reads round; carved holes glow like a candle is inside.
constexpr unsigned skinDark=0xD8650F,skinMid=0xEE8416,skin=0xF99E1C,skinLight=0xFFC45A;
constexpr unsigned carvedRim=0x9A3F08,stemGreen=0x4F7A28,stemDark=0x3A5C1C,leafGreen=0x74A83A;
constexpr unsigned glowColors[]={0xFFD23F,0xFFE06E,0xFFC52C};
constexpr unsigned glowCore=0xFFE68C,pupilNavy=0x14254A,moonGold=0xFFD66B;
constexpr unsigned candyYellow=0xFFC928,candyOrange=0xF4791F,candyWhite=0xFFF8EC;
constexpr unsigned ghostWhite=0xF4F7FF,sparkGold=0xFFE9A0,miniCarve=0x5A2305;
constexpr unsigned batBody=0x1A1026,batEyes=0xFFB23F,nightPurple=0x1C0B30,shadow=0x0B0714;
constexpr unsigned witchSkin=0x7FCB6C,witchNose=0x62B355,witchDress=0x7A4CC2,witchCape=0x3E2468;
constexpr unsigned witchHat=0x1A1030,witchHair=0xF4791F,broomBrown=0x8B5A2B,broomStraw=0xE3B34C;
enum Eyes : uint8_t {EyesTriangle,EyesBlink,EyesRound,EyesHappy,EyesSquint,EyesWink,EyesAngry,EyesStar,EyesHeart,EyesDead,EyesGoogly};
enum Mouth : uint8_t {MouthGrin,MouthO,MouthLaugh,MouthFlat,MouthFangs,MouthZigzag,MouthTongue,MouthBuck,MouthStitched};
enum Nose : uint8_t {NoseTriangle,NoseRound,NoseDown,NoseHeart,NosePig,NoseClown,NoseCarrot,NoseMustache};
// The carving picker's choices, in the order they are shown.
constexpr uint8_t carvedEyes[]={EyesTriangle,EyesRound,EyesAngry,EyesHappy,EyesStar,EyesHeart,EyesDead,EyesGoogly};
constexpr uint8_t carvedNoses[]={NoseTriangle,NoseRound,NoseDown,NoseHeart,NosePig,NoseClown,NoseCarrot,NoseMustache};
constexpr uint8_t carvedMouths[]={MouthGrin,MouthFangs,MouthZigzag,MouthLaugh,MouthTongue,MouthO,MouthBuck,MouthStitched};
constexpr unsigned candleGlow[]={0xFFE680,0xFFF0A8,0xFFD95A};
// Candle flicker is slow on purpose: every change repaints the whole panel.
constexpr bool candleFlicker=true;
constexpr uint32_t flickerMs=190;
struct Painter {
    lv_draw_ctx_t *ctx;
    static lv_coord_t px(float v) {return lv_coord_t(std::lround(v));}
    void rect(float x,float y,float w,float h,unsigned c,lv_coord_t radius=0,lv_opa_t opa=LV_OPA_COVER) const {
        if(w<1 || h<1) return;
        lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);
        d.bg_color=lv_color_hex(c);d.bg_opa=opa;d.radius=radius;
        const lv_area_t a={px(x),px(y),lv_coord_t(px(x+w)-1),lv_coord_t(px(y+h)-1)};
        lv_draw_rect(ctx,&d,&a);
    }
    void pill(float x,float y,float w,float h,unsigned c,lv_opa_t opa=LV_OPA_COVER) const {rect(x,y,w,h,c,LV_RADIUS_CIRCLE,opa);}
    void circle(float cx,float cy,float r,unsigned c,lv_opa_t opa=LV_OPA_COVER) const {pill(cx-r,cy-r,2*r,2*r,c,opa);}
    void triangle(float x0,float y0,float x1,float y1,float x2,float y2,unsigned c,lv_opa_t opa=LV_OPA_COVER) const {
        lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=lv_color_hex(c);d.bg_opa=opa;
        const lv_point_t p[3]={{px(x0),px(y0)},{px(x1),px(y1)},{px(x2),px(y2)}};
        lv_draw_triangle(ctx,&d,p);
    }
    // Convex only, as LVGL's software renderer requires.
    void polygon(const lv_point_t *points,uint16_t count,unsigned c,lv_opa_t opa=LV_OPA_COVER) const {
        lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=lv_color_hex(c);d.bg_opa=opa;
        lv_draw_polygon(ctx,&d,points,count);
    }
    void arc(float cx,float cy,float r,float width,uint16_t start,uint16_t end,unsigned c,bool rounded=true) const {
        lv_draw_arc_dsc_t d;lv_draw_arc_dsc_init(&d);d.color=lv_color_hex(c);d.width=std::max<lv_coord_t>(1,px(width));d.rounded=rounded;
        const lv_point_t center={px(cx),px(cy)};
        lv_draw_arc(ctx,&d,&center,uint16_t(std::max<lv_coord_t>(1,px(r))),start,end);
    }
};
// The skin colour under a point, so carved teeth match the rib they sit on.
inline unsigned skinAt(float x,float cx,float w) {
    const float d=std::fabs(x-cx);
    return d<0.21f*w?skin:d<0.34f*w?skinMid:skinDark;
}
inline void drawSky(const Painter &p,const lv_area_t &a) {
    // A crescent is a gold disc with a navy one laid over it.
    p.circle(a.x1+30,a.y1+30,15,moonGold);p.circle(a.x1+37,a.y1+25,14,badgeNavy);
    const int stars[][3]={{70,22,3},{118,46,2},{24,96,2},{290,128,3},{12,178,2},{300,212,2},{96,14,2}};
    for(const auto &s:stars) p.circle(a.x1+s[0],a.y1+s[1],s[2]/2.0f+0.5f,badgeWhite,s[2]>2?LV_OPA_COVER:LV_OPA_70);
}
// Where a face is carved: the head's centre line, top and size, the carved
// wall's offset, the candle colour, whether the lights are out, and the time
// for anything that jiggles.
struct FaceFrame {float cx,by,w,h,rim;unsigned glow;bool dark;float time;};
inline unsigned toned(bool dark,unsigned c) {
    return dark?((((c>>16)&255)*2/5)<<16)|((((c>>8)&255)*2/5)<<8)|((c&255)*2/5):c;
}
inline void pupil(const Painter &p,float x,float y,float r) {
    p.circle(x,y,r,pupilNavy);p.circle(x-0.35f*r,y-0.35f*r,std::max(1.5f,0.3f*r),badgeWhite);
}
// A thick straight stroke as a convex quad.
inline void bar(const Painter &p,float x0,float y0,float x1,float y1,float half,unsigned c) {
    const float dx=x1-x0,dy=y1-y0,len=std::max(0.001f,std::sqrt(dx*dx+dy*dy)),nx=-dy/len*half,ny=dx/len*half;
    const lv_point_t q[4]={{Painter::px(x0+nx),Painter::px(y0+ny)},{Painter::px(x1+nx),Painter::px(y1+ny)},
                           {Painter::px(x1-nx),Painter::px(y1-ny)},{Painter::px(x0-nx),Painter::px(y0-ny)}};
    p.polygon(q,4,c);
}
// Every carved shape is cut twice: first the wall, a dark rim just above,
// then the candle glow. Shapes made of several pieces draw all their rims
// before any glow, so one piece's rim never lands on another's light.
template<typename Shape> inline void carved(const Painter &,const FaceFrame &f,Shape shape) {
    shape(carvedRim,f.rim);shape(f.glow,0.0f);
}
inline void drawEyes(const Painter &p,const FaceFrame &f,uint8_t eyes,float lookX,float lookY) {
    const float w=f.w,h=f.h,cx=f.cx,by=f.by;
    const float half=0.135f*w,base=by+0.45f*h,top=by+0.15f*h,height=base-top;
    const float side=std::sqrt(half*half+height*height),inradius=half*height/(half+side);
    const float lookLen=std::max(1.0f,std::sqrt(lookX*lookX+lookY*lookY));
    for(int i=0;i<2;++i) {
        const float ex=cx+(i?0.2f:-0.2f)*w,ey=base-0.14f*h;
        uint8_t eye=eyes;
        if(eye==EyesWink) eye=i?EyesHappy:EyesTriangle;
        switch(eye) {
            case EyesTriangle:{
                carved(p,f,[&](unsigned c,float d) {p.triangle(ex,top+d,ex-half,base+d,ex+half,base+d,c);});
                const float pr=inradius*0.6f,room=inradius-pr-1.5f;
                pupil(p,ex+room*lookX/lookLen,base-inradius+room*lookY/lookLen,pr);break;}
            case EyesBlink:case EyesSquint:{
                const float sh=(eye==EyesBlink?0.045f:0.06f)*h,sy=base-(eye==EyesBlink?0.02f:0.1f)*h;
                carved(p,f,[&](unsigned c,float d) {p.pill(ex-half,sy+d,2*half,sh,c);});break;}
            case EyesAngry:{
                // Slanted down towards the nose; the pupil sits low in the corner.
                const float in=i?-1.0f:1.0f,ax=ex-in*half,bx=ex+in*half,tip=ex-in*0.1f*half;
                carved(p,f,[&](unsigned c,float d) {p.triangle(ax,top+0.03f*h+d,bx,top+0.19f*h+d,tip,base+d,c);});
                pupil(p,(ax+bx+tip)/3+2*lookX,(top*2+0.22f*h+base)/3+0.04f*h+lookY,inradius*0.55f);break;}
            case EyesRound:{
                const float r=0.11f*w;
                carved(p,f,[&](unsigned c,float d) {p.circle(ex,ey+d,r,c);});
                pupil(p,ex+0.25f*r*lookX,ey+0.25f*r*lookY,r*0.36f);break;}
            case EyesStar:{
                const float r=0.125f*w;
                carved(p,f,[&](unsigned c,float d) {
                    p.triangle(ex,ey-r+d,ex-0.866f*r,ey+0.5f*r+d,ex+0.866f*r,ey+0.5f*r+d,c);
                    p.triangle(ex,ey+r+d,ex-0.866f*r,ey-0.5f*r+d,ex+0.866f*r,ey-0.5f*r+d,c);
                });break;}
            case EyesHeart:{
                carved(p,f,[&](unsigned c,float d) {
                    p.circle(ex-0.052f*w,ey-0.02f*w+d,0.062f*w,c);p.circle(ex+0.052f*w,ey-0.02f*w+d,0.062f*w,c);
                    p.triangle(ex-0.11f*w,ey+d,ex+0.11f*w,ey+d,ex,ey+0.115f*w+d,c);
                });break;}
            case EyesDead:{
                const float r=0.085f*w;
                carved(p,f,[&](unsigned c,float d) {
                    bar(p,ex-r,ey-r+d,ex+r,ey+r+d,0.03f*w,c);bar(p,ex-r,ey+r+d,ex+r,ey-r+d,0.03f*w,c);
                });break;}
            case EyesGoogly:{
                // Stuck-on googly eyes: not carved, and their pupils never sit still.
                lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);
                d.bg_color=lv_color_hex(badgeWhite);d.radius=LV_RADIUS_CIRCLE;
                d.border_color=lv_color_hex(pupilNavy);d.border_width=2;
                const float r=0.11f*w;
                const lv_area_t a={Painter::px(ex-r),Painter::px(ey-r),Painter::px(ex+r),Painter::px(ey+r)};
                lv_draw_rect(p.ctx,&d,&a);
                const float jx=std::sin(f.time*9+i*1.7f),jy=std::cos(f.time*7+i*0.9f);
                p.circle(ex+0.45f*r*jx,ey+0.45f*r*jy+0.15f*r,0.5f*r,0x111111);
                break;}
            default:{
                // Happy: an upturned carved crescent, ^ ^.
                const float r=0.10f*w,hy=base-0.04f*h,width=0.05f*w;
                carved(p,f,[&](unsigned c,float d) {p.arc(ex,hy+d,r,width,200,340,c);});break;}
        }
    }
}
inline void drawNose(const Painter &p,const FaceFrame &f,uint8_t nose) {
    const float w=f.w,cx=f.cx,ny=f.by+0.535f*f.h;
    switch(nose) {
        case NoseRound:carved(p,f,[&](unsigned c,float d) {p.circle(cx,ny+d,0.042f*w,c);});break;
        case NoseDown:carved(p,f,[&](unsigned c,float d) {p.triangle(cx-0.05f*w,ny-0.045f*w+d,cx+0.05f*w,ny-0.045f*w+d,cx,ny+0.055f*w+d,c);});break;
        case NoseHeart:
            carved(p,f,[&](unsigned c,float d) {
                p.circle(cx-0.028f*w,ny-0.015f*w+d,0.033f*w,c);p.circle(cx+0.028f*w,ny-0.015f*w+d,0.033f*w,c);
                p.triangle(cx-0.06f*w,ny-0.004f*w+d,cx+0.06f*w,ny-0.004f*w+d,cx,ny+0.06f*w+d,c);
            });break;
        case NosePig:
            // A pink snout, stuck on, with two nostrils.
            p.pill(cx-0.09f*w,ny-0.055f*w,0.18f*w,0.115f*w,0xF4A3B5);
            p.pill(cx-0.052f*w,ny-0.03f*w,0.034f*w,0.06f*w,0x9E4A5E);p.pill(cx+0.018f*w,ny-0.03f*w,0.034f*w,0.06f*w,0x9E4A5E);
            break;
        case NoseClown:
            p.circle(cx,ny,0.075f*w,0xE0342F);p.circle(cx-0.025f*w,ny-0.028f*w,0.022f*w,badgeWhite,LV_OPA_70);break;
        case NoseCarrot:
            // A snowman's carrot, poking out sideways.
            p.triangle(cx-0.025f*w,ny-0.04f*w,cx-0.025f*w,ny+0.04f*w,cx+0.22f*w,ny+0.012f*w,0xF26B1D);
            bar(p,cx+0.03f*w,ny-0.028f*w,cx+0.03f*w,ny+0.026f*w,0.006f*w,0xC24E0E);
            bar(p,cx+0.09f*w,ny-0.017f*w,cx+0.09f*w,ny+0.024f*w,0.006f*w,0xC24E0E);
            p.triangle(cx-0.04f*w,ny-0.055f*w,cx-0.015f*w,ny-0.03f*w,cx-0.06f*w,ny-0.02f*w,stemGreen);
            break;
        case NoseMustache:
            // A small carved button nose over a curly moustache.
            carved(p,f,[&](unsigned c,float d) {p.circle(cx,ny-0.012f*w+d,0.03f*w,c);});
            for(float side:{-1.0f,1.0f}) {
                p.arc(cx+side*0.062f*w,ny+0.018f*w,0.062f*w,0.035f*w,0,180,0x3A2412);
                p.arc(cx+side*0.124f*w,ny-0.004f*w,0.022f*w,0.018f*w,side<0?90:270,side<0?270:90,0x3A2412);
            }
            break;
        default:carved(p,f,[&](unsigned c,float d) {p.triangle(cx,ny-0.045f*w+d,cx-0.045f*w,ny+0.045f*w+d,cx+0.045f*w,ny+0.045f*w+d,c);});break;
    }
}
inline void drawMouth(const Painter &p,const FaceFrame &f,uint8_t mouth) {
    const float w=f.w,h=f.h,cx=f.cx,by=f.by;
    auto skinTone=[&](float x) {return toned(f.dark,skinAt(x,cx,w));};
    switch(mouth) {
        case MouthFangs:case MouthZigzag:{
            // A wide grin with its teeth left uncut: pointed fangs, or a whole
            // jagged row of them.
            const float cy=by+0.40f*h,r=0.31f*w,band=0.11f*w,inner=r-band;
            carved(p,f,[&](unsigned c,float d) {p.arc(cx,cy+d,r,band,30,150,c);});
            const bool zig=mouth==MouthZigzag;
            const float top[]={-0.18f,-0.06f,0.06f,0.18f},fang[]={-0.13f,0.13f},low[]={-0.12f,0.0f,0.12f};
            const float *down=zig?top:fang;const unsigned downs=zig?4:2;
            for(unsigned k=0;k<downs;++k) {
                const float dx=down[k]*w,x=cx+dx,edge=cy+std::sqrt(std::max(0.0f,inner*inner-dx*dx));
                p.triangle(x-(zig?0.045f:0.04f)*w,edge-2,x+(zig?0.045f:0.04f)*w,edge-2,x,edge+(zig?0.6f:0.7f)*band,skinTone(x));
            }
            for(unsigned k=0;k<(zig?3u:1u);++k) {
                const float dx=(zig?low[k]:0.0f)*w,x=cx+dx,edge=cy+std::sqrt(std::max(0.0f,r*r-dx*dx));
                p.triangle(x-0.04f*w,edge+1,x+0.04f*w,edge+1,x,edge-0.6f*band,skinTone(x));
            }
            break;}
        case MouthGrin:case MouthFlat:case MouthBuck:{
            const bool small=mouth!=MouthGrin;
            const float cy=by+0.40f*h,r=(small?0.28f:0.31f)*w,band=(small?0.05f:0.10f)*w;
            const uint16_t from=small?55:32,to=small?125:148;
            carved(p,f,[&](unsigned c,float d) {p.arc(cx,cy+d,r,band,from,to,c);});
            if(mouth==MouthGrin) {
                p.arc(cx,cy,r-0.035f*w,0.035f*w,from+14,to-14,glowCore);
                // Two teeth hang from the upper lip; one rises from the lower.
                const float inner=r-band,tw=0.07f*w,th=0.5f*band;
                for(float dx:{-0.11f*w,0.11f*w}) {
                    const float x=cx+dx,edge=cy+std::sqrt(std::max(0.0f,inner*inner-dx*dx));
                    p.rect(x-tw/2,edge-2,tw,th+2,skinTone(x),2);
                }
                p.rect(cx-tw/2,cy+r-th,tw,th+1,toned(f.dark,skin),2);
            } else if(mouth==MouthBuck) {
                // Two big front teeth, stuck on below the lip.
                const float lip=cy+r-2;
                p.rect(cx-0.068f*w,lip,0.064f*w,0.1f*w,0xFFF7E3,3);p.rect(cx+0.004f*w,lip,0.064f*w,0.1f*w,0xFFF7E3,3);
                bar(p,cx,lip+1,cx,lip+0.095f*w,0.004f*w,0xC9B79A);
            }
            break;}
        case MouthLaugh:case MouthTongue:{
            const float cy=by+0.6f*h,r=0.21f*w;
            carved(p,f,[&](unsigned c,float d) {p.arc(cx,cy+d,r,r,0,180,c,false);});
            p.arc(cx,cy+0.02f*h,0.12f*w,0.12f*w,0,180,glowCore,false);
            const float tw=0.075f*w,th=0.08f*h;
            p.rect(cx-0.13f*w,cy-2,tw,th+2,skinTone(cx-0.1f*w),2);p.rect(cx+0.055f*w,cy-2,tw,th+2,skinTone(cx+0.1f*w),2);
            if(mouth==MouthTongue) {
                p.pill(cx-0.045f*w,cy+0.08f*w,0.13f*w,0.16f*w,0xE9567B);
                bar(p,cx+0.02f*w,cy+0.1f*w,cx+0.02f*w,cy+0.19f*w,0.005f*w,0xB83A5C);
            }
            break;}
        case MouthStitched:{
            // Sewn shut: a thin slit with stitches across it.
            const float my=by+0.7f*h;
            carved(p,f,[&](unsigned c,float d) {bar(p,cx-0.2f*w,my+d,cx+0.2f*w,my+0.012f*w+d,0.02f*w,c);});
            for(float dx:{-0.16f,-0.08f,0.0f,0.08f,0.16f}) bar(p,cx+dx*w-0.012f*w,my-0.045f*w,cx+dx*w+0.012f*w,my+0.055f*w,0.009f*w,0x3A2412);
            break;}
        default:{
            const float mw=0.17f*w,mh=0.26f*h,my=by+0.6f*h;
            carved(p,f,[&](unsigned c,float d) {p.pill(cx-mw/2,my+d,mw,mh,c);});
            p.pill(cx-mw/4,my+mh*0.3f,mw/2,mh*0.5f,glowCore);break;}
    }
}
// One carving choice, drawn alone and centred in a picker swatch.
inline void drawCarvedOption(const Painter &p,unsigned part,uint8_t style,const lv_area_t &a,bool dark,float time) {
    const float cx=(a.x1+a.x2)/2.0f,cy=(a.y1+a.y2)/2.0f;
    FaceFrame f{cx,0,0,0,-1.5f,dark?candleGlow[0]:glowColors[0],dark,time};
    if(part==0) {f.w=78;f.h=0.708f*f.w;f.by=cy-0.30f*f.h;drawEyes(p,f,style,0,0);}
    else if(part==1) {
        // Small noses are drawn larger than on the face so they read in a swatch.
        const bool big=style==NosePig || style==NoseClown || style==NoseCarrot || style==NoseMustache;
        f.w=big?150:260;f.h=0.708f*f.w;f.by=cy-0.535f*f.h;f.cx=cx-(style==NoseCarrot?0.09f*f.w:0);drawNose(p,f,style);
    }
    else {f.w=84;f.h=0.708f*f.w;f.by=cy-0.73f*f.h;drawMouth(p,f,style);}
}

inline void drawHead(const Painter &p,float bx,float by,float w,float h,const Ui::PumpkinPose &pose,bool large,float time=0) {
    const float cx=bx+w/2+pose.shake,bottom=by+h,stretch=pose.stretch/100.0f;
    w*=1-0.07f*stretch;h*=1+0.08f*stretch;bx=cx-w/2;by=bottom-h;
    const float rim=large?-3:-2;
    // Lights out: the skin falls into shadow and the carving blazes.
    const bool dark=pose.dark;
    auto tone=[dark](unsigned c) {
        return dark?((((c>>16)&255)*2/5)<<16)|((((c>>8)&255)*2/5)<<8)|((c&255)*2/5):c;
    };
    const unsigned glow=dark?candleGlow[pose.glow%3]:glowColors[pose.glow%3];
    // Stem and a curl of vine sit behind the top of the head. In the finale
    // they are the lid that pops off.
    // Bench switches: 2 leaves out the body, 4 the carved features.
    if(!(badgeDrawSkip&2) && pose.lid>-400) {
        const float lid=pose.lid;
        p.arc(cx+0.085f*w,by-0.075f*h+lid,0.045f*w,large?3:2,180,90,tone(leafGreen));
        p.rect(cx-0.045f*w,by-0.14f*h+lid,0.09f*w,0.24f*h,tone(stemGreen),4);
        p.rect(cx-0.05f*w,by-0.15f*h+lid,0.10f*w,0.05f*h,tone(stemDark),3);
    }
    if(!(badgeDrawSkip&2)) {
        p.pill(bx,by+0.07f*h,0.46f*w,0.9f*h,tone(skinDark));
        p.pill(bx+0.54f*w,by+0.07f*h,0.46f*w,0.9f*h,tone(skinDark));
        p.pill(bx+0.13f*w,by+0.02f*h,0.42f*w,0.97f*h,tone(skinMid));
        p.pill(bx+0.45f*w,by+0.02f*h,0.42f*w,0.97f*h,tone(skinMid));
        p.pill(cx-0.21f*w,by,0.42f*w,h,tone(skin));
        if(!dark) p.pill(bx+0.055f*w,by+0.24f*h,0.035f*w,0.22f*h,skinLight,LV_OPA_60);
        else {
            // Candlelight spills round the holes onto the skin.
            for(float side:{-0.2f,0.2f}) p.circle(cx+side*w,by+0.32f*h,0.16f*w,0xB5540F,LV_OPA_60);
            p.pill(cx-0.34f*w,by+0.5f*h,0.68f*w,0.4f*h,0xB5540F,LV_OPA_50);
        }
    }
    if(badgeDrawSkip&4) return;
    // The carved features, each in its own painter so the carving picker can
    // draw any one of them alone.
    const FaceFrame face{cx,by,w,h,rim,glow,dark,time};
    drawEyes(p,face,pose.eyes,std::clamp(pose.lookX/10.0f,-1.0f,1.0f),std::clamp(pose.lookY/6.0f,-1.0f,1.0f));
    drawNose(p,face,pose.nose);
    drawMouth(p,face,pose.mouth);
}
// Three shapes and, when big and facing out, a face: a party draws dozens of
// these per frame, and on the board every shape costs.
inline void drawMiniPumpkin(const Painter &p,float x,float y,float s,float spin,unsigned face=skin,unsigned sides=skinDark) {
    const float k=0.55f+0.45f*std::fabs(std::cos(spin)),w=s*k,h=s*0.84f;
    p.rect(x-0.07f*s,y-h/2-0.17f*s,0.14f*s,0.25f*s,stemGreen,2);
    p.pill(x-w/2,y-h/2,w,h,sides);
    p.pill(x-0.3f*w,y-h/2,0.6f*w,h,face);
    if(s>=30 && k>0.85f) {
        const float e=0.11f*s;
        p.triangle(x-0.2f*w,y-0.16f*h,x-0.2f*w-e,y+0.02f*h,x-0.2f*w+e,y+0.02f*h,miniCarve);
        p.triangle(x+0.2f*w,y-0.16f*h,x+0.2f*w-e,y+0.02f*h,x+0.2f*w+e,y+0.02f*h,miniCarve);
        p.pill(x-0.24f*w,y+0.14f*h,0.48f*w,0.11f*h,miniCarve);
    }
}
inline void drawCandyCorn(const Painter &p,float x,float y,float s,float spin) {
    const float a=spin*0.45f,c=std::cos(a),sn=std::sin(a);
    auto at=[&](float lx,float ly,float &ox,float &oy) {ox=x+lx*c-ly*sn;oy=y+lx*sn+ly*c;};
    // Nested triangles from the same tip give the three bands.
    const struct {float depth;unsigned color;} bands[]={{1.0f,candyYellow},{0.68f,candyOrange},{0.32f,candyWhite}};
    for(const auto &b:bands) {
        const float f=b.depth;float x0,y0,x1,y1,x2,y2;
        at(0,-0.6f*s,x0,y0);at(-0.42f*s*f,-0.6f*s+s*f,x1,y1);at(0.42f*s*f,-0.6f*s+s*f,x2,y2);
        p.triangle(x0,y0,x1,y1,x2,y2,b.color);
    }
}
inline void drawGhost(const Painter &p,float x,float y,float s,lv_opa_t opa) {
    lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);
    d.bg_color=lv_color_hex(ghostWhite);d.bg_opa=opa;d.radius=LV_RADIUS_CIRCLE;
    d.border_color=lv_color_hex(badgeNavy);d.border_width=2;d.border_opa=opa;
    const lv_area_t body={Painter::px(x-0.36f*s),Painter::px(y-0.5f*s),Painter::px(x+0.36f*s),Painter::px(y+0.45f*s)};
    lv_draw_rect(p.ctx,&d,&body);
    p.pill(x-0.2f*s,y-0.2f*s,0.1f*s,0.15f*s,badgeNavy,opa);p.pill(x+0.1f*s,y-0.2f*s,0.1f*s,0.15f*s,badgeNavy,opa);
    p.pill(x-0.07f*s,y+0.03f*s,0.14f*s,0.16f*s,badgeNavy,opa);
}
// Wings are two triangles each; flap is the wing beat's phase.
inline void drawBat(const Painter &p,float x,float y,float s,float flap,unsigned body) {
    const float f=std::sin(flap),tip=-0.35f*s*f,mid=-0.05f*s*f;
    for(float side:{-1.0f,1.0f}) {
        p.triangle(x+side*0.1f*s,y-0.05f*s,x+side*0.58f*s,y+tip,x+side*0.3f*s,y+0.14f*s+mid,body);
        p.triangle(x+side*0.3f*s,y+0.14f*s+mid,x+side*0.58f*s,y+tip,x+side*0.52f*s,y+0.22f*s+0.3f*tip,body);
        p.triangle(x+side*0.03f*s,y-0.12f*s,x+side*0.08f*s,y-0.32f*s,x+side*0.13f*s,y-0.1f*s,body);
    }
    p.circle(x,y,0.16f*s,body);
    for(float side:{-1.0f,1.0f}) p.circle(x+side*0.065f*s,y-0.04f*s,std::max(1.2f,0.04f*s),batEyes);
}
// A witch on a broomstick, facing right when dir is 1. Tilt is in radians;
// in silhouette every part is the one shadow colour.
inline void drawWitch(const Painter &p,float x,float y,float s,float dir,float tilt,bool silhouette,float time) {
    const float c=std::cos(tilt),sn=std::sin(tilt);
    auto at=[&](float lx,float ly) {const float fx=lx*dir;return lv_point_t{Painter::px(x+s*(fx*c-ly*sn)),Painter::px(y+s*(fx*sn+ly*c))};};
    auto poly=[&](std::initializer_list<float> xy,unsigned color) {
        lv_point_t points[4];uint16_t n=0;
        for(auto i=xy.begin();i!=xy.end() && n<4;i+=2) points[n++]=at(*i,*(i+1));
        p.polygon(points,n,silhouette?shadow:color);
    };
    auto dot=[&](float lx,float ly,float r,unsigned color) {const auto q=at(lx,ly);p.circle(q.x,q.y,r*s,silhouette?shadow:color);};
    const float flutter=0.07f*std::sin(time*14);
    poly({-0.12f,-0.14f, -0.62f,flutter, -0.2f,0.16f},witchCape);
    poly({-0.5f,0.13f, -0.84f,0.04f, -0.9f,0.36f, -0.5f,0.27f},broomStraw);
    poly({-0.55f,0.175f, 0.62f,0.06f, 0.62f,0.1f, -0.55f,0.225f},broomBrown);
    poly({-0.2f,-0.12f, 0.05f,-0.12f, 0.14f,0.19f, -0.34f,0.19f},witchDress);
    poly({-0.06f,0.18f, 0.08f,0.18f, 0.14f,0.31f, 0.0f,0.31f},witchHat);
    poly({0.0f,0.27f, 0.24f,0.28f, 0.14f,0.33f},witchHat);
    poly({-0.02f,-0.06f, 0.08f,-0.07f, 0.28f,0.07f, 0.22f,0.12f},witchDress);
    dot(0.26f,0.1f,0.04f,witchSkin);
    poly({-0.1f,-0.3f, -0.3f,-0.06f, -0.08f,-0.17f},witchHair);
    dot(-0.03f,-0.24f,0.11f,witchSkin);
    poly({0.05f,-0.27f, 0.17f,-0.2f, 0.05f,-0.19f},witchNose);
    if(!silhouette) dot(0.02f,-0.27f,0.022f,shadow);
    poly({-0.27f,-0.33f, 0.17f,-0.36f, 0.18f,-0.31f, -0.26f,-0.28f},witchHat);
    poly({-0.17f,-0.33f, 0.08f,-0.35f, -0.2f,-0.74f},witchHat);
    poly({-0.165f,-0.37f, 0.075f,-0.385f, 0.07f,-0.35f, -0.17f,-0.335f},witchHair);
}
// Where the witch is during the finale, in screen coordinates. She springs out
// of the top of the head like a jack-in-the-box, then loops round the screen
// on a smooth curve and leaves to the right just before the takeover.
inline bool witchAt(uint32_t t,float headX,float headTop,float &x,float &y,float &dx,float &dy,float &scale) {
    if(t<finalePopMs || t>=finaleTakeoverMs) return false;
    if(t<finaleFlyMs) {
        const float u=(t-finalePopMs)/float(finaleFlyMs-finalePopMs);
        const float spring=1-std::exp(-u*5)*std::cos(u*16);
        x=headX;y=headTop-30-26*spring;dx=1;dy=0;scale=popScale(u*1.8f);return true;
    }
    const float way[][2]={{headX,headTop-56},{250,40},{292,160},{200,262},{60,218},{36,96},{150,48},{270,96},{400,150}};
    constexpr unsigned segments=8;
    const float u=(t-finaleFlyMs)/float(finaleTakeoverMs-finaleFlyMs)*segments;
    const unsigned k=std::min(unsigned(u),segments-1);const float f=u-k;
    auto point=[&](int i,unsigned axis) {return way[std::clamp(i,0,int(segments))][axis];};
    for(unsigned axis=0;axis<2;++axis) {
        // Catmull-Rom through the waypoints, and its slope for the heading.
        const float p0=point(int(k)-1,axis),p1=point(k,axis),p2=point(k+1,axis),p3=point(k+2,axis);
        const float value=0.5f*((2*p1)+(-p0+p2)*f+(2*p0-5*p1+4*p2-p3)*f*f+(-p0+3*p1-3*p2+p3)*f*f*f);
        const float slope=0.5f*((-p0+p2)+2*(2*p0-5*p1+4*p2-p3)*f+3*(-p0+3*p1-3*p2+p3)*f*f);
        (axis?y:x)=value;(axis?dy:dx)=slope;
    }
    scale=1;return true;
}
inline void drawSpark(const Painter &p,float x,float y,float s,lv_opa_t opa) {
    p.rect(x-s/2,y-1,s,3,sparkGold,1,opa);p.rect(x-1,y-s/2,3,s,sparkGold,1,opa);
    p.circle(x+0.5f,y+0.5f,std::max(1.5f,0.18f*s),badgeWhite,opa);
}
}
