#include "ui/LabCommand.h"
#include "ui/Theme.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace desktop {
using namespace theme;
namespace {
struct Look {uint32_t dot,bg,border,text;};
Look look(HostState s,bool fresh) {
    if(!fresh) return {muted,0x15130F,0x2A2419,muted};
    switch(s) {
    case HostState::Up:return {toxic,0x13200F,0x2E4A22,foreground};
    case HostState::Warn:return {amber,0x2A2008,amber,foreground};
    case HostState::Down:return {alert,0x3A100C,alert,foreground};
    case HostState::Asleep:return {dim,0x14120E,0x29231A,muted};
    default:return {muted,surface,edge,muted};
    }
}
uint32_t historyColor(char c) {
    switch(c) {case 'u':return toxic;case 'w':return amber;case 'd':return alert;case 's':return dim;default:return edge;}
}
void ago(char *out,size_t n,int64_t seconds) {
    const int t=int(std::clamp<int64_t>(seconds,0,999*86400));
    if(t<45) std::snprintf(out,n,"%ds",t);
    else if(t<3600) std::snprintf(out,n,"%dm",t/60);
    else if(t<172800) std::snprintf(out,n,"%dh %dm",t/3600,t%3600/60);
    else std::snprintf(out,n,"%dd",t/86400);
}
void font(lv_obj_t *o,const lv_font_t *f) {if(lv_obj_get_style_text_font(o,LV_PART_MAIN)!=f) lv_obj_set_style_text_font(o,f,0);}
void showIf(lv_obj_t *o,bool on) {if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)==on) lv_obj_set_flag(o,LV_OBJ_FLAG_HIDDEN,!on);}
void textColor(lv_obj_t *o,uint32_t color) {
    const auto c=lv_color_hex(color);
    if(!lv_color_eq(lv_obj_get_style_text_color(o,LV_PART_MAIN),c)) lv_obj_set_style_text_color(o,c,0);
}
void border(lv_obj_t *o,uint32_t color,int width) {
    const auto c=lv_color_hex(color);
    if(!lv_color_eq(lv_obj_get_style_border_color(o,LV_PART_MAIN),c)) lv_obj_set_style_border_color(o,c,0);
    if(lv_obj_get_style_border_width(o,LV_PART_MAIN)!=width) lv_obj_set_style_border_width(o,width,0);
}
constexpr const char *pillNames[]={"PROXMOX","BACKUPS","AI STACK","POWER","EVENTS"};
constexpr LabCommand::Detail pillDetail[]={LabCommand::Detail::Proxmox,LabCommand::Detail::Backups,LabCommand::Detail::Ai,LabCommand::Detail::Power,LabCommand::Detail::Events};
uint32_t loadColor(float pct) {return pct>=95?alert:pct>=85?amber:toxic;}
void uptime(char *out,size_t n,uint32_t s) {
    if(s>=86400) std::snprintf(out,n,"%lud %luh",(unsigned long)(s/86400),(unsigned long)(s%86400/3600));
    else std::snprintf(out,n,"%luh %lum",(unsigned long)(s/3600),(unsigned long)(s%3600/60));
}
}

