#pragma once
#include "lvgl.h"
#include <cstdint>
#include <algorithm>
#include <cstring>

// "Neon wastes" palette (2026-11-15): Jim's salvaged wasteland machine in a
// cyberpunk night. Indigo night, rust, amber and hazard tape from the wastes;
// neon magenta and cyan from the city. Shared by every page, the arcade and
// Lab Command.
namespace desktop::theme {
inline constexpr uint32_t background=0x0A0911,surface=0x15121E,raised=0x221C2C,edge=0x41354F,visor=0x07060C;
inline constexpr uint32_t foreground=0xEFE7D8,muted=0x9C91AA,dim=0x5C526A;
inline constexpr uint32_t amber=0xFFB000,toxic=0x8CFF4F,rust=0xC2541E,hazard=0xF2C230,alert=0xFF3D5A,ice=0x3DF0FF;
inline constexpr uint32_t neon=0xFF3EA5;
inline constexpr uint32_t pressed=0x4A2F5E;
inline lv_obj_t *box(lv_obj_t *parent,int x,int y,int w,int h,uint32_t color,int radius=0) {
    auto *o=lv_obj_create(parent);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_radius(o,radius,0);lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);lv_obj_remove_flag(o,LV_OBJ_FLAG_CLICKABLE);return o;
}
inline lv_obj_t *label(lv_obj_t *parent,const char *text,int x,int y,int width,const lv_font_t *font,uint32_t color=foreground) {
    auto *o=lv_label_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,width);lv_label_set_text(o,text);
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(color),0);return o;
}
// Small stencilled caption: letter-spaced Montserrat 14 (unscii-16 is 16 px per
// character and too wide for tags).
inline lv_obj_t *tag(lv_obj_t *parent,const char *text,int x,int y,int width,uint32_t color=muted) {
    auto *o=label(parent,text,x,y,width,&lv_font_montserrat_14,color);
    lv_obj_set_style_text_letter_space(o,2,0);return o;
}
inline void text(lv_obj_t *label,const char *value) {if(std::strcmp(lv_label_get_text(label),value)) lv_label_set_text(label,value);}
inline void outline(lv_obj_t *object,uint32_t color,int width=1) {
    lv_obj_set_style_border_width(object,width,0);lv_obj_set_style_border_color(object,lv_color_hex(color),0);
}
inline void fill(lv_obj_t *object,uint32_t color) {
    const auto c=lv_color_hex(color);
    if(!lv_color_eq(lv_obj_get_style_bg_color(object,LV_PART_MAIN),c)) lv_obj_set_style_bg_color(object,c,0);
}
// Diagonal yellow/black hazard tape. One object that draws its own 45-degree
// stripes (clipped by LVGL to the strip), so a full-width band costs no extra
// objects or RAM.
inline void drawTape(lv_event_t *e) {
    auto *obj=lv_event_get_current_target_obj(e);auto *layer=lv_event_get_layer(e);
    lv_area_t a;lv_obj_get_coords(obj,&a);
    const lv_area_t &clip=layer->_clip_area;
    const int s=std::max(2,std::min<int>(lv_area_get_width(&a),lv_area_get_height(&a)));
    lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);
    d.color=lv_color_hex(hazard);d.width=s*72/100+1;
    // Each stripe is the line x+y=c. Draw only stripes that touch the clip.
    const int first=int(a.x1+a.y1),lo=int(clip.x1+clip.y1)-2*s,hi=int(clip.x2+clip.y2)+2*s;
    for(int c=first+((lo-first)>0?(lo-first)/(2*s)*(2*s):0);c<=std::min<int>(hi,a.x2+a.y2+2*s);c+=2*s) {
        d.p1.x=a.x1-s;d.p1.y=c-(a.x1-s);d.p2.x=a.x2+s;d.p2.y=c-(a.x2+s);
        lv_draw_line(layer,&d);
    }
}
inline lv_obj_t *hazardTape(lv_obj_t *parent,int x,int y,int w,int h) {
    auto *strip=box(parent,x,y,w,h,0x14110C);
    lv_obj_add_event_cb(strip,drawTape,LV_EVENT_DRAW_MAIN,nullptr);
    return strip;
}
// Let children hang outside `o` by up to `px` (LVGL 9.5 clips overflow-visible
// children to the parent's extended draw area, which is 0 unless requested).
inline void overhang(lv_obj_t *o,int px) {
    lv_obj_add_flag(o,LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_add_event_cb(o,[](lv_event_t *e){
        lv_event_set_ext_draw_size(e,int32_t(reinterpret_cast<intptr_t>(lv_event_get_user_data(e))));
    },LV_EVENT_REFR_EXT_DRAW_SIZE,reinterpret_cast<void*>(intptr_t(px)));
    lv_obj_refresh_ext_draw_size(o);
}
// Neon tube: magenta-to-cyan horizontal gradient (cyberpunk trim).
inline lv_obj_t *neonLine(lv_obj_t *parent,int x,int y,int w,int h=2,uint32_t from=neon,uint32_t to=ice) {
    auto *o=box(parent,x,y,w,h,from,h/2);
    lv_obj_set_style_bg_grad_color(o,lv_color_hex(to),0);lv_obj_set_style_bg_grad_dir(o,LV_GRAD_DIR_HOR,0);
    return o;
}
// Set by the firmware: objects created between hotAlloc(true) and hotAlloc(false)
// go to fast internal memory. Used for Petey's rig, which redraws constantly.
inline void (*hotAlloc)(bool)=nullptr;
// One seven-segment digit from rounded bars. Unlit segments stay faintly
// visible, like a real display behind smoked glass. digit<0 draws all unlit.
inline void drawDigit(lv_layer_t *layer,int x,int y,int w,int h,int digit,uint32_t lit,uint32_t unlit) {
    static constexpr uint8_t segments[10]={0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F}; // gfedcba
    const int t=std::max(4,w/6),gap=2,mid=h/2;
    lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.radius=t/2;
    auto bar=[&](int bit,int x1,int y1,int x2,int y2) {
        d.bg_color=lv_color_hex(digit>=0 && digit<10 && ((segments[digit]>>bit)&1)?lit:unlit);
        const lv_area_t r{x+x1,y+y1,x+x2,y+y2};lv_draw_rect(layer,&d,&r);
    };
    const int left=t/2+gap,right=w-1-t/2-gap;
    bar(0,left,0,right,t-1);                         // a: top
    bar(6,left,mid-t/2,right,mid-t/2+t-1);           // g: middle
    bar(3,left,h-t,right,h-1);                       // d: bottom
    bar(5,0,t/2+gap,t-1,mid-gap);                    // f: upper left
    bar(1,w-t,t/2+gap,w-1,mid-gap);                  // b: upper right
    bar(4,0,mid+gap,t-1,h-1-t/2-gap);                // e: lower left
    bar(2,w-t,mid+gap,w-1,h-1-t/2-gap);              // c: lower right
}
// Amber corner brackets that frame a viewport like a salvaged scope.
inline void brackets(lv_obj_t *parent,int w,int h,uint32_t color=amber,int arm=18,int t=3) {
    for(int corner=0;corner<4;++corner) {
        const int x=corner&1?w-arm:0,y=corner&2?h-arm:0;
        box(parent,x,corner&2?h-t:0,arm,t,color);box(parent,corner&1?w-t:0,y,t,arm,color);
    }
}
inline void rivet(lv_obj_t *parent,int x,int y,int size=7) {
    auto *r=box(parent,x,y,size,size,0x2A2219,LV_RADIUS_CIRCLE);outline(r,0x8A6A45);
    box(r,1,1,size/2,size/2,0xB89262,LV_RADIUS_CIRCLE);
}
// Faint CRT scanlines over a viewport: one transparent, non-clickable object
// that draws 1 px dark rows only inside the area being refreshed.
inline void drawScanlines(lv_event_t *e) {
    auto *obj=lv_event_get_current_target_obj(e);auto *layer=lv_event_get_layer(e);
    const auto packed=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
    const int pitch=int(packed>>8);
    lv_area_t a;lv_obj_get_coords(obj,&a);
    const lv_area_t &clip=layer->_clip_area;
    lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);
    d.bg_color=lv_color_black();d.bg_opa=lv_opa_t(packed&0xFF);
    lv_area_t row{std::max(a.x1,clip.x1),0,std::min(a.x2,clip.x2),0};
    if(row.x1>row.x2) return;
    int y=a.y1+1;
    if(clip.y1>y) y+=(clip.y1-y+pitch-1)/pitch*pitch;
    for(;y<=std::min(a.y2,clip.y2);y+=pitch) {row.y1=row.y2=y;lv_draw_rect(layer,&d,&row);}
}
inline lv_obj_t *scanlines(lv_obj_t *parent,int w,int h,int pitch=4,lv_opa_t opa=LV_OPA_20) {
    auto *o=box(parent,0,0,w,h,0x000000);lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);
    lv_obj_add_event_cb(o,drawScanlines,LV_EVENT_DRAW_MAIN,reinterpret_cast<void*>(uintptr_t(pitch)<<8|opa));
    return o;
}
}
