#include "ui/Arcade.h"
#include "ui/Theme.h"
#include <algorithm>
#include <array>
#include <string>
#include <cmath>
#include <cstdio>
#ifdef ESP_PLATFORM
#include "nvs.h"
#endif

namespace desktop {
using namespace theme;
namespace {
constexpr const char *names[]={"Meteor Storm","Scrap Merge","Mutant Match","Quick Draw","Neon Drift","Reactor Break","Swarm Protocol"};
constexpr const char *taglines[]={"Tap the falling rocks before they smash the bunker.","Swipe to smash scrap together. Can you build 2048?",
    "Flip two cards. Find all eight mutant pairs.","Two players, one light. Tap first when it turns green!",
    "Dodge traffic. Hold BOOST. Chase the horizon.","Drag the paddle. Catch multiball. Crack the reactor.","Drag to survive. Auto-fire. Choose your upgrades."};
constexpr const char *symbols[]={LV_SYMBOL_CHARGE,LV_SYMBOL_WARNING,LV_SYMBOL_SETTINGS,LV_SYMBOL_WIFI,LV_SYMBOL_BELL,LV_SYMBOL_BATTERY_FULL,LV_SYMBOL_GPS,LV_SYMBOL_EYE_OPEN};
constexpr uint32_t symbolColors[]={hazard,amber,foreground,ice,rust,toxic,alert,0xC1A0FF};
constexpr const char *quips[7][3]={
    {"The bunker held! Mostly.","Nice blasting, rock smasher!","Those meteors never stood a chance."},
    {"That's a lot of scrap!","I could build a whole new robot from that.","Smash, merge, repeat. Excellent."},
    {"Your memory beats my RAM!","Every mutant is back with its twin.","Sharp eyes, scavenger!"},
    {"Fastest finger in the wasteland!","What a showdown!","Rematch? I'm ready."},
    {"That highway goes on forever.","One more run? The neon is calling.","Scrap metal has never moved so fast."},
    {"That reactor needed a tune-up.","Multiball makes everything better.","Just one more wave..."},
    {"They brought a swarm. You brought upgrades.","The bunker will remember this run.","Next time: even more firepower."}};
void show(lv_obj_t *o,bool visible) {
    if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)==visible) lv_obj_set_flag(o,LV_OBJ_FLAG_HIDDEN,!visible);
}
void bgOpa(lv_obj_t *o,lv_opa_t opa) {if(lv_obj_get_style_bg_opa(o,LV_PART_MAIN)!=opa) lv_obj_set_style_bg_opa(o,opa,0);}
void borderOpa(lv_obj_t *o,lv_opa_t opa) {if(lv_obj_get_style_border_opa(o,LV_PART_MAIN)!=opa) lv_obj_set_style_border_opa(o,opa,0);}
void textOpa(lv_obj_t *o,lv_opa_t opa) {if(lv_obj_get_style_text_opa(o,LV_PART_MAIN)!=opa) lv_obj_set_style_text_opa(o,opa,0);}
void borderColor(lv_obj_t *o,uint32_t color) {
    const auto c=lv_color_hex(color);
    if(!lv_color_eq(lv_obj_get_style_border_color(o,LV_PART_MAIN),c)) lv_obj_set_style_border_color(o,c,0);
}
void borderWidth(lv_obj_t *o,int w) {if(lv_obj_get_style_border_width(o,LV_PART_MAIN)!=w) lv_obj_set_style_border_width(o,w,0);}
void textColor(lv_obj_t *o,uint32_t color) {
    const auto c=lv_color_hex(color);
    if(!lv_color_eq(lv_obj_get_style_text_color(o,LV_PART_MAIN),c)) lv_obj_set_style_text_color(o,c,0);
}
void geometry(lv_obj_t *o,int x,int y,int w,int h) {
    if(lv_obj_get_x(o)!=x || lv_obj_get_y(o)!=y) lv_obj_set_pos(o,x,y);
    if(lv_obj_get_width(o)!=w || lv_obj_get_height(o)!=h) lv_obj_set_size(o,w,h);
}
lv_obj_t *centered(lv_obj_t *parent,const char *value,const lv_font_t *font,uint32_t color) {
    auto *l=lv_label_create(parent);lv_label_set_text(l,value);
    lv_obj_set_style_text_font(l,font,0);lv_obj_set_style_text_color(l,lv_color_hex(color),0);
    lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);return l;
}
lv_obj_t *pad(lv_obj_t *parent,const char *caption,int x,int y,int w,int h,bool primary,lv_event_cb_t cb,void *user,lv_event_code_t code=LV_EVENT_CLICKED) {
    auto *b=box(parent,x,y,w,h,primary?amber:raised,5);outline(b,primary?amber:edge,2);
    lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b,lv_color_hex(pressed),LV_STATE_PRESSED);
    centered(b,caption,&lv_font_montserrat_20,primary?background:foreground);
    lv_obj_add_event_cb(b,cb,code,user);return b;
}
uint32_t tileColor(uint16_t v) {
    switch(v) {
    case 0:return 0x1A1930;case 2:return 0x343464;case 4:return 0x46428A;case 8:return 0x6252B8;case 16:return 0x9B4EC7;
    case 32:return 0xC54999;case 64:return 0xE56C79;case 128:return hazard;case 256:return 0x43D8C2;case 512:return toxic;
    case 1024:return 0x5CE0A0;case 2048:return ice;default:return 0xFF6BD5;
    }
}
}

uint32_t Arcade::time() const {return paused_?pauseGame_:now_+lv_tick_elaps(tickAt_)-pausedTotal_;}
uint32_t Arcade::nextSeed() {seed_=seed_*1664525u+1013904223u;return seed_^(time()*2654435761u);}