void LabCommand::build(lv_obj_t *screen) {
    layer_=box(screen,0,0,800,480,background);
    lv_obj_add_flag(layer_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(layer_,LV_OBJ_FLAG_HIDDEN);
    auto *bar=box(layer_,0,0,800,58,surface);
    back_=box(bar,10,8,112,42,raised,5);outline(back_,edge,2);lv_obj_add_flag(back_,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(back_,lv_color_hex(pressed),LV_STATE_PRESSED);
    {auto *l=label(back_,LV_SYMBOL_LEFT " Desk",0,0,112,&lv_font_montserrat_20);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);}
    lv_obj_add_event_cb(back_,onBack,LV_EVENT_CLICKED,this);
    label(bar,"LAB COMMAND",136,6,260,&lv_font_unscii_16,amber);
    feed_=tag(bar,"",136,32,300);
    summary_=label(bar,"",420,4,368,&lv_font_montserrat_24);lv_obj_set_style_text_align(summary_,LV_TEXT_ALIGN_RIGHT,0);
    verdict_=tag(bar,"",420,34,368,toxic);lv_obj_set_style_text_align(verdict_,LV_TEXT_ALIGN_RIGHT,0);
    hazardTape(layer_,0,58,800,5);
    for(int i=0;i<pills;++i) {
        auto *p=pill_[i]=box(layer_,12+i*156,70,150,42,surface,5);outline(p,edge);
        lv_obj_add_flag(p,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(p,onPill,LV_EVENT_CLICKED,this);
        lv_obj_set_style_border_color(p,lv_color_hex(amber),LV_STATE_PRESSED);
        tag(p,pillNames[i],9,3,136);
        pillValue_[i]=label(p,"",9,21,136,&lv_font_montserrat_14);
        lv_label_set_long_mode(pillValue_[i],LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(pillValue_[i],20);
    }
    map_=box(layer_,12,120,516,354,background);
    lv_obj_set_style_bg_opa(map_,LV_OPA_TRANSP,0);
    lv_obj_add_flag(map_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(map_,LV_DIR_VER);
    lv_obj_set_style_bg_color(map_,lv_color_hex(amber),LV_PART_SCROLLBAR);
    for(unsigned g=0;g<LabMap::maxGroups;++g) {
        zones_[g]=box(map_,0,0,254,60,surface,5);outline(zones_[g],edge);lv_obj_add_flag(zones_[g],LV_OBJ_FLAG_HIDDEN);
        zoneName_[g]=tag(zones_[g],"",8,4,170);
        zoneCount_[g]=label(zones_[g],"",160,3,86,&lv_font_montserrat_14,toxic);lv_obj_set_style_text_align(zoneCount_[g],LV_TEXT_ALIGN_RIGHT,0);
    }
    for(unsigned i=0;i<LabMap::maxHosts;++i) {
        auto *t=tiles_[i]=box(map_,0,0,80,26,surface,4);outline(t,edge);
        lv_obj_add_flag(t,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(t,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_event_cb(t,onTile,LV_EVENT_CLICKED,this);
        tileDot_[i]=box(t,2,3,3,20,muted,1); // status edge bar
        tileName_[i]=label(t,"",8,4,71,&lv_font_montserrat_14);
        lv_label_set_long_mode(tileName_[i],LV_LABEL_LONG_MODE_CLIP);lv_obj_set_height(tileName_[i],18);
    }
    panel_=box(layer_,536,120,252,354,surface,6);outline(panel_,edge);
    title_=label(panel_,"",14,8,226,&lv_font_montserrat_24);
    lv_label_set_long_mode(title_,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(title_,30);
    sub_=label(panel_,"",14,40,226,&lv_font_montserrat_14,muted);
    lv_label_set_long_mode(sub_,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(sub_,18);
    chip_=box(panel_,14,64,110,24,toxic,4);
    chipText_=label(chip_,"",0,0,110,&lv_font_montserrat_14,background);
    lv_obj_set_style_text_align(chipText_,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(chipText_);
    age_=label(panel_,"",130,68,116,&lv_font_montserrat_14,muted);
    lv_label_set_long_mode(age_,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(age_,18);
    big_=label(panel_,"",14,94,226,&lv_font_montserrat_32);
    lv_label_set_long_mode(big_,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(big_,38);
    for(int i=0;i<bars;++i) bars_[i]=box(panel_,14+i*9,136,7,16,edge,2);
    for(int i=0;i<rows;++i) {
        rowDot_[i]=box(panel_,14,0,8,8,muted,LV_RADIUS_CIRCLE);
        rowText_[i]=label(panel_,"",28,0,150,&lv_font_montserrat_14);
        lv_label_set_long_mode(rowText_[i],LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(rowText_[i],18);
        rowValue_[i]=label(panel_,"",150,0,88,&lv_font_montserrat_14,muted);
        lv_obj_set_style_text_align(rowValue_[i],LV_TEXT_ALIGN_RIGHT,0);
    }
}
void LabCommand::open() {visible_=true;lv_obj_remove_flag(layer_,LV_OBJ_FLAG_HIDDEN);lastRender_=0;}
void LabCommand::close() {visible_=false;lv_obj_add_flag(layer_,LV_OBJ_FLAG_HIDDEN);}
void LabCommand::onBack(lv_event_t *e) {static_cast<LabCommand*>(lv_event_get_user_data(e))->close();}
void LabCommand::onTile(lv_event_t *e) {
    auto *self=static_cast<LabCommand*>(lv_event_get_user_data(e));
    auto *t=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    for(int i=0;i<int(LabMap::maxHosts);++i) if(self->tiles_[i]==t) self->select(i);
}
void LabCommand::onPill(lv_event_t *e) {
    auto *self=static_cast<LabCommand*>(lv_event_get_user_data(e));
    auto *p=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    for(int i=0;i<pills;++i) if(self->pill_[i]==p) self->show(pillDetail[i]);
}
void LabCommand::select(int host) {
    if(!lab_ || host<0 || host>=int(lab_->hostCount)) return;
    selected_=host;detail_=Detail::Host;render();
}
void LabCommand::show(Detail detail) {detail_=detail;if(detail!=Detail::Host) selected_=-1;if(lab_) render();}

void LabCommand::layout(const LabMap &lab) {
    // Two columns; place the tallest zones first into the shorter column so the
    // map fits the panel without scrolling for Jim's ~36 hosts.
    int order[LabMap::maxGroups],height[LabMap::maxGroups],count[LabMap::maxGroups]{};
    for(unsigned i=0;i<lab.hostCount;++i) ++count[lab.hosts[i].group];
    for(unsigned g=0;g<lab.groupCount;++g) {order[g]=int(g);height[g]=26+((count[g]+2)/3)*30+4;}
    std::stable_sort(order,order+lab.groupCount,[&](int a,int b){return height[a]>height[b];});
    int columnY[2]{0,0},zoneX[LabMap::maxGroups]{},zoneY[LabMap::maxGroups]{};
    for(unsigned k=0;k<lab.groupCount;++k) {
        const int g=order[k],c=columnY[1]<columnY[0]?1:0;
        zoneX[g]=c*262;zoneY[g]=columnY[c];columnY[c]+=height[g]+8;
    }
    for(unsigned g=0;g<LabMap::maxGroups;++g) {
        showIf(zones_[g],g<lab.groupCount);
        if(g>=lab.groupCount) continue;
        lv_obj_set_pos(zones_[g],zoneX[g],zoneY[g]);lv_obj_set_size(zones_[g],254,height[g]);
        char name[24];std::snprintf(name,sizeof(name),"%s",lab.groups[g].name);
        for(char *c=name;*c;++c) if(*c>='a' && *c<='z') *c=char(*c-32);
        text(zoneName_[g],name);
    }
    int slot[LabMap::maxGroups]{};
    for(unsigned i=0;i<LabMap::maxHosts;++i) {
        showIf(tiles_[i],i<lab.hostCount);
        if(i>=lab.hostCount) continue;
        const int g=lab.hosts[i].group,s=slot[g]++;
        lv_obj_set_pos(tiles_[i],zoneX[g]+5+(s%3)*82,zoneY[g]+26+(s/3)*30);
        text(tileName_[i],lab.hosts[i].name);
    }
}
void LabCommand::tick(const LabMap &lab,uint32_t now,bool connected) {
    lab_=&lab;now_=now;connected_=connected;
    if(!visible_) return;
    uint32_t key=lab.groupCount*131u+lab.hostCount;
    for(unsigned i=0;i<lab.hostCount;++i) key=key*31u+lab.hosts[i].group+uint8_t(lab.hosts[i].name[0]);
    if(key!=layoutKey_) {layoutKey_=key;layout(lab);if(selected_>=int(lab.hostCount)) show(Detail::Events);}
    if(lastRender_ && uint32_t(now-lastRender_)<400) return;
    lastRender_=now?now:1;render();
}
void LabCommand::render() {
    const auto &lab=*lab_;
    const bool fresh=lab.fresh(now_,connected_);
    char line[96];
    if(!lab.received) std::snprintf(line,sizeof(line),"WAITING FOR %s FEED",lab.fromKuma?"KUMA":"LAB");
    else if(fresh) {char a[32];ago(a,sizeof(a),int64_t(uint32_t(now_-lab.at)/1000));std::snprintf(line,sizeof(line),"%s FEED / LIVE / %s AGO",lab.fromKuma?"KUMA":"JUMPBOX",a);}
    else std::snprintf(line,sizeof(line),"FEED OFFLINE / LAST KNOWN");
    text(feed_,line);textColor(feed_,fresh?muted:amber);
    std::snprintf(line,sizeof(line),"%u / %u ONLINE",lab.up,lab.total);text(summary_,line);
    if(!fresh) {text(verdict_,lab.received?"READINGS MAY BE OUT OF DATE":"CONNECTING");textColor(verdict_,amber);}
    else if(lab.attention()) {std::snprintf(line,sizeof(line),"%u NEED%s ATTENTION",lab.attention(),lab.attention()==1?"S":"");text(verdict_,line);textColor(verdict_,alert);}
    else {std::snprintf(line,sizeof(line),"ALL CLEAR / %u ASLEEP",lab.asleep);text(verdict_,line);textColor(verdict_,toxic);}
    textColor(summary_,!fresh?muted:lab.down?alert:lab.warn?amber:foreground);
    // Pills
    const auto &px=lab.pve;
    if(px.ok) std::snprintf(line,sizeof(line),"%u/%u guests up",px.running,px.guests);
    else std::snprintf(line,sizeof(line),lab.fromKuma?"Needs labwatch":"No API token");
    text(pillValue_[0],line);textColor(pillValue_[0],!px.ok?muted:!px.quorate?alert:foreground);
    if(px.ok) std::snprintf(line,sizeof(line),"%u/%u covered",px.covered,px.guests);
    else std::snprintf(line,sizeof(line),"--");
    text(pillValue_[1],line);textColor(pillValue_[1],!px.ok?muted:px.missing?amber:toxic);
    const char *aiState=!std::strcmp(lab.ai.state,"loaded")?"ready":!std::strcmp(lab.ai.state,"sleeping")?"asleep":
        !std::strcmp(lab.ai.state,"loading")?"waking":lab.ai.state;
    (void)aiState; // state is carried by colour: cyan asleep, green ready
    if(lab.ai.ok) std::snprintf(line,sizeof(line),"%s%s",lab.ai.model[0]?lab.ai.model:"router",!std::strcmp(lab.ai.state,"loaded")?" ON":" zz");
    else std::snprintf(line,sizeof(line),lab.fromKuma?"Needs labwatch":"Router offline");
    text(pillValue_[2],line);textColor(pillValue_[2],!lab.ai.ok?muted:!std::strcmp(lab.ai.state,"loaded")?toxic:ice);
    if(lab.ups.ok) std::snprintf(line,sizeof(line),"%.2f V %s",double(lab.ups.volts),lab.ups.onBattery?"BATTERY":lab.ups.charging?"charging":"mains");
    else std::snprintf(line,sizeof(line),lab.fromKuma?"Needs labwatch":"UPS offline");
    text(pillValue_[3],line);
    textColor(pillValue_[3],!lab.ups.ok?muted:lab.ups.onBattery?alert:!std::strcmp(lab.ups.status,"OK")?toxic:amber);
    if(lab.eventCount) {
        char a[32];ago(a,sizeof(a),lab.clock(now_)-lab.events[0].ts);
        const auto st=lab.events[0].state;
        std::snprintf(line,sizeof(line),"%s %s %s",lab.events[0].host,st==HostState::Up?"up":st==HostState::Down?"down":st==HostState::Warn?"degraded":"asleep",a);
    } else std::snprintf(line,sizeof(line),"No changes yet");
    text(pillValue_[4],line);textColor(pillValue_[4],lab.eventCount && lab.events[0].state==HostState::Down?alert:foreground);
    for(int i=0;i<pills;++i) border(pill_[i],pillDetail[i]==detail_?amber:edge,pillDetail[i]==detail_?2:1);
    // Zones and tiles
    for(unsigned g=0;g<lab.groupCount;++g) {
        const auto &z=lab.groups[g];
        std::snprintf(line,sizeof(line),"%u/%u",z.up,z.total);text(zoneCount_[g],line);
        textColor(zoneCount_[g],!fresh?muted:z.down?alert:z.warn?amber:toxic);
        border(zones_[g],fresh && z.down?alert:edge,1);
    }
    const bool blink=(now_/500)%2;
    for(unsigned i=0;i<lab.hostCount;++i) {
        const auto &h=lab.hosts[i];const auto l=look(h.state,fresh);
        fill(tiles_[i],l.bg);
        border(tiles_[i],int(i)==selected_?amber:l.border,int(i)==selected_?2:1);
        fill(tileDot_[i],h.state==HostState::Down && fresh && blink?0x5A1A14:l.dot);
        textColor(tileName_[i],l.text);
    }
    renderDetail();
}
void LabCommand::row(int i,uint32_t color,const char *t,const char *v) {
    if(i>=rowLimit_) return; // past the bottom of the panel
    showIf(rowDot_[i],true);showIf(rowText_[i],true);showIf(rowValue_[i],true);
    fill(rowDot_[i],color);text(rowText_[i],t);text(rowValue_[i],v);
}
void LabCommand::rowsFrom(int first,int y) {
    rowLimit_=std::min(rows,first+(350-y)/22);
    for(int i=0;i<rows;++i) {
        const int at=y+(i-first)*22;
        const bool on=i>=first && at+18<=350;
        if(!on) {showIf(rowDot_[i],false);showIf(rowText_[i],false);showIf(rowValue_[i],false);continue;}
        lv_obj_set_y(rowDot_[i],at+5);lv_obj_set_y(rowText_[i],at);lv_obj_set_y(rowValue_[i],at);
    }
}
void LabCommand::renderDetail() {
    const auto &lab=*lab_;const bool fresh=lab.fresh(now_,connected_);
    char line[96],value[32];int r=0;
    auto chip=[&](const char *t,uint32_t color){showIf(chip_,true);fill(chip_,color);text(chipText_,t);};
    auto hideRows=[&](int from){for(int i=from;i<rows;++i) {showIf(rowDot_[i],false);showIf(rowText_[i],false);showIf(rowValue_[i],false);}};
    for(auto *b:bars_) showIf(b,detail_==Detail::Host);
    showIf(big_,detail_!=Detail::Events);
    text(age_,"");
    switch(detail_) {
    case Detail::Host:{
        const auto &h=lab.hosts[selected_];const auto l=look(h.state,fresh);
        text(title_,h.name);std::snprintf(line,sizeof(line),"%s / %s",h.role,h.ip);text(sub_,line);
        chip(fresh?hostStateName(h.state):"STALE",l.dot);
        if(h.since && lab.ts) {char a[32];ago(a,sizeof(a),lab.clock(now_)-h.since);std::snprintf(line,sizeof(line),"%sfor %s",h.critical?"critical / ":"",a);text(age_,line);}
        else text(age_,h.critical?"critical":"");
        if(h.ms>=0) std::snprintf(line,sizeof(line),"%.1f ms",double(h.ms));else std::snprintf(line,sizeof(line),"no reply");
        text(big_,line);textColor(big_,h.ms>=0?foreground:muted);
        const size_t n=std::strlen(h.history),pad=bars-n;
        for(int i=0;i<bars;++i) fill(bars_[i],size_t(i)<pad?edge:historyColor(h.history[i-pad]));
        rowsFrom(0,160);
        if(h.vmid>=0) {
            std::snprintf(line,sizeof(line),"%s %d on %s",!std::strcmp(h.vtype,"lxc")?"LXC":"VM",h.vmid,h.vnode);
            row(r++,!std::strcmp(h.vstate,"running")?toxic:dim,line,h.vstate);
            std::snprintf(value,sizeof(value),"%.0f%% / %.0f%%",double(h.vcpu),double(h.vmem));
            row(r++,loadColor(std::max(h.vcpu,h.vmem)),"CPU / memory",value);
            row(r++,h.vbackup[0]?toxic:alert,"Backup job",h.vbackup[0]?h.vbackup:"NONE");
        }
        if(h.nodeCpu>=0) {
            std::snprintf(value,sizeof(value),"%.0f%% / %.0f%%",double(h.nodeCpu),double(h.nodeMem));
            row(r++,loadColor(std::max(h.nodeCpu,h.nodeMem)),"Node CPU / memory",value);
            char up[24];uptime(up,sizeof(up),h.nodeUptime);row(r++,ice,"Node uptime",up);
        }
        for(unsigned k=0;k<h.checkCount && r<rows;++k)
            row(r++,!fresh?muted:h.checks[k].ok?toxic:h.state==HostState::Asleep?dim:alert,h.checks[k].name,h.checks[k].ok?"OK":"NO REPLY");
        if(h.kuma>=0) {std::snprintf(value,sizeof(value),"%.2f%%",double(h.kuma));row(r++,ice,"Kuma 24h uptime",value);}
        hideRows(r);break;
    }
    case Detail::Events:{
        text(title_,"Lab feed");text(sub_,lab.fromKuma?"Kuma has no change history":"Changes seen by the jumpbox");
        if(lab.attention()) {std::snprintf(line,sizeof(line),"%u ALERT%s",lab.attention(),lab.attention()==1?"":"S");chip(line,alert);}
        else chip(fresh?"ALL CLEAR":"STALE",fresh?toxic:muted);
        rowsFrom(0,100);
        for(unsigned i=0;i<lab.eventCount && r<rows;++i) {
            const auto &e=lab.events[i];char a[32];ago(a,sizeof(a),lab.clock(now_)-e.ts);
            row(r++,e.state==HostState::Down?alert:e.state==HostState::Warn?amber:e.state==HostState::Asleep?dim:toxic,e.text,a);
        }
        // Then anything currently needing attention.
        for(unsigned i=0;i<lab.hostCount && r<rows;++i) {
            const auto &h=lab.hosts[i];
            if(h.state==HostState::Down || h.state==HostState::Warn) row(r++,h.state==HostState::Down?alert:amber,h.name,hostStateName(h.state));
        }
        if(!r) row(r++,dim,"Quiet out there","");
        hideRows(r);break;
    }
    case Detail::Ai:{
        text(title_,"AI stack");text(sub_,"llama.cpp router / GPU rig");
        const bool loaded=!std::strcmp(lab.ai.state,"loaded");
        if(!lab.ai.ok) chip(lab.fromKuma?"NO FEED":"OFFLINE",lab.fromKuma?muted:alert);
        else {std::snprintf(line,sizeof(line),"%s",lab.ai.state);for(char *c=line;*c;++c) if(*c>='a' && *c<='z') *c=char(*c-32);chip(line,loaded?toxic:ice);}
        text(big_,lab.ai.ok?lab.ai.model:"--");textColor(big_,lab.ai.ok?foreground:muted);
        font(big_,&lv_font_montserrat_24);
        rowsFrom(0,140);
        if(lab.ai.ok) {std::snprintf(value,sizeof(value),"%u",lab.ai.models);row(r++,ice,"Models on router",value);}
        if(lab.ai.ok && !loaded) row(r++,dim,"Wakes on first ask","~90 s");
        for(unsigned i=0;i<lab.hostCount && r<rows;++i) {
            const auto &h=lab.hosts[i];
            if(std::strcmp(lab.groups[h.group].name,"AI stack")) continue;
            if(std::strcmp(h.name,"AI host")) {row(r++,look(h.state,fresh).dot,h.name,hostStateName(h.state));continue;}
            for(unsigned k=0;k<h.checkCount && r<rows;++k) {
                std::snprintf(line,sizeof(line),"AI host %s",h.checks[k].name);
                row(r++,!fresh?muted:h.checks[k].ok?toxic:alert,line,h.checks[k].ok?"OK":"NO REPLY");
            }
        }
        hideRows(r);break;
    }
    case Detail::Power:{
        text(title_,lab.ups.name[0]?lab.ups.name:"UPS");text(sub_,"UPS monitor / OrangePi");
        const bool ok=!std::strcmp(lab.ups.status,"OK");
        if(!lab.ups.ok) chip(lab.fromKuma?"NO FEED":"OFFLINE",lab.fromKuma?muted:alert);
        else chip(lab.ups.status,lab.ups.onBattery?alert:ok?toxic:amber);
        std::snprintf(line,sizeof(line),"%.2f V",double(lab.ups.volts));text(big_,lab.ups.ok?line:"--");
        textColor(big_,lab.ups.ok?foreground:muted);font(big_,&lv_font_montserrat_32);
        rowsFrom(0,140);
        if(lab.ups.ok) {
            row(r++,lab.ups.onBattery?alert:toxic,"Source",lab.ups.onBattery?"BATTERY":"Mains");
            row(r++,lab.ups.charging?toxic:dim,"Charging",lab.ups.charging?"yes":"no");
            std::snprintf(value,sizeof(value),"%.1f W",double(lab.ups.watts));row(r++,ice,"Charge power",value);
            if(lab.ups.health>=0) {std::snprintf(value,sizeof(value),"%.1f%%",double(lab.ups.health));row(r++,lab.ups.health>=80?toxic:amber,"Battery health",value);}
            if(lab.ups.temp>=0) {std::snprintf(value,sizeof(value),"%.1f C",double(lab.ups.temp));row(r++,lab.ups.temp<50?toxic:amber,"Hottest sensor",value);}
            if(lab.ups.note[0]) row(r++,amber,lab.ups.note,"");
        }
        hideRows(r);break;
    }
    case Detail::Proxmox:{
        const auto &px=lab.pve;
        text(title_,px.ok?px.name:"Proxmox");
        std::snprintf(line,sizeof(line),"%u nodes / %u guests",px.nodeCount,px.guests);text(sub_,px.ok?line:"Add an API token to labwatch");
        if(!px.ok) chip(lab.fromKuma?"NO FEED":"NO DATA",muted);else chip(px.quorate?"QUORATE":"NO QUORUM",px.quorate?toxic:alert);
        std::snprintf(line,sizeof(line),"%u/%u",px.running,px.guests);text(big_,px.ok?line:"--");
        textColor(big_,px.ok?foreground:muted);font(big_,&lv_font_montserrat_32);text(age_,px.ok?"guests running":"");
        rowsFrom(0,140);
        for(unsigned i=0;i<px.nodeCount && r<rows;++i) {
            const auto &n=px.nodes[i];char up[24];uptime(up,sizeof(up),n.uptime);
            std::snprintf(line,sizeof(line),"%s  %s",n.name,up);
            std::snprintf(value,sizeof(value),"%.0f%% / %.0f%%",double(n.cpu),double(n.mem));
            row(r++,!n.online?alert:loadColor(std::max(n.cpu,n.mem)),line,n.online?value:"OFFLINE");
        }
        for(unsigned i=0;i<px.storageCount && r<rows;++i) {
            std::snprintf(value,sizeof(value),"%.0f%% full",double(px.storage[i].pct));
            row(r++,loadColor(px.storage[i].pct),px.storage[i].name,value);
        }
        hideRows(r);break;
    }
    case Detail::Backups:{
        const auto &px=lab.pve;
        text(title_,"Backups");
        std::snprintf(line,sizeof(line),"%u job%s / vzdump to NAS",px.jobs,px.jobs==1?"":"s");text(sub_,px.ok?line:"Needs the Proxmox token");
        if(!px.ok) chip("NO DATA",muted);else chip(px.missing?"GAPS":"COVERED",px.missing?amber:toxic);
        std::snprintf(line,sizeof(line),"%u/%u",px.covered,px.guests);text(big_,px.ok?line:"--");
        textColor(big_,!px.ok?muted:px.missing?amber:toxic);font(big_,&lv_font_montserrat_32);
        if(px.ok && px.skip) std::snprintf(value,sizeof(value),"%u skipped",px.skip);
        text(age_,!px.ok?"":px.skip?value:"guests covered");
        rowsFrom(0,140);
        if(px.ok && px.last) {
            char a[32];ago(a,sizeof(a),lab.ts-px.last);
            std::snprintf(line,sizeof(line),"Last run %s ago",a);
            std::snprintf(value,sizeof(value),"%s %lum",px.lastOk?"OK":"FAILED",(unsigned long)((px.lastDuration+59)/60));
            row(r++,px.lastOk?toxic:alert,line,value);
        }
        if(px.ok && px.next>lab.ts) {
            char a[32];ago(a,sizeof(a),px.next-lab.ts);row(r++,ice,"Next run in",a);
        }
        if(px.missing) {
            std::snprintf(line,sizeof(line),"%u guests in no job:",px.missing);row(r++,alert,line,"");
            for(unsigned i=0;i<px.missCount && r<rows;++i) row(r++,amber,px.miss[i],"");
        }
        if(px.skip && r<rows) {
            std::snprintf(value,sizeof(value),"%u",px.skip);row(r++,muted,"Excluded by you",value);
            for(unsigned i=0;i<px.skipCount && r<rows;++i) row(r++,dim,px.skipped[i],"skip");
        }
        hideRows(r);break;
    }
    }
    if(detail_==Detail::Host) font(big_,&lv_font_montserrat_32);
}
}
