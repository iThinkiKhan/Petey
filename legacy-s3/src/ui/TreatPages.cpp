#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Experience.h"
#include "BadgeArt.h"
#include <cstdio>
namespace petey {
using namespace theme;
using namespace art;
namespace {
constexpr unsigned cardNavy=0x22457F,nightSky=0x160A2A,lightsOut=0x05070C;
constexpr unsigned ballDeep=0x3A1A6B,ballMid=0x5A2E91,ballLight=0x7446B0,mist=0xD8C7FF,brass=0xB8862B,brassDark=0x8F6620;
// Spooky, friendly and a little bit tech: the crystal ball is Jim's too.
const char *const fortunes[fortuneCount]={
    "A strong Wi-Fi signal is in your future.","Your passwords will grow stronger. Beware \"password123\".",
    "I see a backup in your future. Make it soon!","A printer will fear you tonight.",
    "Extra candy awaits. Share it with a friend!","Your phone will find its charger just in time.",
    "Someone will ask you to fix their computer.","A ghost in your router? Jim can help.",
    "The spirits say: turn it off and on again.","Great treats are coming your way.",
    "You will outsmart a spooky scam email.","Your next update will go smoothly.",
    "I see... a pumpkin-spice keyboard. Yum.","A friendly robot says hello. That's me!",
    "Your costume is the best one here.","Beware of free public Wi-Fi, little ghost.",
    "Tonight, the candy bowl is on your side.","Your battery will last all night long.",
    "A mystery will be solved. It was the cables.","The stars say: you will laugh very soon."};
// The carved head's box inside the carving canvas, and where each part is.
constexpr lv_area_t carveHead={70,62,249,189};
constexpr struct {int x,y;} carveSpots[]={{160,100},{160,130},{160,155},{160,125}};
}
void Ui::treats() {
    lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
    label(root,"TRICK OR TREAT!",16,44,288,&lv_font_montserrat_24,badgeOrange);
    label(root,"Pick a treat!",16,78,288,&lv_font_montserrat_14,badgePale);
    const struct {const char *title,*line;Page page;} tiles[]={
        {"Carve a pumpkin","Make your own face",Page::Carve},{"Crystal ball","See your future",Page::Crystal},
        {"Meet Petey","Boo, treat or hello",Page::Moods},{"Ghost detector","Find invisible signals",Page::Radio}};
    for(unsigned i=0;i<4;++i) {
        auto *tile=box(root,16+(i%2)*148,106+(i/2)*158,140,150,cardNavy,18);
        lv_obj_add_flag(tile,LV_OBJ_FLAG_CLICKABLE);bind(tile,{ActionType::Navigate,int(tiles[i].page)});
        lv_obj_set_user_data(tile,reinterpret_cast<void*>(uintptr_t(i)));
        lv_obj_add_event_cb(tile,drawTreatTile,LV_EVENT_DRAW_MAIN,this);
        auto *title=label(tile,tiles[i].title,4,98,132,&lv_font_montserrat_14,badgeWhite);
        lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_CENTER,0);
        auto *line=label(tile,tiles[i].line,4,120,132,&lv_font_montserrat_12,badgePale);
        lv_obj_set_style_text_align(line,LV_TEXT_ALIGN_CENTER,0);
    }
}
void Ui::drawTreatTile(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    auto *tile=lv_event_get_target(e);const Painter p{lv_event_get_draw_ctx(e)};
    lv_area_t a;lv_obj_get_coords(tile,&a);
    const float x=a.x1+70,y=a.y1+50,time=ui.m->now/1000.0f;
    switch(uintptr_t(lv_obj_get_user_data(tile))) {
        case 0:drawMiniPumpkin(p,x,y+4,70,0);break;
        case 1:{
            const lv_point_t stand[]={{lv_coord_t(x-18),lv_coord_t(y+22)},{lv_coord_t(x+18),lv_coord_t(y+22)},
                                      {lv_coord_t(x+26),lv_coord_t(y+38)},{lv_coord_t(x-26),lv_coord_t(y+38)}};
            p.polygon(stand,4,brass);
            p.circle(x,y,30,ballMid);p.circle(x-5,y-6,20,ballLight);p.pill(x-18,y-20,12,7,badgeWhite,LV_OPA_50);
            break;}
        case 2:drawGhost(p,x,y+2,62,LV_OPA_COVER);break;
        default:
            // A small ghost inside radar rings.
            for(unsigned k=0;k<3;++k) p.arc(x,y+6,22+12*k,3,200,340,badgeOrange);
            drawGhost(p,x,y+10,34,LV_OPA_COVER);
            (void)time;break;
    }
}
void Ui::carvePage() {
    lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
    const auto &c=m->treats;builtTreatsRevision=c.revision;
    treatCanvas=box(root,0,36,320,226,c.dark?lightsOut:badgeNavy,0);
    lv_obj_add_event_cb(treatCanvas,drawCarve,LV_EVENT_DRAW_MAIN,this);
    label(treatCanvas,"CARVE A PUMPKIN",16,6,288,&lv_font_montserrat_20,badgeOrange);
    // Touching a feature on the face opens its choices below; it never cuts.
    const struct {int x,y,w,h,part;} zones[]={{70,74,180,50,CarveEyes},{122,122,76,24,CarveNose},{76,146,168,48,CarveMouth}};
    for(const auto &z:zones) {
        auto *zone=box(treatCanvas,z.x,z.y,z.w,z.h,badgeNavy,0);lv_obj_set_style_bg_opa(zone,LV_OPA_TRANSP,0);
        lv_obj_add_flag(zone,LV_OBJ_FLAG_CLICKABLE);bind(zone,{ActionType::CarvePart,z.part});
    }
    const char *tabs[]={"Eyes","Nose","Mouth"};
    for(int i=0;i<3;++i) button(root,tabs[i],12+i*72,266,68,38,{ActionType::CarvePart,i},c.tab==i);
    button(root,c.dark?LV_SYMBOL_EYE_OPEN:LV_SYMBOL_EYE_CLOSE,228,266,40,38,{ActionType::CarvePart,CarveLights});
    button(root,LV_SYMBOL_SHUFFLE,272,266,40,38,{ActionType::CarvePart,CarveSurprise});
    // Eight swatches of the chosen part; the one on the pumpkin is outlined.
    const uint8_t chosen=c.tab==0?c.eyes:c.tab==1?c.nose:c.mouth;
    for(int i=0;i<8;++i) {
        auto *swatch=box(root,12+(i%4)*76,310+(i/4)*58,70,52,c.dark?0x6A3208:skin,12);
        if(i==chosen) {lv_obj_set_style_border_width(swatch,3,0);lv_obj_set_style_border_color(swatch,color(badgeWhite),0);}
        lv_obj_add_flag(swatch,LV_OBJ_FLAG_CLICKABLE);bind(swatch,{ActionType::CarvePart,carvePick(c.tab,i)});
        lv_obj_set_user_data(swatch,reinterpret_cast<void*>(uintptr_t(i)));
        lv_obj_add_event_cb(swatch,drawSwatch,LV_EVENT_DRAW_MAIN,this);
    }
}
void Ui::drawSwatch(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));auto *swatch=lv_event_get_target(e);
    const Painter p{lv_event_get_draw_ctx(e)};lv_area_t a;lv_obj_get_coords(swatch,&a);
    const auto &c=ui.m->treats;const unsigned i=unsigned(uintptr_t(lv_obj_get_user_data(swatch)));
    const uint8_t style=c.tab==0?carvedEyes[i]:c.tab==1?carvedNoses[i]:carvedMouths[i];
    drawCarvedOption(p,c.tab,style,a,c.dark,ui.m->now/1000.0f);
}
void Ui::drawCarve(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const Painter p{lv_event_get_draw_ctx(e)};
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const auto &c=ui.m->treats;const auto &b=ui.m->behavior;
    if(!c.dark) {
        const int stars[][2]={{24,56},{300,50},{14,150},{306,120},{28,210},{296,200}};
        for(const auto &s:stars) p.circle(a.x1+s[0],a.y1+s[1],1.5f,badgeWhite,LV_OPA_70);
    }
    Ui::PumpkinPose pose;
    pose.eyes=carvedEyes[c.eyes%carveEyes];pose.mouth=carvedMouths[c.mouth%carveMouths];pose.nose=carvedNoses[c.nose%carveNoses];pose.dark=c.dark;
    if(pose.eyes==EyesTriangle && int32_t(b.blinkUntil-ui.m->now)>0) pose.eyes=EyesBlink;
    pose.lookX=int8_t(b.lookX*2);pose.lookY=int8_t(b.lookY*3);
    uint32_t slot=ui.m->now/flickerMs;slot^=slot>>3;slot*=0x45D9F3Bu;
    static constexpr uint8_t flame[]={0,0,1,2};pose.glow=flame[(slot>>13)&3];
    drawHead(p,a.x1+carveHead.x1,a.y1+carveHead.y1,lv_area_get_width(&carveHead),lv_area_get_height(&carveHead),pose,true,ui.m->now/1000.0f);
    // Pulp flies from the last cut.
    const uint32_t since=ui.m->now-c.carvedAt;
    if(c.carvedAt && since<450 && c.part<4) {
        const float f=since/450.0f,x=a.x1+carveSpots[c.part].x,y=a.y1+carveSpots[c.part].y;
        for(unsigned k=0;k<9;++k) {
            const float angle=k*0.698f+0.2f;
            p.circle(x+std::cos(angle)*50*f,y+std::sin(angle)*30*f+26*f*f,4.5f*(1-f)+1,k%3?skin:0xFFE68C,lv_opa_t(255*(1-f)));
        }
    }
}
void Ui::crystal() {
    lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
    treatCanvas=box(root,0,36,320,390,nightSky,0);
    lv_obj_add_event_cb(treatCanvas,drawCrystal,LV_EVENT_DRAW_MAIN,this);
    label(treatCanvas,"PETEY'S CRYSTAL BALL",16,8,288,&lv_font_montserrat_20,badgeOrange);
    label(treatCanvas,"Tap the ball to see your future.",16,36,288,&lv_font_montserrat_12,badgePale);
    auto *ball=box(treatCanvas,50,86,220,220,nightSky,110);lv_obj_set_style_bg_opa(ball,LV_OPA_TRANSP,0);
    lv_obj_add_flag(ball,LV_OBJ_FLAG_CLICKABLE);bind(ball,{ActionType::CrystalAsk});
    fortuneText=label(treatCanvas,"",20,322,280,&lv_font_montserrat_16,badgeWhite);
    lv_obj_set_style_text_align(fortuneText,LV_TEXT_ALIGN_CENTER,0);
}
void Ui::drawCrystal(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const Painter p{lv_event_get_draw_ctx(e)};
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const auto &c=ui.m->treats;const float time=ui.m->now/1000.0f;
    const bool gazing=c.askedAt && ui.m->now-c.askedAt<crystalGazeMs;
    const float cx=a.x1+160,cy=a.y1+196;
    const int stars[][2]={{24,70},{296,66},{16,220},{304,180},{40,300},{280,300},{150,64}};
    for(const auto &s:stars) p.circle(a.x1+s[0],a.y1+s[1],1.5f,badgeWhite,LV_OPA_70);
    // A stand, a glow that pulses while it gazes, the ball, swirling mist.
    const lv_point_t stand[]={{lv_coord_t(cx-50),lv_coord_t(cy+80)},{lv_coord_t(cx+50),lv_coord_t(cy+80)},
                              {lv_coord_t(cx+70),lv_coord_t(cy+116)},{lv_coord_t(cx-70),lv_coord_t(cy+116)}};
    p.polygon(stand,4,brass);p.rect(cx-80,cy+112,160,12,brassDark,6);
    const float pulse=gazing?8*std::sin(time*14):0;
    p.circle(cx,cy,112+pulse,ballMid,gazing?LV_OPA_70:LV_OPA_40);
    p.circle(cx,cy,96,ballDeep);p.circle(cx-10,cy-12,80,ballMid);p.circle(cx-18,cy-22,56,ballLight,LV_OPA_80);
    const float speed=gazing?6.0f:0.5f;
    for(unsigned k=0;k<6;++k) {
        const float angle=k*1.047f+time*speed*(k%2?1:-0.7f),radius=26.0f+14*(k%3);
        p.circle(cx+std::cos(angle)*radius,cy+std::sin(angle)*radius*0.8f,16+4.0f*(k%3),mist,gazing?LV_OPA_70:LV_OPA_40);
    }
    p.pill(cx-58,cy-66,30,18,badgeWhite,LV_OPA_50);
}
void Ui::refreshTreats() {
    if(!treatCanvas) return;
    const auto &c=m->treats;
    if(fortuneText) {
        const bool gazing=c.askedAt && m->now-c.askedAt<crystalGazeMs;
        set(fortuneText,!c.askedAt?"What does the future hold?":gazing?"The mists are swirling...":fortunes[c.fortune%fortuneCount]);
        // The ball's mist always drifts, so it repaints at the resting pace.
        lv_obj_invalidate(treatCanvas);return;
    }
    // The carving repaints for its candle, blinks, glances and pulp.
    uint32_t slot=m->now/flickerMs;slot^=slot>>3;slot*=0x45D9F3Bu;
    const uint32_t key=c.revision*7919u+((slot>>13)&3)*131u+uint32_t(m->behavior.lookX+8)*17u+uint32_t(m->behavior.lookY+8)+
                       (int32_t(m->behavior.blinkUntil-m->now)>0?977u:0u);
    const bool pulp=c.carvedAt && m->now-c.carvedAt<500;
    const bool googly=carvedEyes[c.eyes%carveEyes]==EyesGoogly || (c.tab==0);
    if(key!=shownTreats || pulp || googly) {lv_obj_invalidate(treatCanvas);shownTreats=key;}
}
}
