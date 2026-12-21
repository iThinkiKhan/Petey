#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Projects.h"
#include "core/EventPolicy.h"
#include "ui/SoitLogo.h"
#include "Config.h"
#include <cstdio>
namespace petey {
using namespace theme;
void Ui::badge() {
    if(config::halloweenBadge) {
        // Night-sky hero: Petey as a lit jack-o'-lantern. The whole sky is the
        // touch target, so a kid's tap anywhere near him sets off a burst.
        lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
        pumpkinFace(root,0,36,320,262,{40,76,271,239},true);
        bubble=box(face,178,10,130,52,badgeWhite,18);
        faceText=label(bubble,"Tap my face!",6,0,118,&lv_font_montserrat_16,badgeNavy);
        // Aligned rather than placed, so one- and two-line quips both centre.
        lv_obj_set_style_text_align(faceText,LV_TEXT_ALIGN_CENTER,0);lv_obj_align(faceText,LV_ALIGN_CENTER,0,0);
        popCount=label(face,"",0,246,320,&lv_font_montserrat_12,badgePale);
        lv_obj_set_style_text_align(popCount,LV_TEXT_ALIGN_CENTER,0);
        label(root,"Hi, I'm Jim.",16,302,288,&lv_font_montserrat_32,badgeWhite);
        detail=label(root,"I fix the tech that haunts you.",16,342,288,&lv_font_montserrat_16,badgeOrange);
        lv_label_set_long_mode(detail,LV_LABEL_LONG_DOT);lv_obj_set_height(detail,20);
        button(root,"Scan to connect",16,374,190,44,{ActionType::Navigate,int(Page::Website)},true);
        button(root,"Explore",214,374,90,44,{ActionType::Navigate,int(Page::Gladiator)});
        return;
    }
    lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
    auto *mark=box(root,20,48,44,44,raised,12);
    lv_obj_set_style_border_color(mark,color(accent()),0);lv_obj_set_style_border_width(mark,1,0);
    auto *monogram=label(mark,"SOIT",0,0,44,&lv_font_montserrat_14,accent());
    lv_obj_set_style_text_align(monogram,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(monogram);
    label(root,"IT",78,49,224,&lv_font_montserrat_16,muted);
    label(root,"OFFICE IT",78,70,224,&lv_font_montserrat_16);
    box(root,20,105,280,1,line,0);
    label(root,config::owner,20,121,280,&lv_font_montserrat_32);
    label(root,config::halloweenBadge?"TRUNK OR TREAT  /  TECH AFTER DARK":"IT / ELECTRONICS / NETWORKS",20,163,280,&lv_font_montserrat_12,config::halloweenBadge?twilight:muted);
    robot(root,16,194,288,145);
    detail=label(root,config::halloweenBadge?"Curious by day. Spooky by night.":"A little curiosity. A lot to explore.",20,350,280,&lv_font_montserrat_12,muted);
    lv_label_set_long_mode(detail,LV_LABEL_LONG_DOT);lv_obj_set_height(detail,16);
    button(root,"Scan to connect",16,372,174,44,{ActionType::Navigate,int(Page::Website)},true);
    button(root,"Explore",200,372,104,44,{ActionType::Navigate,int(Page::Gladiator)});
}
void Ui::projects() {
    if(config::halloweenBadge) {
        lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
        const auto &p=petey::projects[m->selectedProject%projectCount];
        label(root,"PROJECT STORIES / INVENTIONS AFTER DARK",16,49,288,&lv_font_montserrat_12,badgeMuted);
        char number[8];snprintf(number,sizeof(number),"%02u",m->selectedProject%projectCount+1);
        label(root,number,16,76,110,&lv_font_montserrat_48,badgeOrange);
        label(root,"/ 05",110,118,75,&lv_font_montserrat_16,badgeNavy);
        label(root,p.name,16,158,288,&lv_font_montserrat_24,badgeNavy);
        auto *tag=box(root,16,201,288,27,badgePale,13);
        label(tag,p.tag,11,6,266,&lv_font_montserrat_12,badgeNavy);
        label(root,p.description,16,243,288,&lv_font_montserrat_14,badgeNavy);
        for(unsigned i=0;i<projectCount;++i)
            box(root,16+59*i,351,51,4,i==m->selectedProject%projectCount?badgeOrange:badgeLine,2);
        button(root,"< Previous",16,373,126,45,{ActionType::ProjectNext,-1});
        button(root,"Next story >",150,373,154,45,{ActionType::ProjectNext,1},true);
        return;
    }
    title("Project stories", config::halloweenBadge?"INVENTIONS AFTER DARK":"IDEAS, BUILDS & EXPERIMENTS");
    const auto &p=petey::projects[m->selectedProject%projectCount];
    auto *card=box(content,0,0,288,230);
    lv_obj_set_style_border_width(card,1,0);lv_obj_set_style_border_color(card,color(line),0);
    char count[20];snprintf(count,sizeof(count),"%02u / %02u",m->selectedProject%projectCount+1,projectCount);
    label(card,count,16,18,200,&lv_font_montserrat_12,accent());
    if(art.valid) {
        artDescriptor={};artDescriptor.header.cf=LV_IMG_CF_TRUE_COLOR;artDescriptor.header.w=32;artDescriptor.header.h=32;
        artDescriptor.data_size=sizeof(art.pixels);artDescriptor.data=reinterpret_cast<const uint8_t*>(art.pixels);
        auto *image=lv_img_create(card);lv_img_set_src(image,&artDescriptor);lv_obj_set_pos(image,240,12);
    } else {
        // A small native circuit motif keeps the card finished without SD art.
        box(card,246,18,20,2,accent(),0);box(card,246,18,2,17,accent(),0);
        box(card,240,30,8,8,accent(),3);box(card,263,15,6,6,accent(),2);
    }
    label(card,p.name,16,52,256,&lv_font_montserrat_24);
    label(card,p.tag,16,88,256,&lv_font_montserrat_12,muted);
    label(card,p.description,16,115,256,&lv_font_montserrat_14);
    for(unsigned i=0;i<projectCount;++i) box(card,16+52*i,215,44,3,i==m->selectedProject%projectCount?accent():line,2);
    const char *question=m->settings.mode==Mode::Badge && m->selectedProject%projectCount==3?"Find nearby signals under More.":p.question;
    label(content,question,2,241,284,&lv_font_montserrat_12,muted);
    button(content,"< Previous",0,272,139,44,{ActionType::ProjectNext,-1});
    button(content,"Next story >",149,272,139,44,{ActionType::ProjectNext,1},true);
}
void Ui::website() {
    if(config::halloweenBadge) {
        lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
        label(root,"Let's",16,60,288,&lv_font_montserrat_32,badgeWhite);
        label(root,"connect.",16,96,288,&lv_font_montserrat_32,badgeOrange);
        auto *logo=lv_img_create(root);lv_img_set_src(logo,&soitLogoLight64);lv_obj_set_pos(logo,236,56);
        box(root,20,155,216,216,badgeOrange,19);
        auto *paper=box(root,24,159,208,208,badgeWhite,16);
        auto *qr=lv_qrcode_create(paper,160,color(badgeNavy),color(badgeWhite));
        lv_obj_center(qr);
        if(lv_qrcode_update(qr,config::website,strlen(config::website))!=LV_RES_OK) {
            lv_obj_del(qr);label(paper,"QR unavailable",12,88,184,&lv_font_montserrat_16,badgeNavy);
        }
        label(root,"<",242,239,50,&lv_font_montserrat_24,badgeOrange);
        label(root,"Point your\nphone camera\nhere",241,276,64,&lv_font_montserrat_12,badgeOrange);
        label(root,"example.com",16,383,288,&lv_font_montserrat_16,badgeWhite);
        label(root,"Home & small office tech help",16,406,288,&lv_font_montserrat_12,badgePale);
        return;
    }
    title("Let's connect", config::halloweenBadge?"TRUNK OR TREAT / JIM":"JIM / IT COMPANY");
    auto *paper=box(content,24,0,240,240,0xFFFFFF,18);
    // 29 modules for this URL at ECC medium; 6 px/module plus >=4-module quiet zone.
    auto *qr=lv_qrcode_create(paper,174,color(0),color(0xFFFFFF));
    lv_obj_center(qr);
    if(lv_qrcode_update(qr,config::website,strlen(config::website))!=LV_RES_OK) {
        lv_obj_del(qr);label(paper,"QR unavailable",14,90,208,&lv_font_montserrat_16,background);
    }
    auto *domain=label(content,"example.com",0,256,288,&lv_font_montserrat_16,accent());
    lv_obj_set_style_text_align(domain,LV_TEXT_ALIGN_CENTER,0);
    auto *hint=label(content,"Scan with your phone camera.",0,284,288,&lv_font_montserrat_12,muted);
    lv_obj_set_style_text_align(hint,LV_TEXT_ALIGN_CENTER,0);
}
void Ui::moods() {
    if(config::halloweenBadge) {
        lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
        label(root,"PICK A HALLOWEEN HELLO",16,51,288,&lv_font_montserrat_12,badgeMuted);
        label(root,"Meet Petey",16,75,288,&lv_font_montserrat_28,badgeNavy);
        label(root,"Tap a choice and watch his face.",16,115,288,&lv_font_montserrat_14,badgeMuted);
        pumpkinFace(root,16,150,288,178,{72,26,215,129},false);
        faceText=label(face,"TAP A CHOICE BELOW",16,148,256,&lv_font_montserrat_12,badgeWhite);
        lv_obj_set_style_text_align(faceText,LV_TEXT_ALIGN_CENTER,0);
        button(root,"BOO!",16,347,89,48,{ActionType::Pet,1},true);
        button(root,"TREAT!",115,347,90,48,{ActionType::Pet,2},true);
        button(root,"HELLO!",215,347,89,48,{ActionType::Pet,3},true);
        label(root,"You can tap Petey's face, too.",16,404,288,&lv_font_montserrat_12,badgeMuted);
        return;
    }
    title("Meet Petey", "TAP A HALLOWEEN HELLO");
    robot(content,0,10,288,178);
    button(content,"BOO!",0,218,90,48,{ActionType::Pet,1},true);
    button(content,"TREAT!",99,218,90,48,{ActionType::Pet,2},true);
    button(content,"HELLO!",198,218,90,48,{ActionType::Pet,3},true);
}
void Ui::badgeSettings() {
    if(config::halloweenBadge) {
        // Jim's page, behind the gear. Nothing here scrolls and there are no
        // sliders: a brush of a sleeve must not change anything.
        title("Badge settings","FOR JIM: HOLD THE GEAR TO COME BACK");
        lv_obj_clear_flag(content,LV_OBJ_FLAG_SCROLLABLE);
        auto stepper=[&](int y,const char *name,int value,ActionType type,int low,int step) {
            label(content,name,0,y+11,140,&lv_font_montserrat_16,badgeNavy);
            button(content,LV_SYMBOL_MINUS,142,y,46,44,{type,value-step<low?low:value-step});
            char text[8];snprintf(text,sizeof(text),"%d%%",value);
            auto *shown=label(content,text,188,y+11,54,&lv_font_montserrat_16,badgeNavy);lv_obj_set_style_text_align(shown,LV_TEXT_ALIGN_CENTER,0);
            button(content,LV_SYMBOL_PLUS,242,y,46,44,{type,value+step>100?100:value+step});
        };
        stepper(0,"Screen",m->settings.badgeBrightness,ActionType::Brightness,10,10);
        stepper(52,"Sound volume",m->settings.badgeVolume,ActionType::BadgeVolume,0,10);
        button(content,m->settings.badgeSounds?"Sounds: on":"Sounds: off",0,104,139,44,{ActionType::BadgeSounds});
        button(content,m->settings.autoDim?"Auto dim: on":"Auto dim: off",149,104,139,44,{ActionType::AutoDim});
        button(content,m->network.connected?"Wi-Fi: online":"Retry event Wi-Fi",0,156,139,44,{ActionType::NetworkProfile});
        button(content,m->settings.badgeListen?(lowEventBattery(m->hardware.power)?"BOO: paused":"Say BOO: on"):"Say BOO: off",149,156,139,44,{ActionType::BadgeListen});
        if(config::eventOnly) label(content,"EVENT LOCKED",0,224,139,&lv_font_montserrat_12,badgeMuted);
        else button(content,"Desk Mode",0,208,139,44,{ActionType::ModeDesk});
        button(content,"Done",149,208,139,44,{ActionType::Navigate,int(Page::Home)},true);
        label(content,"Event Wi-Fi only; private services and updates stay off. BOO measures loudness, saves nothing. Pages return home after 45 s.",
              0,264,288,&lv_font_montserrat_12,badgeMuted);
        return;
    }
    title("Badge settings", "READY FOR THE NEXT CONVERSATION");
    auto *privacy=box(content,0,0,288,60);
    label(privacy,"Public display",14,10,260,&lv_font_montserrat_16,accent());
    label(privacy,"Private replies stay hidden.",14,35,260,&lv_font_montserrat_12,muted);
    label(content,"SCREEN BRIGHTNESS",0,81,222,&lv_font_montserrat_12,muted);
    readout=label(content,"",224,77,64,&lv_font_montserrat_16);
    lv_obj_set_style_text_align(readout,LV_TEXT_ALIGN_RIGHT,0);
    auto *light=lv_slider_create(content);lv_obj_set_pos(light,16,121);lv_obj_set_size(light,256,10);lv_slider_set_range(light,10,100);
    lv_slider_set_value(light,m->settings.badgeBrightness,LV_ANIM_OFF);
    lv_obj_set_style_bg_color(light,color(accent()),LV_PART_INDICATOR);lv_obj_set_style_bg_color(light,color(accent()),LV_PART_KNOB);
    lv_obj_set_style_bg_color(light,color(raised),LV_PART_MAIN);lv_obj_set_ext_click_area(light,18);bind(light,{ActionType::Brightness},LV_EVENT_RELEASED);
    button(content,m->settings.autoDim?"Auto dim: on":"Auto dim: off",0,153,288,44,{ActionType::AutoDim});
    button(content,"Nearby signals",0,213,139,44,{ActionType::Navigate,int(Page::Radio)});
    button(content,"Meet Petey",149,213,139,44,{ActionType::Navigate,int(Page::Moods)});
    if(config::eventOnly) label(content,"EVENT LOCKED",0,286,288,&lv_font_montserrat_12,muted);
    else button(content,"Desk Mode",0,272,288,44,{ActionType::ModeDesk});
    label(content,"CONNECTION",0,346,288,&lv_font_montserrat_12,muted);
    button(content,m->network.connected?"Event Wi-Fi: online":"Retry event Wi-Fi",0,372,288,44,{ActionType::NetworkProfile});
    label(content,"Your badge and contact QR work offline.\n\nAuto dim keeps the badge visible at a lower brightness after 45 seconds.",0,437,288,&lv_font_montserrat_14,muted);
}
}

namespace petey {
void Ui::camera() {
 using namespace theme;lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
 label(root,"ROBOT CAM",16,48,202,&lv_font_montserrat_24,badgeWhite);
 button(root,"LiDAR",224,46,80,34,{ActionType::Navigate,int(Page::Gladiator)});
 label(root,"GLADIATOR / LIVE ON OPAL",16,84,288,&lv_font_montserrat_12,badgeOrange);
 auto *frame=box(root,0,104,320,240,badgeNavy,0);lv_obj_clear_flag(frame,LV_OBJ_FLAG_SCROLLABLE);
 cameraImage=lv_img_create(frame);lv_obj_set_pos(cameraImage,0,0);lv_obj_add_flag(cameraImage,LV_OBJ_FLAG_HIDDEN);
 gladiatorStatus=label(root,"Waiting for Gladiator camera",16,354,288,&lv_font_montserrat_16,badgeWhite);
 gladiatorRange=label(root,"",16,380,288,&lv_font_montserrat_14,badgeOrange);
 gladiatorPower=label(root,"",16,405,288,&lv_font_montserrat_12,badgePale);
 refreshCamera();
}
void Ui::refreshCamera() {
 if(!cameraImage)return;const auto &c=m->camera;
 const bool live=m->network.connected&&c.available&&c.pixels&&uint32_t(m->now-c.at)<600;
 if(live){
  if(c.sequence!=cameraSequence){cameraSequence=c.sequence;lv_img_cache_invalidate_src(&cameraDescriptor);
   cameraDescriptor.header.cf=LV_IMG_CF_TRUE_COLOR;cameraDescriptor.header.w=320;cameraDescriptor.header.h=240;
   cameraDescriptor.data_size=320*240*2;cameraDescriptor.data=reinterpret_cast<const uint8_t*>(c.pixels);
   lv_img_set_src(cameraImage,&cameraDescriptor);lv_obj_invalidate(cameraImage);}
  lv_obj_clear_flag(cameraImage,LV_OBJ_FLAG_HIDDEN);
 }else lv_obj_add_flag(cameraImage,LV_OBJ_FLAG_HIDDEN);
 set(gladiatorStatus,live?"Gladiator's view":!m->network.connected?"Waiting for Opal Wi-Fi":!m->network.gladiator.cameraIp[0]?"Waiting for camera setup":c.http==503?"Camera busy / close other viewer":c.http<0?"Camera not reachable on Opal":"Waiting for Gladiator camera");
 char text[96];const auto &g=m->network.gladiator;
 if(gladiatorFresh(g,m->network.connected,m->now)&&g.rangeValid)snprintf(text,sizeof(text),"LASER RANGE  /  %.2f m",g.nearestMm/1000.0);
 else snprintf(text,sizeof(text),"LASER RANGE  /  waiting for sensor");set(gladiatorRange,text);
 snprintf(text,sizeof(text),"%s",live?"LIVE VIDEO  /  Tap LiDAR for laser vision":"Tap LiDAR for laser vision");set(gladiatorPower,text);
}
void Ui::gladiator() {
 using namespace theme;lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
 label(root,"GLADIATOR",16,48,202,&lv_font_montserrat_24,badgeWhite);
 button(root,"Camera",224,46,80,34,{ActionType::Navigate,int(Page::Camera)});
 label(root,"LIDAR VISION / LIVE ON OPAL",16,84,288,&lv_font_montserrat_12,badgeOrange);
 gladiatorCanvas=box(root,16,104,288,210,badgeNavy,18);
 lv_obj_add_event_cb(gladiatorCanvas,drawGladiator,LV_EVENT_DRAW_MAIN,this);
 gladiatorStatus=label(root,"",16,320,288,&lv_font_montserrat_16,badgeWhite);
 gladiatorRange=label(root,"",16,349,288,&lv_font_montserrat_14,badgeOrange);
 gladiatorPower=label(root,"",16,378,288,&lv_font_montserrat_12,badgePale);
 gladiatorDrawAt=m->now;refreshGladiator();
}
void Ui::refreshGladiator() {
 if(!gladiatorCanvas)return;const auto &s=m->network.gladiator;const bool live=gladiatorFresh(s,m->network.connected,m->now);
 if(uint32_t(m->now-gladiatorDrawAt)>=150){gladiatorDrawAt=m->now;lv_obj_invalidate(gladiatorCanvas);}
 char text[96];snprintf(text,sizeof(text),"%s",live?(s.presenceValid&&s.present?"Gladiator sees company!":!strcmp(s.mode,"alert")?"Something caught my eye":!strcmp(s.mode,"scanning")?"Looking around...":"Hello from Gladiator!"):
 !m->network.connected?"Waiting for Opal Wi-Fi":!m->network.gladiatorIp[0]?"Waiting for robot setup":"Waiting for Gladiator");set(gladiatorStatus,text);
 if(live&&s.rangeValid)snprintf(text,sizeof(text),"LASER RANGE  /  %.2f m",s.nearestMm/1000.0);
 else snprintf(text,sizeof(text),"LASER RANGE  /  waiting for sensor");set(gladiatorRange,text);
 if(live&&s.voltsValid)snprintf(text,sizeof(text),"LIVE  /  %s  /  %.2f V",s.state,s.volts);
 else snprintf(text,sizeof(text),"%s",live?"LIVE  /  robot expression + range":"Tap Badge, Game or Treats while we wait");set(gladiatorPower,text);
}
void Ui::drawGladiator(lv_event_t *e) {
 auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));using namespace theme;
 const auto &s=ui.m->network.gladiator;const bool live=gladiatorFresh(s,ui.m->network.connected,ui.gladiatorDrawAt);
 lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);auto *ctx=lv_event_get_draw_ctx(e);
 const unsigned accent=!live?0x51617D:!strcmp(s.mode,"alert")?0xFF735A:!strcmp(s.mode,"greeting")?0xF8B957:0x55E5D2;
 auto rect=[&](int x,int y,int w,int h,unsigned fill,int radius){lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=color(fill);d.radius=radius;
 lv_area_t q={lv_coord_t(a.x1+x),lv_coord_t(a.y1+y),lv_coord_t(a.x1+x+w-1),lv_coord_t(a.y1+y+h-1)};lv_draw_rect(ctx,&d,&q);};
 // Stylized live expression; no invented camera image or angular obstacles.
 const bool blink=(ui.gladiatorDrawAt%4300)<140;
 const int look=live&&!strcmp(s.mode,"scanning")?int((ui.gladiatorDrawAt/150)%13)-6:0;
 rect(55+look,8,68,blink?3:23,accent,8);rect(165+look,8,68,blink?3:23,accent,8);rect(122,40,44,3,accent,2);
 const bool gridLive=gladiatorGridFresh(s,ui.m->network.connected,ui.gladiatorDrawAt);
 // The actual 8x8 sensor order. Color encodes measured distance; dark cells
 // mean unknown/no return. A scan glint decorates only valid measurements.
 for(unsigned row=0;row<8;++row)for(unsigned col=0;col<8;++col){
  const int x=12+col*33,y=59+row*18;const uint16_t mm=gridLive?s.zones[row*8+col]:0;
  if(mm){unsigned c=mm<500?0xFF7864:mm<1200?0xFFC15D:mm<2200?0x58E5CF:mm<3200?0x329FAC:0x345B83;
   rect(x,y,28,13,c,3);
   if(row==(ui.gladiatorDrawAt/200)%8)rect(x+3,y+2,22,2,0xD5FFF5,1);
  }else{rect(x+10,y+4,7,5,0x2C4261,2);}
 }

}
}
