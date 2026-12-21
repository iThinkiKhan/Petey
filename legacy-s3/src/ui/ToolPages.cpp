#include "ui/Ui.h"
#include "ui/Theme.h"
#include "Config.h"
#include "BadgeArt.h"
#include <cstdio>
#include <algorithm>
namespace petey {
using namespace theme;
void Ui::radio() {
    if(m->settings.mode==Mode::Desk) {
        if(landscape()) {
            title("Signal","LIVE LINK / NEARBY SNAPSHOT");
            readout=label(content,"",0,0,216,&lv_font_montserrat_48);
            storageText=label(content,"",0,49,216,&lv_font_montserrat_14,muted);
            button(content,"Scan Wi-Fi",0,105,103,44,{ActionType::WifiScan},true);
            button(content,"Scan BLE",112,105,104,44,{ActionType::BleScan});
            subtext=label(content,"",0,161,216,&lv_font_montserrat_12,muted);
            auto *card=box(content,230,0,218,193,deskPanel,15);
            lv_obj_set_style_border_width(card,1,0);lv_obj_set_style_border_color(card,color(deskLine),0);
            label(card,"NEARBY CHANNELS",12,9,194,&lv_font_montserrat_12,muted);
            radioChart=lv_chart_create(card);flat(radioChart,deskPanel,8);
            lv_obj_set_pos(radioChart,12,36);lv_obj_set_size(radioChart,194,140);
            lv_chart_set_type(radioChart,LV_CHART_TYPE_BAR);lv_chart_set_point_count(radioChart,13);
            lv_chart_set_range(radioChart,LV_CHART_AXIS_PRIMARY_Y,0,12);lv_chart_set_div_line_count(radioChart,3,0);
            series=lv_chart_add_series(radioChart,color(cyan),LV_CHART_AXIS_PRIMARY_Y);
            lv_obj_set_style_line_color(radioChart,color(deskLine),LV_PART_MAIN);
            radioEmpty=box(radioChart,2,2,190,136,deskPanel,8);
            auto *hint=label(radioEmpty,"",10,42,170,&lv_font_montserrat_12,muted);
            lv_obj_set_style_text_align(hint,LV_TEXT_ALIGN_CENTER,0);
            radioList=label(content,"",0,227,448,&lv_font_montserrat_14);
            return;
        }
        title("Signal","LIVE LINK / NEARBY SNAPSHOT");
        readout=label(content,"",0,0,288,&lv_font_montserrat_48);
        storageText=label(content,"",0,57,288,&lv_font_montserrat_14,muted);
        auto *card=box(content,0,91,288,135,deskPanel,15);
        lv_obj_set_style_border_width(card,1,0);lv_obj_set_style_border_color(card,color(deskLine),0);
        label(card,"NEARBY WI-FI CHANNELS",12,10,264,&lv_font_montserrat_12,muted);
        radioChart=lv_chart_create(card);flat(radioChart,deskPanel,8);
        lv_obj_set_pos(radioChart,12,35);lv_obj_set_size(radioChart,264,86);
        lv_chart_set_type(radioChart,LV_CHART_TYPE_BAR);lv_chart_set_point_count(radioChart,13);
        lv_chart_set_range(radioChart,LV_CHART_AXIS_PRIMARY_Y,0,12);
        lv_chart_set_div_line_count(radioChart,3,0);
        series=lv_chart_add_series(radioChart,color(cyan),LV_CHART_AXIS_PRIMARY_Y);
        lv_obj_set_style_line_color(radioChart,color(deskLine),LV_PART_MAIN);
        radioEmpty=box(radioChart,2,2,260,82,deskPanel,8);
        auto *hint=label(radioEmpty,"",12,20,236,&lv_font_montserrat_12,muted);
        lv_obj_set_style_text_align(hint,LV_TEXT_ALIGN_CENTER,0);
        button(content,"Scan Wi-Fi",0,241,139,48,{ActionType::WifiScan},true);
        button(content,"Scan BLE",149,241,139,48,{ActionType::BleScan});
        subtext=label(content,"",0,303,288,&lv_font_montserrat_12,muted);
        radioList=label(content,"",0,363,288,&lv_font_montserrat_14);
        return;
    }
    if(m->settings.mode==Mode::Badge && config::halloweenBadge) {ghostRadar();return;}
    title(m->settings.mode==Mode::Badge?"Nearby signals":"Signals around you.","REAL OBSERVATIONS. A SHORT SAMPLE.");
    button(content,"Scan Wi-Fi",0,0,139,48,{ActionType::WifiScan},true);
    button(content,"Scan BLE",149,0,139,48,{ActionType::BleScan});
    subtext=label(content,"Tap a radio to take a short sample.",0,64,288,&lv_font_montserrat_12,muted);
    radioChart=lv_chart_create(content);flat(radioChart,surface,14);lv_obj_set_pos(radioChart,0,108);lv_obj_set_size(radioChart,288,114);
    lv_chart_set_type(radioChart,LV_CHART_TYPE_BAR);lv_chart_set_point_count(radioChart,13);lv_chart_set_range(radioChart,LV_CHART_AXIS_PRIMARY_Y,0,12);
    lv_chart_set_div_line_count(radioChart,3,0);series=lv_chart_add_series(radioChart,color(accent()),LV_CHART_AXIS_PRIMARY_Y);
    lv_obj_set_style_line_color(radioChart,color(line),LV_PART_MAIN);
    if(m->settings.mode==Mode::Badge) {
        radioEmpty=box(radioChart,2,2,284,110,surface,12);
        auto *hint=label(radioEmpty,"",16,29,252,&lv_font_montserrat_14,muted);
        lv_obj_set_style_text_align(hint,LV_TEXT_ALIGN_CENTER,0);
    }
    label(content,"AP COUNT / CHANNELS  1 ... 13",0,233,288,&lv_font_montserrat_12,muted);
    radioList=label(content,"No sample yet.\n\nWi-Fi: nearby access points.\nBLE: advertising devices.\nSignal strength is not distance.",0,263,288,&lv_font_montserrat_14);
}
void Ui::refreshRadio() {
    if(radar) {refreshRadar();return;}
    char text[1600];
    if(m->settings.mode==Mode::Desk && readout) {
        if(m->network.connected) snprintf(text,sizeof(text),"%d dBm",m->network.rssi);
        else snprintf(text,sizeof(text),"Offline");
        set(readout,text);
        set(storageText,m->network.connected?m->network.ssid:"Wi-Fi is not connected");
    }
    if(radioEmpty) {
        if(m->network.scanValid) lv_obj_add_flag(radioEmpty,LV_OBJ_FLAG_HIDDEN);
        else {
            lv_obj_clear_flag(radioEmpty,LV_OBJ_FLAG_HIDDEN);
            set(lv_obj_get_child(radioEmpty,0),m->network.scanning?"Listening for Wi-Fi beacons...":"No Wi-Fi sample yet.\nScan to see channel activity.");
        }
    }
    if(m->network.scanning) set(subtext,"Sampling Wi-Fi beacons...");
    else if(m->ble.scanning) set(subtext,"Sampling BLE advertisements...");
    else if(m->network.scanValid || m->ble.valid) {
        char wifiAge[30]="not sampled",bleAge[30]="not sampled";
        if(m->network.scanValid) snprintf(wifiAge,sizeof(wifiAge),"%lus old",(unsigned long)((m->now-m->network.scanAt)/1000));
        if(m->ble.valid) snprintf(bleAge,sizeof(bleAge),"%lus old",(unsigned long)((m->now-m->ble.at)/1000));
        snprintf(text,sizeof(text),"Snapshot, not continuous monitoring.\nWi-Fi %s / BLE %s",wifiAge,bleAge);set(subtext,text);
    } else set(subtext,"Tap a radio to take a short sample.");
    if(radioAt==m->network.scanAt && bleAt==m->ble.at) return;
    radioAt=m->network.scanAt;bleAt=m->ble.at;
    unsigned channels[13]={};
    for(unsigned i=0;i<m->network.count;++i) if(m->network.aps[i].channel>=1 && m->network.aps[i].channel<=13) ++channels[m->network.aps[i].channel-1];
    for(int i=0;i<13;++i) lv_chart_set_value_by_id(radioChart,series,i,channels[i]);
    if(m->settings.mode==Mode::Badge && !m->network.scanValid && !m->ble.valid) {
        set(radioList,"Wi-Fi finds nearby access points.\nBLE samples advertising devices.\n\nScans work without joining a network.");return;
    }
    size_t at=0;
    auto append=[&](const char *line) {size_t n=strlen(line);if(at+n<sizeof(text)) {memcpy(text+at,line,n+1);at+=n;}};
    text[0]=0;append("WI-FI / ACCESS POINTS\n");
    if(!m->network.scanValid) append("No Wi-Fi sample yet.\n");
    else if(!m->network.count) append("No access points observed.\n");
    for(unsigned i=0;i<m->network.count;++i) {
        char row[120];const auto &a=m->network.aps[i];
        snprintf(row,sizeof(row),"\n%s\nCH %d  /  %d dBm  /  %s\n",a.ssid[0]?a.ssid:"Hidden SSID",a.channel,a.rssi,a.secure?"secured":"open");append(row);
    }
    append("\nBLE / ADVERTISERS\n");
    if(!m->ble.valid) append("No BLE sample yet.\n");
    else if(!m->ble.count) append("No advertisers observed.\n");
    for(unsigned i=0;i<m->ble.count;++i) {
        char row[90];snprintf(row,sizeof(row),"\n%s  /  %d dBm\n",m->ble.devices[i].name,m->ble.devices[i].rssi);append(row);
    }
    append("\nSnapshot limited to 12 APs / 8 advertisers.\nNo device identities are saved.\nRSSI does not measure distance.\n");set(radioList,text);
}
void Ui::settings() {
    if(m->settings.mode==Mode::Badge) {badgeSettings();return;}
    if(landscape()) {
        title("Setup","PRIVATE TOOLS / PUBLIC BADGE");
        auto *mode=box(content,0,0,216,53,deskPanel,14);
        button(mode,"Desk",5,5,100,42,{ActionType::ModeDesk},true);
        button(mode,"Event",111,5,100,42,{ActionType::ModeBadge});
        button(content,"Landscape: on",232,0,216,53,{ActionType::DeskOrientation},true);
        auto *bright=box(content,0,68,216,98,deskPanel,14);
        label(bright,"BRIGHTNESS",12,9,140,&lv_font_montserrat_12,muted);
        readout=label(bright,"",151,8,53,&lv_font_montserrat_14);
        auto *light=lv_slider_create(bright);lv_obj_set_pos(light,14,56);lv_obj_set_size(light,188,10);
        lv_slider_set_range(light,10,100);lv_slider_set_value(light,m->settings.deskBrightness,LV_ANIM_OFF);
        lv_obj_set_style_bg_color(light,color(cyan),LV_PART_INDICATOR);lv_obj_set_style_bg_color(light,color(cyan),LV_PART_KNOB);
        lv_obj_set_style_bg_color(light,color(deskLine),LV_PART_MAIN);lv_obj_set_ext_click_area(light,18);
        bind(light,{ActionType::Brightness},LV_EVENT_RELEASED);
        button(content,m->settings.autoDim?"Auto dim: on":"Auto dim: off",232,68,216,44,{ActionType::AutoDim});
        button(content,m->settings.muted?"Sound: off":"Sound: on",232,122,216,44,{ActionType::Mute});
        button(content,m->settings.eventNetwork?"Desk Wi-Fi":"Event Wi-Fi",0,181,216,44,{ActionType::NetworkProfile});
        button(content,"Test chime",232,181,216,44,{ActionType::Chime});
        label(content,"SPEAKER VOLUME",0,255,448,&lv_font_montserrat_12,muted);
        auto *volume=lv_slider_create(content);lv_obj_set_pos(volume,16,286);lv_obj_set_size(volume,416,12);
        lv_slider_set_range(volume,0,100);lv_slider_set_value(volume,m->settings.volume,LV_ANIM_OFF);
        lv_obj_set_style_bg_color(volume,color(cyan),LV_PART_INDICATOR);lv_obj_set_style_bg_color(volume,color(cyan),LV_PART_KNOB);
        lv_obj_set_style_bg_color(volume,color(deskLine),LV_PART_MAIN);lv_obj_set_ext_click_area(volume,18);
        bind(volume,{ActionType::Volume},LV_EVENT_RELEASED);
        button(content,"Nearby radios",0,323,144,44,{ActionType::Navigate,int(Page::Radio)});
        button(content,"Play",152,323,144,44,{ActionType::UtilityQuick,3});
        button(content,"Device details",304,323,144,44,{ActionType::Navigate,int(Page::Utilities)});
        return;
    }
    title("Setup","PRIVATE TOOLS / PUBLIC BADGE");
    auto *mode=box(content,0,0,288,54,deskPanel,14);
    lv_obj_set_style_border_width(mode,1,0);lv_obj_set_style_border_color(mode,color(deskLine),0);
    button(mode,"Desk",5,5,135,44,{ActionType::ModeDesk},true);
    button(mode,"Event",148,5,135,44,{ActionType::ModeBadge});
    label(content,"Private tools. Event shows your public badge.",0,60,288,&lv_font_montserrat_12,muted);
    auto *bright=box(content,0,83,288,83,deskPanel,14);
    lv_obj_set_style_border_width(bright,1,0);lv_obj_set_style_border_color(bright,color(deskLine),0);
    label(bright,"BRIGHTNESS",12,12,180,&lv_font_montserrat_12,muted);
    readout=label(bright,"",207,10,69,&lv_font_montserrat_16);
    lv_obj_set_style_text_align(readout,LV_TEXT_ALIGN_RIGHT,0);
    auto *light=lv_slider_create(bright);lv_obj_set_pos(light,14,52);lv_obj_set_size(light,260,8);lv_slider_set_range(light,10,100);
    lv_slider_set_value(light,m->settings.deskBrightness,LV_ANIM_OFF);
    lv_obj_set_style_bg_color(light,color(cyan),LV_PART_INDICATOR);lv_obj_set_style_bg_color(light,color(cyan),LV_PART_KNOB);
    lv_obj_set_style_bg_color(light,color(deskLine),LV_PART_MAIN);lv_obj_set_ext_click_area(light,18);
    bind(light,{ActionType::Brightness},LV_EVENT_RELEASED);
    auto *toggles=box(content,0,174,288,84,deskPanel,14);
    lv_obj_set_style_border_width(toggles,1,0);lv_obj_set_style_border_color(toggles,color(deskLine),0);
    button(toggles,m->settings.autoDim?"Auto dim: on":"Auto dim: off",10,5,268,35,{ActionType::AutoDim});
    box(toggles,12,42,264,1,deskLine,0);
    button(toggles,m->settings.muted?"Sound: off":"Sound: on",10,45,268,35,{ActionType::Mute});
    button(content,"Display: portrait",0,268,288,44,{ActionType::DeskOrientation},true);
    button(content,m->settings.eventNetwork?"Use desk Wi-Fi":"Use event Wi-Fi",0,324,288,44,{ActionType::NetworkProfile});
    label(content,"SPEAKER VOLUME",0,394,288,&lv_font_montserrat_12,muted);
    auto *volume=lv_slider_create(content);lv_obj_set_pos(volume,16,431);lv_obj_set_size(volume,256,12);
    lv_slider_set_range(volume,0,100);lv_slider_set_value(volume,m->settings.volume,LV_ANIM_OFF);
    lv_obj_set_style_bg_color(volume,color(cyan),LV_PART_INDICATOR);lv_obj_set_style_bg_color(volume,color(cyan),LV_PART_KNOB);
    lv_obj_set_style_bg_color(volume,color(deskLine),LV_PART_MAIN);lv_obj_set_ext_click_area(volume,18);
    bind(volume,{ActionType::Volume},LV_EVENT_RELEASED);
    button(content,"Test chime",0,469,288,48,{ActionType::Chime});
    button(content,"Nearby Wi-Fi & Bluetooth",0,527,288,48,{ActionType::Navigate,int(Page::Radio)});
    button(content,"Play with Petey",0,585,139,48,{ActionType::UtilityQuick,3});
    button(content,"Device details",149,585,139,48,{ActionType::Navigate,int(Page::Utilities)});
    label(content,"Desk dims, then turns the screen off after three minutes. Tap to wake.",0,651,288,&lv_font_montserrat_12,muted);
}
}

