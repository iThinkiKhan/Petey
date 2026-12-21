#include "ui/DesktopUi.h"
#include "ui/Theme.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include "src/core/lv_obj_draw_private.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace desktop {
namespace {
using namespace theme;
// Battle-worn salvage metal for Petey's shell.
constexpr uint32_t plate=0x5A4632,plateEdge=0x9C7A4E,plateDark=0x3A2E20,bolt=0x6B5236,cloth=0x8E2A1E;
constexpr int radarX=204,radarY=152,radarRadius=126;
constexpr uint32_t highAltitude=0xDB9BFF;
struct AltitudeBand {int ceiling;uint32_t color;const char *caption;};
constexpr AltitudeBand altitudeBands[]={
    {1000,0xFF7373,"<1k"},
    {2000,0xDDE96F,"1-<2k"},
    {5000,amber,"2-<5k"},
    {15000,ice,"5-<15k"},
    {65001,highAltitude,"15k+"},
};
constexpr uint32_t altitudeInk(const AircraftTrack &track) {
    if(!track.hasAltitude) return muted;
    for(const auto &band:altitudeBands) if(track.altitude<band.ceiling) return band.color;
    return highAltitude;
}
const char *compassDirection(unsigned degrees) {
    constexpr const char *directions[]={"N","NE","E","SE","S","SW","W","NW"};
    return directions[((degrees+22)/45)%8];
}
void radarHome(lv_obj_t *radar,int x,int y) {
    auto *marker=box(radar,x-10,y-10,21,21,visor,LV_RADIUS_CIRCLE);
    auto *house=label(marker,LV_SYMBOL_HOME,0,0,21,&lv_font_montserrat_16,toxic);
    lv_obj_set_style_text_align(house,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(house);
}
void drawAircraftIcon(lv_event_t *event) {
    const auto &icon=*static_cast<const AircraftIcon*>(lv_event_get_user_data(event));
    auto *layer=lv_event_get_layer(event);
    auto *marker=lv_event_get_current_target_obj(event);
    lv_area_t area;lv_obj_get_coords(marker,&area);
    const int x=area.x1+12,y=area.y1+12;
    const float angle=std::max(0,int(icon.course))*0.01745329252f;
    const float c=std::cos(angle),s=std::sin(angle);
    auto point=[=](int dx,int dy) {
        return lv_point_precise_t{lv_value_precise_t(x+std::lround(dx*c-dy*s)),
                                  lv_value_precise_t(y+std::lround(dx*s+dy*c))};
    };
    lv_draw_line_dsc_t stroke;lv_draw_line_dsc_init(&stroke);
    stroke.color=lv_obj_get_style_text_color(marker,LV_PART_MAIN);stroke.round_start=1;stroke.round_end=1;
    auto line=[&](int x1,int y1,int x2,int y2,int width) {
        stroke.p1=point(x1,y1);stroke.p2=point(x2,y2);stroke.width=width;lv_draw_line(layer,&stroke);
    };
    if(icon.kind==AircraftKind::Plane) {
        line(0,-10,0,8,4);line(-9,3,0,-3,3);line(0,-3,9,3,3);
        line(-4,9,0,6,2);line(0,6,4,9,2);
    } else if(icon.kind==AircraftKind::Helicopter) {
        line(0,-6,0,0,7);line(0,1,0,9,3);line(-4,9,4,9,2);
        line(-9,-3,9,-3,2);line(-6,3,6,-9,1);
    } else {
        line(0,-5,5,0,1);line(5,0,0,5,1);line(0,5,-5,0,1);line(-5,0,0,-5,1);
    }
}
// Draw a finished group of static parts once and replace it with one image in
// the same place and z-order. LVGL queues one draw per rectangle, border, line
// and label, and re-scans that queue for every one it adds, so every part that
// becomes a picture makes each redraw of Petey's viewport cheaper.
[[maybe_unused]] lv_obj_t *bake(lv_obj_t *group,lv_color_format_t format=LV_COLOR_FORMAT_ARGB8888) {
#if LV_USE_SNAPSHOT
    lv_obj_update_layout(group);
    auto *parent=lv_obj_get_parent(group);
    const int32_t index=lv_obj_get_index(group),margin=lv_obj_get_ext_draw_size(group);
    const int32_t x=lv_obj_get_x(group),y=lv_obj_get_y(group);
    if(auto *baked=lv_snapshot_take(group,format)) {
        lv_obj_delete(group);
        auto *picture=lv_image_create(parent);lv_obj_remove_style_all(picture);
        lv_image_set_src(picture,baked);lv_obj_set_pos(picture,x-margin,y-margin);
        lv_obj_remove_flag(picture,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_move_to_index(picture,index);
        return picture;
    }
#endif
    return group;
}
// A one-colour picture whose pixels are only opacities: a single draw in place
// of dozens of translucent rectangles.
lv_obj_t *maskImage(lv_obj_t *parent,int x,int y,lv_draw_buf_t *mask,uint32_t color) {
    auto *picture=lv_image_create(parent);lv_obj_remove_style_all(picture);
    lv_image_set_src(picture,mask);lv_obj_set_pos(picture,x,y);
    lv_obj_set_style_image_recolor(picture,lv_color_hex(color),0);
    lv_obj_remove_flag(picture,LV_OBJ_FLAG_CLICKABLE);
    return picture;
}
// The cracked visor keeps its points for the life of the line object.
lv_point_precise_t crack[]={{148,0},{139,14},{146,22},{131,40},{137,46},{126,58}};
}
bool DesktopUi::enqueue(UiAction action) {poked_=true;const auto next=(write_+1)%queue_.size();if(next==read_) return false;queue_[write_]=action;write_=next;return true;}
void DesktopUi::clicked(lv_event_t *event) {
    auto *self=static_cast<DesktopUi*>(lv_event_get_user_data(event));
    auto *target=static_cast<lv_obj_t*>(lv_event_get_target(event));
    if(self->piloting_ && target==self->buttons_[static_cast<unsigned>(UiAction::PilotStop)]) {
        self->resetSticks();
        if(self->pilot_) self->pilot_->stop();
        self->refreshPilot();return;
    }
    for(unsigned i=0;i<static_cast<unsigned>(UiAction::Count);++i) if(self->buttons_[i]==target) {
        auto action=static_cast<UiAction>(i);
        if(self->piloting_) self->perform(action);else self->enqueue(action);
        break;
    }
}
void DesktopUi::keyboardEvent(lv_event_t *event) {
    auto *self=static_cast<DesktopUi*>(lv_event_get_user_data(event));
    self->enqueue(lv_event_get_code(event)==LV_EVENT_READY?UiAction::Submit:UiAction::CloseKeyboard);
}
lv_obj_t *DesktopUi::button(lv_obj_t *parent,const char *caption,int x,int y,int width,UiAction action,bool primary) {
    auto *o=box(parent,x,y,width,46,primary?amber:raised,4);
    outline(o,primary?amber:edge,2);
    lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(o,lv_color_hex(pressed),LV_STATE_PRESSED);
    lv_obj_set_style_border_color(o,lv_color_hex(amber),LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(o,LV_OPA_40,LV_STATE_DISABLED);
    lv_obj_set_style_bg_opa(o,LV_OPA_40,LV_STATE_DISABLED);
    auto *l=label(o,caption,0,0,width,&lv_font_montserrat_16,primary?background:foreground);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);
    buttons_[static_cast<unsigned>(action)]=o;lv_obj_add_event_cb(o,clicked,LV_EVENT_CLICKED,this);return o;
}
void DesktopUi::begin(Model &model,AssistantActions *assistant,PilotActions *pilot,RingActions *ring) {
    pilot_=pilot;ring_=ring;
    model_=&model;assistant_=assistant;root_=lv_screen_active();lv_obj_remove_style_all(root_);
    lv_obj_set_style_bg_color(root_,lv_color_hex(background),0);lv_obj_set_style_bg_opa(root_,LV_OPA_COVER,0);
    lv_obj_remove_flag(root_,LV_OBJ_FLAG_SCROLLABLE);

    // Header: unit plate, link status with signal bars, clock.
    auto *header=box(root_,0,0,800,64,surface);
    auto *emblem=box(header,20,12,42,40,amber,4);
    auto *mark=label(emblem,"P7",0,0,42,&lv_font_unscii_16,background);lv_obj_set_style_text_align(mark,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(mark);
    label(header,"PETEY",74,6,150,&lv_font_montserrat_24,foreground);
    tag(header,"NEON WASTES // JIM",74,40,190);
    linkLight_=box(header,270,27,10,10,amber,LV_RADIUS_CIRCLE);
    networkLabel_=label(header,"Joining Wi-Fi",288,20,200,&lv_font_montserrat_16,foreground);
    for(int i=0;i<5;++i) signalBars_[i]=box(header,492+i*8,44-(6+i*4),5,6+i*4,dim,1);
    // Battery: a 40 x 20 cell with a terminal nub, between the signal bars and the clock.
    battery_=lv_obj_create(header);lv_obj_remove_style_all(battery_);lv_obj_set_pos(battery_,534,8);lv_obj_set_size(battery_,80,52);
    lv_obj_remove_flag(battery_,LV_OBJ_FLAG_CLICKABLE);lv_obj_remove_flag(battery_,LV_OBJ_FLAG_SCROLLABLE);
    {auto *cell=box(battery_,22,4,40,20,surface,3);outline(cell,muted,2);box(battery_,62,10,4,8,muted,1);}
    batteryFill_=box(battery_,26,8,32,12,toxic,1);
    batteryBolt_=label(battery_,LV_SYMBOL_CHARGE,2,5,18,&lv_font_montserrat_16,ice);
    batteryLabel_=label(battery_,"",12,30,60,&lv_font_montserrat_14,muted);
    lv_obj_set_style_text_align(batteryLabel_,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_add_flag(battery_,LV_OBJ_FLAG_HIDDEN);
    clockLabel_=label(header,"",568,5,212,&lv_font_montserrat_24,foreground);
    dateLabel_=label(header,"",520,38,260,&lv_font_unscii_16,amber);
    lv_obj_set_style_text_align(clockLabel_,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_style_text_align(dateLabel_,LV_TEXT_ALIGN_RIGHT,0);
    neonLine(root_,0,64,800,2);
    hazardTape(root_,0,64,150,6);hazardTape(root_,650,64,150,6);

    home_=box(root_,0,72,800,326,background);
    tools_=box(root_,0,72,800,326,background);lv_obj_add_flag(tools_,LV_OBJ_FLAG_HIDDEN);
    settings_=box(root_,0,72,800,326,background);lv_obj_add_flag(settings_,LV_OBJ_FLAG_HIDDEN);
    arcadePage_=box(root_,0,72,800,326,background);lv_obj_add_flag(arcadePage_,LV_OBJ_FLAG_HIDDEN);
    radioPage_=box(root_,0,72,800,326,background);lv_obj_add_flag(radioPage_,LV_OBJ_FLAG_HIDDEN);

    // Petey's viewport: a salvaged camera feed. Parts stay layered so gaze,
    // blinking, voice grill and pose animate independently.
    if(hotAlloc) hotAlloc(true);
    rig_=box(home_,35,9,300,299,0x0B0A1A,6);
    lv_obj_set_style_bg_grad_color(rig_,lv_color_hex(0x3A1238),0);lv_obj_set_style_bg_grad_dir(rig_,LV_GRAD_DIR_VER,0);
    outline(rig_,0x5A3A70,2);
    lv_obj_add_flag(rig_,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(rig_,[](lv_event_t *e){
        auto *self=static_cast<DesktopUi*>(lv_event_get_user_data(e));
        // The tap that wakes Petey from a nap doesn't also start a recording.
        if(self->napping_ || uint32_t(self->model_->now-self->wokeAt_)<700) {self->poked_=true;return;}
        self->enqueue(UiAction::Talk);
    },LV_EVENT_CLICKED,this);
    // Backdrop: night sky, neon glow on the horizon, lit ruins, ground and
    // rubble. None of it changes, so it is drawn once and kept as one image.
    // That is about 75 fewer objects to walk every time Petey's viewport redraws.
    auto *backdrop=box(rig_,0,0,300,299,0x0B0A1A);
    lv_obj_set_style_bg_grad_color(backdrop,lv_color_hex(0x3A1238),0);lv_obj_set_style_bg_grad_dir(backdrop,LV_GRAD_DIR_VER,0);
    auto *glow=box(backdrop,0,200,300,72,neon);lv_obj_set_style_bg_opa(glow,LV_OPA_20,0);
    lv_obj_set_style_bg_grad_color(glow,lv_color_hex(0x0B0A1A),0);lv_obj_set_style_bg_grad_dir(glow,LV_GRAD_DIR_VER,0);
    constexpr std::array<int,3> ruins[]={{{0,44,70}},{{40,30,44}},{{226,38,82}},{{260,40,52}}};
    for(const auto &r:ruins) {
        auto *b=box(backdrop,r[0],272-r[2],r[1],r[2],0x120F1C);
        for(int wy=8;wy<r[2]-8;wy+=13) for(int wx=6;wx<r[1]-6;wx+=10) if(((wx*7+wy*3+r[0])%5)<2) box(b,wx,wy,4,5,((wx+wy)%3)?ice:neon);
    }
    box(backdrop,0,270,300,29,0x13101A);neonLine(backdrop,0,270,300,2,neon,ice);
    for(auto [x,y,w]:{std::array<int,3>{30,278,14},std::array<int,3>{58,284,8},std::array<int,3>{222,280,18},std::array<int,3>{250,288,9},std::array<int,3>{196,290,6}})
        box(backdrop,x,y,w,4,0x2E2618,1);
    bake(backdrop,LV_COLOR_FORMAT_NATIVE);
    // Jim's mark: a neon SOIT sign bolted to the tallest ruin.
    auto *sign=sign_=box(rig_,222,163,48,24,0x1A0A1E,3);outline(sign,neon,2);
    {auto *l=label(sign,"SOIT",0,0,48,&lv_font_montserrat_14,neon);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);}
    box(rig_,245,187,2,8,0x3A3046);
    // Rain over everything behind Petey: one picture of opacities, replotted as it falls.
    rainMask_=lv_draw_buf_create(300,246,LV_COLOR_FORMAT_A8,0);
    if(rainMask_) {lv_draw_buf_clear(rainMask_,nullptr);rain_=maskImage(rig_,0,24,rainMask_,ice);stepRain(0);}
    // Tank treads.
    auto *tread=box(rig_,84,244,132,32,0x2A2219,15);outline(tread,bolt,2);
    for(int i=0;i<4;++i) {
        auto *wheel=box(tread,10+i*29,6,18,18,0x4A3B28,LV_RADIUS_CIRCLE);outline(wheel,0x8A6A45);
        box(wheel,6,6,6,6,rust,LV_RADIUS_CIRCLE);
    }
    bake(tread);
    for(unsigned i=0;i<2;++i) {
        arms_[i]=lv_line_create(rig_);lv_obj_remove_style_all(arms_[i]);
        lv_obj_set_style_line_width(arms_[i],16,0);lv_obj_set_style_line_rounded(arms_[i],true,0);
        lv_obj_set_style_line_color(arms_[i],lv_color_hex(plate),0);
    }
    auto *neck=box(rig_,134,158,32,22,plateDark);box(neck,0,5,32,3,amber);box(neck,0,13,32,3,amber);
    // Chest plate: status lights (live homelab LEDs), vents, hazard band, bandana.
    jacket_=box(rig_,87,168,126,86,0x4A3A28,10);outline(jacket_,plateEdge,2);
    overhang(jacket_,14);
    auto *panel=box(jacket_,8,22,46,40,visor,4);outline(panel,ice);
    box(jacket_,54,40,12,2,ice);box(jacket_,64,40,2,26,ice);box(jacket_,64,64,18,2,neon);
    for(unsigned i=0;i<12;++i) labLeds_[i]=box(panel,5+(i%3)*13,5+(i/3)*8,9,4,muted,1);
    for(int i=0;i<4;++i) box(jacket_,68,24+i*9,46,4,0x231B12,2);
    label(jacket_,"P-7",68,4,52,&lv_font_unscii_16,plateEdge);
    auto *patch=box(jacket_,92,60,24,12,rust,4);lv_obj_set_style_bg_opa(patch,LV_OPA_50,0);
    hazardTape(jacket_,2,74,122,8);
    rivet(jacket_,6,6,6);rivet(jacket_,58,66,6);
    box(jacket_,30,-8,66,14,cloth,5);
    auto *knot=box(jacket_,24,0,14,28,0x7A2318,3);
    lv_obj_set_style_transform_pivot_x(knot,7,0);lv_obj_set_style_transform_rotation(knot,200,0);
    // Data cable plugged into the chest port.
    box(jacket_,-6,30,10,6,0x2A2433,2);box(jacket_,-6,32,4,2,ice);
    labBadge_=tag(rig_,"LAB / WAITING",128,10,160);
    lv_obj_set_style_text_align(labBadge_,LV_TEXT_ALIGN_RIGHT,0);
    for(unsigned i=0;i<2;++i) {
        cuffs_[i]=box(rig_,i?223:53,216,26,18,bolt,4);
        box(cuffs_[i],6,7,14,4,visor,1);
    }
    box(cuffs_[1],9,8,8,2,amber,1);
    antenna_=box(rig_,145,15,10,35,bolt,2);overhang(antenna_,10);
    box(antenna_,0,12,10,4,hazard);box(antenna_,0,22,10,4,hazard);
    beacon_=box(antenna_,-4,-8,18,12,alert,LV_RADIUS_CIRCLE);
    head_=box(rig_,48,44,204,130,plate,16);outline(head_,plateEdge,2);
    overhang(head_,26);
    box(head_,-9,44,11,36,plateDark,3);box(head_,201,44,11,36,plateDark,3);
    // Cyberdeck module bolted to the head: status strip and neon port.
    auto *deck=box(head_,10,-12,48,12,0x1C1726,3);outline(deck,0x5A4A6E);
    box(deck,5,4,22,3,ice,1);box(deck,32,3,10,5,neon,2);
    for(auto [x,y,w,h]:{std::array<int,4>{150,4,42,9},std::array<int,4>{4,100,20,22}}) {
        auto *r=box(head_,x,y,w,h,rust,5);lv_obj_set_style_bg_opa(r,LV_OPA_40,0);
    }
    auto *face=box(head_,12,14,180,98,visor,12);outline(face,neon,2);lv_obj_set_style_border_opa(face,LV_OPA_70,0);
    auto *crackLine=lv_line_create(face);lv_obj_remove_style_all(crackLine);
    lv_line_set_points(crackLine,crack,sizeof(crack)/sizeof(crack[0]));
    lv_obj_set_style_line_width(crackLine,2,0);lv_obj_set_style_line_color(crackLine,lv_color_hex(0xCFC6B0),0);
    lv_obj_set_style_line_opa(crackLine,LV_OPA_30,0);
    for(unsigned i=0;i<2;++i) {
        eyeGlow_[i]=box(head_,i?123:41,36,40,47,amber,12);lv_obj_set_style_bg_opa(eyeGlow_[i],LV_OPA_20,0);
        brows_[i]=box(head_,i?125:43,30,36,4,plateEdge,1);
        eyes_[i]=box(head_,i?129:47,42,28,35,amber,5);
    }
    mouth_=box(head_,72,84,60,24,0x0F120C,4);outline(mouth_,0x2C3A22);
    for(unsigned k=0;k<7;++k) mouthBars_[k]=box(head_,79+k*7,93,4,6,amber,2);
    box(head_,24,86,8,3,amber,1);box(head_,172,86,8,3,amber,1);
    rivet(head_,6,6);rivet(head_,191,6);rivet(head_,6,117);rivet(head_,191,117);
    // Viewport overlay: scanlines, scope brackets, live tally.
    // CRT scanlines: every fourth row darkened by a fifth, as one picture.
    if(auto *lines=lv_draw_buf_create(300,299,LV_COLOR_FORMAT_A8,0)) {
        lv_draw_buf_clear(lines,nullptr);
        for(uint32_t row=1;row<lines->header.h;row+=4) std::memset(lines->data+row*lines->header.stride,LV_OPA_20,lines->header.w);
        maskImage(rig_,0,0,lines,0x000000);
    }
    brackets(rig_,300,299,amber,20,3);
    liveDot_=box(rig_,14,13,9,9,alert,LV_RADIUS_CIRCLE);
    tag(rig_,"CAM-01",28,10,90);
    if(hotAlloc) hotAlloc(false);

    homeTimer_=tag(home_,"",370,10,402,amber);lv_obj_set_style_text_font(homeTimer_,&lv_font_montserrat_16,0);
    status_=label(home_,"Good to see you, Jim.",370,30,405,&lv_font_montserrat_32);
    // Live voice trace beside the one-word turn state: the microphone while
    // Petey listens, the speaker while he talks.
    voiceViz_=box(home_,540,32,232,40,background);lv_obj_set_style_bg_opa(voiceViz_,LV_OPA_TRANSP,0);
    lv_obj_add_event_cb(voiceViz_,drawVoice,LV_EVENT_DRAW_MAIN,this);lv_obj_add_flag(voiceViz_,LV_OBJ_FLAG_HIDDEN);
    auto *conversation=box(home_,370,78,402,162,0x100E0A,4);outline(conversation,edge);
    lv_obj_set_style_border_side(conversation,LV_BORDER_SIDE_LEFT,0);
    lv_obj_set_style_border_width(conversation,4,0);
    lv_obj_set_style_border_color(conversation,lv_color_hex(amber),0);
    lv_obj_set_style_bg_color(conversation,lv_color_hex(amber),LV_PART_SCROLLBAR);
    lv_obj_add_flag(conversation,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(conversation,LV_DIR_VER);
    reply_=label(conversation,model.session.reply,20,16,362,&lv_font_montserrat_20);
    button(home_,"Talk",370,257,116,UiAction::Talk,true);
    button(home_,"Type",496,257,116,UiAction::Type);
    button(home_,"Stop",622,257,150,UiAction::Stop);
    modelHeatLabel_=label(home_,"",370,307,402,&lv_font_montserrat_14,muted);
    lv_obj_set_style_text_color(lv_obj_get_child(buttons_[static_cast<unsigned>(UiAction::Stop)],0),lv_color_hex(alert),0);
    // Nap view: after a few idle minutes Petey dozes and this clock covers the
    // conversation column. Any touch wakes him.
    napPanel_=box(home_,350,0,450,326,background);
    lv_obj_add_flag(napPanel_,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(napPanel_,LV_OBJ_FLAG_CLICKABLE);
    tag(napPanel_,"PETEY IS NAPPING  //  TAP TO WAKE",20,12,420);
    napClock_=box(napPanel_,20,50,410,150,background);lv_obj_set_style_bg_opa(napClock_,LV_OPA_TRANSP,0);
    lv_obj_add_event_cb(napClock_,drawNapClock,LV_EVENT_DRAW_MAIN,this);
    napDate_=label(napPanel_,"",20,216,410,&lv_font_montserrat_24,amber);
    napLab_=tag(napPanel_,"",20,258,420,toxic);
    napTimer_=tag(napPanel_,"",20,284,420);

    buildTools();

    label(settings_,"Sound, screen & system",28,8,470,&lv_font_montserrat_32);
    label(settings_,"// COMMS + POWER",512,20,260,&lv_font_unscii_16,amber);
    auto *servicePanel=box(settings_,28,52,744,82,surface,4);outline(servicePanel,edge);
    servicesLabel_=label(settings_,"",42,59,716,&lv_font_montserrat_16);
    lv_obj_set_style_text_line_space(servicesLabel_,5,0);
    auto centered=[this](int y){auto *l=label(settings_,"",468,y,244,&lv_font_montserrat_16);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);return l;};
    button(settings_,"Mic off",28,144,180,UiAction::Microphone);
    button(settings_,"Speaker on",218,144,180,UiAction::Speaker);
    button(settings_,LV_SYMBOL_VOLUME_MID,408,144,56,UiAction::VolumeDown);
    volumeLabel_=centered(157);
    button(settings_,LV_SYMBOL_VOLUME_MAX,716,144,56,UiAction::VolumeUp);
    button(settings_,"Wake word off",28,198,180,UiAction::WakeWord);
    button(settings_,"System vitals",218,198,180,UiAction::System,true);
    button(settings_,LV_SYMBOL_MINUS,408,198,56,UiAction::BrightnessDown);
    brightnessLabel_=centered(211);
    button(settings_,LV_SYMBOL_PLUS,716,198,56,UiAction::BrightnessUp);
    button(settings_,"Speaker check",28,252,180,UiAction::SpeakerTest);
    button(settings_,"Mic check",218,252,180,UiAction::MicrophoneTest);
    button(settings_,"Expressions",408,252,177,UiAction::Preview);
    button(settings_,"Nap now",595,252,177,UiAction::Nap);
    label(settings_,"Mic check records 3 seconds and replays locally. Nothing is uploaded.",28,304,744,&lv_font_montserrat_16,muted);

    buildAircraft();
    buildSensors();
    buildCameras();
    radioPanel_.build(radioPage_,model,assistant);
    box(root_,28,401,744,1,edge);
    constexpr const char *nav[]={"Home","Tools","Homelab","Settings","Arcade","Radio","Cameras","Gladiator"};
    constexpr UiAction navAction[]={UiAction::Home,UiAction::Tools,UiAction::Lab,UiAction::Settings,UiAction::Arcade,UiAction::Radio,UiAction::Cameras,UiAction::Pilot};
    for(unsigned i=0;i<std::size(nav);++i) button(root_,nav[i],28+int(i)*94,415,86,navAction[i],i==0);
    lv_obj_set_style_text_color(lv_obj_get_child(buttons_[static_cast<unsigned>(UiAction::Arcade)],0),lv_color_hex(toxic),0);
    buildPilot();

    keyboardPanel_=box(root_,0,0,800,480,background);lv_obj_add_flag(keyboardPanel_,LV_OBJ_FLAG_HIDDEN);
    label(keyboardPanel_,"Tell Petey",24,14,300,&lv_font_montserrat_24);
    label(keyboardPanel_,"// TYPED COMMS",540,22,236,&lv_font_unscii_16,amber);
    input_=lv_textarea_create(keyboardPanel_);lv_obj_set_pos(input_,24,52);lv_obj_set_size(input_,752,68);
    lv_textarea_set_one_line(input_,true);lv_textarea_set_max_length(input_,191);
    lv_textarea_set_placeholder_text(input_,"set tea timer for five minutes");
    lv_obj_set_style_text_font(input_,&lv_font_montserrat_20,0);
    lv_obj_set_style_bg_color(input_,lv_color_hex(surface),0);
    lv_obj_set_style_text_color(input_,lv_color_hex(foreground),0);
    lv_obj_set_style_text_color(input_,lv_color_hex(muted),LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_color(input_,lv_color_hex(edge),0);
    lv_obj_set_style_border_color(input_,lv_color_hex(amber),LV_STATE_FOCUSED);
    lv_obj_set_style_bg_color(input_,lv_color_hex(amber),LV_PART_CURSOR);
    lv_obj_set_style_border_color(input_,lv_color_hex(amber),LV_PART_CURSOR);
    lv_obj_set_style_radius(input_,4,0);
    button(keyboardPanel_,"Send",24,135,160,UiAction::Submit,true);
    button(keyboardPanel_,"Back",198,135,160,UiAction::CloseKeyboard);
    keyboard_=lv_keyboard_create(keyboardPanel_);lv_obj_set_size(keyboard_,800,275);lv_obj_align(keyboard_,LV_ALIGN_TOP_LEFT,0,205);
    lv_keyboard_set_textarea(keyboard_,input_);
    lv_obj_set_style_bg_color(keyboard_,lv_color_hex(background),0);
    lv_obj_set_style_bg_color(keyboard_,lv_color_hex(raised),LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard_,lv_color_hex(foreground),LV_PART_ITEMS);
    lv_obj_set_style_border_color(keyboard_,lv_color_hex(edge),LV_PART_ITEMS);
    lv_obj_set_style_border_width(keyboard_,1,LV_PART_ITEMS);
    lv_obj_set_style_radius(keyboard_,4,LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(keyboard_,0,LV_PART_ITEMS);
    const lv_style_selector_t commandKey=static_cast<lv_style_selector_t>(LV_PART_ITEMS)|LV_STATE_CHECKED;
    lv_obj_set_style_bg_color(keyboard_,lv_color_hex(plateDark),commandKey);
    lv_obj_set_style_text_color(keyboard_,lv_color_hex(amber),commandKey);
    const lv_style_selector_t pressedKey=static_cast<lv_style_selector_t>(LV_PART_ITEMS)|LV_STATE_PRESSED;
    lv_obj_set_style_bg_color(keyboard_,lv_color_hex(amber),pressedKey);
    lv_obj_set_style_text_color(keyboard_,lv_color_hex(background),pressedKey);
    lv_obj_set_style_bg_color(keyboard_,lv_color_hex(amber),pressedKey|LV_STATE_CHECKED);
    lv_obj_set_style_text_color(keyboard_,lv_color_hex(background),pressedKey|LV_STATE_CHECKED);
    lv_obj_add_event_cb(keyboard_,keyboardEvent,LV_EVENT_READY,this);
    lv_obj_add_event_cb(keyboard_,keyboardEvent,LV_EVENT_CANCEL,this);

    arcade_.build(arcadePage_,root_);
    labCmd_.build(root_);
    system_.build(root_);
    page_=home_;

    // Boot splash: shown for a moment on power-up; any tap skips it.
    bootPanel_=box(root_,0,0,800,480,background);
    lv_obj_add_flag(bootPanel_,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(bootPanel_,[](lv_event_t *e){static_cast<DesktopUi*>(lv_event_get_user_data(e))->dismissBoot();},LV_EVENT_CLICKED,this);
    hazardTape(bootPanel_,0,0,800,10);hazardTape(bootPanel_,0,470,800,10);
    auto *title=label(bootPanel_,"PETEY",0,130,800,&lv_font_montserrat_48,amber);lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
    auto *sub=label(bootPanel_,"NEON WASTES OS 3.0 // SALVAGE UNIT P-7 // SOIT",0,196,800,&lv_font_unscii_16,muted);lv_obj_set_style_text_align(sub,LV_TEXT_ALIGN_CENTER,0);
    auto *meter=box(bootPanel_,200,250,400,18,0x14110C,2);outline(meter,edge);
    bootBar_=box(meter,2,2,4,14,amber,1);
    bootLine_=label(bootPanel_,"",180,286,460,&lv_font_unscii_16,toxic);
    scanlines(bootPanel_,800,480,3,LV_OPA_30);
    refreshText();renderPose();
}
void DesktopUi::dismissBoot() {if(bootPanel_) lv_obj_add_flag(bootPanel_,LV_OBJ_FLAG_HIDDEN);bootAt_=0;}
void DesktopUi::buildTools() {
    label(tools_,"Tools",28,8,430,&lv_font_montserrat_32);
    auto tile=[this](const char *title,int x,UiAction action,uint32_t ink,uint32_t tone) {
        auto *card=button(tools_,title,x,63,240,action);
        lv_obj_set_height(card,239);lv_obj_set_style_radius(card,10,0);fill(card,tone);outline(card,ink);
        auto *headline=lv_obj_get_child(card,0);
        lv_obj_set_width(headline,213);lv_obj_align(headline,LV_ALIGN_TOP_LEFT,19,111);
        lv_obj_set_style_text_align(headline,LV_TEXT_ALIGN_LEFT,0);
        lv_obj_set_style_text_font(headline,&lv_font_montserrat_24,0);
        label(card,LV_SYMBOL_RIGHT,197,196,28,&lv_font_montserrat_20,ink);
        return card;
    };
    auto *air=tile("Aircraft",28,UiAction::Aircraft,ice,0x10242A);
    auto *scope=box(air,22,19,74,74,visor,LV_RADIUS_CIRCLE);outline(scope,ice);
    box(scope,7,36,60,1,edge);box(scope,36,7,1,60,edge);
    auto *ring=box(scope,12,12,50,50,visor,LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(ring,LV_OPA_TRANSP,0);outline(ring,edge);
    radarHome(scope,37,37);
    static AircraftIcon tilePlane{AircraftKind::Plane,55};
    auto *tileIcon=box(scope,37,10,25,25,visor);lv_obj_set_style_bg_opa(tileIcon,LV_OPA_TRANSP,0);
    lv_obj_set_style_text_color(tileIcon,lv_color_hex(ice),0);
    lv_obj_add_event_cb(tileIcon,drawAircraftIcon,LV_EVENT_DRAW_MAIN,&tilePlane);
    label(air,"Live radar around\nyour antenna",19,157,195,&lv_font_montserrat_16,foreground);

    auto *clocks=tile("Timers & alarms",280,UiAction::Timers,amber,0x2A2019);
    auto *clock=box(clocks,22,19,74,74,visor,LV_RADIUS_CIRCLE);outline(clock,amber);
    box(clock,35,19,4,22,amber,2);box(clock,35,37,16,4,amber,2);
    timerSummary_=label(clocks,"",19,157,200,&lv_font_montserrat_14,foreground);
    lv_label_set_long_mode(timerSummary_,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(timerSummary_,21);
    alarmSummary_=label(clocks,"",19,182,190,&lv_font_montserrat_16,amber);

    auto *sensors=tile("Local Sensors",532,UiAction::Sensors,toxic,0x1B291E);
    auto *radio=box(sensors,22,19,74,74,visor,LV_RADIUS_CIRCLE);outline(radio,toxic);
    auto *signal=label(radio,LV_SYMBOL_WIFI,0,0,74,&lv_font_montserrat_32,toxic);
    lv_obj_set_style_text_align(signal,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(signal);
    label(sensors,"Tower readings and\nlast-heard times",19,157,195,&lv_font_montserrat_16);

    buildClocks();
}

void DesktopUi::buildClocks() {
    timerPage_=box(root_,0,72,800,326,background);
    lv_obj_add_flag(timerPage_,LV_OBJ_FLAG_HIDDEN);
    label(timerPage_,"Timers & alarms",28,7,470,&lv_font_montserrat_32);
    button(timerPage_,"+ New timer",574,1,198,UiAction::NewTimer,true);

    auto *timers=box(timerPage_,28,57,430,260,surface,10);outline(timers,edge);
    timerEmpty_=label(timers,"No timers running\n\nSay \"set a timer for ten minutes\"",22,38,384,&lv_font_montserrat_20,muted);
    for(unsigned i=0;i<4;++i) {
        timerRows_[i]=button(timers,"",10,8+i*47,410,UiAction(unsigned(UiAction::TimerRow0)+i));
        timerNames_[i]=label(timerRows_[i],"",13,11,250,&lv_font_montserrat_16);
        timerTimes_[i]=label(timerRows_[i],"",274,7,123,&lv_font_montserrat_24,amber);
        lv_obj_set_style_text_align(timerTimes_[i],LV_TEXT_ALIGN_RIGHT,0);
    }
    button(timers,"Pause",10,204,118,UiAction::Pause);
    button(timers,"Change time",139,204,151,UiAction::EditTimer);
    button(timers,"Cancel timer",301,204,119,UiAction::Cancel);

    auto *alarm=box(timerPage_,474,57,298,146,surface,10);outline(alarm,edge);
    tag(alarm,"ALARM",15,12,260,amber);
    alarmTools_=label(alarm,"",15,42,268,&lv_font_montserrat_20);
    button(alarm,"Set alarm",13,90,137,UiAction::AlarmSet);
    button(alarm,"Cancel alarm",157,90,128,UiAction::AlarmCancel);

    auto *watch=box(timerPage_,474,213,298,104,surface,10);outline(watch,edge);
    tag(watch,"STOPWATCH",15,11,145);
    watch_=label(watch,"",148,8,135,&lv_font_montserrat_20);
    lv_obj_set_style_text_align(watch_,LV_TEXT_ALIGN_RIGHT,0);
    button(watch,"Start",13,46,137,UiAction::Watch);
    button(watch,"Reset",157,46,128,UiAction::ResetWatch);

    clockEditor_=box(timerPage_,0,0,800,326,background);
    lv_obj_add_flag(clockEditor_,LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(clockEditor_,LV_OBJ_FLAG_CLICKABLE);
    clockTitle_=label(clockEditor_,"",28,15,390,&lv_font_montserrat_32);
    clockPrompt_=label(clockEditor_,"",30,72,385,&lv_font_montserrat_16,muted);
    clockValue_=label(clockEditor_,"",29,128,390,&lv_font_montserrat_48,amber);
    clockError_=label(clockEditor_,"",30,199,390,&lv_font_montserrat_16,alert);
    button(clockEditor_,"Back",28,260,110,UiAction::ClockBack);
    button(clockEditor_,"Save",150,260,210,UiAction::ClockSave,true);
    auto *keypad=lv_buttonmatrix_create(clockEditor_);
    static const char *const keys[]={"7","8","9","\n","4","5","6","\n","1","2","3","\n",":","0",LV_SYMBOL_BACKSPACE,""};
    lv_buttonmatrix_set_map(keypad,keys);
    lv_obj_set_pos(keypad,438,16);lv_obj_set_size(keypad,334,290);
    lv_obj_set_style_bg_color(keypad,lv_color_hex(surface),0);
    lv_obj_set_style_bg_color(keypad,lv_color_hex(raised),LV_PART_ITEMS);
    lv_obj_set_style_text_color(keypad,lv_color_hex(foreground),LV_PART_ITEMS);
    lv_obj_set_style_text_font(keypad,&lv_font_montserrat_24,LV_PART_ITEMS);
    lv_obj_add_event_cb(keypad,clockKey,LV_EVENT_VALUE_CHANGED,this);
}

void DesktopUi::refreshClocks() {
    const auto &m=*model_;
    auto setButton=[this](UiAction action,const char *caption,bool visible) {
        auto *item=buttons_[unsigned(action)];
        lv_obj_set_flag(item,LV_OBJ_FLAG_HIDDEN,!visible);
        text(lv_obj_get_child(item,0),caption);
    };
    unsigned count=0;
    const auto selected=m.timers.selected;
    const auto state=m.timers.current().state;
    constexpr const char *states[]={"","Running","Paused","Finished"};
    for(unsigned i=0;i<4;++i) {
        const auto &timer=m.timers.timers[i];
        lv_obj_set_flag(timerRows_[i],LV_OBJ_FLAG_HIDDEN,timer.state==FocusTimer::Ready);
        if(timer.state==FocusTimer::Ready) continue;
        lv_obj_set_y(timerRows_[i],8+47*count++);
        fill(timerRows_[i],i==selected?0x382A21:raised);
        const auto ink=lv_color_hex(i==selected?amber:edge);
        if(!lv_color_eq(lv_obj_get_style_border_color(timerRows_[i],LV_PART_MAIN),ink)) lv_obj_set_style_border_color(timerRows_[i],ink,0);
        char caption[48];
        std::snprintf(caption,sizeof(caption),"%s   %s",m.timers.names[i],(m.timers.alerts&(1u<<i))?"Ringing":states[timer.state]);
        text(timerNames_[i],caption);
        const unsigned seconds=(timer.remaining+999)/1000;
        char value[16];
        std::snprintf(value,sizeof(value),"%02u:%02u:%02u",seconds/3600,seconds/60%60,seconds%60);
        text(timerTimes_[i],value);
    }
    lv_obj_set_flag(timerEmpty_,LV_OBJ_FLAG_HIDDEN,count!=0);
    const bool active=state==FocusTimer::Running || state==FocusTimer::Paused;
    setButton(UiAction::Pause,state==FocusTimer::Paused?"Resume":"Pause",active);
    setButton(UiAction::EditTimer,"Change time",active);
    setButton(UiAction::Cancel,state==FocusTimer::Done?"Clear":"Cancel timer",state!=FocusTimer::Ready);
    setButton(UiAction::AlarmSet,m.alarm.ringing?"Snooze 5 min":m.alarm.deadline?"Change alarm":"Set alarm",true);
    setButton(UiAction::AlarmCancel,m.alarm.ringing?"Dismiss":"Cancel alarm",m.alarm.ringing || m.alarm.deadline);
    setButton(UiAction::Watch,m.stopwatch.running?"Pause":"Start",true);
}

void DesktopUi::editClock(ClockEdit mode) {
    clockMode_=mode;clockEntry_[0]=0;
    auto &m=*model_;
    if(mode==ClockEdit::Timer) {
        editedTimer_=m.timers.selected;
        const unsigned seconds=(std::min<uint32_t>(m.timers.current().remaining,86400000)+999)/1000;
        std::snprintf(clockEntry_,sizeof(clockEntry_),"%u:%02u",seconds/60,seconds%60);
    } else if(mode==ClockEdit::Alarm && m.alarm.deadline) {
        const auto deadline=static_cast<std::time_t>(m.alarm.deadline);
        if(const auto *local=std::localtime(&deadline)) std::strftime(clockEntry_,sizeof(clockEntry_),"%H:%M",local);
    }
    text(clockTitle_,mode==ClockEdit::Alarm?"Set alarm":mode==ClockEdit::Timer?"Change timer":"New timer");
    text(clockPrompt_,mode==ClockEdit::Alarm?"Enter 24-hour time. Try 07:30 or 19:30.":"Enter minutes or minutes:seconds.\nTry 5 or 0:30.");
    text(clockValue_,clockEntry_[0]?clockEntry_:"--");text(clockError_,"");
    lv_obj_set_flag(clockEditor_,LV_OBJ_FLAG_HIDDEN,mode==ClockEdit::None);
}

void DesktopUi::clockKey(lv_event_t *event) {
    auto *self=static_cast<DesktopUi*>(lv_event_get_user_data(event));
    auto *keypad=lv_event_get_current_target_obj(event);
    const auto *key=lv_buttonmatrix_get_button_text(keypad,lv_buttonmatrix_get_selected_button(keypad));
    if(!key || self->clockMode_==ClockEdit::None) return;
    self->poked_=true;
    auto &entry=self->clockEntry_;
    const auto length=std::strlen(entry);
    if(!std::strcmp(key,LV_SYMBOL_BACKSPACE)) {if(length) entry[length-1]=0;}
    else if(length+1<sizeof(entry) && (*key!=':' || (length && !std::strchr(entry,':')))) {
        entry[length]=*key;entry[length+1]=0;
    }
    text(self->clockValue_,entry[0]?entry:"--");text(self->clockError_,"");
}

void DesktopUi::saveClock() {
    auto &m=*model_;
    char *end=nullptr;
    const auto first=std::strtoul(clockEntry_,&end,10);
    const bool paired=*end==':' && std::strlen(end+1)==2 && end[1]>='0' && end[1]<='9' && end[2]>='0' && end[2]<='9';
    const unsigned second=paired?unsigned((end[1]-'0')*10+end[2]-'0'):0;
    if(clockMode_==ClockEdit::Alarm) {
        if(!paired || first>=24 || second>=60) {text(clockError_,"Enter a time from 00:00 to 23:59.");return;}
        if(!m.wallTime || !m.alarm.set(m.wallTime,first*60+second)) {text(clockError_,"Waiting for the clock to sync.");return;}
    } else {
        if(!clockEntry_[0] || (!paired && *end) || first>1440 || second>=60 || first*60+second>86400 || !(first || second)) {
            text(clockError_,"Enter a duration from 1 second to 24 hours.");return;
        }
        if(clockMode_==ClockEdit::Timer) {
            m.timers.selected=editedTimer_;
            if(!m.timers.replace(first*60+second,m.now)) {text(clockError_,"This timer has already finished.");return;}
        } else if(!m.timers.startNew(first*60+second,m.now)) {text(clockError_,"Clear a finished timer or cancel one first.");return;}
    }
    editClock(ClockEdit::None);
}

void DesktopUi::buildCameras() {
    cameraPage_=box(root_,0,72,800,326,background);
    lv_obj_add_flag(cameraPage_,LV_OBJ_FLAG_HIDDEN);
    ringViewport_=box(cameraPage_,28,18,RingView::width,RingView::height,visor);
    lv_obj_add_flag(ringViewport_,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ringViewport_,LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(ringViewport_,ringTouch,LV_EVENT_ALL,this);
    ringVideo_=lv_image_create(ringViewport_);lv_obj_remove_style_all(ringVideo_);
    lv_obj_remove_flag(ringVideo_,LV_OBJ_FLAG_CLICKABLE);
    lv_image_set_pivot(ringVideo_,0,0);
    lv_obj_add_flag(ringVideo_,LV_OBJ_FLAG_HIDDEN);
    ringMessage_=label(ringViewport_,"",0,0,RingView::width-48,&lv_font_montserrat_20,muted);
    lv_obj_align(ringMessage_,LV_ALIGN_CENTER,0,0);
    lv_obj_set_style_text_align(ringMessage_,LV_TEXT_ALIGN_CENTER,0);
    auto *exit=button(ringViewport_,"Exit fullscreen",624,14,162,UiAction::CameraFullscreen);
    lv_obj_add_flag(exit,LV_OBJ_FLAG_HIDDEN);
    // Camera name over the fullscreen video, so a swipe shows where it landed.
    ringFullName_=label(ringViewport_,"",16,14,420,&lv_font_montserrat_20);
    lv_label_set_long_mode(ringFullName_,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(ringFullName_,LV_SIZE_CONTENT);lv_obj_set_style_max_width(ringFullName_,420,0);
    lv_obj_set_style_bg_color(ringFullName_,lv_color_hex(background),0);lv_obj_set_style_bg_opa(ringFullName_,LV_OPA_70,0);
    lv_obj_set_style_pad_hor(ringFullName_,12,0);lv_obj_set_style_pad_ver(ringFullName_,8,0);
    lv_obj_set_style_radius(ringFullName_,4,0);
    lv_obj_add_flag(ringFullName_,LV_OBJ_FLAG_HIDDEN);
    ringHint_=label(cameraPage_,"Tap for fullscreen. Pinch to zoom. Swipe to change camera.",28,307,RingView::width,&lv_font_montserrat_14,muted);
    lv_obj_add_flag(ringHint_,LV_OBJ_FLAG_HIDDEN);

    label(cameraPage_,"Ring cameras",558,22,214,&lv_font_montserrat_24,amber);
    ringName_=label(cameraPage_,"",558,72,214,&lv_font_montserrat_20);
    lv_label_set_long_mode(ringName_,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(ringName_,54);
    ringIndex_=label(cameraPage_,"",559,129,212,&lv_font_montserrat_16,muted);
    button(cameraPage_,LV_SYMBOL_LEFT " Prev",558,157,100,UiAction::CameraPrev);
    button(cameraPage_,"Next " LV_SYMBOL_RIGHT,670,157,102,UiAction::CameraNext);
    button(cameraPage_,"Mode: Stay live",558,208,214,UiAction::CameraMode);
    button(cameraPage_,"Retry live view",558,260,214,UiAction::CameraRetry);
}

int32_t DesktopUi::ringScale() const {
    // Both layouts fit the source by width. The fullscreen view letterboxes at 1x.
    return std::lround(ringZoom_*(ringFullscreen_?800.0f/RingView::width:1.0f)*LV_SCALE_NONE);
}

void DesktopUi::layoutRingVideo() {
    const float halfWidth=(ringFullscreen_?800:RingView::width)/2.0f;
    const float halfHeight=(ringFullscreen_?480:RingView::height)/2.0f;
    const int32_t scale=ringScale();
    const float ratio=float(scale)/LV_SCALE_NONE;
    const float insetX=std::min(RingView::width/2.0f,halfWidth/ratio);
    const float insetY=std::min(RingView::height/2.0f,halfHeight/ratio);
    ringFocusX_=std::clamp(ringFocusX_,insetX,RingView::width-insetX);
    ringFocusY_=std::clamp(ringFocusY_,insetY,RingView::height-insetY);
    lv_obj_set_pos(ringVideo_,std::lround(halfWidth-ringFocusX_*ratio),std::lround(halfHeight-ringFocusY_*ratio));
    if(lv_image_get_scale(ringVideo_)!=scale) lv_image_set_scale(ringVideo_,scale);
}

void DesktopUi::setRingFullscreen(bool full) {
    if(ringFullscreen_==full) return;
    ringFullscreen_=full;
    ringTouches_[0]=ringTouches_[1]={};ringSwipeDevice_=nullptr;
    lv_obj_set_parent(ringViewport_,full?root_:cameraPage_);
    lv_obj_set_pos(ringViewport_,full?0:28,full?0:18);
    lv_obj_set_size(ringViewport_,full?800:RingView::width,full?480:RingView::height);
    if(full) lv_obj_move_foreground(ringViewport_);
    lv_obj_set_flag(buttons_[unsigned(UiAction::CameraFullscreen)],LV_OBJ_FLAG_HIDDEN,!full);
    layoutRingVideo();
}

void DesktopUi::resetRingZoom() {
    ringTouches_[0]=ringTouches_[1]={};
    ringZoom_=1;ringFocusX_=RingView::width/2.0f;ringFocusY_=RingView::height/2.0f;
    layoutRingVideo();
}

void DesktopUi::ringTouch(lv_event_t *event) {
    const auto code=lv_event_get_code(event);
    if(code!=LV_EVENT_PRESSED && code!=LV_EVENT_PRESSING && code!=LV_EVENT_RELEASED && code!=LV_EVENT_PRESS_LOST) return;
    auto &ui=*static_cast<DesktopUi*>(lv_event_get_user_data(event));
    auto *device=lv_event_get_indev(event);
    if(!device || !ui.camerasOpen()) return;
    lv_point_t position;lv_indev_get_point(device,&position);
    // Swipes work even while a camera is still opening, so a stuck one can be skipped.
    if(code==LV_EVENT_PRESSED) {
        if(!ui.ringSwipeDevice_) {ui.ringSwipeDevice_=device;ui.ringSwipeStart_=position;ui.ringSwipeValid_=true;}
        else ui.ringSwipeValid_=false; // a second finger makes it a pinch
    } else if(code!=LV_EVENT_PRESSING && device==ui.ringSwipeDevice_) {
        ui.ringSwipeDevice_=nullptr;
        const int dx=position.x-ui.ringSwipeStart_.x,dy=position.y-ui.ringSwipeStart_.y;
        if(code==LV_EVENT_RELEASED && ui.ringSwipeValid_ && ui.ringZoom_<=1.0f &&
           std::abs(dx)>=ringSwipeMin && std::abs(dx)>2*std::abs(dy)) {
            ui.ringTouches_[0]=ui.ringTouches_[1]={};
            ui.enqueue(dx<0?UiAction::CameraNext:UiAction::CameraPrev);
            return;
        }
    }
    if(!ui.ringLive_) return;
    auto &first=ui.ringTouches_[0],&second=ui.ringTouches_[1];
    auto *touch=first.device==device?&first:second.device==device?&second:nullptr;
    lv_area_t area;lv_obj_get_coords(ui.ringViewport_,&area);
    const float centerX=(area.x1+area.x2+1)/2.0f,centerY=(area.y1+area.y2+1)/2.0f;
    auto distance=[&]{return std::hypot(float(first.point.x-second.point.x),float(first.point.y-second.point.y));};
    const float scale=float(ui.ringScale())/LV_SCALE_NONE;
    if(code==LV_EVENT_PRESSED) {
        if(touch || (first.device && second.device)) return;
        touch=first.device?&second:&first;
        *touch={device,position};
        ui.poked_=true;
        ui.ringGesture_=first.device && second.device;
        if(ui.ringGesture_) {
            ui.ringPinchDistance_=std::max(12.0f,distance());ui.ringPinchZoom_=ui.ringZoom_;
            ui.ringAnchorX_=ui.ringFocusX_+((first.point.x+second.point.x)/2.0f-centerX)/scale;
            ui.ringAnchorY_=ui.ringFocusY_+((first.point.y+second.point.y)/2.0f-centerY)/scale;
        }
        return;
    }
    if(!touch) return;
    if(code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST) {
        const bool tap=code==LV_EVENT_RELEASED && !ui.ringGesture_ &&
            std::abs(position.x-touch->point.x)<=10 && std::abs(position.y-touch->point.y)<=10;
        touch->device=nullptr;
        if(tap) ui.enqueue(UiAction::CameraFullscreen);
        return;
    }
    if(position.x==touch->point.x && position.y==touch->point.y) return;
    if(first.device && second.device) {
        touch->point=position;
        ui.ringZoom_=std::clamp(ui.ringPinchZoom_*std::max(12.0f,distance())/ui.ringPinchDistance_,1.0f,4.0f);
        const float newScale=float(ui.ringScale())/LV_SCALE_NONE;
        ui.ringFocusX_=ui.ringAnchorX_-((first.point.x+second.point.x)/2.0f-centerX)/newScale;
        ui.ringFocusY_=ui.ringAnchorY_-((first.point.y+second.point.y)/2.0f-centerY)/newScale;
    } else {
        const auto dx=position.x-touch->point.x,dy=position.y-touch->point.y;
        if(!ui.ringGesture_ && std::abs(dx)<=10 && std::abs(dy)<=10) return;
        ui.ringGesture_=true;touch->point=position;
        ui.ringFocusX_-=dx/scale;ui.ringFocusY_-=dy/scale;
    }
    ui.layoutRingVideo();
}

void DesktopUi::refreshCameras(uint32_t now) {
    auto view=ring_?ring_->view():RingView{};
    if(ring_ && view.status==RingStatus::Connecting && view.count && view.selected<0) {ring_->select(0);view=ring_->view();}
    // Time spent on this camera in this state drives reconnects and rotation.
    if(view.selected!=ringTracked_ || view.status!=ringTrackedStatus_) {
        ringTracked_=view.selected;ringTrackedStatus_=view.status;ringPhaseAt_=now;
    }
    const uint32_t held=now-ringPhaseAt_;
    if(ring_ && view.selected>=0 && view.count) {
        const unsigned here=unsigned(view.selected),next=(here+1)%view.count;
        // Rotation pauses while zoomed in, so a close look is not cut off.
        const bool rotate=ringRotate_ && view.count>1 && ringZoom_<=1.0f;
        int target=-1;
        if(view.status==RingStatus::Ended && held>=ringReconnectMs) target=int(rotate?next:here);
        else if(view.status==RingStatus::Unavailable && held>=ringRetryMs) target=int(rotate?next:here);
        else if(view.status==RingStatus::Live && rotate && held>=ringRotateMs) target=int(next);
        else if(view.status==RingStatus::Connecting && held>=(rotate?ringRotateStuckMs:ringStuckMs)) target=int(rotate?next:here);
        if(target>=0) {ring_->select(unsigned(target));view=ring_->view();ringTrackedStatus_=view.status;ringTracked_=view.selected;ringPhaseAt_=now;}
    } else if(ring_ && view.status==RingStatus::Unavailable && held>=ringRetryMs) {
        ring_->open(true);ringPhaseAt_=now;
    }
    text(lv_obj_get_child(buttons_[unsigned(UiAction::CameraMode)],0),ringRotate_?"Mode: Rotate 30 s":"Mode: Stay live");
    lv_obj_set_flag(buttons_[unsigned(UiAction::CameraMode)],LV_OBJ_FLAG_HIDDEN,view.count<2);
    text(ringName_,view.name);
    text(ringFullName_,view.name);
    lv_obj_set_flag(ringFullName_,LV_OBJ_FLAG_HIDDEN,!ringFullscreen_ || !view.name[0]);
    char counter[24]{};
    if(view.selected>=0) std::snprintf(counter,sizeof(counter),"%u of %u",unsigned(view.selected)+1,view.count);
    text(ringIndex_,counter);
    lv_obj_set_flag(buttons_[unsigned(UiAction::CameraPrev)],LV_OBJ_FLAG_HIDDEN,view.count<2);
    lv_obj_set_flag(buttons_[unsigned(UiAction::CameraNext)],LV_OBJ_FLAG_HIDDEN,view.count<2);
    const bool retry=view.status==RingStatus::Offline || view.status==RingStatus::SignIn || view.status==RingStatus::Empty ||
        view.status==RingStatus::Denied || view.status==RingStatus::Unavailable || view.status==RingStatus::Ended;
    lv_obj_set_flag(buttons_[unsigned(UiAction::CameraRetry)],LV_OBJ_FLAG_HIDDEN,!retry);
    const bool live=view.status==RingStatus::Live && view.pixels;
    if(ringSelection_!=view.selected) {ringSelection_=view.selected;resetRingZoom();}
    if(!live && ringLive_) ringTouches_[0]=ringTouches_[1]={};
    ringLive_=live;
    if(live && (ringFrame_!=view.frame || lv_obj_has_flag(ringVideo_,LV_OBJ_FLAG_HIDDEN))) {
        lv_image_cache_drop(&ringPicture_);
        ringPicture_.header.magic=LV_IMAGE_HEADER_MAGIC;ringPicture_.header.cf=LV_COLOR_FORMAT_RGB565;
        ringPicture_.header.w=RingView::width;ringPicture_.header.h=RingView::height;
        ringPicture_.header.stride=RingView::width*2;
        ringPicture_.data=view.pixels;ringPicture_.data_size=RingView::width*RingView::height*2;
        lv_image_set_src(ringVideo_,&ringPicture_);lv_obj_invalidate(ringVideo_);ringFrame_=view.frame;
    }
    lv_obj_set_flag(ringVideo_,LV_OBJ_FLAG_HIDDEN,!live);
    lv_obj_set_flag(ringMessage_,LV_OBJ_FLAG_HIDDEN,live);
    lv_obj_set_flag(ringHint_,LV_OBJ_FLAG_HIDDEN,!live);
    constexpr const char *messages[]={"Ring camera bridge needs setup","Waiting for desk Wi-Fi","Finding your cameras...",
        "No cameras found on the Ring account","Opening Live View...","Opening Live View...","Sign in to Ring on the bridge PC",
        "Bridge key denied","Can't reach the Ring camera bridge","Live View ended. Reconnecting..."};
    text(ringMessage_,messages[unsigned(view.status)]);
}
void DesktopUi::buildSensors() {
    sensorsPage_=box(root_,0,72,800,326,background);
    lv_obj_add_flag(sensorsPage_,LV_OBJ_FLAG_HIDDEN);
    label(sensorsPage_,"Local Sensors",28,8,284,&lv_font_montserrat_24);
    sensorsStatus_=label(sensorsPage_,"",278,14,493,&lv_font_montserrat_16,toxic);
    lv_obj_set_style_text_align(sensorsStatus_,LV_TEXT_ALIGN_RIGHT,0);
    auto *table=box(sensorsPage_,28,52,744,263,surface,8);outline(table,edge);
    label(table,"Sensor",18,9,280,&lv_font_montserrat_14,muted);
    label(table,"Latest reading",350,9,216,&lv_font_montserrat_14,muted);
    label(table,"Last heard",576,9,148,&lv_font_montserrat_14,muted);
    sensorsScroll_=box(table,5,32,734,225,surface);
    lv_obj_add_flag(sensorsScroll_,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(sensorsScroll_,LV_DIR_VER);
    lv_obj_set_scrollbar_mode(sensorsScroll_,LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_bg_color(sensorsScroll_,lv_color_hex(dim),LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(sensorsScroll_,LV_OPA_COVER,LV_PART_SCROLLBAR);
    lv_obj_set_style_width(sensorsScroll_,3,LV_PART_SCROLLBAR);
    box(table,13,30,718,1,edge);
    for(unsigned i=0;i<RadioSensors::maxRows;++i) {
        auto &cells=sensorLabels_[i];
        cells.row=box(sensorsScroll_,3,48*int(i),721,46,i%2?surface:raised,4);
        lv_obj_add_flag(cells.row,LV_OBJ_FLAG_HIDDEN);
        cells.name=label(cells.row,"",10,4,319,&lv_font_montserrat_16);
        cells.description=label(cells.row,"",10,24,319,&lv_font_montserrat_14,muted);
        cells.reading=label(cells.row,"",342,12,217,&lv_font_montserrat_14);
        lv_label_set_long_mode(cells.reading,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(cells.reading,19);
        cells.age=label(cells.row,"",568,4,145,&lv_font_montserrat_16);
        cells.heard=label(cells.row,"",568,24,145,&lv_font_montserrat_14,muted);
    }
}

void DesktopUi::refreshSensors() {
    const auto &feed=model_->sensors;
    char line[100];
    if(!feed.configured) std::snprintf(line,sizeof(line),"Tower sensor feed not configured");
    else if(!model_->network.connected) std::snprintf(line,sizeof(line),"Desk Wi-Fi offline");
    else if(!feed.received || !feed.checked) std::snprintf(line,sizeof(line),"Waiting for the tower archive");
    else if(!feed.count) std::snprintf(line,sizeof(line),"No recent sensor packets in the archive");
    else if(uint32_t(model_->now-feed.at)>30000) std::snprintf(line,sizeof(line),"Tower feed delayed | Last known readings");
    else if(feed.total>feed.count) std::snprintf(line,sizeof(line),"Showing %u of %u sensors",feed.count,feed.total);
    else std::snprintf(line,sizeof(line),"%u %s from the tower",feed.count,feed.count==1?"sensor":"sensors");
    text(sensorsStatus_,line);
    const unsigned elapsed=uint32_t(model_->now-feed.at)/1000;
    for(unsigned i=0;i<RadioSensors::maxRows;++i) {
        const auto &cells=sensorLabels_[i];
        lv_obj_set_flag(cells.row,LV_OBJ_FLAG_HIDDEN,i>=feed.count);
        if(i>=feed.count) continue;
        const auto &sensor=feed.rows[i];
        text(cells.name,sensor.name);text(cells.description,sensor.description);text(cells.reading,sensor.reading);
        const auto color=lv_color_hex(sensor.kind==RadioSensorKind::Soil?amber:sensor.kind==RadioSensorKind::Weather?toxic:foreground);
        if(!lv_color_eq(lv_obj_get_style_text_color(cells.name,LV_PART_MAIN),color)) lv_obj_set_style_text_color(cells.name,color,0);
        const unsigned age=sensor.age+elapsed;
        if(age<60) std::snprintf(line,sizeof(line),"Just heard");
        else if(age<3600) std::snprintf(line,sizeof(line),"%u min ago",age/60);
        else if(age<86400) std::snprintf(line,sizeof(line),"%u h %u m ago",age/3600,age/60%60);
        else std::snprintf(line,sizeof(line),"%u d %u h ago",age/86400,age/3600%24);
        text(cells.age,line);
        const std::time_t when=sensor.heard;
        const auto *local=std::localtime(&when);
        if(!local || !std::strftime(line,sizeof(line),"%b %d, %I:%M %p",local)) line[0]=0;
        text(cells.heard,line);
    }
}
void DesktopUi::buildAircraft() {
    aircraftPage_=box(root_,0,72,800,326,background);
    lv_obj_add_flag(aircraftPage_,LV_OBJ_FLAG_HIDDEN);
    label(aircraftPage_,"Nearby aircraft",455,10,312,&lv_font_montserrat_24);
    aircraftStatus_=label(aircraftPage_,"",455,42,312,&lv_font_montserrat_14,ice);
    auto *radar=box(aircraftPage_,28,8,408,309,visor,8);outline(radar,edge);
    box(radar,radarX-radarRadius,radarY,2*radarRadius,1,edge);
    box(radar,radarX,radarY-radarRadius,1,2*radarRadius,edge);
    for(auto &ring:aircraftRings_) {
        ring=box(radar,0,0,1,1,visor,LV_RADIUS_CIRCLE);
        lv_obj_set_style_bg_opa(ring,LV_OPA_TRANSP,0);
        outline(ring,edge);
    }
    box(radar,13,275,radarRadius+1,1,muted);
    box(radar,13,272,1,7,muted);
    label(radar,"0",11,282,19,&lv_font_montserrat_14,muted);
    for(unsigned i=0;i<3;++i) {
        aircraftScaleTicks_[i]=box(radar,0,272,1,7,muted);
        aircraftRingLabels_[i]=label(radar,"",0,282,59,&lv_font_montserrat_14,muted);
    }
    radarHome(radar,radarX,radarY);
    label(radar,"N",radarX-6,6,20,&lv_font_montserrat_16,ice);
    label(radar,"S",radarX-6,282,20,&lv_font_montserrat_16,muted);
    label(radar,"W",55,radarY-10,20,&lv_font_montserrat_16,muted);
    label(radar,"E",341,radarY-10,20,&lv_font_montserrat_16,muted);
    auto *range=button(radar,"Auto 30 NM",11,11,118,UiAction::AircraftRange);
    lv_obj_set_height(range,40);
    aircraftRange_=lv_obj_get_child(range,0);
    lv_obj_set_style_text_font(aircraftRange_,&lv_font_montserrat_14,0);

    auto *list=aircraftList_=box(aircraftPage_,448,66,324,212,surface,8);outline(list,edge);
    label(list,"Aircraft",33,7,95,&lv_font_montserrat_14,muted);
    label(list,"Alt. (ft)",133,7,76,&lv_font_montserrat_14,muted);
    label(list,"Range / dir.",210,7,110,&lv_font_montserrat_14,muted);
    for(unsigned i=0;i<AircraftFeed::maxTracks;++i) {
        char number[4];std::snprintf(number,sizeof(number),"%u",i+1);
        auto *marker=aircraftMarkers_[i]=box(radar,0,0,40,25,visor);
        lv_obj_set_style_bg_opa(marker,LV_OPA_TRANSP,0);
        lv_obj_set_style_text_color(marker,lv_color_hex(muted),0);
        lv_obj_set_style_outline_color(marker,lv_color_hex(ice),0);
        lv_obj_add_event_cb(marker,drawAircraftIcon,LV_EVENT_DRAW_MAIN,&aircraftIcons_[i]);
        label(marker,number,24,5,14,&lv_font_montserrat_14,muted);
        lv_obj_add_flag(marker,LV_OBJ_FLAG_HIDDEN);

        auto *row=aircraftRows_[i]=box(list,6,26+23*int(i),312,22,i%2?surface:raised,3);
        label(row,number,6,2,19,&lv_font_montserrat_14,muted);
        aircraftIds_[i]=label(row,"",27,2,97,&lv_font_montserrat_16);
        aircraftAltitudes_[i]=label(row,"",127,2,76,&lv_font_montserrat_14,muted);
        aircraftPositions_[i]=label(row,"",204,2,103,&lv_font_montserrat_14);
        lv_obj_add_flag(row,LV_OBJ_FLAG_HIDDEN);
        for(auto *target:{marker,row}) {
            lv_obj_add_flag(target,LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(target,flightTapped,LV_EVENT_PRESSED,this);
            lv_obj_add_event_cb(target,flightTapped,LV_EVENT_CLICKED,this);
        }
    }
    for(unsigned i=0;i<=std::size(altitudeBands);++i) {
        const int x=455+105*int(i%3),y=283+20*int(i/3);
        const bool known=i<std::size(altitudeBands);
        box(aircraftPage_,x,y+5,7,7,known?altitudeBands[i].color:muted,LV_RADIUS_CIRCLE);
        label(aircraftPage_,known?altitudeBands[i].caption:"Unknown",x+11,y,94,&lv_font_montserrat_14);
    }
    // Draw the nearest tracks last so they remain visible when markers overlap.
    for(unsigned n=AircraftFeed::maxTracks;n>0;--n) lv_obj_move_foreground(aircraftMarkers_[n-1]);

    flightPanel_=box(aircraftPage_,448,66,324,251,surface,8);outline(flightPanel_,edge);
    flightTitle_=label(flightPanel_,"",13,12,210,&lv_font_montserrat_24);
    auto *back=button(flightPanel_,"List",234,10,77,UiAction::AircraftDetailsBack);
    lv_obj_set_height(back,41);
    flightId_=label(flightPanel_,"",13,49,293,&lv_font_montserrat_14,muted);
    flightStats_=label(flightPanel_,"",13,68,293,&lv_font_montserrat_14);
    flightCarrier_=label(flightPanel_,"",13,87,293,&lv_font_montserrat_14,muted);
    lv_label_set_long_mode(flightCarrier_,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(flightCarrier_,19);
    flightMotion_=label(flightPanel_,"",13,107,293,&lv_font_montserrat_14,ice);
    flightHeading_=label(flightPanel_,"",13,126,293,&lv_font_montserrat_14,muted);
    box(flightPanel_,12,149,300,1,edge);
    flightAirports_=box(flightPanel_,12,156,300,71,surface);
    for(unsigned i=0;i<2;++i) {
        const int y=35*int(i);
        label(flightAirports_,i==0?"From":"To",0,y,64,&lv_font_montserrat_14,muted);
        flightCodes_[i]=label(flightAirports_,"",61,y+1,70,&lv_font_montserrat_24,ice);
        flightPlaces_[i]=label(flightAirports_,"",138,y+5,160,&lv_font_montserrat_16);
        lv_label_set_long_mode(flightPlaces_[i],LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(flightPlaces_[i],20);
    }
    flightNotice_=label(flightPanel_,"",13,228,295,&lv_font_montserrat_14,muted);
    lv_obj_add_flag(flightPanel_,LV_OBJ_FLAG_HIDDEN);
}

void DesktopUi::flightTapped(lv_event_t *event) {
    auto &ui=*static_cast<DesktopUi*>(lv_event_get_user_data(event));
    if(!ui.aircraftOpen()) return;
    auto *target=lv_event_get_current_target_obj(event);
    for(unsigned i=0;i<AircraftFeed::maxTracks;++i) {
        if(target!=ui.aircraftMarkers_[i] && target!=ui.aircraftRows_[i]) continue;
        if(lv_event_get_code(event)==LV_EVENT_PRESSED) {
            ui.pressedAircraft_=ui.shownAircraft_[i];ui.pressedAircraftControl_=target;
            return;
        }
        const auto track=ui.pressedAircraftControl_==target?ui.pressedAircraft_:ui.shownAircraft_[i];
        ui.pressedAircraftControl_=nullptr;
        if(!track.id[0]) return;
        auto &detail=ui.model_->selectedAircraft;
        detail.open=true;++detail.sequence;detail.track=track;detail.route=AircraftRoute{};
        if(!track.address[0] || !track.callsign[0]) detail.route.state=RouteState::Missing;
        ui.poked_=true;ui.aircraftRefresh_=UINT32_MAX;
        return;
    }
}

void DesktopUi::closeFlight() {
    auto &detail=model_->selectedAircraft;
    if(detail.open) {detail.open=false;++detail.sequence;}
    pressedAircraftControl_=nullptr;
    lv_obj_add_flag(flightPanel_,LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(aircraftList_,LV_OBJ_FLAG_HIDDEN);
    aircraftRefresh_=UINT32_MAX;
}

void DesktopUi::refreshFlight(bool live) {
    auto &detail=model_->selectedAircraft;
    lv_obj_set_flag(flightPanel_,LV_OBJ_FLAG_HIDDEN,!detail.open);
    lv_obj_set_flag(aircraftList_,LV_OBJ_FLAG_HIDDEN,detail.open);
    if(!detail.open) return;
    bool current=false;
    for(unsigned i=0;live && i<model_->aircraft.count;++i) {
        const auto &track=model_->aircraft.tracks[i];
        if(std::strcmp(track.id,detail.track.id)==0 && std::strcmp(track.address,detail.track.address)==0) {
            detail.track=track;current=true;break;
        }
    }
    const auto &track=detail.track;
    const auto &route=detail.route;
    const bool ready=route.state==RouteState::Ready;
    text(flightTitle_,ready?route.flight:track.id);
    char line[108];
    if(track.callsign[0]) std::snprintf(line,sizeof(line),"Callsign %s",track.callsign);
    else if(track.address[0]) std::snprintf(line,sizeof(line),"Aircraft ID %s",track.address);
    else std::snprintf(line,sizeof(line),"Aircraft %s",track.id);
    text(flightId_,line);
    char height[24];
    if(track.hasAltitude) std::snprintf(height,sizeof(height),"%d ft",track.altitude);
    else std::snprintf(height,sizeof(height),"Altitude unknown");
    std::snprintf(line,sizeof(line),"%s%s  |  %.1f NM from home",current?"":"Last seen  |  ",height,double(track.distance));
    text(flightStats_,line);
    text(flightCarrier_,ready?route.carrier:"");
    char speed[32],course[32];
    if(track.groundSpeed>=0) {
        constexpr double milesPerNauticalMile=1852.0/1609.344;
        const long mph=std::lround(track.groundSpeed*milesPerNauticalMile);
        std::snprintf(speed,sizeof(speed),"Ground speed %ld mph",mph);
    } else std::snprintf(speed,sizeof(speed),"Ground speed unknown");
    if(track.icon.course>=0) std::snprintf(course,sizeof(course),"Track %03d° %s",track.icon.course,compassDirection(track.icon.course));
    else std::snprintf(course,sizeof(course),"Track unknown");
    std::snprintf(line,sizeof(line),"%s  |  %s",speed,course);text(flightMotion_,line);
    if(track.heading>=0) std::snprintf(line,sizeof(line),"Heading %03d° %s",track.heading,track.magneticHeading?"magnetic":"true");
    else std::snprintf(line,sizeof(line),"Heading unavailable");
    text(flightHeading_,line);
    lv_obj_set_flag(flightAirports_,LV_OBJ_FLAG_HIDDEN,!ready);
    lv_obj_set_y(flightNotice_,ready?228:161);
    if(ready) {
        text(flightCodes_[0],route.origin.code);text(flightPlaces_[0],route.origin.place);
        text(flightCodes_[1],route.destination.code);text(flightPlaces_[1],route.destination.place);
        text(flightNotice_,"Usual route from ADSBDB");
    } else {
        const char *notice="Looking up the route...";
        if(route.state==RouteState::Missing) notice=track.callsign[0]?"No route found for this callsign.":"No callsign was broadcast.";
        else if(route.state==RouteState::Stale) notice="The live track has expired.";
        else if(route.state==RouteState::Unavailable) notice="Route service unavailable.\nTap the aircraft to retry.";
        else if(!model_->network.connected) notice="Route lookup needs desk Wi-Fi.";
        text(flightNotice_,notice);
    }
}
void DesktopUi::setAircraftScale(unsigned range) {
    const unsigned spacing=range>=15?range/15*5:std::max(1u,range/3);
    const unsigned rings[]={spacing,spacing*2,range};
    for(unsigned i=0;i<3;++i) {
        const bool visible=i==2 || rings[i]<range;
        lv_obj_set_flag(aircraftRings_[i],LV_OBJ_FLAG_HIDDEN,!visible);
        lv_obj_set_flag(aircraftScaleTicks_[i],LV_OBJ_FLAG_HIDDEN,!visible);
        lv_obj_set_flag(aircraftRingLabels_[i],LV_OBJ_FLAG_HIDDEN,!visible);
        if(!visible) continue;
        const int radius=int((radarRadius*rings[i]+range/2)/range);
        lv_obj_set_pos(aircraftRings_[i],radarX-radius,radarY-radius);
        lv_obj_set_size(aircraftRings_[i],2*radius+1,2*radius+1);
        lv_obj_set_x(aircraftScaleTicks_[i],13+radius);
        lv_obj_set_x(aircraftRingLabels_[i],10+radius);
        char caption[12];std::snprintf(caption,sizeof(caption),i==2?"%u NM":"%u",rings[i]);text(aircraftRingLabels_[i],caption);
    }
    aircraftScale_=range;
}
void DesktopUi::refreshAircraft() {
    const auto &m=*model_;
    const auto &feed=m.aircraft;
    const bool fresh=feed.fresh(m.now,m.network.connected);
    const bool live=fresh && feed.state==AircraftState::Live;
    unsigned range=std::min(aircraftManualRange_,feed.range);
    if(!range) {
        range=feed.range;
        if(live && feed.count) {
            float farthest=0;
            for(unsigned i=0;i<feed.count;++i) farthest=std::max(farthest,feed.tracks[i].distance);
            for(unsigned step:{2u,3u,5u,10u,15u,20u,30u,40u,60u}) {
                if(step>=farthest && step<range) {range=step;break;}
            }
            // Leave some room before zooming in so a plane crossing a ring does not flip the scale repeatedly.
            if(aircraftTrackScale_ && range<aircraftScale_ && range*2>=aircraftScale_ &&
                    aircraftScale_<=feed.range && farthest>range*0.85f)
                range=aircraftScale_;
        } else if(aircraftScale_) range=std::min(aircraftScale_,feed.range);
    }
    aircraftTrackScale_=live && feed.count && !aircraftManualRange_;
    if(range!=aircraftScale_) setAircraftScale(range);
    unsigned displayed=0;
    for(unsigned i=0;live && i<feed.count;++i) if(feed.tracks[i].distance<=range) ++displayed;
    char line[96];
    const char *status=nullptr;
    if(!feed.configured) status="Aircraft feed not configured";
    else if(!m.network.connected) status="Desk Wi-Fi offline";
    else if(!feed.received) status=feed.attempted?"Orange Pi feed unreachable":"Waiting for the Orange Pi feed";
    else if(!fresh || feed.state==AircraftState::Stale) status="Aircraft feed is stale";
    else if(feed.state==AircraftState::Starting) status="Waiting for the Orange Pi radio";
    else if(feed.state==AircraftState::Busy) status="Orange Pi radio is busy";
    else if(feed.state==AircraftState::NoLocation) status="Receiver location needed";
    else if(feed.state==AircraftState::Unavailable) status="Receiver data unavailable";
    else if(!displayed) status="Live | No aircraft in this range";
    else {
        if(feed.total>displayed) std::snprintf(line,sizeof(line),"Live | Showing %u of %u aircraft",displayed,feed.total);
        else std::snprintf(line,sizeof(line),"Live | %u aircraft in range",displayed);
        status=line;
    }
    text(aircraftStatus_,status);
    std::snprintf(line,sizeof(line),aircraftManualRange_?"%u NM range":"Auto %u NM",range);text(aircraftRange_,line);
    unsigned source=0;
    for(unsigned i=0;i<AircraftFeed::maxTracks;++i) {
        while(live && source<feed.count && feed.tracks[source].distance>range) ++source;
        const bool visible=live && source<feed.count;
        lv_obj_set_flag(aircraftMarkers_[i],LV_OBJ_FLAG_HIDDEN,!visible);
        lv_obj_set_flag(aircraftRows_[i],LV_OBJ_FLAG_HIDDEN,!visible);
        if(!visible) {shownAircraft_[i]=AircraftTrack{};continue;}
        const auto &track=feed.tracks[source++];
        shownAircraft_[i]=track;
        const float angle=track.bearing*0.01745329252f;
        const float radius=track.distance*radarRadius/range;
        auto *marker=aircraftMarkers_[i];
        lv_obj_set_pos(marker,radarX-12+int(std::lround(std::sin(angle)*radius)),
                              radarY-12-int(std::lround(std::cos(angle)*radius)));
        const auto &detail=m.selectedAircraft;
        const int border=detail.open && std::strcmp(track.id,detail.track.id)==0 &&
            std::strcmp(track.address,detail.track.address)==0?1:0;
        if(lv_obj_get_style_outline_width(marker,LV_PART_MAIN)!=border)
            lv_obj_set_style_outline_width(marker,border,0);
        auto &icon=aircraftIcons_[i];
        const auto ink=lv_color_hex(altitudeInk(track));
        if(!lv_color_eq(lv_obj_get_style_text_color(marker,LV_PART_MAIN),ink)) {
            lv_obj_set_style_text_color(marker,ink,0);
            lv_obj_set_style_text_color(lv_obj_get_child(marker,0),ink,0);
            lv_obj_set_style_text_color(lv_obj_get_child(aircraftRows_[i],0),ink,0);
            lv_obj_set_style_text_color(aircraftAltitudes_[i],ink,0);
        }
        if(icon.kind!=track.icon.kind || icon.course!=track.icon.course) {
            icon=track.icon;lv_obj_invalidate(marker);
        }
        text(aircraftIds_[i],track.id);
        if(track.hasAltitude) std::snprintf(line,sizeof(line),"%d ft",track.altitude);
        else std::snprintf(line,sizeof(line),"--");
        text(aircraftAltitudes_[i],line);
        std::snprintf(line,sizeof(line),"%.1f NM %s",double(track.distance),compassDirection(track.bearing));
        text(aircraftPositions_[i],line);
    }
    refreshFlight(live);
}
// Home glance: rig badge and chest LEDs (the first twelve critical hosts).
void DesktopUi::refreshLab() {
    const auto &lab=model_->lab;
    const bool fresh=lab.fresh(model_->now,model_->network.connected);
    char line[40];
    if(!lab.received) std::snprintf(line,sizeof(line),"LAB / WAITING");
    else if(!fresh) std::snprintf(line,sizeof(line),"LAB / STALE");
    else if(lab.down) std::snprintf(line,sizeof(line),"LAB / %u DOWN",lab.down);
    else if(lab.warn) std::snprintf(line,sizeof(line),"LAB / %u DEGRADED",lab.warn);
    else std::snprintf(line,sizeof(line),"LAB %u/%u",lab.up,lab.total);
    text(labBadge_,line);
    const auto badge=lv_color_hex(!fresh?muted:lab.down?alert:lab.warn?amber:toxic);
    if(!lv_color_eq(lv_obj_get_style_text_color(labBadge_,LV_PART_MAIN),badge)) lv_obj_set_style_text_color(labBadge_,badge,0);
    unsigned led=0;
    for(unsigned i=0;i<lab.hostCount && led<12;++i) {
        const auto &h=lab.hosts[i];
        if(!h.critical) continue;
        const uint32_t color=!fresh?muted:h.state==HostState::Up?toxic:h.state==HostState::Warn?amber:
            h.state==HostState::Down?alert:h.state==HostState::Asleep?dim:muted;
        if(lv_obj_has_flag(labLeds_[led],LV_OBJ_FLAG_HIDDEN)) lv_obj_remove_flag(labLeds_[led],LV_OBJ_FLAG_HIDDEN);
        fill(labLeds_[led++],color);
    }
    for(;led<12;++led) {
        if(lv_obj_has_flag(labLeds_[led],LV_OBJ_FLAG_HIDDEN)!=lab.received) lv_obj_set_flag(labLeds_[led],LV_OBJ_FLAG_HIDDEN,lab.received);
        fill(labLeds_[led],muted);
    }
}
void DesktopUi::buildPilot() {
    constexpr uint32_t glass=0x15282E,white=0xF5FCFA,cyan=0x9CEDCF;
    cockpit_=box(root_,0,0,800,480,0x101C20);
    lv_obj_add_flag(cockpit_,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(cockpit_,LV_OBJ_FLAG_CLICKABLE);
    video_=lv_image_create(cockpit_);
    lv_obj_set_size(video_,800,480);lv_image_set_inner_align(video_,LV_IMAGE_ALIGN_COVER);
    auto *status=box(cockpit_,16,16,231,89,glass,13);
    lv_obj_set_style_bg_opa(status,LV_OPA_70,0);
    feedLabel_=label(status,"CAMERA OFFLINE",14,9,205,&lv_font_montserrat_14,cyan);
    driveLabel_=label(status,"Waiting for robot",14,31,208,&lv_font_montserrat_16,white);
    mastLabel_=label(status,"Mast off",14,57,208,&lv_font_montserrat_14,cyan);
    for(int side=0;side<2;++side) {
        auto *stick=sticks_[side]=box(cockpit_,side?642:16,318,142,148,glass,32);
        lv_obj_set_style_bg_opa(stick,LV_OPA_50,0);
        lv_obj_set_style_border_width(stick,2,0);
        lv_obj_set_style_border_color(stick,lv_color_hex(white),0);
        lv_obj_set_style_border_opa(stick,LV_OPA_60,0);
        for(int y:{22,46,70,94}) {
            box(stick,38,y,9,2,white,1);box(stick,95,y,9,2,white,1);
        }
        thumbs_[side]=box(stick,49,36,44,44,cyan,LV_RADIUS_CIRCLE);
        lv_obj_set_style_bg_opa(thumbs_[side],LV_OPA_60,0);
        lv_obj_set_style_border_width(thumbs_[side],2,0);
        lv_obj_set_style_border_color(thumbs_[side],lv_color_hex(white),0);
        auto *caption=stickLabels_[side]=label(stick,side?"DRIVE":"MAST",0,119,142,&lv_font_montserrat_14,white);
        lv_obj_set_style_text_align(caption,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_add_flag(stick,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(stick,LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_add_event_cb(stick,stickEvent,LV_EVENT_ALL,this);
    }
    auto *bar=box(cockpit_,177,404,446,62,glass,16);
    lv_obj_set_style_bg_opa(bar,LV_OPA_60,0);
    auto control=[&](lv_obj_t *parent,const char *caption,int x,int width,UiAction action,uint32_t color) {
        auto *b=button(parent,caption,x,8,width,action);
        lv_obj_set_style_bg_color(b,lv_color_hex(color),0);lv_obj_set_style_bg_opa(b,LV_OPA_70,0);
        lv_obj_set_style_text_color(lv_obj_get_child(b,0),lv_color_hex(white),0);
        lv_obj_set_style_bg_opa(b,LV_OPA_30,LV_STATE_DISABLED);
        lv_obj_set_style_text_opa(lv_obj_get_child(b,0),LV_OPA_COVER,0);
        return b;
    };
    control(bar,"Arm",8,92,UiAction::PilotArm,0x277464);
    auto *stop=control(bar,"STOP",108,110,UiAction::PilotStop,0xBC493D);
    lv_obj_remove_event_cb(stop,clicked);
    lv_obj_add_event_cb(stop,clicked,LV_EVENT_PRESSED,this);
    control(bar,"25%",226,105,UiAction::PilotPower,0x344C55);
    control(bar,"Exit",339,99,UiAction::PilotExit,0x344C55);
    auto *aim=box(cockpit_,531,16,253,62,glass,16);
    lv_obj_set_style_bg_opa(aim,LV_OPA_60,0);
    control(aim,"Arm mast",8,111,UiAction::PilotMast,0x277464);
    control(aim,"Tank mode",127,118,UiAction::PilotMode,0x344C55);
}
void DesktopUi::resetSticks() {
    for(int i=0;i<2;++i) {axes_[i]=turn_[i]=0;fingers_[i]=nullptr;lv_obj_set_pos(thumbs_[i],49,36);}
}
void DesktopUi::stickEvent(lv_event_t *event) {
    auto code=lv_event_get_code(event);
    if(code!=LV_EVENT_PRESSED && code!=LV_EVENT_PRESSING && code!=LV_EVENT_RELEASED && code!=LV_EVENT_PRESS_LOST) return;
    auto *ui=static_cast<DesktopUi*>(lv_event_get_user_data(event));
    if(!ui->piloting_) return;
    auto *target=static_cast<lv_obj_t*>(lv_event_get_target(event));
    int side=target==ui->sticks_[1];
    const bool mastStick=!side && !ui->tankMode_;
    if(mastStick?!ui->mastArmed_:!ui->driving_) return;
    auto *finger=lv_event_get_indev(event);
    if(!finger) return;
    if(code==LV_EVENT_PRESSED && !ui->fingers_[side]) {
        ui->fingers_[side]=finger;
        if(mastStick) lv_indev_get_point(finger,&ui->mastTouchOrigin_);
    }
    if(ui->fingers_[side]!=finger) return;
    ui->stickAt_[side]=lv_tick_get();
    int vertical=0,horizontal=0;
    if(code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST) ui->fingers_[side]=nullptr;
    else {
        lv_point_t point;lv_indev_get_point(finger,&point);
        if(mastStick) {
            vertical=std::clamp(int(ui->mastTouchOrigin_.y-point.y),-42,42);
            horizontal=std::clamp(int(point.x-ui->mastTouchOrigin_.x),-42,42);
        } else {
            lv_area_t bounds;lv_obj_get_coords(target,&bounds);
            vertical=std::clamp(int(bounds.y1+60-point.y),-42,42);
            if(!ui->tankMode_) horizontal=std::clamp(int(point.x-bounds.x1-71),-42,42);
        }
    }
    const auto axis=[](int travel){return (travel<0?-1:1)*std::max(0,std::abs(travel)-5)*100/37;};
    ui->axes_[side]=axis(vertical);ui->turn_[side]=axis(horizontal);
    lv_obj_set_pos(ui->thumbs_[side],49+horizontal,36-vertical);
}
void DesktopUi::refreshPilot() {
    for(int i=0;i<2;++i) {
        if(fingers_[i] && lv_tick_elaps(stickAt_[i])>=250) {
            resetSticks();
            if(pilot_) pilot_->stop();
            break;
        }
    }
    int left=axes_[0],right=axes_[1];
    if(!tankMode_) mixStick(turn_[1],axes_[1],left,right);
    if(pilot_) pilot_->aim(tankMode_?0:turn_[0],tankMode_?0:axes_[0]);
    PilotView view=pilot_?pilot_->update(left,right,power_):PilotView{};
    if((!view.driving && driving_) || (!view.mastArmed && mastArmed_)) resetSticks();
    driving_=view.driving;
    mastArmed_=view.mastArmed;
    if(view.live && view.pixels) {
        if(view.frame!=frame_ || lv_obj_has_flag(video_,LV_OBJ_FLAG_HIDDEN)) {
            lv_image_cache_drop(&picture_);
            picture_.header.magic=LV_IMAGE_HEADER_MAGIC;picture_.header.cf=LV_COLOR_FORMAT_RGB565;
            picture_.header.w=view.width;picture_.header.h=view.height;picture_.header.stride=view.stride;
            picture_.data=view.pixels;picture_.data_size=view.stride*view.height;
            lv_image_set_src(video_,&picture_);lv_obj_invalidate(video_);frame_=view.frame;
        }
        lv_obj_remove_flag(video_,LV_OBJ_FLAG_HIDDEN);
    } else lv_obj_add_flag(video_,LV_OBJ_FLAG_HIDDEN);
    text(feedLabel_,view.live?"LIVE CAMERA":"CAMERA OFFLINE");text(driveLabel_,view.status);
    text(mastLabel_,view.mastStatus);
    text(stickLabels_[0],tankMode_?"LEFT TRACK":"MAST");
    text(stickLabels_[1],tankMode_?"RIGHT TRACK":"DRIVE");
    auto *mode=buttons_[static_cast<unsigned>(UiAction::PilotMode)];
    text(lv_obj_get_child(mode,0),tankMode_?"Drive + mast":"Tank mode");
    auto *mast=buttons_[static_cast<unsigned>(UiAction::PilotMast)];
    text(lv_obj_get_child(mast,0),mastArmed_?"Mast off":"Arm mast");
    lv_obj_set_state(mast,LV_STATE_DISABLED,tankMode_ || !view.mastReady);
    auto *arm=buttons_[static_cast<unsigned>(UiAction::PilotArm)];
    lv_obj_set_state(arm,LV_STATE_DISABLED,!view.ready);
    auto *power=buttons_[static_cast<unsigned>(UiAction::PilotPower)];
    char value[12];std::snprintf(value,sizeof(value),"%d%%",power_);text(lv_obj_get_child(power,0),value);
    lv_obj_set_state(power,LV_STATE_DISABLED,axes_[0] || axes_[1] || turn_[1]);
}
void DesktopUi::perform(UiAction action) {
    auto &m=*model_;
    auto page=[this](lv_obj_t *target){showPage(target);};
    if(piloting_ && action<UiAction::Pilot) return;
    switch(action) {
    case UiAction::Pilot:
        if(piloting_) break;
        if(assistant_ && m.session.busy()) assistant_->stop();
        piloting_=true;driving_=false;tankMode_=false;mastArmed_=false;power_=25;frame_=0;resetSticks();
        if(pilot_) pilot_->open(true);
        lv_obj_remove_flag(cockpit_,LV_OBJ_FLAG_HIDDEN);break;
    case UiAction::PilotExit:
        piloting_=false;driving_=false;resetSticks();
        if(pilot_) pilot_->open(false);
        lv_obj_add_flag(cockpit_,LV_OBJ_FLAG_HIDDEN);break;
    case UiAction::PilotArm:if(piloting_ && pilot_) pilot_->arm();break;
    case UiAction::PilotStop:if(piloting_ && pilot_) pilot_->stop();resetSticks();break;
    case UiAction::PilotPower:if(piloting_ && !axes_[0] && !axes_[1] && !turn_[1]) power_=power_==100?25:power_+25;break;
    case UiAction::PilotMode:
        if(piloting_) {if(pilot_) pilot_->stop();tankMode_=!tankMode_;resetSticks();}
        break;
    case UiAction::PilotMast:if(piloting_ && !tankMode_ && pilot_) pilot_->armMast();break;
    case UiAction::Home:page(home_);break;
    case UiAction::Tools:page(tools_);break;
    case UiAction::Sensors:
        sensorsRefresh_=UINT32_MAX;lv_obj_scroll_to_y(sensorsScroll_,0,LV_ANIM_OFF);page(sensorsPage_);break;
    case UiAction::Timers:labCmd_.close();system_.close();page(timerPage_);break;
    case UiAction::Aircraft:
        labCmd_.close();system_.close();lv_obj_add_flag(keyboardPanel_,LV_OBJ_FLAG_HIDDEN);
        closeFlight();
        if(page_!=aircraftPage_) aircraftTrackScale_=false;
        poked_=true;aircraftRefresh_=UINT32_MAX;page(aircraftPage_);break;
    case UiAction::AircraftRange:
        if(!aircraftManualRange_) aircraftManualRange_=std::min(5u,m.aircraft.range);
        else if(aircraftManualRange_>=m.aircraft.range) {aircraftManualRange_=0;aircraftScale_=0;}
        else aircraftManualRange_=std::min(aircraftManualRange_<10?10u:aircraftManualRange_<15?15u:m.aircraft.range,m.aircraft.range);
        aircraftRefresh_=UINT32_MAX;break;
    case UiAction::AircraftDetailsBack:closeFlight();break;
    case UiAction::Settings:page(settings_);break;
    case UiAction::Lab:labCmd_.tick(m.lab,m.now,m.network.connected);labCmd_.open();break;
    case UiAction::Arcade:page(arcadePage_);break;
    case UiAction::Radio:labCmd_.close();system_.close();page(radioPage_);break;
    case UiAction::Cameras:
        labCmd_.close();system_.close();lv_obj_add_flag(keyboardPanel_,LV_OBJ_FLAG_HIDDEN);page(cameraPage_);break;
    case UiAction::CameraFullscreen:
        if(camerasOpen() && (ringLive_ || ringFullscreen_)) setRingFullscreen(!ringFullscreen_);
        break;
    case UiAction::CameraMode:ringRotate_=!ringRotate_;ringPhaseAt_=m.now;break;
    case UiAction::CameraPrev:case UiAction::CameraNext:case UiAction::CameraRetry:
        if(ring_ && camerasOpen()) {
            const auto view=ring_->view();
            if(action==UiAction::CameraRetry && view.selected<0) ring_->open(true);
            else if(view.selected>=0 && view.count) {
                const unsigned offset=action==UiAction::CameraPrev?view.count-1:action==UiAction::CameraNext?1:0;
                ring_->select((unsigned(view.selected)+offset)%view.count);
            }
        }
        break;
    case UiAction::Talk:if(assistant_) assistant_->talk();else m.say("Voice isn't available in this preview. Type a command or use Tools.");break;
    // Stop also silences desk alerts. A future alarm stays scheduled.
    case UiAction::Stop:if(assistant_) assistant_->stop();else m.session.stop();m.preview=false;m.dismissDeskAlert();m.character.set(Expression::Idle,m.now);break;
    case UiAction::Preview:if(assistant_) assistant_->stop();previewIndex_=(previewIndex_+1)%7;m.preview=true;m.character.set(static_cast<Expression>(previewIndex_),m.now);m.say("Expression preview only. No audio is being recorded or played.");page(home_);break;
    case UiAction::NewTimer:editClock(ClockEdit::NewTimer);break;
    case UiAction::EditTimer:editClock(ClockEdit::Timer);break;
    case UiAction::ClockBack:editClock(ClockEdit::None);break;
    case UiAction::ClockSave:if(clockMode_!=ClockEdit::None) saveClock();break;
    case UiAction::TimerRow0:case UiAction::TimerRow1:case UiAction::TimerRow2:case UiAction::TimerRow3:
        m.timers.selected=unsigned(action)-unsigned(UiAction::TimerRow0);break;
    case UiAction::Pause:if(m.timers.current().state==FocusTimer::Running) m.command("pause timer",false);else m.command("resume timer",false);break;
    case UiAction::Cancel:m.command("cancel timer",false);break;
    case UiAction::AlarmSet:if(m.alarm.ringing) m.command("snooze alarm",false);else editClock(ClockEdit::Alarm);break;
    case UiAction::AlarmCancel:m.command(m.alarm.ringing?"dismiss alarm":"cancel alarm",false);break;
    case UiAction::Watch:m.command(m.stopwatch.running?"pause stopwatch":"start stopwatch",false);break;
    case UiAction::ResetWatch:m.command("reset stopwatch",false);break;
    case UiAction::Type:lv_obj_remove_flag(keyboardPanel_,LV_OBJ_FLAG_HIDDEN);lv_obj_add_state(input_,LV_STATE_FOCUSED);break;
    case UiAction::Submit:if(assistant_) assistant_->text(lv_textarea_get_text(input_));else if(!m.command(lv_textarea_get_text(input_))) m.say("The assistant isn't connected in this preview.");lv_textarea_set_text(input_,"");lv_obj_add_flag(keyboardPanel_,LV_OBJ_FLAG_HIDDEN);page(home_);break;
    case UiAction::CloseKeyboard:lv_obj_add_flag(keyboardPanel_,LV_OBJ_FLAG_HIDDEN);break;
    case UiAction::Microphone:if(assistant_) assistant_->toggleMicrophone();else m.session.microphoneEnabled=!m.session.microphoneEnabled;break;
    case UiAction::Speaker:if(assistant_) assistant_->toggleSpeaker();else m.session.speakerMuted=!m.session.speakerMuted;break;
    case UiAction::VolumeDown:case UiAction::VolumeUp:{
        const int level=std::clamp(m.speakerVolume+(action==UiAction::VolumeUp?10:-10),minSpeakerVolume,maxSpeakerVolume);
        if(assistant_) assistant_->setSpeakerVolume(level);else m.speakerVolume=level;
        break;
    }
    case UiAction::BrightnessDown:case UiAction::BrightnessUp:{
        const int level=std::clamp(m.brightness+(action==UiAction::BrightnessUp?10:-10),minBrightness,maxBrightness);
        if(assistant_) assistant_->setBrightness(level);else m.brightness=level;
        break;
    }
    case UiAction::WakeWord:if(assistant_) assistant_->toggleWakeWord();else m.wakeWord=!m.wakeWord;break;
    case UiAction::System:system_.open();break;
    case UiAction::Nap:forceNap_=true;break;
    case UiAction::SpeakerTest:case UiAction::MicrophoneTest:if(assistant_) assistant_->audioTest(action==UiAction::MicrophoneTest);else m.say("Audio checks need the physical board.");page(home_);break;
    default:break;
    }
}
void DesktopUi::showPage(lv_obj_t *target) {
    lv_obj_t *pages[]={home_,tools_,settings_,nullptr,arcadePage_}; // Homelab is the Lab Command overlay
    if(target!=aircraftPage_ && model_->selectedAircraft.open) closeFlight();
    lv_obj_set_flag(aircraftPage_,LV_OBJ_FLAG_HIDDEN,target!=aircraftPage_);
    lv_obj_set_flag(timerPage_,LV_OBJ_FLAG_HIDDEN,target!=timerPage_);
    if(target!=timerPage_ && clockMode_!=ClockEdit::None) editClock(ClockEdit::None);
    lv_obj_set_flag(sensorsPage_,LV_OBJ_FLAG_HIDDEN,target!=sensorsPage_);
    lv_obj_set_flag(radioPage_,LV_OBJ_FLAG_HIDDEN,target!=radioPage_);
    lv_obj_set_flag(cameraPage_,LV_OBJ_FLAG_HIDDEN,target!=cameraPage_);
    auto *radioButton=buttons_[static_cast<unsigned>(UiAction::Radio)];
    lv_obj_set_style_bg_color(radioButton,lv_color_hex(target==radioPage_?amber:raised),0);
    lv_obj_set_style_border_color(radioButton,lv_color_hex(target==radioPage_?amber:edge),0);
    lv_obj_set_style_text_color(lv_obj_get_child(radioButton,0),lv_color_hex(target==radioPage_?background:foreground),0);
    auto *cameraButton=buttons_[unsigned(UiAction::Cameras)];
    fill(cameraButton,target==cameraPage_?amber:raised);outline(cameraButton,target==cameraPage_?amber:edge,2);
    lv_obj_set_style_text_color(lv_obj_get_child(cameraButton,0),lv_color_hex(target==cameraPage_?background:foreground),0);
    for(unsigned i=0;i<5;++i) {
        const bool active=pages[i]==target || (pages[i]==tools_ && (target==aircraftPage_ || target==timerPage_ || target==sensorsPage_));
        if(pages[i]) lv_obj_set_flag(pages[i],LV_OBJ_FLAG_HIDDEN,pages[i]!=target);
        lv_obj_set_style_bg_color(buttons_[i],lv_color_hex(active?amber:raised),0);
        lv_obj_set_style_border_color(buttons_[i],lv_color_hex(active?amber:edge),0);
        lv_obj_set_style_text_color(lv_obj_get_child(buttons_[i],0),lv_color_hex(active?background:i==4?toxic:foreground),0);
    }
    // The incoming page eases in from the right.
    if(motion_ && target && target!=page_) {
        lv_anim_t slide;lv_anim_init(&slide);lv_anim_set_var(&slide,target);
        lv_anim_set_values(&slide,28,0);lv_anim_set_duration(&slide,170);
        lv_anim_set_exec_cb(&slide,[](void *page,int32_t x){lv_obj_set_style_translate_x(static_cast<lv_obj_t*>(page),x,0);});
        lv_anim_set_path_cb(&slide,lv_anim_path_ease_out);lv_anim_start(&slide);
    }
    page_=target;
}
void DesktopUi::nap(bool on) {
    auto &m=*model_;napping_=on;m.napping=on;
    lv_obj_set_flag(napPanel_,LV_OBJ_FLAG_HIDDEN,!on);
    if(on) {
        m.preview=false;showPage(home_);napSecond_=UINT32_MAX;
        m.character.set(Expression::Sleepy,m.now);
    } else {
        wokeAt_=m.now;
        if(!m.session.busy() && m.character.expression()==Expression::Sleepy) m.character.set(Expression::Happy,m.now);
    }
}
// Petey naps after a few idle minutes (sooner in quiet hours). Touches, voice
// turns, a ringing timer or a lab alert all count as activity and wake him.
void DesktopUi::updateNap(uint32_t now) {
    auto &m=*model_;
    if(forceNap_) {forceNap_=false;poked_=false;napGraceUntil_=now;lastActivity_=now-napAfterMs;}
    // "Nap now" is itself a touch: ignore input for a moment so it can take effect.
    const bool grace=napGraceUntil_ && uint32_t(now-napGraceUntil_)<900;
    if(!grace) {
        napGraceUntil_=0;
        if(poked_ || lv_display_get_inactive_time(nullptr)<120) lastActivity_=now;
    }
    poked_=false;
    if(m.labAlertSeq!=labAlertSeen_) {labAlertSeen_=m.labAlertSeq;lastActivity_=now;}
    if(m.session.busy() || m.deskAlert() || arcade_.playing() || (m.radio.active && page_==radioPage_)) lastActivity_=now;
    const bool idle=uint32_t(now-lastActivity_)>=(m.quietHours()?napAfterQuietMs:napAfterMs);
    const bool overlay=labCmd_.visible() || system_.visible() || aircraftOpen() || sensorsOpen() || radioOpen() || camerasOpen() || !lv_obj_has_flag(keyboardPanel_,LV_OBJ_FLAG_HIDDEN);
    const bool want=idle && !overlay;
    if(want!=napping_) nap(want);
    // An overlay left open (Lab Command as a wall display) keeps its brightness
    // by day and dims with the nap level during quiet hours.
    m.napping=napping_ || (idle && overlay && m.quietHours());
}
void DesktopUi::tick(uint32_t now) {
    model_->tick(now);
    bool acted=read_!=write_;
    while(read_!=write_) {auto action=queue_[read_];read_=(read_+1)%queue_.size();perform(action);}
    if(model_->openAircraft) {
        model_->openAircraft=false;
        if(!piloting_ && !arcade_.playing()) {perform(UiAction::Aircraft);acted=true;}
    }
    if(model_->openRadio && !piloting_ && !arcade_.playing()) {
        model_->openRadio=false;poked_=true;perform(UiAction::Radio);acted=true;
    }
    if(model_->openTimers) {
        model_->openTimers=false;
        if(!piloting_ && !arcade_.playing()) {poked_=true;perform(UiAction::Timers);acted=true;}
    }
    if(model_->openCameras) {
        model_->openCameras=false;
        if(!piloting_ && !arcade_.playing()) {poked_=true;perform(UiAction::Cameras);acted=true;}
    }
    const bool hasCameras=camerasOpen();
    if(hasCameras!=ringWasOpen_) {
        if(!hasCameras) {setRingFullscreen(false);resetRingZoom();ringLive_=false;ringSelection_=-1;ringTracked_=-2;}
        if(ring_) ring_->open(hasCameras);
    }
    ringWasOpen_=hasCameras;
    const bool hasRadio=radioOpen();
    if(radioWasOpen_ && !hasRadio) model_->radio.stop();
    radioWasOpen_=hasRadio;
    // Hands-free listening pauses while a game or the Gladiator has the screen.
    model_->wakeHold=arcade_.playing() || piloting_;
    system_.tick(*model_);
    if(piloting_) {lastActivity_=now;refreshPilot();return;}
    if(bootPanel_ && !lv_obj_has_flag(bootPanel_,LV_OBJ_FLAG_HIDDEN)) {
        if(bootAt_==UINT32_MAX) bootAt_=now;
        const uint32_t elapsed=now-bootAt_;
        constexpr const char *steps[]={"> FUSION CELL ......... OK","> NEON VISOR .......... OK","> SCRAP ARMOR ......... OK","> LAB UPLINK .......... OK"};
        lv_obj_set_width(bootBar_,4+int(std::min<uint32_t>(elapsed,2200)*392/2200));
        text(bootLine_,steps[std::min<uint32_t>(elapsed/550,3)]);
        lastActivity_=now;
        if(elapsed>=2400) dismissBoot();
    }
    arcade_.tick(now);
    updateNap(now);
    if(arcade_.playing()) return; // The game owns the screen; skip hidden desktop work.
    labCmd_.tick(model_->lab,now,model_->network.connected);
    if(labCmd_.visible() || system_.visible()) return;
    if(page_==radioPage_) radioPanel_.refresh();
    if(hasCameras) refreshCameras(now);
    // Text changes slowly: refresh it right after an action, else 30 times a second.
    if(acted || uint32_t(now-lastText_)>=textIntervalMs_) {refreshText();lastText_=now;}
    // The P4 redraws Petey every display frame; a dozing Petey needs far fewer.
    if(page_!=radioPage_ && !hasCameras && uint32_t(now-lastFrame_)>=(napping_?66u:15u)) {renderPose();lastFrame_=now;}
}
// Rain: 70 streaks, each two 1 px columns with the lower one a pixel to the
// left. Positions come from the clock alone, so the previous step is erased by
// replaying it, and nothing else has to be remembered.
void DesktopUi::stepRain(uint32_t clock) {
    if(!rainMask_ || !rain_) return;
    const int w=int(rainMask_->header.w),h=int(rainMask_->header.h),stride=int(rainMask_->header.stride);
    uint8_t *pixels=rainMask_->data;
    auto plot=[&](uint32_t at,bool lit) {
        uint32_t seed=0x9E37u;
        for(int i=0;i<70;++i) {
            seed=seed*1103515245u+12345u;const int startX=int(seed>>8)%w;
            seed=seed*1103515245u+12345u;const int startY=int(seed>>8)%h;
            const int len=6+int(seed>>20)%10,speed=60+int(seed>>12)%75; // a slow drizzle, in pixels per second
            const int fallen=int((uint32_t(startY)+uint32_t(uint64_t(at)*speed/1000))%uint32_t(h));
            const int x=((startX-fallen*3/10)%w+w)%w;
            // Nearer drops fall faster and read brighter.
            const uint8_t value=lit?uint8_t(speed>105?LV_OPA_40:LV_OPA_20):uint8_t(0);
            for(int k=0;k<len;++k) {
                const int row=fallen+k,column=k<len/2?x:x-1;
                if(row<h && column>=0) pixels[row*stride+column]=value;
            }
        }
    };
    plot(rainClock_,false);plot(clock,true);rainClock_=clock;
    lv_obj_invalidate(rain_);
}
// Voice trace: 29 bars, newest on the right. Listening and speaking plot the
// measured level; decoding and thinking show a travelling ripple instead.
void DesktopUi::drawVoice(lv_event_t *event) {
    auto *self=static_cast<DesktopUi*>(lv_event_get_user_data(event));
    auto *obj=lv_event_get_current_target_obj(event);auto *layer=lv_event_get_layer(event);
    lv_area_t a;lv_obj_get_coords(obj,&a);
    const auto state=self->model_->session.state;
    const bool measured=state==TurnState::Listening || state==TurnState::Speaking;
    lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.radius=2;
    d.bg_color=lv_color_hex(state==TurnState::Listening?ice:state==TurnState::Speaking?toxic:0xC1A0FF);
    const int mid=(a.y1+a.y2)/2;const float t=self->model_->now/1000.0f;
    for(int i=0;i<29;++i) {
        const int level=measured?self->voiceHistory_[(self->voiceHead_+i)%29]:int(95+80*std::sin(t*7.0f-i*0.55f));
        const int h=std::max(3,level*38/255);
        d.bg_opa=lv_opa_t(measured?70+185*i/28:200);
        const lv_area_t bar{a.x1+i*8,mid-h/2,a.x1+i*8+4,mid-h/2+h-1};
        lv_draw_rect(layer,&d,&bar);
    }
}
// Nap clock: four seven-segment digits and a blinking colon, drawn by one object.
void DesktopUi::drawNapClock(lv_event_t *event) {
    auto *self=static_cast<DesktopUi*>(lv_event_get_user_data(event));
    auto *obj=lv_event_get_current_target_obj(event);auto *layer=lv_event_get_layer(event);
    lv_area_t a;lv_obj_get_coords(obj,&a);
    const auto &m=*self->model_;
    constexpr uint32_t unlit=0x1B1508;
    constexpr int w=68,h=140,gap=12,colon=24;
    const bool known=m.hour>=0;
    const int hour=known?(m.hour+11)%12+1:0;
    const int digits[4]={known && hour>=10?1:-1,known?hour%10:-1,known?m.minute/10:-1,known?m.minute%10:-1};
    int x=a.x1;const int y=a.y1+4;
    for(int i=0;i<4;++i) {
        drawDigit(layer,x,y,w,h,digits[i],amber,unlit);x+=w+gap;
        if(i!=1) continue;
        lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.radius=LV_RADIUS_CIRCLE;
        d.bg_color=lv_color_hex(known && (m.now/1000)%2==0?amber:unlit);
        for(int dot=0;dot<2;++dot) {
            const int cy=y+h/3+dot*h/3;
            const lv_area_t r{x+6,cy-6,x+17,cy+5};lv_draw_rect(layer,&d,&r);
        }
        x+=colon+gap;
    }
    if(known) {
        lv_draw_label_dsc_t caption;lv_draw_label_dsc_init(&caption);
        caption.font=&lv_font_montserrat_24;caption.color=lv_color_hex(muted);caption.text=m.hour<12?"AM":"PM";
        const lv_area_t r{x,y+h-28,a.x2,y+h};lv_draw_label(layer,&caption,&r);
    }
}
void DesktopUi::refreshBattery() {
    const auto &b=model_->battery;
    if(!b.valid) {lv_obj_add_flag(battery_,LV_OBJ_FLAG_HIDDEN);return;}
    lv_obj_remove_flag(battery_,LV_OBJ_FLAG_HIDDEN);
    char line[12];
    if(!b.present) {
        lv_obj_add_flag(batteryFill_,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(batteryBolt_,LV_OBJ_FLAG_HIDDEN);
        text(batteryLabel_,"NO CELL");lv_obj_set_style_text_color(batteryLabel_,lv_color_hex(dim),0);return;
    }
    // Low and not charging: blink the last sliver once a second.
    const bool low=b.percent<=10 && !b.charging;
    const uint32_t color=b.charging?ice:b.percent>=50?toxic:b.percent>=20?amber:alert;
    const int width=std::max(3,int(b.percent)*32/100);
    if(lv_obj_get_width(batteryFill_)!=width) lv_obj_set_width(batteryFill_,width);
    fill(batteryFill_,color);
    lv_obj_set_flag(batteryFill_,LV_OBJ_FLAG_HIDDEN,low && (model_->now/500)%2);
    lv_obj_set_flag(batteryBolt_,LV_OBJ_FLAG_HIDDEN,!b.charging);
    std::snprintf(line,sizeof(line),"%u%%",unsigned(b.percent));text(batteryLabel_,line);
    const lv_color_t ink=lv_color_hex(b.charging?ice:b.percent<20?alert:muted);
    if(!lv_color_eq(lv_obj_get_style_text_color(batteryLabel_,LV_PART_MAIN),ink)) lv_obj_set_style_text_color(batteryLabel_,ink,0);
}
void DesktopUi::refreshText() {
    const auto &m=*model_;
    if(aircraftOpen() && (aircraftRefresh_==UINT32_MAX || uint32_t(m.now-aircraftRefresh_)>=250)) {
        refreshAircraft();aircraftRefresh_=m.now;
    }
    if(sensorsOpen() && (sensorsRefresh_==UINT32_MAX || uint32_t(m.now-sensorsRefresh_)>=1000)) {
        refreshSensors();sensorsRefresh_=m.now;
    }
    text(modelHeatLabel_,m.modelHeatLabel());
    if(lastLabRefresh_==UINT32_MAX || uint32_t(model_->now-lastLabRefresh_)>=250) {
        refreshLab();lastLabRefresh_=model_->now;
    }
    char conversation[1152];std::snprintf(conversation,sizeof(conversation),"%s%s%s%s%s",m.transcript[0]?"You: ":"",m.transcript,m.transcript[0]?"\n\n":"",m.session.reply,m.serviceNotice[0]?"\n":"");
    if(m.serviceNotice[0]) std::snprintf(conversation+std::strlen(conversation),sizeof(conversation)-std::strlen(conversation),"%s",m.serviceNotice);
    text(reply_,conversation);
    constexpr const char *networkNames[]={"Wi-Fi not configured","Starting Wi-Fi","Joining Wi-Fi","Desk LAN connected","Reconnecting Wi-Fi","Wi-Fi unavailable"};
    text(networkLabel_,networkNames[static_cast<unsigned>(m.network.phase)]);
    fill(linkLight_,m.network.connected?toxic:amber);
    const int rssi=m.network.rssi;
    const int strength=!m.network.connected?0:rssi>-55?5:rssi>-63?4:rssi>-71?3:rssi>-79?2:1;
    for(int i=0;i<5;++i) fill(signalBars_[i],i<strength?(strength>=3?toxic:amber):dim);
    text(clockLabel_,m.clock[0]?m.clock:"--:--");
    text(dateLabel_,m.clock[0]?m.date:"Clock syncing");
    refreshBattery();
    char link[70];
    if(m.network.connected) std::snprintf(link,sizeof(link),"Desk LAN   %s   /   %d dBm",m.network.ip,m.network.rssi);
    else std::snprintf(link,sizeof(link),"Desk LAN offline   /   Local tools ready");
    char wake[48];
    if(!m.wakeReady) std::snprintf(wake,sizeof(wake),"Wake word not installed");
    else std::snprintf(wake,sizeof(wake),"Wake word \"%s\" %s",m.wakePhrase,m.wakeWord?"on":"off");
    char services[400];std::snprintf(services,sizeof(services),"%s\nSpeaker %s   /   Microphone %s   /   %s\nLocalAi %s   /   ASR %s   /   Piper %s",link,m.audio.speaker?"ready":"unavailable",m.audio.microphone?"ready":"unavailable",wake,m.assistantConfigured?"configured":"not set",m.asrConfigured?"configured":"not set",m.ttsConfigured?"configured":"not set");
    text(servicesLabel_,services);
    auto *wakeButton=buttons_[static_cast<unsigned>(UiAction::WakeWord)];
    text(lv_obj_get_child(wakeButton,0),!m.wakeReady?"Wake word n/a":m.wakeWord?"Wake word on":"Wake word off");
    lv_obj_set_state(wakeButton,LV_STATE_DISABLED,!m.wakeReady);
    char bright[24];std::snprintf(bright,sizeof(bright),"Brightness %d%%",m.brightness);
    text(brightnessLabel_,bright);
    lv_obj_set_state(buttons_[static_cast<unsigned>(UiAction::BrightnessDown)],LV_STATE_DISABLED,m.brightness<=minBrightness);
    lv_obj_set_state(buttons_[static_cast<unsigned>(UiAction::BrightnessUp)],LV_STATE_DISABLED,m.brightness>=maxBrightness);
    text(lv_obj_get_child(buttons_[static_cast<unsigned>(UiAction::Microphone)],0),m.session.microphoneEnabled?"Mic on":"Mic off");
    text(lv_obj_get_child(buttons_[static_cast<unsigned>(UiAction::Speaker)],0),m.session.speakerMuted?"Speaker muted":"Speaker on");
    char volume[20];std::snprintf(volume,sizeof(volume),"Volume %d%%",m.speakerVolume);
    text(volumeLabel_,volume);
    lv_obj_set_state(buttons_[static_cast<unsigned>(UiAction::VolumeDown)],LV_STATE_DISABLED,m.speakerVolume<=minSpeakerVolume);
    lv_obj_set_state(buttons_[static_cast<unsigned>(UiAction::VolumeUp)],LV_STATE_DISABLED,m.speakerVolume>=maxSpeakerVolume);
    char status[80];
    if(m.preview) std::snprintf(status,sizeof(status),"Preview: %s",expressionName(m.character.expression()));
    else if(m.session.busy() || m.session.state==TurnState::Error) {
        constexpr const char *states[]={"Ready","Listening","Decoding","Thinking","Speaking","Reply","Static. Try again."};
        std::snprintf(status,sizeof(status),"%s",states[static_cast<unsigned>(m.session.state)]);
    }
    else if(m.alarm.ringing) std::snprintf(status,sizeof(status),"Your alarm is ringing.");
    else if(m.timers.alerts) std::snprintf(status,sizeof(status),"Your timer is ready.");
    else if(m.lab.fresh(m.now,m.network.connected) && m.lab.down) std::snprintf(status,sizeof(status),"Trouble in the lab.");
    else std::snprintf(status,sizeof(status),"%s",m.greeting());
    text(status_,status);
    const bool trace=!m.preview && m.session.busy();
    if(lv_obj_has_flag(voiceViz_,LV_OBJ_FLAG_HIDDEN)==trace) {
        std::memset(voiceHistory_,0,sizeof(voiceHistory_));
        lv_obj_set_flag(voiceViz_,LV_OBJ_FLAG_HIDDEN,!trace);
    }
    constexpr const char *states[]={"ready","running","paused","finished"};
    char line[120];
    // Prioritize an alert, then the nearest running timer, then a paused timer.
    int nearest=-1;
    for(int i=0;i<4;++i) {
        const auto &timer=m.timers.timers[i];
        if(m.timers.alerts&(1u<<i)) {nearest=i;break;}
        if(timer.state==FocusTimer::Paused && nearest<0) nearest=i;
        if(timer.state==FocusTimer::Running && (nearest<0 || m.timers.timers[nearest].state!=FocusTimer::Running ||
                timer.remaining<m.timers.timers[nearest].remaining)) nearest=i;
    }
    if(nearest>=0) {
        const auto &active=m.timers.timers[nearest];const unsigned left=(active.remaining+999)/1000;
        std::snprintf(line,sizeof(line),"%s  /  %02u:%02u:%02u  /  %s",m.timers.names[nearest],left/3600,left/60%60,left%60,states[active.state]);
    } else std::snprintf(line,sizeof(line),"No active timers");
    text(timerSummary_,line);
    char alarmTime[40];
    if(m.alarm.ringing) std::snprintf(line,sizeof(line),"Alarm ringing");
    else if(m.alarm.describe(alarmTime,sizeof(alarmTime))) std::snprintf(line,sizeof(line),"Alarm at %s",alarmTime);
    else std::snprintf(line,sizeof(line),"No alarm set");
    text(alarmSummary_,line);
    text(alarmTools_,m.alarm.ringing?"Ringing":m.alarm.describe(alarmTime,sizeof(alarmTime))?alarmTime:m.wallTime?"No alarm set":"Clock syncing");
    if(page_==timerPage_) refreshClocks();
    // Home line priority: clock alarm, finished timer, lab alert, timer, prompt.
    const char *trouble=nullptr;const char *how="";
    if(m.lab.fresh(m.now,m.network.connected)) for(unsigned i=0;i<m.lab.hostCount && !trouble;++i) {
        const auto &h=m.lab.hosts[i];
        if(h.state==HostState::Down) {trouble=h.name;how="DOWN";}
        else if(h.state==HostState::Warn) {trouble=h.name;how="DEGRADED";}
    }
    if(m.alarm.ringing) text(homeTimer_,"> ALARM RINGING");
    else if(nearest>=0 && (m.timers.alerts || !trouble)) {
        const auto &active=m.timers.timers[nearest];
        const unsigned left=(active.remaining+999)/1000;
        std::snprintf(line,sizeof(line),"%s   /   %02u:%02u:%02u   /   %s",m.timers.names[nearest],left/3600,left/60%60,left%60,states[active.state]);
        text(homeTimer_,line);
    } else if(trouble) {std::snprintf(line,sizeof(line),"> LAB ALERT: %s %s",trouble,how);text(homeTimer_,line);}
    else if(m.session.microphoneEnabled && m.wakeReady && m.wakeWord) {
        char phrase[24];size_t n=0;
        for(;m.wakePhrase[n] && n<sizeof(phrase)-1;++n) phrase[n]=m.wakePhrase[n]>='a' && m.wakePhrase[n]<='z'?char(m.wakePhrase[n]-32):m.wakePhrase[n];
        phrase[n]=0;
        std::snprintf(line,sizeof(line),"> SAY \"%s\" OR TAP PETEY",phrase);text(homeTimer_,line);
    }
    else text(homeTimer_,m.session.microphoneEnabled?"> TAP PETEY OR TALK":"> MICROPHONE OFF");
    if(napping_) {
        text(napDate_,m.clock[0]?m.date:"Clock syncing");
        uint32_t labColor=muted;
        if(!m.lab.received) std::snprintf(line,sizeof(line),"LAB FEED WAITING");
        else if(!m.lab.fresh(m.now,m.network.connected)) std::snprintf(line,sizeof(line),"LAB FEED STALE");
        else if(trouble) {std::snprintf(line,sizeof(line),"LAB ALERT: %s %s",trouble,how);labColor=m.lab.down?alert:amber;}
        else {std::snprintf(line,sizeof(line),"LAB %u/%u ONLINE  /  ALL CLEAR",m.lab.up,m.lab.total);labColor=toxic;}
        text(napLab_,line);
        if(!lv_color_eq(lv_obj_get_style_text_color(napLab_,LV_PART_MAIN),lv_color_hex(labColor))) lv_obj_set_style_text_color(napLab_,lv_color_hex(labColor),0);
        if(nearest>=0) {
            const auto &active=m.timers.timers[nearest];const unsigned left=(active.remaining+999)/1000;
            std::snprintf(line,sizeof(line),"TIMER %s  %02u:%02u:%02u  %s",m.timers.names[nearest],left/3600,left/60%60,left%60,states[active.state]);
        } else std::snprintf(line,sizeof(line),"NO TIMERS RUNNING");
        text(napTimer_,line);
        if(m.now/1000!=napSecond_) {napSecond_=m.now/1000;lv_obj_invalidate(napClock_);}
    }
    const auto elapsed=static_cast<unsigned>(m.stopwatch.elapsed/1000);
    std::snprintf(line,sizeof(line),"%02u:%02u:%02u",elapsed/3600,elapsed/60%60,elapsed%60);text(watch_,line);
}
void DesktopUi::renderPose() {
    const uint32_t now=model_->now;
    const auto expression=model_->character.expression();
    // Petey glances toward whatever Jim is touching.
    if(!napping_) for(auto *indev=lv_indev_get_next(nullptr);indev;indev=lv_indev_get_next(indev)) {
        if(lv_indev_get_type(indev)!=LV_INDEV_TYPE_POINTER || lv_indev_get_state(indev)!=LV_INDEV_STATE_PRESSED) continue;
        lv_point_t at;lv_indev_get_point(indev,&at);
        model_->character.glance(std::clamp((at.x-185)*0.035f,-12.0f,12.0f),std::clamp((at.y-190)*0.04f,-7.0f,5.0f),now);
        break;
    }
    // Speech moves the voice grill from the measured speaker level when the
    // board supplies one; previews and host renders use the built-in pattern.
    float voice=-1;
    if(model_->voiceLive && !model_->preview && expression==Expression::Speaking) {
        const float target=model_->voiceLevel/255.0f;
        voiceEnvelope_+=(target-voiceEnvelope_)*(target>voiceEnvelope_?0.6f:0.25f);
        voice=voiceEnvelope_;
    } else voiceEnvelope_=0;
    const Pose p=model_->character.sample(now,voice);
    uint32_t faceColor=amber;
    switch(expression) {
    case Expression::Listening:faceColor=ice;break;
    case Expression::Thinking:faceColor=0xC1A0FF;break;
    case Expression::Speaking:case Expression::Happy:faceColor=toxic;break;
    case Expression::Error:faceColor=alert;break;
    case Expression::Sleepy:faceColor=muted;break;
    default:break;
    }
    for(auto *part:{eyes_[0],eyes_[1],eyeGlow_[0],eyeGlow_[1]}) fill(part,faceColor);
    for(auto *bar:mouthBars_) fill(bar,faceColor);
    const int bob=static_cast<int>(std::lround(p.bob)),lean=static_cast<int>(std::lround(p.lean));
    lv_obj_set_pos(head_,48+lean,44+bob);
    const int eyeHeight=std::max(3,static_cast<int>(35*p.eyeOpen));
    for(unsigned i=0;i<2;++i) {
        const int ex=(i?129:47)+static_cast<int>(p.lookX),ey=42+(35-eyeHeight)/2+static_cast<int>(p.lookY);
        lv_obj_set_pos(eyes_[i],ex,ey);lv_obj_set_height(eyes_[i],eyeHeight);
        lv_obj_set_pos(eyeGlow_[i],ex-6,ey-6);lv_obj_set_height(eyeGlow_[i],eyeHeight+12);
        const int shoulderX=i?208:92,shoulderY=195;
        const int handX=(i?236:66)+(i?static_cast<int>(p.rightReach):0);
        const int handY=224+static_cast<int>(i?p.rightArm:p.leftArm)+bob;
        // Each arm is a line object that hugs the arm, and it is only touched
        // when the arm moves. (Before 2026-11-16 both arms were re-set every
        // frame with boxes reaching back to the viewport corner, which made
        // LVGL redraw nearly all of Petey's viewport on every frame.)
        const int originX=std::min(shoulderX,handX)-10,originY=std::min(shoulderY,handY)-10;
        const lv_point_precise_t from{static_cast<lv_value_precise_t>(shoulderX-originX),static_cast<lv_value_precise_t>(shoulderY-originY)};
        const lv_point_precise_t to{static_cast<lv_value_precise_t>(handX-originX),static_cast<lv_value_precise_t>(handY-originY)};
        if(armOrigin_[i][0]!=originX || armOrigin_[i][1]!=originY || armPoints_[i][0].x!=from.x || armPoints_[i][0].y!=from.y ||
           armPoints_[i][1].x!=to.x || armPoints_[i][1].y!=to.y) {
            armOrigin_[i][0]=originX;armOrigin_[i][1]=originY;armPoints_[i][0]=from;armPoints_[i][1]=to;
            lv_obj_set_pos(arms_[i],originX,originY);
            lv_line_set_points(arms_[i],armPoints_[i],2);
        }
        lv_obj_set_pos(cuffs_[i],handX-13,handY-9);
        const int browY=expression==Expression::Thinking?(i?24:33):expression==Expression::Error?(i?33:26):expression==Expression::Listening?26:30;
        lv_obj_set_y(brows_[i],browY);
    }
    lv_obj_set_y(jacket_,168+static_cast<int>(p.bodyBob));
    lv_obj_set_pos(antenna_,145+lean+static_cast<int>(p.antenna),15+bob);
    // Voice grill: seven bars. Speaking ripples them like a level meter; happy
    // bends them into a grin and error into a frown.
    const float t=now/1000.0f;
    for(int k=0;k<7;++k) {
        float wave=1.0f;
        if(expression==Expression::Speaking) wave=voice>=0?0.5f+0.5f*std::fabs(std::sin(t*14.0f+k*1.9f)):
            0.35f+0.65f*std::fabs(std::sin(t*11.0f+k*1.7f)*std::cos(t*3.3f+k*0.9f));
        const int h=std::clamp(static_cast<int>(3+24*p.mouth*wave),3,20);
        const int shape=3-std::abs(k-3);
        const int curve=expression==Expression::Happy?shape:expression==Expression::Error?-shape:0;
        lv_obj_set_pos(mouthBars_[k],79+k*7,96-h/2+curve);lv_obj_set_height(mouthBars_[k],h);
    }
    // Antenna reflects measured model residency, independent of conversation
    // animation. Never infer warmth from Wi-Fi or a previous successful reply.
    const auto heat=model_->modelHeat();
    const uint32_t heatColor=heat==ModelHeat::Warm?toxic:heat==ModelHeat::Loading?amber:
        heat==ModelHeat::Sleeping?ice:heat==ModelHeat::Offline?alert:muted;
    const lv_opa_t beaconOpa=heat==ModelHeat::Loading && (now/350)%2?LV_OPA_30:LV_OPA_COVER;
    if(lv_obj_get_style_bg_opa(beacon_,LV_PART_MAIN)!=beaconOpa) lv_obj_set_style_bg_opa(beacon_,beaconOpa,0);
    fill(beacon_,heatColor);
    if(!lv_color_eq(lv_obj_get_style_text_color(modelHeatLabel_,LV_PART_MAIN),lv_color_hex(heatColor)))
        lv_obj_set_style_text_color(modelHeatLabel_,lv_color_hex(heatColor),0);
    const lv_opa_t liveOpa=(now/700)%2?LV_OPA_20:LV_OPA_COVER;
    if(lv_obj_get_style_bg_opa(liveDot_,LV_PART_MAIN)!=liveOpa) lv_obj_set_style_bg_opa(liveDot_,liveOpa,0);
    // Scene life: rain falls; the neon sign has a loose connection. Moving the
    // rain redraws Petey's whole viewport (about 21 ms on the board), so it
    // steps at rainIntervalMs and falls slowly enough to read as smooth.
    if(uint32_t(now-lastRain_)>=rainIntervalMs) {lastRain_=now;stepRain(now);}
    const auto signColor=lv_color_hex(((now/80)*2654435761u>>24)<7?0x5A1A40:neon);
    if(!lv_color_eq(lv_obj_get_style_border_color(sign_,LV_PART_MAIN),signColor)) {
        lv_obj_set_style_border_color(sign_,signColor,0);
        lv_obj_set_style_text_color(lv_obj_get_child(sign_,0),signColor,0);
    }
    if(!lv_obj_has_flag(voiceViz_,LV_OBJ_FLAG_HIDDEN)) {
        if(uint32_t(now-lastVoicePush_)>=33) {
            lastVoicePush_=now;
            // Without a board (host renders), draw a plausible speech envelope.
            const uint8_t level=model_->voiceLive?model_->voiceLevel:uint8_t(120+110*std::sin(now/90.0f)*std::sin(now/370.0f));
            voiceHistory_[voiceHead_]=level;voiceHead_=(voiceHead_+1)%29;
        }
        lv_obj_invalidate(voiceViz_);
    }
}
}
