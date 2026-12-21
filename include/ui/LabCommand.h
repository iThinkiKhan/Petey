#pragma once
#include "lvgl.h"
#include "core/LabMap.h"

namespace desktop {
// Lab Command: full-screen homelab view. Zoned map of every host, AI stack,
// power and event cards, and a detail panel for whatever is selected.
class LabCommand {
public:
    enum class Detail {Events,Host,Ai,Power,Proxmox,Backups};
    void build(lv_obj_t *screen);
    void open();
    void close();
    bool visible() const {return visible_;}
    void tick(const LabMap &lab,uint32_t now,bool connected);
    void select(int host);           // also used by host checks
    void show(Detail detail);
    Detail detail() const {return detail_;}
private:
    static constexpr int pills=5,rows=12,bars=LabHost::historySize;
    bool visible_=false;
    Detail detail_=Detail::Events;
    int selected_=-1,rowLimit_=0;
    uint32_t lastRender_=0,layoutKey_=0;
    const LabMap *lab_=nullptr;uint32_t now_=0;bool connected_=false;
    lv_obj_t *layer_=nullptr,*back_=nullptr,*feed_=nullptr,*summary_=nullptr,*verdict_=nullptr,*map_=nullptr;
    lv_obj_t *pill_[pills]{},*pillValue_[pills]{};
    lv_obj_t *zones_[LabMap::maxGroups]{},*zoneName_[LabMap::maxGroups]{},*zoneCount_[LabMap::maxGroups]{};
    lv_obj_t *tiles_[LabMap::maxHosts]{},*tileDot_[LabMap::maxHosts]{},*tileName_[LabMap::maxHosts]{};
    lv_obj_t *panel_=nullptr,*title_=nullptr,*sub_=nullptr,*chip_=nullptr,*chipText_=nullptr,*age_=nullptr,*big_=nullptr;
    lv_obj_t *bars_[bars]{},*rowDot_[rows]{},*rowText_[rows]{},*rowValue_[rows]{};
    void layout(const LabMap &lab);
    void render();
    void renderDetail();
    void row(int i,uint32_t color,const char *text,const char *value);
    void rowsFrom(int first,int y);
    static void onBack(lv_event_t *e);static void onTile(lv_event_t *e);static void onPill(lv_event_t *e);
};
}
