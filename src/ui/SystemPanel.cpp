#include "ui/SystemPanel.h"
#include "ui/Theme.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace desktop {
using namespace theme;
namespace {
constexpr uint32_t track=0x0F0D16,violet=0xC1A0FF;
uint32_t loadColor(unsigned pct) {return pct>=90?alert:pct>=70?amber:toxic;}
void fillTo(lv_obj_t *bar,int width,uint32_t color) {
    if(lv_obj_get_width(bar)!=width) lv_obj_set_width(bar,width);
    fill(bar,color);
}
void textColor(lv_obj_t *o,uint32_t color) {
    const auto c=lv_color_hex(color);
    if(!lv_color_eq(lv_obj_get_style_text_color(o,LV_PART_MAIN),c)) lv_obj_set_style_text_color(o,c,0);
}
void size(char *out,size_t n,uint32_t bytes) {
    if(bytes>=10u*1024*1024) std::snprintf(out,n,"%u.%u MB",unsigned(bytes>>20),unsigned((bytes&0xFFFFF)*10>>20));
    else std::snprintf(out,n,"%u K",unsigned(bytes>>10));
}
}
void SystemPanel::onBack(lv_event_t *event) {static_cast<SystemPanel*>(lv_event_get_user_data(event))->close();}
// History plots drawn straight into the chart tile: no chart widget, no
// per-point objects. Index head_ is the oldest sample.
void SystemPanel::drawChart(lv_event_t *event) {
    auto *self=static_cast<SystemPanel*>(lv_event_get_user_data(event));
    auto *obj=lv_event_get_current_target_obj(event);auto *layer=lv_event_get_layer(event);
    lv_area_t a;lv_obj_get_coords(obj,&a);
    const bool frames=obj==self->charts_[0];
    const int left=a.x1+12,right=a.x2-34,top=a.y1+34,bottom=a.y2-12,span=frames?70:100;
    lv_draw_line_dsc_t grid;lv_draw_line_dsc_init(&grid);grid.color=lv_color_hex(edge);grid.width=1;grid.opa=LV_OPA_60;
    lv_draw_label_dsc_t caption;lv_draw_label_dsc_init(&caption);caption.font=&lv_font_montserrat_14;caption.color=lv_color_hex(dim);
    const int marks[2][2]={{30,60},{50,100}};
    char names[2][4];
    for(int i=0;i<2;++i) {
        const int value=marks[frames?0:1][i],y=bottom-(bottom-top)*value/span;
        grid.p1.x=left;grid.p1.y=y;grid.p2.x=right;grid.p2.y=y;lv_draw_line(layer,&grid);
        std::snprintf(names[i],sizeof(names[i]),"%d",value);caption.text=names[i];caption.text_local=1;
        const lv_area_t at{right+5,y-8,a.x2-2,y+8};lv_draw_label(layer,&caption,&at);
    }
    auto plot=[&](const uint8_t *series,uint32_t color) {
        lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);d.color=lv_color_hex(color);d.width=2;d.round_start=1;d.round_end=1;
        for(int i=1;i<history;++i) {
            const int from=std::min<int>(series[(self->head_+i-1)%history],span),to=std::min<int>(series[(self->head_+i)%history],span);
            d.p1.x=left+(right-left)*(i-1)/(history-1);d.p1.y=bottom-(bottom-top)*from/span;
            d.p2.x=left+(right-left)*i/(history-1);d.p2.y=bottom-(bottom-top)*to/span;
            lv_draw_line(layer,&d);
        }
    };
    if(frames) plot(self->frames_,toxic);
    else {plot(self->load_[0],ice);plot(self->load_[1],neon);}
}
void SystemPanel::build(lv_obj_t *screen) {
    layer_=box(screen,0,0,800,480,background);
    lv_obj_add_flag(layer_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(layer_,LV_OBJ_FLAG_HIDDEN);
    auto *bar=box(layer_,0,0,800,58,surface);
    auto *back=box(bar,10,8,112,42,raised,5);outline(back,edge,2);lv_obj_add_flag(back,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(back,lv_color_hex(pressed),LV_STATE_PRESSED);
    {auto *l=label(back,LV_SYMBOL_LEFT " Back",0,0,112,&lv_font_montserrat_20);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);}
    lv_obj_add_event_cb(back,onBack,LV_EVENT_CLICKED,this);
    label(bar,"P4 CORE",136,6,260,&lv_font_unscii_16,amber);
    chip_=tag(bar,"ESP32-P4 / 2x RISC-V 400 MHz / 32 MB PSRAM",136,32,470);
    uptime_=label(bar,"",600,4,188,&lv_font_montserrat_24);lv_obj_set_style_text_align(uptime_,LV_TEXT_ALIGN_RIGHT,0);
    {auto *l=tag(bar,"UPTIME",600,34,188);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_RIGHT,0);}
    hazardTape(layer_,0,58,800,5);

    constexpr const char *names[]={"FRAME RATE","CORE 0","CORE 1","DIE TEMP"};
    for(int i=0;i<4;++i) {
        auto *tile=box(layer_,12+i*196,72,188,92,surface,5);outline(tile,edge);
        tag(tile,names[i],10,6,170);
        big_[i]=label(tile,"--",10,24,170,&lv_font_montserrat_32,i==0?toxic:foreground);
        if(i==1 || i==2) {
            auto *rail=box(tile,10,70,168,10,track,3);
            meter_[i-1]=box(rail,0,0,4,10,toxic,3);
        } else sub_[i]=label(tile,"",10,66,170,&lv_font_montserrat_14,muted);
    }
    constexpr const char *titles[]={"FRAMES PER SECOND / LAST 60 S","CORE LOAD % / LAST 60 S"};
    for(int i=0;i<2;++i) {
        charts_[i]=box(layer_,12+i*392,172,384,148,surface,5);outline(charts_[i],edge);
        lv_obj_add_event_cb(charts_[i],drawChart,LV_EVENT_DRAW_MAIN,this);
        tag(charts_[i],titles[i],10,6,300);
    }
    box(charts_[1],292,10,10,10,ice,2);label(charts_[1],"0",306,5,14,&lv_font_montserrat_14,muted);
    box(charts_[1],326,10,10,10,neon,2);label(charts_[1],"1",340,5,14,&lv_font_montserrat_14,muted);

    auto *memory=box(layer_,12,328,384,142,surface,5);outline(memory,edge);
    tag(memory,"MEMORY",10,6,200);
    for(int i=0;i<2;++i) {
        memoryText_[i]=label(memory,"",10,28+i*42,364,&lv_font_montserrat_16);
        auto *rail=box(memory,10,50+i*42,364,10,track,3);
        memoryBar_[i]=box(rail,0,0,4,10,i?neon:ice,3);
    }
    lowWater_=label(memory,"",10,114,364,&lv_font_montserrat_14,muted);

    auto *senses=box(layer_,404,328,384,142,surface,5);outline(senses,edge);
    tag(senses,"SENSES + RADIO",10,6,240);
    for(int i=0;i<4;++i) {
        senseDot_[i]=box(senses,10,34+i*27,8,8,muted,LV_RADIUS_CIRCLE);
        senseText_[i]=label(senses,"",26,28+i*27,350,&lv_font_montserrat_16);
        lv_label_set_long_mode(senseText_[i],LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(senseText_[i],22);
    }
    auto *rail=box(senses,250,62,122,8,track,3);
    micBar_=box(rail,0,0,4,8,ice,3);
}
void SystemPanel::open() {visible_=true;lastText_=UINT32_MAX;lv_obj_remove_flag(layer_,LV_OBJ_FLAG_HIDDEN);}
void SystemPanel::close() {visible_=false;lv_obj_add_flag(layer_,LV_OBJ_FLAG_HIDDEN);}
void SystemPanel::tick(const Model &m) {
    const auto &v=m.vitals;
    // Keep collecting while closed, so the plots are full when the panel opens.
    if(v.valid && v.uptime!=sampled_) {
        sampled_=v.uptime;
        frames_[head_]=uint8_t(std::min<unsigned>(v.fps,255));load_[0][head_]=v.load[0];load_[1][head_]=v.load[1];
        head_=(head_+1)%history;
        if(visible_) {lv_obj_invalidate(charts_[0]);lv_obj_invalidate(charts_[1]);}
    }
    if(!visible_) return;
    fillTo(micBar_,4+m.voiceLevel*118/255,m.session.state==TurnState::Speaking?toxic:ice);
    if(lastText_==m.now/250) return;
    lastText_=m.now/250;
    char line[112];
    if(v.revision) std::snprintf(line,sizeof(line),"ESP32-P4 v%u.%u / 2x RISC-V 400 MHz / 32 MB PSRAM",v.revision/100,v.revision%100);
    else std::snprintf(line,sizeof(line),"ESP32-P4 / 2x RISC-V 400 MHz / 32 MB PSRAM");
    if(m.battery.valid) {
        // Short chip name so the cell reading fits beside it.
        const unsigned rev=v.revision;
        char cell[48];
        if(!m.battery.present) std::snprintf(cell,sizeof(cell),"no battery");
        else std::snprintf(cell,sizeof(cell),"Battery %u.%02u V  %u%%%s",unsigned(m.battery.millivolts/1000),unsigned(m.battery.millivolts%1000/10),
            unsigned(m.battery.percent),m.battery.charging?"  charging":"");
        if(rev) std::snprintf(line,sizeof(line),"ESP32-P4 v%u.%u  /  %s",rev/100,rev%100,cell);
        else std::snprintf(line,sizeof(line),"ESP32-P4  /  %s",cell);
    }
    text(chip_,line);
    if(!v.valid) {
        text(uptime_,"--");for(auto *o:big_) text(o,"--");
        text(sub_[0],"waiting for first sample");text(sub_[3],"");
    } else {
        if(v.uptime>=86400) std::snprintf(line,sizeof(line),"%ud %uh %um",unsigned(v.uptime/86400),unsigned(v.uptime%86400/3600),unsigned(v.uptime%3600/60));
        else std::snprintf(line,sizeof(line),"%uh %02um %02us",unsigned(v.uptime/3600),unsigned(v.uptime%3600/60),unsigned(v.uptime%60));
        text(uptime_,line);
        std::snprintf(line,sizeof(line),"%u fps",v.fps);text(big_[0],line);
        textColor(big_[0],v.fps>=50?toxic:v.fps>=28?amber:alert);
        std::snprintf(line,sizeof(line),"render %u.%u ms / frame",v.renderTenths/10,v.renderTenths%10);text(sub_[0],line);
        for(int core=0;core<2;++core) {
            std::snprintf(line,sizeof(line),"%u%%",v.load[core]);text(big_[1+core],line);
            fillTo(meter_[core],std::max(4,v.load[core]*168/100),loadColor(v.load[core]));
        }
        if(v.tempTenths==INT16_MIN) text(big_[3],"--");
        else {std::snprintf(line,sizeof(line),"%d.%d C",v.tempTenths/10,v.tempTenths%10<0?-(v.tempTenths%10):v.tempTenths%10);text(big_[3],line);}
        textColor(big_[3],v.tempTenths!=INT16_MIN && v.tempTenths>=750?alert:v.tempTenths>=650?amber:foreground);
        std::snprintf(line,sizeof(line),"UI tick %u.%u ms worst",v.uiTenths/10,v.uiTenths%10);text(sub_[3],line);
        const uint32_t free[2]={v.internalFree,v.psramFree},total[2]={v.internalTotal,v.psramTotal};
        constexpr const char *pool[2]={"Internal SRAM","PSRAM"};
        for(int i=0;i<2;++i) {
            char a[16],b[16];size(a,sizeof(a),free[i]);size(b,sizeof(b),total[i]);
            std::snprintf(line,sizeof(line),"%s   %s free of %s",pool[i],a,b);text(memoryText_[i],line);
            const unsigned used=total[i]?unsigned(uint64_t(total[i]-std::min(free[i],total[i]))*100/total[i]):0;
            fillTo(memoryBar_[i],std::max<int>(4,used*364/100),used>=90?alert:i?neon:ice);
        }
        char low[16];size(low,sizeof(low),v.internalLow);
        std::snprintf(line,sizeof(line),"Lowest internal free since boot: %s",low);text(lowWater_,line);
    }
    if(m.network.connected) std::snprintf(line,sizeof(line),"C6 %s   %s   %d dBm",m.network.radioVersion[0]?m.network.radioVersion:"unknown",m.network.ip,m.network.rssi);
    else std::snprintf(line,sizeof(line),"Wi-Fi 6 radio (C6)   offline");
    text(senseText_[0],line);fill(senseDot_[0],m.network.connected?toxic:amber);
    const bool micOn=m.audio.microphone && m.session.microphoneEnabled;
    text(senseText_[1],!m.audio.microphone?"Microphones unavailable":m.session.microphoneEnabled?"Microphones ready":"Microphones off");
    fill(senseDot_[1],micOn?toxic:muted);
    if(!m.wakeReady) std::snprintf(line,sizeof(line),"Wake word not installed");
    else if(m.wakeWord && micOn) std::snprintf(line,sizeof(line),"Wake word \"%s\" listening",m.wakePhrase);
    else std::snprintf(line,sizeof(line),"Wake word \"%s\" off",m.wakePhrase);
    text(senseText_[2],line);fill(senseDot_[2],m.wakeReady && m.wakeWord && micOn?violet:muted);
    if(!m.audio.speaker) std::snprintf(line,sizeof(line),"Speaker unavailable");
    else std::snprintf(line,sizeof(line),"Speaker %s, volume %d%%",m.session.speakerMuted?"muted":"ready",m.speakerVolume);
    text(senseText_[3],line);fill(senseDot_[3],m.audio.speaker && !m.session.speakerMuted?toxic:muted);
}
}
