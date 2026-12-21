#pragma once
#include "core/DesktopModel.h"
#include "services/AssistantActions.h"
#include "lvgl.h"

namespace desktop {
class RadioPanel {
public:
    void build(lv_obj_t *page,Model &model,AssistantActions *assistant);
    void refresh();
private:
    enum class Action : uint8_t { Play, Previous, Next, Band, Favorite, Directory, Favorites,
        Schedule, Select, Remove, Tune, AddSchedule, Talk, Key, Erase, Apply, Cancel, Repeat, Duration };
    struct Control {RadioPanel *panel;Action action;unsigned index;};
    enum class Tab : uint8_t { Directory, Favorites, Schedule };
    Model *model_=nullptr;
    AssistantActions *assistant_=nullptr;
    Control controls_[64]{};
    unsigned controlCount_=0;
    lv_obj_t *freq_=nullptr,*station_=nullptr,*status_=nullptr,*spectrum_=nullptr,*waterfall_=nullptr;
    lv_obj_t *play_=nullptr,*favorite_=nullptr,*band_=nullptr,*signalNotice_=nullptr;
    lv_obj_t *tabs_[3]{},*list_=nullptr,*empty_=nullptr,*rows_[RadioPrefs::favoriteLimit]{},*remove_[RadioPrefs::scheduleLimit]{},*add_=nullptr;
    lv_obj_t *editor_=nullptr,*editorTitle_=nullptr,*entry_=nullptr,*error_=nullptr,*repeat_=nullptr,*duration_=nullptr;
    lv_draw_buf_t *waterfallBuffer_=nullptr;
    Tab tab_=Tab::Directory;
    RadioChannel channel_{};
    uint32_t changed_=UINT32_MAX,signalSerial_=0,lastSpectrumAt_=0;
    uint8_t levels_[RadioSignal::bins]{};
    bool scheduleEditor_=false,daily_=true;
    unsigned minutes_=30;
    char input_[10]{};
    lv_obj_t *button(lv_obj_t *parent,const char *caption,int x,int y,int w,int h,Action action,unsigned index=0);
    void selectTab(Tab tab);
    void refreshList();
    void edit(bool schedule);
    void apply();
    void act(Action action,unsigned index);
    void updateSpectrum();
    static void clicked(lv_event_t *event);
    static void draw(lv_event_t *event);
    static void tuneSpectrum(lv_event_t *event);
};
}