void Arcade::build(lv_obj_t *page,lv_obj_t *screen) {
    buildMenu(page);
    layer_=box(screen,0,0,800,480,background);
    lv_obj_add_flag(layer_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(layer_,LV_OBJ_FLAG_HIDDEN);
    for(int i=0;i<count;++i) {
        stages_[i]=box(layer_,0,62,800,418,0x101022);
        lv_obj_set_style_bg_grad_color(stages_[i],lv_color_hex(0x081B25),0);
        lv_obj_set_style_bg_grad_dir(stages_[i],LV_GRAD_DIR_VER,0);
        lv_obj_add_flag(stages_[i],LV_OBJ_FLAG_HIDDEN);
    }
    buildMeteor(stages_[0]);buildMerge(stages_[1]);buildMatch(stages_[2]);buildDuel(stages_[3]);
    for(int i=0;i<4;++i) {
        const int x=i==0?482:i==3?250:470;
        const int y=i==0?12:i==3?372:318;
        goals_[i]=label(stages_[i],"",x,y,300,&lv_font_montserrat_16,ice);
        auto *track=box(stages_[i],x,y+29,300,8,raised,4);
        progress_[i]=box(track,0,0,1,8,i==2?toxic:ice,4);
    }
    buildPlus();buildArt();
    feedback_=label(layer_,"",470,335,310,&lv_font_montserrat_24,toxic);
    lv_obj_add_flag(feedback_,LV_OBJ_FLAG_HIDDEN);
    buildHud();
}
void Arcade::buildMenu(lv_obj_t *page) {
    label(page,"Bunker Arcade",28,4,330,&lv_font_montserrat_32);
    label(page,"7 GAMES / ONE MORE RUN",390,17,390,&lv_font_montserrat_16,ice);
    const uint32_t accents[]={ice,toxic,neon,amber,neon,ice,toxic};
    const char *icons[]={LV_SYMBOL_CHARGE,LV_SYMBOL_WARNING,LV_SYMBOL_EYE_OPEN,LV_SYMBOL_WIFI,LV_SYMBOL_GPS,LV_SYMBOL_REFRESH,LV_SYMBOL_SETTINGS};
    for(int i=0;i<count;++i) {
        auto *card=box(page,28+(i%4)*188,50+(i/4)*136,180,126,surface,10);outline(card,accents[i],2);
        lv_obj_add_flag(card,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_color(card,lv_color_hex(amber),LV_STATE_PRESSED);
        lv_obj_add_event_cb(card,onCard,LV_EVENT_CLICKED,this);
        label(card,names[i],10,10,162,&lv_font_montserrat_20,accents[i]);
        label(card,taglines[i],10,40,160,&lv_font_montserrat_14,muted);
        cardBest_[i]=label(card,"",10,103,160,&lv_font_montserrat_14,accents[i]);
        label(card,icons[i],144,98,25,&lv_font_montserrat_16,accents[i]);
    }
    auto *note=box(page,592,186,180,126,0x10242B,10);outline(note,ice);
    label(note,"P4 AFTER HOURS",12,12,156,&lv_font_montserrat_16,ice);
    label(note,"Pause any run.\nKeep your records.\nLose track of time.",12,43,156,&lv_font_montserrat_14,muted);
}
void Arcade::buildHud() {
    auto *hud=box(layer_,0,0,800,56,surface);
    hazardTape(layer_,0,56,800,6);
    exitButton_=pad(hud,LV_SYMBOL_LEFT " Exit",10,7,112,42,false,onHud,this);
    title_=label(hud,"",136,14,205,&lv_font_montserrat_24);
    scoreLabel_=label(hud,"",340,8,150,&lv_font_montserrat_24,amber);
    lv_obj_set_style_text_align(scoreLabel_,LV_TEXT_ALIGN_RIGHT,0);
    bestLabel_=label(hud,"",310,36,180,&lv_font_unscii_16,muted);
    lv_obj_set_style_text_align(bestLabel_,LV_TEXT_ALIGN_RIGHT,0);
    modeButton_=pad(hud,"Vs Petey",344,7,146,42,false,onHud,this);
    pauseButton_=pad(hud,"Pause",500,7,112,42,false,onHud,this);
    restartButton_=pad(hud,"Again",626,7,164,42,true,onHud,this);
    pausePanel_=box(layer_,0,62,800,418,0x080B18);
    lv_obj_set_style_bg_opa(pausePanel_,LV_OPA_90,0);
    lv_obj_add_flag(pausePanel_,LV_OBJ_FLAG_CLICKABLE);show(pausePanel_,false);
    auto *pauseCard=box(pausePanel_,190,70,420,260,surface,20);outline(pauseCard,ice,2);
    label(pauseCard,"TAKE A BREATHER",40,30,360,&lv_font_montserrat_24,ice);
    label(pauseCard,"Your game is saved right here.\nTimers and Petey keep running.",40,85,340,&lv_font_montserrat_16,muted);
    resumeButton_=pad(pauseCard,"Resume",90,165,240,60,true,onHud,this);
    overPanel_=box(layer_,0,62,800,418,0x080B18);
    lv_obj_set_style_bg_opa(overPanel_,LV_OPA_90,0);
    lv_obj_add_flag(overPanel_,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(overPanel_,LV_OBJ_FLAG_HIDDEN);
    auto *result=box(overPanel_,150,40,500,330,surface,20);outline(result,ice,2);
    overTitle_=label(result,"",0,26,500,&lv_font_montserrat_32,ice);
    overText_=label(result,"",0,78,500,&lv_font_montserrat_20);
    starsLabel_=label(result,"",0,122,500,&lv_font_montserrat_32,hazard);
    lv_obj_set_style_text_align(starsLabel_,LV_TEXT_ALIGN_CENTER,0);
    overQuip_=label(result,"",30,180,440,&lv_font_montserrat_16,muted);
    for(auto *l:{overTitle_,overText_,overQuip_}) lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);
    againButton_=pad(result,"Play again",40,250,230,56,true,onHud,this);
    menuButton_=pad(result,"Menu",290,250,170,56,false,onHud,this);
}
void Arcade::buildMeteor(lv_obj_t *stage) {
    games::Rng stars;stars.seed(77);
    for(int i=0;i<46;++i) {auto *s=box(stage,stars.range(0,796),stars.range(0,280),2,2,i%5?dim:muted);(void)s;}
    // A ruined skyline behind the bunker.
    for(int x=0;x<800;) {
        const int w=stars.range(38,84),h=stars.range(26,90);
        box(stage,x,356-h,w,h,0x18140F);
        for(int wy=356-h+8;wy<350;wy+=14) if(stars.next()%3==0) {auto *win=box(stage,x+8+int(stars.next()%uint32_t(std::max(1,w-16))),wy,4,5,amber);lv_obj_set_style_bg_opa(win,LV_OPA_40,0);}
        x+=w+stars.range(0,10);
    }
    box(stage,0,356,800,62,0x1F1A12);box(stage,0,356,800,3,rust);
    for(int i=0;i<20;++i) box(stage,stars.range(0,790),stars.range(366,410),stars.range(4,12),3,0x2E2618,1);
    bunkerGlow_=box(stage,300,290,200,80,alert,40);lv_obj_set_style_bg_opa(bunkerGlow_,LV_OPA_TRANSP,0);
    bunker_=box(stage,320,306,160,70,0x4A3A28,34);outline(bunker_,0x8A6A45,2);
    box(stage,320,340,160,22,0x4A3A28);
    hazardTape(stage,320,350,160,8);
    box(bunker_,58,22,44,14,visor,4);
    tag(stage,"BUNKER",346,382,120);
    waveLabel_=label(stage,"",14,10,200,&lv_font_unscii_16,amber);
    tag(stage,"SHIELDS",14,36,90,muted);
    for(int i=0;i<games::MeteorGame::maxShields;++i) {shieldPips_[i]=box(stage,104+i*34,36,28,16,toxic,3);outline(shieldPips_[i],0xD8FFB0);}
    comboLabel_=label(stage,"",14,60,300,&lv_font_montserrat_24,hazard);
    overdriveButton_=pad(stage,"Charge 0%",592,343,194,60,false,onHud,this);
    for(int i=0;i<games::MeteorGame::maxMeteors;++i) {
        auto *m=meteors_[i]=box(stage,0,-100,56,56,0x5A3A22,LV_RADIUS_CIRCLE);
        lv_obj_add_flag(m,LV_OBJ_FLAG_OVERFLOW_VISIBLE);lv_obj_add_flag(m,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(m,20);outline(m,rust,3);
        auto *tail=box(m,0,0,10,30,amber,6);lv_obj_set_style_bg_opa(tail,LV_OPA_20,0);lv_obj_remove_flag(tail,LV_OBJ_FLAG_CLICKABLE);
        cores_[i]=box(m,0,0,20,20,amber,LV_RADIUS_CIRCLE);lv_obj_set_style_bg_opa(cores_[i],LV_OPA_60,0);
        lv_obj_add_event_cb(m,onMeteor,LV_EVENT_PRESSED,this);
        lv_obj_add_flag(m,LV_OBJ_FLAG_HIDDEN);
    }
    for(int i=0;i<games::MeteorGame::maxBlasts;++i) {
        blasts_[i]=box(stage,0,0,20,20,amber,LV_RADIUS_CIRCLE);lv_obj_set_style_bg_opa(blasts_[i],LV_OPA_TRANSP,0);
        outline(blasts_[i],amber,5);lv_obj_add_flag(blasts_[i],LV_OBJ_FLAG_HIDDEN);
        blastText_[i]=label(stage,"",0,0,80,&lv_font_montserrat_24,hazard);
        lv_obj_set_style_text_align(blastText_[i],LV_TEXT_ALIGN_CENTER,0);lv_obj_add_flag(blastText_[i],LV_OBJ_FLAG_HIDDEN);
    }
}
void Arcade::buildMerge(lv_obj_t *stage) {
    board_=box(stage,40,22,372,372,0x101020,18);outline(board_,edge,2);
    lv_obj_add_flag(board_,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(board_,onBoard,LV_EVENT_PRESSED,this);
    lv_obj_add_event_cb(board_,onBoard,LV_EVENT_RELEASED,this);
    for(int r=0;r<4;++r) for(int c=0;c<4;++c) {
        tiles_[r][c]=box(board_,10+c*90,10+r*90,82,82,tileColor(0),12);
        tileText_[r][c]=centered(tiles_[r][c],"",&lv_font_montserrat_32,foreground);
    }
    for(int i=0;i<16;++i) {
        slideTiles_[i]=box(board_,10,10,82,82,tileColor(2),12);
        slideText_[i]=centered(slideTiles_[i],"",&lv_font_montserrat_32,foreground);
        show(slideTiles_[i],false);
    }
    label(stage,"// SALVAGE YARD",450,22,320,&lv_font_unscii_16,amber);
    biggestLabel_=label(stage,"",450,46,320,&lv_font_montserrat_24);
    label(stage,"Swipe the board or tap the arrows.\nTwo matching scraps smash into one!",450,82,330,&lv_font_montserrat_16,muted);
    undoButton_=pad(stage,"Undo move",470,364,300,46,false,onHud,this);
    const char *arrows[]={LV_SYMBOL_LEFT,LV_SYMBOL_RIGHT,LV_SYMBOL_UP,LV_SYMBOL_DOWN};
    const int at[4][2]={{460,238},{660,238},{560,166},{560,238}};
    for(int i=0;i<4;++i) arrows_[i]=pad(stage,arrows[i],at[i][0],at[i][1],92,66,false,onArrow,this,LV_EVENT_PRESSED);
}
void Arcade::buildMatch(lv_obj_t *stage) {
    for(int i=0;i<games::MatchGame::cards;++i) {
        auto *card=cards_[i]=box(stage,40+(i%4)*100,12+(i/4)*100,92,92,raised,8);outline(card,edge,2);
        lv_obj_add_flag(card,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(card,onMatch,LV_EVENT_PRESSED,this);
        cardBack_[i]=box(card,8,8,72,72,0x1C1712,5);
        lv_obj_set_style_border_width(cardBack_[i],1,0);lv_obj_set_style_border_color(cardBack_[i],lv_color_hex(dim),0);
        centered(cardBack_[i],"?",&lv_font_montserrat_32,dim);
        cardFace_[i]=centered(card,"",&lv_font_montserrat_48,foreground);
        lv_obj_add_flag(cardFace_[i],LV_OBJ_FLAG_HIDDEN);
    }
    label(stage,"// MUTANT MATCH",470,18,300,&lv_font_unscii_16,amber);
    movesLabel_=label(stage,"",470,44,300,&lv_font_montserrat_48);
    pairsLabel_=label(stage,"",470,108,300,&lv_font_montserrat_20);
    clockLabel_=label(stage,"",470,138,300,&lv_font_montserrat_20,muted);
    matchHint_=label(stage,"Find the twins! Tap two cards.\nFewer moves is better.",470,186,310,&lv_font_montserrat_16,muted);
    peekButton_=pad(stage,"Peek / once per game",470,364,300,46,false,onHud,this);
}
void Arcade::buildDuel(lv_obj_t *stage) {
    const uint32_t tint[2]={0x22170A,0x0A1A20},accent[2]={amber,ice};
    for(int side=0;side<2;++side) {
        auto *half=halves_[side]=box(stage,side?404:0,0,396,418,tint[side]);
        lv_obj_add_flag(half,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(half,lv_color_hex(side?0x12313B:0x3C2810),LV_STATE_PRESSED);
        lv_obj_add_event_cb(half,onDuel,LV_EVENT_PRESSED,this);
        duelName_[side]=label(half,"",0,18,396,&lv_font_montserrat_24,accent[side]);
        duelScore_[side]=label(half,"0",0,150,396,&lv_font_montserrat_48,foreground);
        duelNote_[side]=label(half,"",0,330,396,&lv_font_montserrat_20,muted);
        for(auto *l:{duelName_[side],duelScore_[side],duelNote_[side]}) lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);
    }
    hazardTape(stage,396,0,8,418);
    signal_=box(stage,325,96,150,150,alert,LV_RADIUS_CIRCLE);outline(signal_,0x2A0E0A,6);
    signalText_=centered(signal_,"WAIT",&lv_font_montserrat_24,background);
    duelBanner_=label(stage,"",200,268,400,&lv_font_montserrat_20,foreground);
    lv_obj_set_style_text_align(duelBanner_,LV_TEXT_ALIGN_CENTER,0);
}

// ------------------------------------------------------------------- events
void Arcade::onCard(lv_event_t *e) {
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    auto *card=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    for(int i=0;i<count;++i) if(lv_obj_get_parent(self->cardBest_[i])==card) self->launch(Game(i));
}
void Arcade::onHud(lv_event_t *e) {
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    auto *target=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    if(target==self->exitButton_ || target==self->menuButton_) self->exit();
    else if(target==self->restartButton_ || target==self->againButton_) self->restart();
    else if(target==self->modeButton_) self->toggleDuelMode();
    else if(target==self->pauseButton_ || target==self->resumeButton_) self->togglePause();
    else if(target==self->undoButton_) self->undoMerge();
    else if(target==self->overdriveButton_) self->overdrive();
    else if(target==self->peekButton_) self->peek();
}
void Arcade::onMeteor(lv_event_t *e) {
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    auto *target=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    for(int i=0;i<games::MeteorGame::maxMeteors;++i) if(self->meteors_[i]==target) self->tapMeteor(i);
}
void Arcade::onBoard(lv_event_t *e) {
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    auto *indev=lv_event_get_indev(e);if(!indev) return;
    lv_point_t p;lv_indev_get_point(indev,&p);
    if(lv_event_get_code(e)==LV_EVENT_PRESSED) {self->swipeFrom_=p;self->swiping_=true;return;}
    if(!self->swiping_) return;
    self->swiping_=false;
    const int dx=p.x-self->swipeFrom_.x,dy=p.y-self->swipeFrom_.y;
    if(std::max(std::abs(dx),std::abs(dy))<28) return;
    if(std::abs(dx)>std::abs(dy)) self->swipe(dx<0?games::Direction::Left:games::Direction::Right);
    else self->swipe(dy<0?games::Direction::Up:games::Direction::Down);
}
void Arcade::onArrow(lv_event_t *e) {
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    auto *target=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    constexpr games::Direction d[]={games::Direction::Left,games::Direction::Right,games::Direction::Up,games::Direction::Down};
    for(int i=0;i<4;++i) if(self->arrows_[i]==target) self->swipe(d[i]);
}
void Arcade::onMatch(lv_event_t *e) {
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    auto *target=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    for(int i=0;i<games::MatchGame::cards;++i) if(self->cards_[i]==target) self->tapCard(i);
}
void Arcade::onDuel(lv_event_t *e) {
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    auto *target=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    self->tapDuel(target==self->halves_[1]?1:0);
}

// ------------------------------------------------------------------ actions
void Arcade::launch(Game game) {
    if(game==Game::None) {exit();return;}
    if(int(game)<0 || int(game)>=count) return;
    game_=game;
    if(int(game)>=4 && pixelImage_) lv_obj_set_parent(pixelImage_,stages_[int(game)]);
    for(int i=0;i<count;++i) show(stages_[i],i==int(game));
    show(layer_,true);
    text(title_,names[int(game)]);
    show(modeButton_,game==Game::Duel);
    show(scoreLabel_,game!=Game::Duel);show(bestLabel_,game!=Game::Duel);
    restart();
}
void Arcade::exit() {
    if(paused_) togglePause();
    if(sound_)sound_->stop();
    drift_.boost=false;game_=Game::None;swiping_=false;
    if(layer_) {show(overPanel_,false);show(layer_,false);}
}
void Arcade::restart() {
    if(paused_) togglePause();
    const uint32_t t=time();
    if(sound_){sound_->begin();sound(GameSound::Start);}
    record_=false;endedAt_=0;show(overPanel_,false);
    canUndo_=false;peekUsed_=false;peekUntil_=0;
    show(feedback_,false);
    std::fill(std::begin(matchLast_),std::end(matchLast_),-1);
    switch(game_) {
    case Game::Meteor:meteor_.reset(nextSeed(),t);break;
    case Game::Merge:merge_.reset(nextSeed());mergeMovedAt_=t;break;
    case Game::Match:match_.reset(nextSeed(),t);break;
    case Game::Duel:duel_.reset(nextSeed(),duelCpu_);break;
    case Game::Drift:drift_.reset(nextSeed(),t);break;
    case Game::Reactor:reactor_.reset(nextSeed(),t);break;
    case Game::Swarm:swarm_.reset(nextSeed(),t);break;
    default:return;
    }
    drift_.boost=false;
    if(upgradePanel_) show(upgradePanel_,false);
    if(boostButton_) show(boostButton_,game_==Game::Drift);
    if(plusStatus_) show(plusStatus_,int(game_)>=4);
    if(plusHint_) show(plusHint_,int(game_)>=4);
    renderHud();renderProgress();
    if(int(game_)>=4) renderPlus();
    switch(game_) {
    case Game::Meteor:renderMeteor();break;case Game::Merge:renderMerge();break;
    case Game::Match:renderMatch();break;case Game::Duel:renderDuel();break;default:break;
    }
}
void Arcade::togglePause() {
    if(!playing() || !lv_obj_has_flag(overPanel_,LV_OBJ_FLAG_HIDDEN)) return;
    const uint32_t wall=now_+lv_tick_elaps(tickAt_);
    drift_.boost=false;
    if(!paused_) {pauseGame_=time();pauseWall_=wall;paused_=true;}
    else {pausedTotal_+=uint32_t(wall-pauseWall_);paused_=false;}
    if(sound_){if(paused_)sound_->stop();else sound_->begin();}
    show(pausePanel_,paused_);text(lv_obj_get_child(pauseButton_,0),paused_?"Resume":"Pause");
}
void Arcade::toggleDuelMode() {
    duelCpu_=!duelCpu_;
    text(lv_obj_get_child(modeButton_,0),duelCpu_?"Vs Petey":"2 players");
    if(game_==Game::Duel) restart();
}
void Arcade::swipe(games::Direction d) {
    if(paused_ || game_!=Game::Merge || !lv_obj_has_flag(overPanel_,LV_OBJ_FLAG_HIDDEN)) return;
    const auto before=merge_;
    if(merge_.move(d)) {sound(merge_.score>before.score?GameSound::Merge:GameSound::Tap,unsigned(std::log2(merge_.biggest())));mergeUndo_=before;canUndo_=true;mergeMovedAt_=time();renderMerge();renderHud();renderProgress();}
}
void Arcade::undoMerge() {
    if(paused_ || game_!=Game::Merge || !canUndo_ || !lv_obj_has_flag(overPanel_,LV_OBJ_FLAG_HIDDEN)) return;
    merge_=mergeUndo_;merge_.slideCount=0;canUndo_=false;mergeMovedAt_=time()-300;renderMerge();renderHud();renderProgress();
}
void Arcade::overdrive() {
    if(paused_ || game_!=Game::Meteor) return;
    if(meteor_.overdrive(time())) {sound(GameSound::Power);feedbackAt_=time();text(feedback_,"OVERDRIVE!");show(feedback_,true);renderMeteor();renderHud();}
}
void Arcade::peek() {
    if(paused_ || game_!=Game::Match || peekUsed_ || match_.over) return;
    sound(GameSound::Power);peekUsed_=true;peekUntil_=time()+1200;renderMatch();renderProgress();
}
void Arcade::tapCard(int index) {
    if(paused_ || game_!=Game::Match || match_.over || (peekUntil_ && int32_t(time()-peekUntil_)<0)) return;
    const int pairs=match_.pairs;
    if(match_.tap(index,time())) {
        sound(match_.pairs>pairs?GameSound::Pair:match_.second>=0?GameSound::Miss:GameSound::Tap);
        if(match_.pairs>pairs) {feedbackAt_=time();text(feedback_,"PAIR FOUND!");show(feedback_,true);}
        renderMatch();renderHud();
    }
}
void Arcade::tapMeteor(int index) {
    if(paused_ || game_!=Game::Meteor || meteor_.over) return;
    if(index<0 || index>=games::MeteorGame::maxMeteors)return;
    const auto &m=meteor_.meteors[index];
    if(m.live)sound(m.gold?GameSound::Power:m.hp>1?GameSound::Bounce:GameSound::Blast);
    meteor_.hit(index,time());renderMeteor();renderHud();
}
void Arcade::tapDuel(int side) {
    if(paused_ || game_!=Game::Duel) return;
    const auto phase=duel_.phase;duel_.tap(side,time());
    if(duel_.phase!=phase)sound(duel_.falseStart?GameSound::Miss:GameSound::Tap);
    renderDuel();
}
void Arcade::gameOver(uint32_t score,bool lowerIsBetter) {
    const int g=int(game_);
    record_=score && (!best_[g] || (lowerIsBetter?score<best_[g]:score>best_[g]));
    if(record_) {best_[g]=score;saveBests();}
    endedAt_=time();
    if(sound_)sound_->engine=0;
    sound(game_==Game::Match?GameSound::Win:GameSound::Lose);
    char line[96]{};
    switch(game_) {
    case Game::Meteor:text(overTitle_,"BUNKER BREACHED");std::snprintf(line,sizeof(line),"Score %lu  /  %lu rocks smashed",(unsigned long)score,(unsigned long)meteor_.hits);break;
    case Game::Merge:text(overTitle_,"YARD IS FULL");std::snprintf(line,sizeof(line),"Score %lu  /  biggest scrap %u",(unsigned long)score,unsigned(merge_.biggest()));break;
    case Game::Match:text(overTitle_,"ALL PAIRS FOUND!");std::snprintf(line,sizeof(line),"%lu moves in %lu seconds",(unsigned long)score,(unsigned long)match_.seconds(endedAt_));break;
    default:break;
    }
    if(int(game_)>=4) {
        text(overTitle_,game_==Game::Drift?"END OF THE ROAD":game_==Game::Reactor?"REACTOR OFFLINE":"PROTOCOL COMPLETE");
        std::snprintf(line,sizeof(line),"Score %lu  /  %s %d",(unsigned long)score,
            game_==Game::Drift?"passed":game_==Game::Reactor?"wave":"kills",
            game_==Game::Drift?drift_.passed:game_==Game::Reactor?reactor_.wave:swarm_.kills);
    }
    if(game_!=Game::Duel) text(overText_,line);
    const int stars=game_==Game::Meteor?(score>=500?3:score>=150?2:score?1:0):
        game_==Game::Merge?(merge_.biggest()>=512?3:merge_.biggest()>=128?2:score?1:0):
        game_==Game::Match?(score<=10?3:score<=16?2:1):score>=2000?3:score>=500?2:score?1:0;
    const char *ratings[]={"TRY AGAIN","BRONZE / 1 STAR","SILVER / 2 STARS","GOLD / 3 STARS"};
    text(starsLabel_,ratings[stars]);
    char quip[96];std::snprintf(quip,sizeof(quip),"%s%s",record_?"NEW RECORD!  ":"",quips[g][nextSeed()%3]);
    text(overQuip_,quip);textColor(overQuip_,record_?toxic:muted);
    show(overPanel_,true);
}

// ------------------------------------------------------------------- render
void Arcade::renderProgress() {
    if(!playing()) return;
    int value=0,target=1;char line[80];
    switch(game_) {
    case Game::Meteor:
        value=int(meteor_.score%160);target=160;
        std::snprintf(line,sizeof(line),"NEXT WAVE / %d points",target-value);
        {char charge[32];std::snprintf(charge,sizeof(charge),meteor_.energy>=100?"OVERDRIVE!":"Charge %d%%",meteor_.energy);
        text(lv_obj_get_child(overdriveButton_,0),charge);lv_obj_set_state(overdriveButton_,LV_STATE_DISABLED,meteor_.energy<100);
        fill(overdriveButton_,meteor_.energy>=100?toxic:raised);}
        break;
    case Game::Merge:
        value=merge_.biggest();target=128;while(target<=value && target<2048) target*=2;
        std::snprintf(line,sizeof(line),"NEXT TILE / %d",target);
        lv_obj_set_state(undoButton_,LV_STATE_DISABLED,!canUndo_);break;
    case Game::Match:
        value=match_.pairs;target=8;std::snprintf(line,sizeof(line),"PAIRS FOUND / %d of 8",value);
        lv_obj_set_state(peekButton_,LV_STATE_DISABLED,peekUsed_);
        text(lv_obj_get_child(peekButton_,0),peekUsed_?"Peek used":"Peek / once per game");break;
    case Game::Duel:
        value=std::max(duel_.score[0],duel_.score[1]);target=games::DuelGame::target;
        std::snprintf(line,sizeof(line),"SHOWDOWN / first to %d",target);break;
    default:return;
    }
    text(goals_[int(game_)],line);const int width=std::clamp(value*300/target,1,300);
    if(lv_obj_get_width(progress_[int(game_)])!=width) lv_obj_set_width(progress_[int(game_)],width);
}
void Arcade::renderHud() {
    char line[48];
    switch(game_) {
    case Game::Meteor:
        std::snprintf(line,sizeof(line),"%lu",(unsigned long)meteor_.score);text(scoreLabel_,line);
        std::snprintf(line,sizeof(line),"BEST %lu",(unsigned long)best_[0]);text(bestLabel_,line);break;
    case Game::Merge:
        std::snprintf(line,sizeof(line),"%lu",(unsigned long)merge_.score);text(scoreLabel_,line);
        std::snprintf(line,sizeof(line),"BEST %lu",(unsigned long)best_[1]);text(bestLabel_,line);break;
    case Game::Match:
        std::snprintf(line,sizeof(line),"%d moves",match_.moves);text(scoreLabel_,line);
        if(best_[2]) std::snprintf(line,sizeof(line),"BEST %lu MOVES",(unsigned long)best_[2]);else std::snprintf(line,sizeof(line),"NO RECORD YET");
        text(bestLabel_,line);break;
    default:break;
    }
}
void Arcade::renderMeteor() {
    const auto &g=meteor_;const uint32_t t=time();
    for(int i=0;i<games::MeteorGame::maxMeteors;++i) {
        const auto &m=g.meteors[i];auto *o=meteors_[i];
        show(o,m.live);
        if(!m.live) continue;
        geometry(o,int(m.x)-m.size/2,int(m.y)-m.size/2,m.size,m.size);
        auto *tail=lv_obj_get_child(o,0);
        geometry(tail,m.size/3,-m.size*3/4,m.size/3,m.size);
        geometry(cores_[i],m.size/4,m.size/4,m.size/2-3,m.size/2-3);
        if(meteorArt_[i]){
            const auto *source=art_[m.gold?2:m.hp>1?1:0];
            if(lv_image_get_src(meteorArt_[i])!=source)lv_image_set_src(meteorArt_[i],source);
            lv_image_set_scale(meteorArt_[i],uint32_t(m.size*256/56));lv_obj_set_pos(meteorArt_[i],-m.size*4/56,-m.size*40/56);
        }
        fill(o,m.gold?hazard:m.hp>1?0x5C5A55:0x5A3A22);
        borderColor(o,m.gold?0xFFF2B0:m.hp>1?0xB8B8B0:rust);borderWidth(o,m.hp>1?5:3);
        fill(cores_[i],m.gold?0xFFFFFF:amber);
    }
    for(int i=0;i<games::MeteorGame::maxBlasts;++i) {
        const auto &b=g.blasts[i];
        const float k=std::min(1.f,uint32_t(t-b.at)/420.f);
        const bool live=b.live && k<1.f;
        show(blasts_[i],live);show(blastText_[i],b.live && uint32_t(t-b.at)<650);
        if(!b.live) continue;
        if(live) {
            const int r=int(14+62*k);
            geometry(blasts_[i],int(b.x)-r,int(b.y)-r,2*r,2*r);
            borderColor(blasts_[i],b.gold?toxic:amber);borderOpa(blasts_[i],lv_opa_t(255*(1-k)));
        }
        char pts[12];std::snprintf(pts,sizeof(pts),"+%d",b.points);text(blastText_[i],pts);
        geometry(blastText_[i],int(b.x)-40,int(b.y)-30-int(uint32_t(t-b.at)/12),80,30);
        textColor(blastText_[i],b.gold?toxic:hazard);
    }
    bgOpa(bunkerGlow_,g.impact?lv_opa_t(150):lv_opa_t(LV_OPA_TRANSP));
    fill(bunker_,g.impact?0x7A2A1E:0x4A3A28);
    char line[48];
    std::snprintf(line,sizeof(line),"WAVE %d",g.level);text(waveLabel_,line);
    for(int i=0;i<games::MeteorGame::maxShields;++i) {fill(shieldPips_[i],i<g.shields?toxic:0x2A2219);borderOpa(shieldPips_[i],i<g.shields?LV_OPA_COVER:LV_OPA_30);}
    if(g.combo>=3 && uint32_t(t-g.lastHit)<1400) {std::snprintf(line,sizeof(line),"x%d COMBO!",g.combo);text(comboLabel_,line);}
    else text(comboLabel_,"");
}
void Arcade::renderMerge() {
    const uint32_t age=uint32_t(time()-mergeMovedAt_);
    const bool sliding=merge_.slideCount && age<110;
    const bool fresh=age>=110 && age<350;
    for(int r=0;r<4;++r) for(int c=0;c<4;++c) {
        const uint16_t v=sliding?0:merge_.cell[r][c];
        fill(tiles_[r][c],tileColor(v));
        char value[8];if(v) std::snprintf(value,sizeof(value),"%u",unsigned(v));else value[0]=0;
        text(tileText_[r][c],value);
        textColor(tileText_[r][c],v>=128 && v<=2048?background:foreground);
        const lv_font_t *font=v>=1024?&lv_font_montserrat_24:&lv_font_montserrat_32;
        if(lv_obj_get_style_text_font(tileText_[r][c],LV_PART_MAIN)!=font) lv_obj_set_style_text_font(tileText_[r][c],font,0);
        const uint8_t pop=fresh?merge_.pop[r][c]:0;
        const float phase=age<110?0.f:std::min(1.f,(age-110)/240.f);
        const int inset=pop?int((pop==2?-5.f:12.f)*std::sin(phase*3.14159265f)):0;
        geometry(tiles_[r][c],10+c*90+inset,10+r*90+inset,82-2*inset,82-2*inset);
        borderWidth(tiles_[r][c],pop?3:0);borderColor(tiles_[r][c],pop==2?0xFFFFFF:amber);
    }
    for(unsigned i=0;i<16;++i) {
        const bool visible=sliding && i<merge_.slideCount;show(slideTiles_[i],visible);
        if(!visible) continue;
        const auto &s=merge_.slides[i];const float linear=std::min(1.f,age/110.f),ease=1-(1-linear)*(1-linear);
        geometry(slideTiles_[i],10+int((s.fromCol+(s.toCol-s.fromCol)*ease)*90),10+int((s.fromRow+(s.toRow-s.fromRow)*ease)*90),82,82);
        fill(slideTiles_[i],tileColor(s.value));char value[8];std::snprintf(value,sizeof(value),"%u",unsigned(s.value));text(slideText_[i],value);
        textColor(slideText_[i],s.value>=128 && s.value<=2048?background:foreground);
        const lv_font_t *font=s.value>=1024?&lv_font_montserrat_24:&lv_font_montserrat_32;
        if(lv_obj_get_style_text_font(slideText_[i],LV_PART_MAIN)!=font) lv_obj_set_style_text_font(slideText_[i],font,0);
    }
    char line[48];
    if(merge_.won) std::snprintf(line,sizeof(line),"SCRAP KING!  %u",unsigned(merge_.biggest()));
    else std::snprintf(line,sizeof(line),"Biggest scrap: %u",unsigned(merge_.biggest()));
    text(biggestLabel_,line);textColor(biggestLabel_,merge_.won?toxic:foreground);
}
void Arcade::renderMatch() {
    const auto &g=match_;
    for(int i=0;i<games::MatchGame::cards;++i) {
        const int state=int(g.state[i]);
        if(state!=matchLast_[i]) {matchLast_[i]=state;matchFlipAt_[i]=time();}
        const float phase=std::min(1.f,uint32_t(time()-matchFlipAt_[i])/220.f);
        const int inset=int(17*std::sin(phase*3.14159265f));
        geometry(cards_[i],40+(i%4)*100+inset,12+(i/4)*100,92-2*inset,92);
        const bool up=g.state[i]!=games::MatchGame::Hidden || (peekUntil_ && int32_t(time()-peekUntil_)<0);
        show(cardBack_[i],!up);show(cardFace_[i],up && !mutantArt_[i]);
        if(mutantArt_[i]){show(mutantArt_[i],up);const auto *source=art_[4+g.face[i]];if(lv_image_get_src(mutantArt_[i])!=source)lv_image_set_src(mutantArt_[i],source);}
        const uint32_t color=symbolColors[g.face[i]];
        if(up) {text(cardFace_[i],symbols[g.face[i]]);textColor(cardFace_[i],color);}
        const bool matched=g.state[i]==games::MatchGame::Matched;
        fill(cards_[i],up?visor:raised);
        borderColor(cards_[i],matched?toxic:up?color:edge);
        textOpa(cardFace_[i],matched?LV_OPA_60:LV_OPA_COVER);
    }
    char line[48];
    std::snprintf(line,sizeof(line),"%d",g.moves);text(movesLabel_,line);
    std::snprintf(line,sizeof(line),"moves  /  %d of 8 pairs",g.pairs);text(pairsLabel_,line);
    const uint32_t s=g.seconds(time());
    std::snprintf(line,sizeof(line),"Time %lu:%02lu",(unsigned long)(s/60),(unsigned long)(s%60));text(clockLabel_,line);
}
void Arcade::renderDuel() {
    const auto &g=duel_;using Phase=games::DuelGame::Phase;
    const char *who[2]={"PLAYER 1",g.cpu?"PETEY":"PLAYER 2"};
    for(int side=0;side<2;++side) {
        text(duelName_[side],who[side]);
        for(int i=0;i<5;++i)fill(duelPips_[side][i],i<g.score[side]?(side?ice:amber):0x24303B);
        char n[8];std::snprintf(n,sizeof(n),"%d",g.score[side]);text(duelScore_[side],n);
        char note[48]="";
        if(g.phase==Phase::Ready) std::snprintf(note,sizeof(note),"%s",g.cpu && side?"Ready when you are!":"Tap to start");
        else if(g.phase==Phase::Waiting) std::snprintf(note,sizeof(note),"Wait for green...");
        else if(g.phase==Phase::Draw) std::snprintf(note,sizeof(note),"TAP!");
        else if(g.winner==side) {
            if(g.falseStart) std::snprintf(note,sizeof(note),"Wins! (too early over there)");
            else std::snprintf(note,sizeof(note),"Wins!  %lu ms",(unsigned long)g.reaction);
        } else if(g.falseStart) std::snprintf(note,sizeof(note),"Too early!");
        text(duelNote_[side],note);
        textColor(duelNote_[side],g.phase==Phase::Draw?toxic:g.winner==side?hazard:muted);
    }
    const bool go=g.phase==Phase::Draw;
    textColor(signalText_,go?background:foreground);
    fill(signal_,go?toxic:g.phase==Phase::Waiting?alert:g.phase==Phase::Ready?amber:edge);
    text(signalText_,go?"DRAW!":g.phase==Phase::Waiting?"WAIT":g.phase==Phase::Ready?"READY":g.phase==Phase::Over?"DONE":"...");
    char banner[64];
    if(g.phase==Phase::Over) std::snprintf(banner,sizeof(banner),"%s wins the showdown!",who[g.score[1]>g.score[0]]);
    else std::snprintf(banner,sizeof(banner),"First to %d wins",games::DuelGame::target);
    text(duelBanner_,banner);
}
void Arcade::tick(uint32_t now) {
    now_=now;tickAt_=lv_tick_get();
    if(!bestsLoaded_) loadBests();
    for(int i=0;i<count;++i) {
        char line[40];
        if(!best_[i]) std::snprintf(line,sizeof(line),i==3?"VS PETEY: 0 WINS":"NO RECORD YET");
        else if(i==2) std::snprintf(line,sizeof(line),"BEST %lu MOVES",(unsigned long)best_[i]);
        else if(i==3) std::snprintf(line,sizeof(line),"VS PETEY: %lu WINS",(unsigned long)best_[i]);
        else std::snprintf(line,sizeof(line),"BEST %lu",(unsigned long)best_[i]);
        text(cardBest_[i],line);
    }
    if(!playing() || paused_) return;
    if(endedAt_ && uint32_t(time()-endedAt_)>650 && sound_)sound_->stop();
    const uint32_t gameNow=time();
    if(uint32_t(gameNow-feedbackAt_)>850) show(feedback_,false);
    else if(!lv_obj_has_flag(feedback_,LV_OBJ_FLAG_HIDDEN)) lv_obj_set_y(feedback_,335-int(uint32_t(gameNow-feedbackAt_)/35));
    renderProgress();
    if(int(game_)>=4) {tickPlus(gameNow);return;}
    const bool ended=!lv_obj_has_flag(overPanel_,LV_OBJ_FLAG_HIDDEN);
    switch(game_) {
    case Game::Meteor:
        {const int shields=meteor_.shields;meteor_.update(gameNow);if(meteor_.shields<shields)sound(GameSound::Hurt);}
        renderMeteor();renderHud();
        if(meteor_.over && !ended) gameOver(meteor_.score);
        break;
    case Game::Merge:
        if(uint32_t(gameNow-mergeMovedAt_)<400) renderMerge();
        if(merge_.over && !ended) gameOver(merge_.score);
        break;
    case Game::Match:
        match_.update(gameNow);renderMatch();renderHud();
        if(match_.over && !ended && uint32_t(gameNow-match_.finished)>600) gameOver(uint32_t(match_.moves),true);
        break;
    case Game::Duel:{
        const auto before=duel_.phase;
        duel_.update(gameNow);renderDuel();
        if(before!=duel_.phase && duel_.phase==games::DuelGame::Phase::Draw)sound(GameSound::Signal);
        if(before!=duel_.phase && duel_.phase==games::DuelGame::Phase::Result)sound(GameSound::Miss);
        if(duel_.phase==games::DuelGame::Phase::Over && before!=duel_.phase) {
            endedAt_=gameNow;sound(GameSound::Win);
            const bool kidsWon=duel_.score[0]>duel_.score[1];
            if(duel_.cpu && kidsWon) {++best_[3];saveBests();}
            char title[48];std::snprintf(title,sizeof(title),"%s WINS!",duel_.score[1]>duel_.score[0]?(duel_.cpu?"PETEY":"PLAYER 2"):"PLAYER 1");
            text(overTitle_,title);
            text(starsLabel_,kidsWon?"SHOWDOWN CHAMPION":"REMATCH?");
            char score[48];std::snprintf(score,sizeof(score),"Final score  %d - %d",duel_.score[0],duel_.score[1]);text(overText_,score);
            text(overQuip_,duel_.cpu && !kidsWon?"Beep boop! Want a rematch?":quips[3][nextSeed()%3]);
            textColor(overQuip_,muted);show(overPanel_,true);
        }
        break;
    }
    default:break;
    }
}
void Arcade::loadBests() {
#ifdef ESP_PLATFORM
    nvs_handle_t prefs;
    if(nvs_open("petey",NVS_READONLY,&prefs)!=ESP_OK) {
        // NVS is initialized by the assistant worker; retry on later ticks.
        if(++loadTries_<300) return;
        bestsLoaded_=true;return;
    }
    size_t size=sizeof(best_);uint32_t stored[count]{};
    if(nvs_get_blob(prefs,"arcade",stored,&size)==ESP_OK && size%sizeof(uint32_t)==0 && size<=sizeof(stored)) std::copy(stored,stored+size/sizeof(uint32_t),best_);
    nvs_close(prefs);
#endif
    bestsLoaded_=true;
}
void Arcade::saveBests() {
#ifdef ESP_PLATFORM
    nvs_handle_t prefs;
    if(nvs_open("petey",NVS_READWRITE,&prefs)!=ESP_OK) return;
    if(nvs_set_blob(prefs,"arcade",best_,sizeof(best_))==ESP_OK) nvs_commit(prefs);
    nvs_close(prefs);
#endif
}
}
