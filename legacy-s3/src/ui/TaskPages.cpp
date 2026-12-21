// The Desk task list: open tasks first, then finished ones, each a row that
// ticks off with a tap. Reminders due soon sit beside it.
#include "ui/Ui.h"
#include "ui/Theme.h"
#include <cstdio>
namespace petey {
using namespace theme;
uint32_t Ui::tasksSignature() const {
    uint32_t h=2166136261u;
    for(const auto &n:m->utilities.notes) {
        h=(h^(n.used|(n.done<<1)))*16777619u;
        if(n.used) for(const char *c=n.text;*c;++c) h=(h^uint8_t(*c))*16777619u;
    }
    for(const auto &r:m->utilities.reminders) h=(h^(r.used|(r.done<<1)|(r.paused<<2)))*16777619u;
    return h^m->durableReady;
}
void Ui::tasks() {
    const bool wide=landscape();
    builtTasks=tasksSignature();
    unsigned open=0,done=0;for(const auto &n:m->utilities.notes) {open+=n.used && !n.done;done+=n.used && n.done;}
    char caption[48];snprintf(caption,sizeof(caption),"%u TO DO  /  %s",open,m->durableReady?"SAVED ON SD":"NO SD: NOT SAVED");
    title("Tasks",caption);
    const int listW=wide?292:288,listY=wide?0:56,rowH=44,gap=6;
    button(content,LV_SYMBOL_PLUS "  Add task",wide?304:0,0,wide?144:(done?184:288),wide?46:44,{ActionType::TaskAdd},true);
    if(done) button(content,"Clear done",wide?304:194,wide?56:0,wide?144:94,wide?40:44,{ActionType::TasksClear});
    int y=listY;
    if(!open && !done) {
        auto *empty=box(content,0,y,listW,wide?118:112,deskPanel,14);
        lv_obj_set_style_border_width(empty,1,0);lv_obj_set_style_border_color(empty,color(deskLine),0);
        label(empty,"Nothing on your list.",16,16,listW-32,&lv_font_montserrat_16);
        label(empty,"Tap Add task, or tell Petey:\n\"add buy solder to my list\"",16,44,listW-32,&lv_font_montserrat_14,muted);
        y+=wide?128:122;
    }
    // Open tasks in the order they were added, then the finished ones.
    for(int pass=0;pass<2;++pass) for(unsigned i=0;i<taskSlots;++i) {
        const auto &n=m->utilities.notes[i];if(!n.used || n.done!=(pass==1)) continue;
        auto *row=lv_btn_create(content);flat(row,deskPanel,12);lv_obj_set_pos(row,0,y);lv_obj_set_size(row,listW,rowH);
        lv_obj_set_style_border_width(row,1,0);lv_obj_set_style_border_color(row,color(deskLine),0);
        lv_obj_set_style_bg_color(row,color(line),LV_STATE_PRESSED);bind(row,{ActionType::TaskToggle,int(i)});
        auto *check=box(row,12,11,22,22,n.done?cyan:deskPanel,11);
        lv_obj_set_style_border_width(check,2,0);lv_obj_set_style_border_color(check,color(n.done?cyan:muted),0);
        if(n.done) {auto *tick=label(check,LV_SYMBOL_OK,0,3,18,&lv_font_montserrat_12,background);lv_obj_set_style_text_align(tick,LV_TEXT_ALIGN_CENTER,0);}
        auto *text=label(row,n.text,46,13,listW-58,&lv_font_montserrat_14,n.done?muted:ink);
        lv_label_set_long_mode(text,LV_LABEL_LONG_DOT);lv_obj_set_height(text,18);
        if(n.done) lv_obj_set_style_text_decor(text,LV_TEXT_DECOR_STRIKETHROUGH,0);
        y+=rowH+gap;
    }
    // Reminders: beside the list in landscape, below it in portrait.
    const int remX=wide?304:0,remY=wide?(done?110:60):y+14;
    label(content,"COMING UP",remX,remY,wide?144:288,&lv_font_montserrat_12,muted);
    utilityText=label(content,"",remX,remY+22,wide?144:288,&lv_font_montserrat_14);
    if(!wide) label(content,"Tap a task to tick it off. Tap again to bring it back.",0,remY+130,288,&lv_font_montserrat_12,muted);
}
void Ui::refreshTasks() {
    if(!utilityText) return;
    char text[640];size_t used=0;text[0]=0;
    for(unsigned i=0;i<4;++i) {
        const auto &r=m->utilities.reminders[i];if(!r.used || r.done) continue;
        char when[20];
        if(r.paused) snprintf(when,sizeof(when),"Paused");
        else if(!r.delay && !m->unixTime) snprintf(when,sizeof(when),"Needs clock");
        else {char left[16];shortDuration(reminderLeft(*m,r),left,sizeof(left));snprintf(when,sizeof(when),"In %s",left);}
        used+=snprintf(text+used,sizeof(text)-used,"%s%s\n%s",used?"\n\n":"",when,r.text);
        if(used>=sizeof(text)) break;
    }
    set(utilityText,text[0]?text:"No reminders. Say \"remind me in ten minutes to stretch\".");
}
}
