#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Experience.h"
#include <cstdio>
namespace petey {
using namespace theme;
void Ui::system() {
    title("Your homelab.","LAST KNOWN HEALTH, ALWAYS IN VIEW");
    // The landscape viewport fits one row. Page through fixed pairs instead
    // of scrolling past the final cards into a mostly empty diagnostics tail.
    if(landscape()) {
        labUp=lv_btn_create(root);flat(labUp,raised,12);lv_obj_set_pos(labUp,328,104);lv_obj_set_size(labUp,120,45);
        auto *up=label(labUp,"Previous",0,0,116,&lv_font_montserrat_14);lv_obj_center(up);
        lv_obj_add_event_cb(labUp,labScroll,LV_EVENT_CLICKED,this);
        labDown=lv_btn_create(root);flat(labDown,raised,12);lv_obj_set_pos(labDown,328,158);lv_obj_set_size(labDown,120,45);
        auto *down=label(labDown,"More",0,0,116,&lv_font_montserrat_14);lv_obj_center(down);
        lv_obj_add_event_cb(labDown,labScroll,LV_EVENT_CLICKED,this);
        lv_obj_clear_flag(content,LV_OBJ_FLAG_SCROLLABLE);
    } else {
        lv_obj_set_scrollbar_mode(content,LV_SCROLLBAR_MODE_AUTO);
    }
    labSummary=label(content,"",0,0,288,&lv_font_montserrat_12,muted);
    if(landscape() && labPage==4) {
        storageText=label(content,"",0,28,288,&lv_font_montserrat_12,muted);
        button(content,"Check gateway / DNS",0,157,288,44,{ActionType::NetworkCheck});
        return;
    }
    const unsigned order[]={7,5,0,1,2,6,3,4};
    const unsigned first=landscape()?labPage*2:0;
    const unsigned end=landscape()?first+2:8;
    for(unsigned slot=first;slot<end;++slot) {
        unsigned i=order[slot];
        const unsigned position=landscape()?slot-first:slot;
        auto *card=box(content,int(position%2)*149,28+int(position/2)*144,139,134,surface,14);
        label(card,LabState::names[i],10,10,120,&lv_font_montserrat_12,muted);
        labHealth[i]=label(card,"",10,32,120,&lv_font_montserrat_16,cyan);
        labDetail[i]=label(card,"",10,56,120,&lv_font_montserrat_12);
        labAge[i]=label(card,"",10,111,120,&lv_font_montserrat_12,muted);
        labBar[i]=lv_bar_create(card);lv_obj_set_pos(labBar[i],10,102);lv_obj_set_size(labBar[i],119,3);
        lv_obj_set_style_bg_color(labBar[i],color(line),LV_PART_MAIN);lv_obj_set_style_bg_color(labBar[i],color(cyan),LV_PART_INDICATOR);
    }
    if(!landscape()) {
        button(content,"Check gateway / DNS",0,615,288,44,{ActionType::NetworkCheck});
        storageText=label(content,"",0,677,288,&lv_font_montserrat_12,muted);
        button(content,"Device details & utilities",0,820,288,44,{ActionType::Navigate,int(Page::Utilities)});
    }
}
void Ui::labScroll(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const bool down=lv_event_get_target(e)==ui.labDown;
    ui.labPage=(ui.labPage+(down?1:4))%5;
    ui.labPageChanged=true;
}
void Ui::refreshLab() {
    if(!labSummary) return;
    char text[480];const auto &lab=m->network.lab;unsigned warnings=0,live=0,known=0;
    for(unsigned i=0;i<8;++i) {
        const auto &o=lab.items[i];const Freshness f=o.freshness(m->now,m->network.connected);
        known+=o.received;live+=f==Freshness::Live;warnings+=o.received && (o.health==Health::Warning || o.health==Health::Failed);
        const char *health=!o.received?"Unavailable":o.health==Health::Healthy?"Healthy":o.health==Health::Warning?"Warning":o.health==Health::Failed?"Needs attention":"Unknown";
        // A failed last observation is still failed, but explicitly stale.
        if(!labHealth[i]) continue;
        set(labHealth[i],health);
        const unsigned tint=!o.received?muted:o.health==Health::Failed?red:o.health==Health::Warning?amber:cyan;
        if(lv_obj_get_style_text_color(labHealth[i],0).full!=color(tint).full) lv_obj_set_style_text_color(labHealth[i],color(tint),0);
        set(labDetail[i],o.received?o.detail:m->network.connected?"No collector\nconfigured":"Waiting for a\nLAN observation");
        if(o.cachedOnly) {
            if(m->unixTime && m->unixTime>=o.observedUnix) snprintf(text,sizeof(text),"CACHED / %llus",(unsigned long long)(m->unixTime-o.observedUnix));
            else snprintf(text,sizeof(text),"CACHED / age ?");
        } else if(o.received) snprintf(text,sizeof(text),"%s / %lus",f==Freshness::Live?"LIVE":"STALE",(unsigned long)((m->now-o.at)/1000));
        else snprintf(text,sizeof(text),"NO DATA");set(labAge[i],text);
        if(o.percent>=0 && o.received) {lv_obj_clear_flag(labBar[i],LV_OBJ_FLAG_HIDDEN);lv_bar_set_value(labBar[i],o.percent,LV_ANIM_OFF);}
        else lv_obj_add_flag(labBar[i],LV_OBJ_FLAG_HIDDEN);
    }
    if(landscape()) snprintf(text,sizeof(text),"%s%u live / %u no data / page %u of 5",lab.fixture?"DEMO / ":"",live,8-known,labPage+1);
    else snprintf(text,sizeof(text),"%s%u live / %u cached / %u warnings",lab.fixture?"DEMO / ":"",live,known-live,warnings);
    set(labSummary,text);
    const auto &s=m->storage;
    if(storageText) {
        if(landscape()) snprintf(text,sizeof(text),"STORAGE / %s / %u files\nCache %llu / %llu MB\nNETWORK / %s\n%s",s.health==StorageHealth::Ready?"READY":s.health==StorageHealth::Full?"FULL":s.health==StorageHealth::Error?"ERROR":"SD MISSING",s.files,
            (unsigned long long)(s.used/(1024*1024)),(unsigned long long)(s.quota/(1024*1024)),m->network.connected?"LAN CONNECTED":"OFFLINE",m->network.probe);
        else snprintf(text,sizeof(text),"STORAGE / %s\nCache %llu / %llu MB / %u files\n%s\n\nNETWORK / %s\n%s\n\nObservation times: Unix seconds from source.\nNodes %llu / NAS %llu",s.health==StorageHealth::Ready?"READY":s.health==StorageHealth::Full?"FULL":s.health==StorageHealth::Error?"ERROR":"SD MISSING",
            (unsigned long long)(s.used/(1024*1024)),(unsigned long long)(s.quota/(1024*1024)),s.files,s.message,m->network.connected?"LAN CONNECTED":"OFFLINE",m->network.probe,
            (unsigned long long)lab.items[0].observedUnix,(unsigned long long)lab.items[2].observedUnix);
        set(storageText,text);
    }
}
void Ui::utilities() {
    title("Desk tools.","FAST, LOCAL, READY WITHOUT WI-FI");
    storageText=label(content,"",0,0,288,&lv_font_montserrat_12,muted);
    button(content,"5-minute reminder",0,28,174,44,{ActionType::UtilityQuick,0},true);
    button(content,"Mute",184,28,104,44,{ActionType::Mute});
    button(content,"Stopwatch",0,82,139,44,{ActionType::Navigate,int(Page::Timers)});
    button(content,"Network check",149,82,139,44,{ActionType::NetworkCheck});
    button(content,"Shortcut 1",0,136,139,44,{ActionType::UtilityQuick,1});
    button(content,"Shortcut 2",149,136,139,44,{ActionType::UtilityQuick,2});
    button(content,"Mark notifications read",0,190,288,40,{ActionType::ReadNotifications});
    utilityText=label(content,"",0,250,288,&lv_font_montserrat_14);
}
void Ui::refreshUtilities() {
    if(!utilityText) return;char text[4096];size_t used=0;
    set(storageText,m->storage.message);
    auto add=[&](const char *s) {size_t n=strlen(s);if(used+n<sizeof(text)) {memcpy(text+used,s,n+1);used+=n;}};
    text[0]=0;add(m->durableSaved?"SD SAVE / UP TO DATE\n\n":m->durableReady?"SD SAVE / PENDING\n\n":"SD SAVE / UNAVAILABLE\n\n");add("REMINDERS\n");bool any=false;char row[320];
    for(unsigned i=0;i<4;++i) {const auto &r=m->utilities.reminders[i];if(r.used) {
        uint32_t elapsed=m->now-r.at;snprintf(row,sizeof(row),"%u. %s / %s",i+1,r.done?"DUE":r.paused?"Paused after restart":r.dueUnix && !r.delay && !m->unixTime?"Waiting for clock":"Pending",r.text);add(row);
        if(!r.done && !r.paused && (r.delay || m->unixTime)) {snprintf(row,sizeof(row)," (%llus)",(unsigned long long)(r.delay?elapsed>=r.delay?0:(r.delay-elapsed+999)/1000:r.dueUnix>m->unixTime?r.dueUnix-m->unixTime:0));add(row);}add("\n");any=true;
    }}
    if(!any) add("Nothing scheduled. Take a breath.\n");
    add("\nNOTES\n");any=false;
    for(unsigned i=0;i<taskSlots;++i) {const auto &n=m->utilities.notes[i];if(n.used) {snprintf(row,sizeof(row),"%u. %s / ",i+1,n.done?"Done":"To do");add(row);add(n.text);add("\n");any=true;}}
    if(!any) add("No notes yet.\n");
    add("\nNOTIFICATIONS\n");any=false;
    for(const auto &n:m->notifications.items) if(m->notifications.visible(n,false,m->now,m->unixTime)) {
        snprintf(row,sizeof(row),"%s / %s / %s\n%s\n%s / %s / %lus since received\nTimestamp %llu\n",n.source,n.read?"Read":"Unread",n.privacy==Privacy::Private?"Private":"Public",n.text,m->network.connected?"Cached":"Offline cache",n.severity==Health::Failed?"Error":n.severity==Health::Warning?"Warning":"Info",(unsigned long)((m->now-n.receivedAt)/1000),(unsigned long long)n.timestamp);add(row);any=true;
    }
    if(!any) add("All quiet.\n");
    add("\nLOCAL COMMANDS\ncalculate 12 * 8\nnote buy solder\nremind five minutes to stretch\nresume reminders\nbrightness 50 / mute / who are you\n\n");
    char update[128];otaSummary(m->ota,update,sizeof(update));
    snprintf(row,sizeof(row),"\nUPDATES\n%s\n",update);add(row);
    snprintf(row,sizeof(row),"DEVICE\nIP %s / gateway %s\nDNS %s / signal %d dBm\nRAM %lu KB / PSRAM %lu KB\nUptime %lu min / brightness %u%%\n%s\n\nNotes and Play progress save on SD. Reminders without a clock pause after reboot.",m->network.ip,m->network.gateway,m->network.dns,m->network.rssi,(unsigned long)(m->freeHeap/1024),(unsigned long)(m->freePsram/1024),(unsigned long)(m->now/60000),m->brightness,m->storage.message);add(row);
    set(utilityText,text);
}
}