namespace petey {
using namespace theme;
namespace {
constexpr unsigned radarDark=0x03140D,radarRing=0x145C3A,radarGreen=0x3CFF9E,radarDim=0x0F3F29;
constexpr float radarRadius=128,radarPeriod=2.4f;
// A stable direction for each thing found, from its name, so it stays put
// between sweeps and scans. Stronger signals sit nearer the middle.
float blipAngle(const char *name,unsigned index) {
    uint32_t h=2166136261u+index*16777619u;for(const char *c=name;*c;++c) {h^=uint8_t(*c);h*=16777619u;}
    return float(h%3600)/10.0f;
}
float blipDistance(int rssi) {return radarRadius*std::clamp((-float(rssi)-30)/65.0f,0.1f,0.95f);}
}
void Ui::ghostRadar() {
    lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
    title("Ghost detector","INVISIBLE WI-FI AND BLUETOOTH SPIRITS");
    radar=box(root,0,98,320,276,background,0);lv_obj_set_style_bg_opa(radar,LV_OPA_TRANSP,0);
    lv_obj_add_event_cb(radar,drawRadar,LV_EVENT_DRAW_MAIN,this);
    radioList=label(root,"",16,374,288,&lv_font_montserrat_16,badgeWhite);lv_obj_set_style_text_align(radioList,LV_TEXT_ALIGN_CENTER,0);
    subtext=label(root,"",16,398,288,&lv_font_montserrat_12,0x8FD9B4);lv_obj_set_style_text_align(subtext,LV_TEXT_ALIGN_CENTER,0);
}
void Ui::refreshRadar() {
    char text[96];const unsigned ghosts=m->network.scanValid?m->network.count:0,bats=m->ble.valid?m->ble.count:0;
    if(!m->network.scanValid && !m->ble.valid) snprintf(text,sizeof(text),"Sweeping for spirits...");
    else snprintf(text,sizeof(text),"%u Wi-Fi ghost%s  /  %u Bluetooth bat%s",ghosts,ghosts==1?"":"s",bats,bats==1?"":"s");
    set(radioList,text);
    int strongest=-120;
    for(unsigned i=0;i<ghosts;++i) strongest=std::max(strongest,m->network.aps[i].rssi);
    for(unsigned i=0;i<bats && i<8;++i) strongest=std::max(strongest,m->ble.devices[i].rssi);
    const char *near=strongest>-50?"Something is right next to you!":strongest>-65?"A spirit is close by.":strongest>-80?"Faint spirits in the distance.":"";
    snprintf(text,sizeof(text),"%s%s%s",m->network.scanning?"Listening for Wi-Fi ghosts... ":m->ble.scanning?"Listening for Bluetooth bats... ":"",
             near,(m->network.scanning||m->ble.scanning||near[0])?"":"Nothing found yet.");
    set(subtext,text);
    lv_obj_invalidate(radar);
}
void Ui::drawRadar(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const art::Painter p{lv_event_get_draw_ctx(e)};
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const float cx=a.x1+160,cy=a.y1+radarRadius+8,time=ui.m->now/1000.0f;
    // Scope, rings and cross hairs.
    p.circle(cx,cy,radarRadius+6,radarDim);p.circle(cx,cy,radarRadius,radarDark);
    for(float f:{0.34f,0.67f,1.0f}) p.arc(cx,cy,radarRadius*f,2,0,359,radarRing,false);
    art::bar(p,cx-radarRadius,cy,cx+radarRadius,cy,0.7f,radarRing);art::bar(p,cx,cy-radarRadius,cx,cy+radarRadius,0.7f,radarRing);
    // The sweep: a bright leading line with a fading wedge behind it.
    const float sweep=std::fmod(time/radarPeriod,1.0f)*360.0f;
    constexpr float degree=3.14159265f/180;
    for(int k=0;k<10;++k) {
        const float from=(sweep-6*(k+1))*degree,to=(sweep-6*k)*degree;
        p.triangle(cx,cy,cx+std::cos(from)*radarRadius,cy+std::sin(from)*radarRadius,
                   cx+std::cos(to)*radarRadius,cy+std::sin(to)*radarRadius,radarGreen,lv_opa_t(90-8*k));
    }
    art::bar(p,cx,cy,cx+std::cos(sweep*degree)*radarRadius,cy+std::sin(sweep*degree)*radarRadius,1.2f,radarGreen);
    // Each find glows as the sweep passes it and fades until it comes round.
    auto brightness=[&](float angle) {
        const float behind=std::fmod(sweep-angle+720.0f,360.0f);
        return lv_opa_t(255*std::clamp(1.0f-behind/300.0f,0.22f,1.0f));
    };
    if(ui.m->network.scanValid) for(unsigned i=0;i<ui.m->network.count;++i) {
        const auto &ap=ui.m->network.aps[i];const float angle=blipAngle(ap.ssid,i),d=blipDistance(ap.rssi);
        art::drawGhost(p,cx+std::cos(angle*degree)*d,cy+std::sin(angle*degree)*d+2*std::sin(time*3+i),22,brightness(angle));
    }
    if(ui.m->ble.valid) for(unsigned i=0;i<ui.m->ble.count && i<8;++i) {
        const auto &device=ui.m->ble.devices[i];const float angle=blipAngle(device.name,i+97),d=blipDistance(device.rssi);
        const lv_opa_t glow=brightness(angle);
        if(glow>100) art::drawBat(p,cx+std::cos(angle*degree)*d,cy+std::sin(angle*degree)*d,24,time*18+i,radarGreen);
        else p.circle(cx+std::cos(angle*degree)*d,cy+std::sin(angle*degree)*d,3,radarGreen,glow);
    }
    p.circle(cx,cy,4,radarGreen);
}
}
