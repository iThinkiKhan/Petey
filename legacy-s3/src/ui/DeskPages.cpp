#include "ui/Ui.h"
#include "ui/Theme.h"
#include <cstdio>
namespace petey {
using namespace theme;
void Ui::timers() {
    title("Timers","FOCUS / DEEP WORK");
    if(landscape()) {
        timerArc=lv_arc_create(content);lv_obj_set_size(timerArc,176,176);lv_obj_set_pos(timerArc,18,0);
        lv_arc_set_rotation(timerArc,270);lv_arc_set_bg_angles(timerArc,0,360);lv_arc_set_range(timerArc,0,1000);
        lv_obj_remove_style(timerArc,nullptr,LV_PART_KNOB);lv_obj_clear_flag(timerArc,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_arc_color(timerArc,color(deskLine),LV_PART_MAIN);lv_obj_set_style_arc_color(timerArc,color(cyan),LV_PART_INDICATOR);
        lv_obj_set_style_arc_width(timerArc,9,LV_PART_MAIN);lv_obj_set_style_arc_width(timerArc,9,LV_PART_INDICATOR);
        readout=label(content,"25:00",25,51,162,&lv_font_montserrat_48);lv_obj_set_style_text_align(readout,LV_TEXT_ALIGN_CENTER,0);
        subtext=label(content,"READY",30,104,150,&lv_font_montserrat_12,muted);lv_obj_set_style_text_align(subtext,LV_TEXT_ALIGN_CENTER,0);
        auto *toggle=button(content,"Start",216,0,145,55,{ActionType::TimerToggle},true);timerButtonText=lv_obj_get_child(toggle,0);
        button(content,"+5 min",370,0,78,55,{ActionType::TimerAdd,300});
        button(content,"Cancel",216,65,232,40,{ActionType::TimerCancel});
        button(content,"5m",216,117,53,42,{ActionType::TimerStart,300});
        button(content,"15m",275,117,53,42,{ActionType::TimerStart,900});
        button(content,"25m",334,117,53,42,{ActionType::TimerStart,1500});
        button(content,"50m",393,117,55,42,{ActionType::TimerStart,3000});
        label(content,"TIMER SLOTS",0,202,448,&lv_font_montserrat_12,muted);
        for(unsigned i=0;i<4;++i) button(content,m->timers.names[i][0]?m->timers.names[i]:"+ New",i*113,226,108,42,{ActionType::TimerSelect,int(i)},i==m->timers.selected);
        detail=label(content,"Stopwatch",0,286,448,&lv_font_montserrat_20);
        button(content,"Start / pause",0,320,280,44,{ActionType::StopwatchToggle});
        button(content,"Reset",292,320,156,44,{ActionType::StopwatchReset});
        return;
    }
    timerArc=lv_arc_create(content);lv_obj_set_size(timerArc,166,166);lv_obj_set_pos(timerArc,61,2);
    lv_arc_set_rotation(timerArc,270);lv_arc_set_bg_angles(timerArc,0,360);lv_arc_set_range(timerArc,0,1000);
    lv_obj_remove_style(timerArc,nullptr,LV_PART_KNOB);lv_obj_clear_flag(timerArc,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_color(timerArc,color(deskLine),LV_PART_MAIN);lv_obj_set_style_arc_color(timerArc,color(cyan),LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(timerArc,9,LV_PART_MAIN);lv_obj_set_style_arc_width(timerArc,9,LV_PART_INDICATOR);
    readout=label(content,"25:00",0,53,288,&lv_font_montserrat_48);lv_obj_set_style_text_align(readout,LV_TEXT_ALIGN_CENTER,0);
    subtext=label(content,"READY",0,111,288,&lv_font_montserrat_12,muted);lv_obj_set_style_text_align(subtext,LV_TEXT_ALIGN_CENTER,0);
    button(content,"Cancel",0,179,72,50,{ActionType::TimerCancel});
    auto *toggle=button(content,"Start",82,175,124,58,{ActionType::TimerToggle},true);timerButtonText=lv_obj_get_child(toggle,0);
    button(content,"+5 min",216,179,72,50,{ActionType::TimerAdd,300});
    label(content,"START A FRESH TIMER",0,247,288,&lv_font_montserrat_12,muted);
    button(content,"5m",0,270,66,44,{ActionType::TimerStart,300});
    button(content,"15m",74,270,66,44,{ActionType::TimerStart,900});
    button(content,"25m",148,270,66,44,{ActionType::TimerStart,1500});
    button(content,"50m",222,270,66,44,{ActionType::TimerStart,3000});
    label(content,"TIMER SLOTS",0,349,288,&lv_font_montserrat_12,muted);
    for(unsigned i=0;i<4;++i) {
        char name[20];snprintf(name,sizeof(name),"%s",m->timers.names[i][0]?m->timers.names[i]:"+ New");
        button(content,name,i*73,374,69,44,{ActionType::TimerSelect,int(i)},i==m->timers.selected);
    }
    detail=label(content,"Stopwatch",0,444,288,&lv_font_montserrat_20);
    button(content,"Start / pause",0,481,174,48,{ActionType::StopwatchToggle});
    button(content,"Reset",184,481,104,48,{ActionType::StopwatchReset});
    label(content,"Timers continue across pages and modes.\nCountdowns reset after a reboot.",0,549,288,&lv_font_montserrat_12,muted);
}
// The whole conversation: Petey's face, smaller, with the controls under it,
// and the reply and recognized words beside it, scrolling when long.
void Ui::voice() {
    const bool wide=landscape();
    title("Conversation","TAP PETEY TO TALK");
    companionFace(wide?16:49,wide?62:96,wide?0.6f:0.75f);
    button(root,"Talk",wide?16:16,wide?182:246,wide?178:90,wide?40:44,{ActionType::Talk},true);
    button(root,"Type",wide?16:115,wide?228:246,wide?85:90,wide?36:44,{ActionType::TypeInput});
    button(root,"Cancel",wide?109:214,wide?228:246,wide?85:90,wide?36:44,{ActionType::CancelVoice});
    lv_obj_set_pos(content,wide?210:16,wide?64:300);lv_obj_set_size(content,wide?254:288,wide?206:122);
    const int w=wide?254:288;
    subtext=label(content,m->voice.message,0,0,w,&lv_font_montserrat_14,cyan);
    micBar=lv_bar_create(content);lv_obj_set_pos(micBar,0,40);lv_obj_set_size(micBar,w,4);
    lv_obj_set_style_bg_color(micBar,color(line),LV_PART_MAIN);lv_obj_set_style_bg_color(micBar,color(cyan),LV_PART_INDICATOR);
    label(content,"PETEY SAYS",0,56,w,&lv_font_montserrat_12,muted);
    readout=label(content,"",0,76,w,&lv_font_montserrat_16);
    detail=label(content,"",0,200,w,&lv_font_montserrat_14,muted);
}
void Ui::compose() {
    if(composePanel || m->settings.mode==Mode::Badge) return;
    if(landscape()) {
        composePanel=box(root,0,30,480,244,background,0);
        label(composePanel,composeTask?"Add a task":"Type to Petey",16,8,200,&lv_font_montserrat_20);
        textInput=lv_textarea_create(composePanel);lv_obj_set_pos(textInput,16,42);lv_obj_set_size(textInput,448,44);
        lv_textarea_set_max_length(textInput,composeTask?64:191);lv_textarea_set_placeholder_text(textInput,composeTask?"What needs doing?":"Ask Petey or give a command");
        lv_obj_set_style_text_font(textInput,&lv_font_montserrat_14,0);
        lv_obj_set_style_bg_color(textInput,color(surface),0);lv_obj_set_style_text_color(textInput,color(ink),0);lv_obj_set_style_border_color(textInput,color(line),0);
        auto *keyboard=lv_keyboard_create(composePanel);lv_obj_set_align(keyboard,LV_ALIGN_TOP_LEFT);lv_obj_set_pos(keyboard,0,94);lv_obj_set_size(keyboard,480,103);lv_keyboard_set_textarea(keyboard,textInput);
        lv_obj_set_style_bg_color(keyboard,color(background),0);lv_obj_set_style_bg_color(keyboard,color(raised),LV_PART_ITEMS);
        lv_obj_set_style_text_color(keyboard,color(ink),LV_PART_ITEMS);lv_obj_set_style_text_font(keyboard,&lv_font_montserrat_12,LV_PART_ITEMS);
        lv_obj_add_event_cb(keyboard,submitText,LV_EVENT_READY,this);lv_obj_add_event_cb(keyboard,submitText,LV_EVENT_CANCEL,this);
        auto *send=lv_btn_create(composePanel);flat(send,cyan,12);lv_obj_set_pos(send,16,200);lv_obj_set_size(send,448,40);
        auto *text=label(send,"Send",0,0,440,&lv_font_montserrat_14,background);lv_obj_set_style_text_align(text,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(text);
        lv_obj_add_event_cb(send,submitText,LV_EVENT_CLICKED,this);
        return;
    }
    composePanel=box(root,0,30,320,396,background,0);
    label(composePanel,composeTask?"Add a task":"Type to Petey",16,12,288,&lv_font_montserrat_24);
    textInput=lv_textarea_create(composePanel);lv_obj_set_pos(textInput,16,54);lv_obj_set_size(textInput,288,78);
    lv_textarea_set_max_length(textInput,composeTask?64:191);lv_textarea_set_placeholder_text(textInput,composeTask?"What needs doing?":"Try: what's on my list");
    lv_obj_set_style_text_font(textInput,&lv_font_montserrat_14,0);
    lv_obj_set_style_bg_color(textInput,color(surface),0);lv_obj_set_style_text_color(textInput,color(ink),0);lv_obj_set_style_border_color(textInput,color(line),0);
    auto *keyboard=lv_keyboard_create(composePanel);lv_obj_set_align(keyboard,LV_ALIGN_TOP_LEFT);lv_obj_set_pos(keyboard,0,142);lv_obj_set_size(keyboard,320,186);lv_keyboard_set_textarea(keyboard,textInput);
    lv_obj_set_style_bg_color(keyboard,color(background),0);lv_obj_set_style_bg_color(keyboard,color(raised),LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard,color(ink),LV_PART_ITEMS);lv_obj_set_style_text_font(keyboard,&lv_font_montserrat_14,LV_PART_ITEMS);
    lv_obj_add_event_cb(keyboard,submitText,LV_EVENT_READY,this);lv_obj_add_event_cb(keyboard,submitText,LV_EVENT_CANCEL,this);
    auto *send=lv_btn_create(composePanel);flat(send,cyan,14);lv_obj_set_pos(send,16,342);lv_obj_set_size(send,288,44);
    auto *text=label(send,"Send",0,0,280,&lv_font_montserrat_14,background);lv_obj_set_style_text_align(text,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(text);
    lv_obj_add_event_cb(send,submitText,LV_EVENT_CLICKED,this);
}
void Ui::submitText(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));if(!ui.textInput) return;
    if(lv_event_get_code(e)!=LV_EVENT_CANCEL && ui.textSink && ui.m->settings.mode==Mode::Desk) {
        const char *typed=lv_textarea_get_text(ui.textInput);
        // Whatever is typed under "Add a task" is the task, never a command.
        if(ui.composeTask) {if(typed[0]) {char line[80];snprintf(line,sizeof(line),"task %s",typed);ui.textSink(ui.context,line);}}
        else ui.textSink(ui.context,typed);
    }
    // Deletion is deferred until LVGL finishes delivering the keyboard event.
    lv_obj_add_flag(ui.composePanel,LV_OBJ_FLAG_HIDDEN);ui.composeClosing=true;
}
}
