#include "ui/RadioPanel.h"
#include "ui/Theme.h"

namespace desktop {
namespace {
using namespace theme;
constexpr uint32_t instrument=0x101A24,grid=0x273744;
constexpr int plotWidth=402,waterHeight=49,rowHeight=39;
constexpr char keys[]="123456789.0:";
void show(lv_obj_t *object,bool visible) {
    if(lv_obj_has_flag(object,LV_OBJ_FLAG_HIDDEN)==visible) lv_obj_set_flag(object,LV_OBJ_FLAG_HIDDEN,!visible);
}
void caption(lv_obj_t *button,const char *value) {text(lv_obj_get_child(button,0),value);}
}

lv_obj_t *RadioPanel::button(lv_obj_t *parent,const char *title,int x,int y,int w,int h,Action action,unsigned index) {
    auto *object=box(parent,x,y,w,h,raised,5);
    outline(object,edge);lv_obj_add_flag(object,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(object,lv_color_hex(pressed),LV_STATE_PRESSED);
    auto *name=label(object,title,0,0,w-4,&lv_font_montserrat_16);
    lv_obj_set_style_text_align(name,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(name);
    auto &control=controls_[controlCount_++];control={this,action,index};
    lv_obj_add_event_cb(object,clicked,LV_EVENT_CLICKED,&control);
    return object;
}

void RadioPanel::build(lv_obj_t *page,Model &model,AssistantActions *assistant) {
    model_=&model;assistant_=assistant;
    auto *tuner=box(page,28,5,435,312,surface,8);outline(tuner,edge);
    station_=label(tuner,"WBEZ",15,11,242,&lv_font_montserrat_20,ice);
    band_=button(tuner,"FM broadcast",273,9,146,35,Action::Band);
    freq_=label(tuner,"91.5",14,32,210,&lv_font_montserrat_48,foreground);
    tag(tuner,"MHz",204,60,58,muted);
    status_=label(tuner,"Radio off",16,89,404,&lv_font_montserrat_14,muted);
    lv_obj_set_height(status_,18);lv_label_set_long_mode(status_,LV_LABEL_LONG_DOT);
    spectrum_=box(tuner,16,112,plotWidth,64,instrument,2);
    lv_obj_add_event_cb(spectrum_,draw,LV_EVENT_DRAW_MAIN,this);
    lv_obj_add_flag(spectrum_,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(spectrum_,tuneSpectrum,LV_EVENT_CLICKED,this);
    waterfallBuffer_=lv_draw_buf_create(plotWidth,waterHeight,LV_COLOR_FORMAT_RGB565,0);
    if(waterfallBuffer_) {
        std::memset(waterfallBuffer_->data,0,waterfallBuffer_->data_size);
        waterfall_=lv_image_create(tuner);lv_obj_set_pos(waterfall_,16,179);
        lv_image_set_src(waterfall_,waterfallBuffer_);
    }
    tag(tuner,"-256 kHz",16,233,105,muted);tag(tuner,"+256 kHz",329,233,90,muted);
    signalNotice_=label(tuner,"Live RF spectrum while listening",115,233,225,&lv_font_montserrat_14,muted);
    button(tuner,LV_SYMBOL_LEFT,16,261,42,37,Action::Previous);
    button(tuner,LV_SYMBOL_RIGHT,64,261,42,37,Action::Next);
    button(tuner,"Tune",113,261,59,37,Action::Tune);
    play_=button(tuner,"Listen",179,261,80,37,Action::Play);fill(play_,0x22505B);
    favorite_=button(tuner,"Save",266,261,69,37,Action::Favorite);
    button(tuner,"Talk",342,261,76,37,Action::Talk);

    auto *browse=box(page,474,5,298,312,surface,8);outline(browse,edge);
    tabs_[0]=button(browse,"Stations",9,10,88,36,Action::Directory);
    tabs_[1]=button(browse,"Favorites",103,10,88,36,Action::Favorites);
    tabs_[2]=button(browse,"Schedule",197,10,92,36,Action::Schedule);
    list_=box(browse,9,55,279,245,surface);
    lv_obj_add_flag(list_,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(list_,LV_DIR_VER);
    empty_=label(list_,"",5,8,265,&lv_font_montserrat_16,muted);
    for(unsigned i=0;i<RadioPrefs::favoriteLimit;++i) rows_[i]=button(list_,"",0,int(i)*rowHeight,269,rowHeight-4,Action::Select,i);
    for(unsigned i=0;i<RadioPrefs::scheduleLimit;++i) remove_[i]=button(list_,"X",235,int(i)*rowHeight,34,rowHeight-4,Action::Remove,i);
    add_=button(list_,"Schedule this station",0,165,269,39,Action::AddSchedule);
    refreshList();

    editor_=box(page,28,5,744,312,surface,8);outline(editor_,ice);lv_obj_add_flag(editor_,LV_OBJ_FLAG_CLICKABLE);
    editorTitle_=label(editor_,"",18,14,332,&lv_font_montserrat_24,foreground);
    auto *entryBack=box(editor_,18,56,332,53,instrument,5);outline(entryBack,grid);
    entry_=label(entryBack,"",12,7,306,&lv_font_montserrat_32,ice);
    error_=label(editor_,"",18,116,332,&lv_font_montserrat_16,muted);
    repeat_=button(editor_,"Daily",18,184,145,40,Action::Repeat);
    duration_=button(editor_,"30 minutes",174,184,176,40,Action::Duration);
    button(editor_,"Cancel",18,252,145,42,Action::Cancel);
    button(editor_,"Apply",174,252,176,42,Action::Apply);
    for(unsigned i=0;i<sizeof(keys)-1;++i) {
        const char key[]={keys[i],0};
        button(editor_,key,374+int(i%3)*113,12+int(i/3)*56,99,48,Action::Key,i);
    }
    button(editor_,"Delete digit",374,244,325,49,Action::Erase);
    show(editor_,false);
}

void RadioPanel::clicked(lv_event_t *event) {
    auto *control=static_cast<Control*>(lv_event_get_user_data(event));
    control->panel->act(control->action,control->index);
}

void RadioPanel::selectTab(Tab tab) {
    tab_=tab;lv_obj_scroll_to_y(list_,0,LV_ANIM_OFF);refreshList();
}

void RadioPanel::refreshList() {
    const auto &prefs=model_->radio.prefs;
    for(unsigned i=0;i<3;++i) fill(tabs_[i],i==unsigned(tab_)?0x22505B:raised);
    unsigned visible=0;
    for(unsigned i=0;i<RadioPrefs::favoriteLimit;++i) {
        char line[96]{},frequency[16];bool present=false;
        RadioChannel channel{};
        if(tab_==Tab::Directory && i<std::size(radioStations)) {channel=radioStations[i].channel;present=true;}
        else if(tab_==Tab::Favorites && i<prefs.favoriteCount) {channel=prefs.favorites[i];present=true;}
        if(tab_==Tab::Schedule && i<RadioPrefs::scheduleLimit) {
            const auto &slot=prefs.schedules[i];present=slot.next>0;
            show(remove_[i],present);
            if(present) {
                radioFrequency(frequency,sizeof(frequency),slot.channel);
                std::snprintf(line,sizeof(line),"%u  %02u:%02u %s  %s",i+1,slot.minute/60,slot.minute%60,slot.daily?"daily":"once",frequency);
                lv_obj_set_y(remove_[i],int(visible)*rowHeight);
            }
        } else if(i<RadioPrefs::scheduleLimit) show(remove_[i],false);
        if(present && tab_!=Tab::Schedule) {
            radioFrequency(frequency,sizeof(frequency),channel);
            std::snprintf(line,sizeof(line),"%s   %s MHz",radioName(channel),frequency);
        }
        show(rows_[i],present);
        if(present) {
            lv_obj_set_y(rows_[i],int(visible++)*rowHeight);
            lv_obj_set_width(rows_[i],tab_==Tab::Schedule?228:269);
            lv_obj_set_width(lv_obj_get_child(rows_[i],0),tab_==Tab::Schedule?224:265);
            caption(rows_[i],line);
        }
    }
    show(empty_,visible==0);text(empty_,tab_==Tab::Favorites?"Save a station to see it here.":"No scheduled starts.");
    show(add_,tab_==Tab::Schedule);
    lv_obj_set_y(add_,visible?int(visible)*rowHeight+4:44);
}

void RadioPanel::edit(bool schedule) {
    scheduleEditor_=schedule;input_[0]=0;minutes_=30;daily_=true;
    text(editorTitle_,schedule?"Schedule radio":"Tune by frequency");
    text(entry_,schedule?"HH:MM":"MHz");
    text(error_,schedule?"Use local 24-hour time, e.g. 07:30.\nThe selected station plays at that time.":
        "Enter an FM, NOAA or airband frequency, e.g. 98.7.");
    caption(repeat_,"Daily");caption(duration_,"30 minutes");
    show(repeat_,schedule);show(duration_,schedule);show(editor_,true);
}

void RadioPanel::apply() {
    auto &radio=model_->radio;
    if(scheduleEditor_) {
        const int minute=radioLocalMinute(input_);
        if(minute<0) {text(error_,"Enter a valid local time.");return;}
        if(!model_->wallTime) {text(error_,"Waiting for the clock to sync.");return;}
        if(!radio.schedule(model_->wallTime,unsigned(minute),minutes_,daily_,radio.prefs.current)) {
            text(error_,"No free slots. Remove a schedule first.");return;
        }
        selectTab(Tab::Schedule);
    } else {
        if(char *point=std::strchr(input_,'.')) *point=':';
        const auto channel=radioChannel(AssistantCommand::parseRadioFrequency(input_));
        if(!validRadioChannel(channel)) {text(error_,"Enter a frequency in a supported band.");return;}
        radio.tune(channel);if(!radio.active) radio.play(model_->now);
    }
    show(editor_,false);
}

void RadioPanel::act(Action action,unsigned index) {
    auto &radio=model_->radio;
    switch(action) {
    case Action::Play:if(radio.active) radio.stop();else radio.play(model_->now);break;
    case Action::Previous:case Action::Next:radio.step(action==Action::Next?1:-1);break;
    case Action::Band:{
        const auto mode=RadioMode((unsigned(radio.prefs.current.mode)+1)%3);
        radio.tune({radioBands[unsigned(mode)].low,mode});break;
    }
    case Action::Favorite:
        if(!radio.toggleFavorite()) selectTab(Tab::Favorites);
        break;
    case Action::Directory:selectTab(Tab::Directory);break;
    case Action::Favorites:selectTab(Tab::Favorites);break;
    case Action::Schedule:selectTab(Tab::Schedule);break;
    case Action::Select:
        if(tab_==Tab::Schedule) break;
        if(tab_==Tab::Directory && index<std::size(radioStations)) radio.tune(radioStations[index].channel);
        else if(tab_==Tab::Favorites && index<radio.prefs.favoriteCount) radio.tune(radio.prefs.favorites[index]);
        if(!radio.active) radio.play(model_->now);
        break;
    case Action::Remove:radio.cancel(index);break;
    case Action::Tune:case Action::AddSchedule:edit(action==Action::AddSchedule);break;
    case Action::Talk:if(assistant_) assistant_->talk();break;
    case Action::Key:{
        const auto length=std::strlen(input_);
        if(length+1<sizeof(input_)) {input_[length]=keys[index];input_[length+1]=0;text(entry_,input_);}break;
    }
    case Action::Erase:{const auto length=std::strlen(input_);if(length) input_[length-1]=0;text(entry_,input_);break;}
    case Action::Apply:apply();break;
    case Action::Cancel:show(editor_,false);break;
    case Action::Repeat:daily_=!daily_;caption(repeat_,daily_?"Daily":"Once");break;
    case Action::Duration:minutes_=minutes_==15?30:minutes_==30?60:15;
        caption(duration_,minutes_==15?"15 minutes":minutes_==30?"30 minutes":"60 minutes");break;
    }
    refresh();
}

void RadioPanel::draw(lv_event_t *event) {
    const auto *self=static_cast<RadioPanel*>(lv_event_get_user_data(event));
    lv_area_t area;lv_obj_get_coords(lv_event_get_current_target_obj(event),&area);
    lv_draw_line_dsc_t line;lv_draw_line_dsc_init(&line);line.width=1;line.color=lv_color_hex(grid);
    auto *layer=lv_event_get_layer(event);
    for(int i=1;i<=3;++i) {
        line.p1={area.x1,area.y1+i*16};line.p2={area.x2,area.y1+i*16};lv_draw_line(layer,&line);
        line.p1={area.x1+i*plotWidth/4,area.y1};line.p2={line.p1.x,area.y2};lv_draw_line(layer,&line);
    }
    if(!self->signalSerial_) return;
    line.width=2;line.color=lv_color_hex(ice);
    for(unsigned i=1;i<RadioSignal::bins;++i) {
        line.p1={area.x1+int((i-1)*(plotWidth-1)/(RadioSignal::bins-1)),area.y2-2-self->levels_[i-1]*60/255};
        line.p2={area.x1+int(i*(plotWidth-1)/(RadioSignal::bins-1)),area.y2-2-self->levels_[i]*60/255};
        lv_draw_line(layer,&line);
    }
}

void RadioPanel::tuneSpectrum(lv_event_t *event) {
    auto *self=static_cast<RadioPanel*>(lv_event_get_user_data(event));
    auto *input=lv_event_get_indev(event);
    if(!self->signalSerial_ || !input) return;
    lv_area_t area;lv_point_t point;
    lv_obj_get_coords(lv_event_get_current_target_obj(event),&area);lv_indev_get_point(input,&point);
    auto &radio=self->model_->radio;
    const auto current=radio.prefs.current;
    const auto &band=radioBands[unsigned(current.mode)];
    const int offset=(point.x-area.x1)*512/(plotWidth-1)-256;
    const int khz=std::clamp(int(current.khz)+offset,int(band.low),int(band.high));
    const auto snapped=band.low+uint32_t(khz-int(band.low)+int(band.step)/2)/band.step*band.step;
    radio.tune({std::min(snapped,band.high),current.mode});
}

void RadioPanel::updateSpectrum() {
    const auto &radio=model_->radio;
    const bool clear=!(channel_==radio.prefs.current) || (!radio.signal.serial && signalSerial_);
    if(clear) {
        channel_=radio.prefs.current;signalSerial_=0;
        if(waterfallBuffer_) std::memset(waterfallBuffer_->data,0,waterfallBuffer_->data_size);
    }
    const bool fresh=radio.signal.serial && radio.signal.serial!=signalSerial_ && uint32_t(model_->now-lastSpectrumAt_)>=180;
    if(fresh) {
        lastSpectrumAt_=model_->now;signalSerial_=radio.signal.serial;
        std::copy(radio.signal.levels.begin(),radio.signal.levels.end(),levels_);
        if(waterfallBuffer_) {
            const auto stride=waterfallBuffer_->header.stride;
            auto *pixels=waterfallBuffer_->data;
            std::memmove(pixels+stride,pixels,stride*(waterHeight-1));
            auto *row=reinterpret_cast<uint16_t*>(pixels);
            for(int x=0;x<plotWidth;++x) {
                const int value=levels_[x*RadioSignal::bins/plotWidth];
                const int red=std::max(0,value-128)*31/127;
                const int green=value*63/255;
                const int blue=std::min(31,value/4+2);
                row[x]=uint16_t(red<<11 | green<<5 | blue);
            }
        }
    }
    if(clear || fresh) {lv_obj_invalidate(spectrum_);if(waterfall_) lv_obj_invalidate(waterfall_);}
}

void RadioPanel::refresh() {
    const auto &radio=model_->radio;
    const auto channel=radio.prefs.current;
    char frequency[16];radioFrequency(frequency,sizeof(frequency),channel);
    text(freq_,frequency);text(station_,radioName(channel));
    caption(band_,radioBands[unsigned(channel.mode)].name);
    caption(play_,radio.active?"Stop":"Listen");
    caption(favorite_,radio.favorite(channel)>=0?"Saved":"Save");
    static constexpr const char *statuses[]={"Radio off","Acquiring the tower SDR...","Live from the tower SDR",
        "Receiver in use by another live session","Tower connection unavailable","SDR not available at the tower",
        "Signal stream interrupted. Reconnecting...","Radio paused for other audio","Radio gateway is not configured"};
    if(model_->session.busy()) text(status_,model_->session.reply);
    else text(status_,statuses[unsigned(radio.status)]);
    if(changed_!=radio.changed) {changed_=radio.changed;refreshList();}
    updateSpectrum();
    text(signalNotice_,signalSerial_?"Tap spectrum to tune":"Live RF spectrum while listening");
}
}
