#pragma once
#include <lvgl.h>
namespace petey::theme {
inline lv_color_t color(unsigned hex) {return lv_color_hex(hex);}
inline constexpr unsigned background=0x0B1118,surface=0x151F2B,raised=0x202D3A,line=0x2C3B49;
inline constexpr unsigned ink=0xF1F5F4,muted=0xA2B1BD,cyan=0x62B5FF,amber=0xFFD479,red=0xFF8585;
inline constexpr unsigned deskPanel=0x142338,deskGrid=0x172333,deskLine=0x30445F;
inline constexpr unsigned pumpkin=0xFFB85C, twilight=0xBAA5E8;
inline constexpr unsigned badgeNavy=0x193764,badgeOrange=0xF7A820,badgeWhite=0xFFFFFF;
inline constexpr unsigned badgeMuted=0x52647D,badgeLine=0xD9E4F5,badgePale=0xE9F1FF;
inline void flat(lv_obj_t *o,unsigned bg,int radius=18) {
    lv_obj_set_style_bg_color(o,color(bg),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(o,0,0);lv_obj_set_style_radius(o,radius,0);
    lv_obj_set_style_pad_all(o,0,0);lv_obj_set_style_shadow_width(o,0,0);
}
inline lv_obj_t *box(lv_obj_t *parent,int x,int y,int w,int h,unsigned bg=surface,int radius=18) {
    auto *o=lv_obj_create(parent);flat(o,bg,radius);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;
}
inline lv_obj_t *label(lv_obj_t *parent,const char *text,int x,int y,int w,
                       const lv_font_t *font=&lv_font_montserrat_14,unsigned c=ink) {
    auto *o=lv_label_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,color(c),0);
    lv_label_set_long_mode(o,LV_LABEL_LONG_WRAP);lv_label_set_text(o,text);return o;
}
inline void set(lv_obj_t *o,const char *text) {if(o && strcmp(lv_label_get_text(o),text)) lv_label_set_text(o,text);}
}
