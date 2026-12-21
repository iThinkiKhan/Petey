#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Experience.h"
#include "core/EventPolicy.h"
#include "ui/SoitLogo.h"
#include "Sprites.h"
#include "Config.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
namespace petey {
using namespace theme;
// Badge pages drawn on navy: the contact QR, the shared dark tools and, for the
// event, the night-sky home with Petey's jack-o'-lantern and the game.
static bool darkBadgePage(const Model &m) {
    const Page page=m.settings.mode==Mode::Badge && deskOnly(m.page)?Page::Home:m.page;
    return page==Page::Website || page==Page::Radio || page==Page::Play || page==Page::Home || page==Page::Patch ||
           page==Page::Treats || page==Page::Carve || page==Page::Crystal || page==Page::Gladiator || page==Page::Camera;
}
unsigned Ui::accent() const {return m->settings.mode==Mode::Desk?cyan:config::halloweenBadge?badgeOrange:amber;}
void Ui::begin(const Model &model,void *ctx,ActionSink callback,TextSink words) {
    m=&model;context=ctx;sink=callback;textSink=words;
    art::buildSprites();   // once, before any burst draws
    rebuild();
}
void Ui::bind(lv_obj_t *o,Action a,lv_event_code_t code) {
    if(bindingCount>=80) return;
    bindings[bindingCount]={this,a};lv_obj_add_event_cb(o,event,code,&bindings[bindingCount++]);
}
lv_obj_t *Ui::button(lv_obj_t *p,const char *text,int x,int y,int w,int h,Action a,bool primary) {
    const bool lightBadge=m->settings.mode==Mode::Badge && config::halloweenBadge &&
        m->page!=Page::Website && m->page!=Page::Radio && m->page!=Page::Play;
    auto *b=lv_btn_create(p);flat(b,primary?accent():lightBadge?badgeWhite:raised,14);lv_obj_set_pos(b,x,y);lv_obj_set_size(b,w,h);
    if(lightBadge && !primary) {lv_obj_set_style_border_width(b,1,0);lv_obj_set_style_border_color(b,color(badgeLine),0);}
    lv_obj_set_style_bg_color(b,color(line),LV_STATE_PRESSED);
    auto *l=label(b,text,0,0,w-8,&lv_font_montserrat_14,lightBadge?badgeNavy:primary?background:ink);
    lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);bind(b,a);return b;
}
// Hold the gear 1.2 s to open Settings. A release followed by a press within
// 300 ms is the same hold, so a touch controller that drops a sample or two
// from a still finger cannot reset it. A ring fills round the gear meanwhile.
constexpr uint32_t gearHoldMs=1200,gearGapMs=300;
void Ui::gearEvent(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const auto code=lv_event_get_code(e);const uint32_t now=lv_tick_get();
    if(code==LV_EVENT_PRESSED) {
        ++ui.gearPresses;
        if(!ui.gearHeldAt || now-ui.gearReleasedAt>gearGapMs) {ui.gearHeldAt=now;ui.gearFired=false;}
        ui.gearDown=true;
    } else if(code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST) {
        if(ui.gearDown) ui.gearLongest=std::max(ui.gearLongest,now-ui.gearHeldAt);
        ui.gearDown=false;ui.gearReleasedAt=now;
    }
}
void Ui::refreshGear() {
    if(!gear || !gearHeldAt) return;
    const uint32_t now=lv_tick_get();
    if(!gearDown && now-gearReleasedAt>gearGapMs) {gearHeldAt=0;lv_obj_invalidate(gear);return;}
    lv_obj_invalidate(gear);
    if(!gearFired && now-gearHeldAt>=gearHoldMs) {
        gearFired=true;gearLongest=std::max(gearLongest,now-gearHeldAt);
        if(sink) sink(context,{ActionType::Navigate,int(Page::Settings)});
    }
}
void Ui::drawGear(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    if(!ui.gearHeldAt) return;
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const uint32_t held=std::min(gearHoldMs,lv_tick_get()-ui.gearHeldAt);
    lv_draw_arc_dsc_t d;lv_draw_arc_dsc_init(&d);d.color=color(badgeOrange);d.width=3;d.rounded=1;
    const lv_point_t centre={lv_coord_t((a.x1+a.x2)/2),lv_coord_t(a.y1+18)};
    const uint16_t sweep=uint16_t(std::min<uint32_t>(359,359*held/gearHoldMs));
    if(sweep) lv_draw_arc(lv_event_get_draw_ctx(e),&d,&centre,13,270,uint16_t((270+sweep)%360));
}
// The touch controller can drop a sample from a still finger, so the finger
// that just changed page "taps" again on whatever sits under it on the new
// page (Camera and LiDAR share a corner). Real touches within this window of
// a page change are ignored; synthetic events (tests, serial) are not.
constexpr uint32_t pageTapGuardMs=400;
void Ui::event(lv_event_t *e) {
    auto &b=*static_cast<Binding*>(lv_event_get_user_data(e));auto &ui=*b.ui;
    if(lv_indev_get_act() && lv_tick_elaps(ui.pageShownAt)<pageTapGuardMs) return;
    Action a=b.action;
    if(a.type==ActionType::TypeInput || a.type==ActionType::TaskAdd) {ui.composeTask=a.type==ActionType::TaskAdd;ui.compose();return;}
    if(lv_event_get_code(e)==LV_EVENT_RELEASED) {
        a.value=lv_slider_get_value(lv_event_get_target(e));
    }
    if(a.type==ActionType::ModeDesk && ui.m->settings.mode==Mode::Badge && !ui.confirmDesk) {
        ui.confirmDesk=true;ui.deskConfirmation();return;
    }
    if(ui.sink) ui.sink(ui.context,a);
}
void Ui::title(const char *heading,const char *caption) {
    const bool lightBadge=m->settings.mode==Mode::Badge && config::halloweenBadge &&
        m->page!=Page::Radio && m->page!=Page::Website;
    if(landscape()) {
        label(root,heading,16,31,220,&lv_font_montserrat_24,ink);
        auto *note=label(root,caption,230,39,234,&lv_font_montserrat_12,muted);
        lv_obj_set_style_text_align(note,LV_TEXT_ALIGN_RIGHT,0);
    } else {
        label(root,heading,16,39,288,&lv_font_montserrat_28,lightBadge?badgeNavy:ink);
        label(root,caption,16,72,288,&lv_font_montserrat_12,lightBadge?badgeMuted:muted);
    }
}
void Ui::rebuild() {
    if(root) lv_obj_del(root);
    labPageChanged=false;
    bindingCount=0;confirmDesk=false;
    gladiatorCanvas=gladiatorStatus=gladiatorRange=gladiatorPower=nullptr;cameraImage=nullptr;cameraSequence=0;
    composePanel=textInput=nullptr;composeClosing=false;
    clockText=dateText=detail=readout=subtext=timerArc=timerButtonText=micBar=nullptr;
    labSummary=storageText=utilityText=labUp=labDown=nullptr;
    for(unsigned i=0;i<8;++i) labHealth[i]=labDetail[i]=labAge[i]=labBar[i]=nullptr;
    face=mouth=faceText=motionBall=motionReadout=radioList=radioChart=nullptr;series=nullptr;
    radioEmpty=nullptr;radar=nullptr;gear=nullptr;gearDown=false;gearHeldAt=0;takeover=patchField=patchScore=patchClock=treatCanvas=fortuneText=nullptr;
    shownTreats=UINT32_MAX;bubbleText[0]=0;bubbleIdle=true;
    builtBrightness=m->settings.badgeBrightness;builtVolume=m->settings.badgeVolume;
    for(auto &light:playLights) light=nullptr;
    playStatus=nullptr;
    builtPlayRevision=m->play.revision;
    eyes[0]=eyes[1]=pupils[0]=pupils[1]=nullptr;
    bubble=popCount=nullptr;pumpkin=largePumpkin=burstShown=takeoverPainted=false;burstCount=0;shownPopped=UINT32_MAX;
    memset(burstTiles,0,sizeof(burstTiles));
    faceEyeHeight=facePupilX=facePupilY=faceMouthHeight=-1;faceColor=-1;
    deskFace=deskShown=false;subtitle=nullptr;
    for(unsigned i=0;i<3;++i) tileCaption[i]=tileValue[i]=tileBar[i]=nullptr;
    // Public event pages have their own bright surface; the shared Radio and
    // Play pages retain their established dark controls and text contrast.
    const Page visiblePage=m->settings.mode==Mode::Badge && deskOnly(m->page)?Page::Home:m->page;
    const bool eventPage=m->settings.mode==Mode::Badge && config::halloweenBadge;
    builtLandscape=landscape();
    const int screenW=builtLandscape?480:320,screenH=builtLandscape?320:480;
    const int dockY=builtLandscape?274:426;
    const unsigned pageBg=eventPage && darkBadgePage(*m) && visiblePage!=Page::Radio && visiblePage!=Page::Play?badgeNavy:
        eventPage && visiblePage!=Page::Radio && visiblePage!=Page::Play?badgeWhite:background;
    root=box(lv_scr_act(),0,0,screenW,screenH,pageBg,0);
    lv_obj_set_style_bg_color(lv_scr_act(),color(pageBg),0);
    // Burst particles are drawn after every child, so they fly over the whole page.
    if(eventPage) lv_obj_add_event_cb(root,drawBurst,LV_EVENT_DRAW_POST,this);
    if(m->settings.mode==Mode::Desk) {
        for(int x=16;x<screenW;x+=32) box(root,x,builtLandscape?30:36,1,dockY-(builtLandscape?30:36),deskGrid,0);
        for(int y=builtLandscape?30:36;y<dockY;y+=32) box(root,0,y,screenW,1,deskGrid,0);
    }
    if(m->page!=builtPage) pageShownAt=lv_tick_get();
    builtMode=m->settings.mode;builtPage=m->page;builtProject=m->selectedProject;builtTimer=m->timers.selected;
    builtEventConnected=m->network.connected;builtLowBattery=lowEventBattery(m->hardware.power);
    if(eventPage) {
        const bool darkHeader=darkBadgePage(*m);
        box(root,0,0,320,36,darkHeader?badgeNavy:badgeWhite,0);
        // Jim's own logo, rendered from his PDF by tools/make_logo.py.
        auto *mark=lv_img_create(root);lv_img_set_src(mark,darkHeader?&soitLogoLight28:&soitLogo28);lv_obj_set_pos(mark,8,4);
        label(root,"IT COMPANY",44,12,160,&lv_font_montserrat_12,darkHeader?badgeWhite:badgeNavy);
        // Settings hide behind this gear, and only a long hold opens them: a
        // curious visitor can tap it all evening without changing a thing.
        gear=box(root,264,0,56,36,badgeNavy,0);lv_obj_set_style_bg_opa(gear,LV_OPA_TRANSP,0);
        lv_obj_add_flag(gear,LV_OBJ_FLAG_CLICKABLE);lv_obj_set_ext_click_area(gear,8);
        lv_obj_add_event_cb(gear,gearEvent,LV_EVENT_ALL,this);lv_obj_add_event_cb(gear,drawGear,LV_EVENT_DRAW_POST,this);
        auto *cog=label(gear,LV_SYMBOL_SETTINGS,0,10,56,&lv_font_montserrat_16,darkHeader?0x6F86B3:badgeLine);
        lv_obj_set_style_text_align(cog,LV_TEXT_ALIGN_CENTER,0);
        // Said openly on the badge whenever the microphone is listening.
        if(badgeListeningAllowed(*m)) {
            auto *hint=label(root,"SAY BOO!",186,12,78,&lv_font_montserrat_12,badgeOrange);
            lv_obj_set_style_text_align(hint,LV_TEXT_ALIGN_RIGHT,0);
        }
    } else label(root,"DESK  /  PRIVATE",16,13,145,&lv_font_montserrat_12,muted);
    status=label(root,"",builtLandscape?305:eventPage?190:116,13,builtLandscape?159:eventPage?84:188,&lv_font_montserrat_12,eventPage?red:muted);lv_obj_set_style_text_align(status,LV_TEXT_ALIGN_RIGHT,0);
    content=box(root,16,builtLandscape?64:98,builtLandscape?448:288,builtLandscape?210:316,pageBg,0);
    if(builtMode==Mode::Desk) lv_obj_set_style_bg_opa(content,LV_OPA_TRANSP,0);
    lv_obj_add_flag(content,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(content,LV_DIR_VER);
    lv_obj_set_scrollbar_mode(content,LV_SCROLLBAR_MODE_AUTO);
    if(builtMode==Mode::Desk) lv_obj_set_scrollbar_mode(content,LV_SCROLLBAR_MODE_OFF);
    if(builtMode==Mode::Badge) {
        lv_obj_set_style_width(content,2,LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(content,color(line),LV_PART_SCROLLBAR);
    }
    // Render boundary as well as controller boundary: an invalid private page
    // can never leak through a delayed model update after entering Badge Mode.
    switch(visiblePage) {
        case Page::Home: if(builtMode==Mode::Desk) companion();else badge();break;
        case Page::Tasks: tasks();break;
        case Page::Timers: timers();break;
        case Page::Voice: voice();break;
        case Page::Projects: projects();break;
        case Page::Gladiator: gladiator();break;
        case Page::Camera: camera();break;
        case Page::Website: website();break;
        case Page::Moods: moods();break;
        case Page::Radio: radio();break;
        case Page::Settings: settings();break;
        case Page::System: system();break;
        case Page::Utilities: utilities();break;
        case Page::Play: play();break;
        case Page::Patch: patch();break;
        case Page::Treats: treats();break;
        case Page::Carve: carvePage();break;
        case Page::Crystal: crystal();break;
    }
    box(root,0,dockY,screenW,screenH-dockY,eventPage?badgeWhite:surface,0);
    if(builtMode==Mode::Badge) {
        box(root,0,426,320,1,eventPage?badgeLine:line,0);
        // Project stories now live under More; the tab is the Pumpkin Patch game.
        // The event badge's last tab is Treats; its settings sit behind the gear.
        const bool event=config::halloweenBadge;
        const char *names[]={"Badge",event?"Game":"Projects","Connect",event?"Treats":"More"};
        const Page pages[]={Page::Home,event?Page::Patch:Page::Projects,Page::Website,event?Page::Treats:Page::Settings};
        const bool treat=visiblePage==Page::Moods || visiblePage==Page::Radio || visiblePage==Page::Carve || visiblePage==Page::Crystal;
        const Page selected=event?(treat?Page::Treats:visiblePage):(visiblePage==Page::Moods || visiblePage==Page::Radio?Page::Settings:visiblePage);
        for(unsigned i=0;i<4;++i) {
            auto *tab=button(root,names[i],4+79*i,431,75,44,{ActionType::Navigate,int(pages[i])});
            flat(tab,eventPage?badgeWhite:surface,10);
            auto *text=lv_obj_get_child(tab,0);lv_obj_set_style_text_font(text,&lv_font_montserrat_12,0);
            lv_obj_set_style_text_color(text,color(eventPage?(pages[i]==selected?badgeNavy:badgeMuted):(pages[i]==selected?accent():muted)),0);
            if(pages[i]==selected) box(root,23+79*i,426,36,3,accent(),1);
        }
    } else {
        // Petey is Home. The conversation belongs to him, and the radio and
        // device pages are reached from Setup.
        const char *names[]={"Petey","Tasks","Homelab","Timers","Setup"};
        const Page pages[]={Page::Home,Page::Tasks,Page::System,Page::Timers,Page::Settings};
        const Page selected=visiblePage==Page::Voice || visiblePage==Page::Play?Page::Home:
            visiblePage==Page::Radio || visiblePage==Page::Utilities?Page::Settings:visiblePage;
        for(unsigned i=0;i<5;++i) {
            auto *tab=button(root,names[i],builtLandscape?2+96*i:2+64*i,builtLandscape?277:431,builtLandscape?92:61,builtLandscape?39:44,{ActionType::Navigate,int(pages[i])});
            flat(tab,deskPanel,0);
            auto *text=lv_obj_get_child(tab,0);lv_obj_set_style_text_font(text,&lv_font_montserrat_12,0);
            // The whole tab's width, so "Homelab" fits the narrow portrait dock.
            lv_obj_set_width(text,builtLandscape?92:61);lv_obj_center(text);
            lv_obj_set_style_text_color(text,color(pages[i]==selected?cyan:muted),0);
            if(pages[i]==selected) box(root,builtLandscape?26+96*i:15+64*i,dockY,builtLandscape?44:34,2,cyan,1);
        }
    }
    notice=box(root,builtLandscape?68:12,builtLandscape?199:350,builtLandscape?344:296,68,accent(),14);
    lv_obj_add_flag(notice,LV_OBJ_FLAG_CLICKABLE);bind(notice,{ActionType::Dismiss});
    noticeText=label(notice,"",14,10,builtLandscape?316:268,&lv_font_montserrat_14,eventPage?badgeNavy:background);
    lv_obj_add_flag(notice,LV_OBJ_FLAG_HIDDEN);
    if(pumpkin) finaleScreen();   // last, so it covers everything when shown
    radioAt=bleAt=UINT32_MAX;renderedAt=m->now-200;refreshText();animateFace();
}
void Ui::deskConfirmation() {
    auto *shade=box(root,0,30,320,396,background,0);
    auto *card=box(shade,12,40,296,320,surface,20);
    lv_obj_set_style_border_width(card,1,0);lv_obj_set_style_border_color(card,color(line),0);
    label(card,"PRIVATE WORKSPACE",20,24,256,&lv_font_montserrat_12,amber);
    label(card,"Return to Desk?",20,58,256,&lv_font_montserrat_24);
    label(card,"Desk Mode can show your timers, network details and voice replies.",20,105,256,&lv_font_montserrat_16,muted);
    button(card,"Go to Desk",20,196,256,48,{ActionType::ModeDesk},true);
    button(card,"Stay in Badge",20,258,256,44,{ActionType::Navigate,int(Page::Home)});
}
void Ui::robot(lv_obj_t *p,int x,int y,int w,int h) {
    const bool large=m->settings.mode==Mode::Desk && m->page==Page::Voice;
    face=box(p,x,y,w,h,large?deskPanel:surface,24);
    lv_obj_set_style_border_width(face,1,0);lv_obj_set_style_border_color(face,color(line),0);
    lv_obj_add_flag(face,LV_OBJ_FLAG_CLICKABLE);bind(face,{large?ActionType::Talk:ActionType::Pet});
    for(unsigned i=0;i<2;++i) {
        eyes[i]=box(face,large?w/2-(landscape()?92:97)+int(i)*(landscape()?104:108):w/2-73+int(i)*88,large?(landscape()?35:55):26,large?(landscape()?81:86):58,large?(landscape()?82:92):60,accent(),large?35:22);
        pupils[i]=box(eyes[i],large?27:19,large?23:17,large?26:18,large?37:27,background,large?12:8);
        box(pupils[i],3,3,5,5,ink,3);
    }
    mouth=box(face,w/2-(large?23:15),large?(landscape()?145:171):102,large?46:30,large?7:4,accent(),4);
    if(m->settings.mode==Mode::Badge && config::halloweenBadge) {
        // A small crescent and stars give the face an event cue without
        // interrupting the eyes or the touch target.
        box(face,w-48,13,19,19,pumpkin,10);
        box(face,w-42,9,20,20,surface,10);
        box(face,26,22,4,4,twilight,2);
        box(face,37,36,3,3,twilight,2);
        box(face,w-67,37,3,3,twilight,2);
    }
    faceText=label(face,"CURIOUS BY DESIGN",0,h-24,w,&lv_font_montserrat_12,muted);
    lv_obj_set_style_text_align(faceText,LV_TEXT_ALIGN_CENTER,0);
}
void Ui::animateFace() {
    if(!face) return;
    if(deskFace) {animateCompanion();return;}
    if(pumpkin) {animatePumpkin();return;}
    const auto &v=m->voice;
    unsigned c=accent();
    if(m->settings.mode==Mode::Badge && config::halloweenBadge) c=m->page==Page::Moods?badgeOrange:badgeNavy;
    if(m->settings.mode==Mode::Desk) {
        if(v.state==VoiceState::Listening) c=cyan;
        if(v.state==VoiceState::Processing) c=amber;
        if(v.state==VoiceState::Error) c=red;
    }
    bool blink=int32_t(m->behavior.blinkUntil-m->now)>0;
    float x=float(m->behavior.lookX),y=float(m->behavior.lookY);
    if(m->hardware.motion.valid) {x=std::clamp(m->hardware.motion.x*12.0f,-10.0f,10.0f);y=std::clamp(-m->hardware.motion.y*8.0f,-6.0f,6.0f);}
    bool speaking=m->settings.mode==Mode::Desk && v.state==VoiceState::Speaking;
    const bool large=m->settings.mode==Mode::Desk && m->page==Page::Voice;
    const int eyeHeight=blink?7:large?(landscape()?82:92):60,pupilX=(large?(landscape()?27:29):19)+int(x),pupilY=(large?(landscape()?23:26):17)+int(y);
    const int mouthHeight=speaking?8+int(7*(1+std::sin(m->now/75.0f))):m->behavior.expression==Expression::Happy?10:m->behavior.expression==Expression::Playful?14:large?7:4;
    if(m->behavior.expression==Expression::Concern) c=amber;
    // Only write what actually moved; an unchanged style write still repaints.
    for(int i=0;i<2;++i) {
        if(eyeHeight!=faceEyeHeight) {lv_obj_set_height(eyes[i],eyeHeight);lv_obj_set_y(eyes[i],blink?(large?(landscape()?73:97):52):(large?(landscape()?35:55):26));}
        if(long(c)!=faceColor) lv_obj_set_style_bg_color(eyes[i],color(c),0);
        if(pupilX!=facePupilX || pupilY!=facePupilY) lv_obj_set_pos(pupils[i],pupilX,pupilY);
    }
    if(mouthHeight!=faceMouthHeight) lv_obj_set_height(mouth,mouthHeight);
    if(long(c)!=faceColor) lv_obj_set_style_bg_color(mouth,color(c),0);
    faceEyeHeight=eyeHeight;facePupilX=pupilX;facePupilY=pupilY;faceMouthHeight=mouthHeight;faceColor=c;
    const char *text=m->behavior.caption;
    if(m->settings.mode==Mode::Desk) {
        if(v.state==VoiceState::Listening) text="I'M LISTENING";
        else if(v.state==VoiceState::Processing) text="ASKING LOCAL_AI";
        else if(v.state==VoiceState::Speaking) text="HERE'S WHAT I FOUND";
        else if(m->interaction.state==Interaction::AskingLocalAi) text="ASKING LOCAL_AI";
        else if(m->interaction.state==Interaction::LocalProcessing) text="ON IT. RIGHT HERE.";
    } else if(config::halloweenBadge) {
        const bool active=int32_t(m->behavior.until-m->now)>0;
        if(m->page==Page::Moods) text=active?m->behavior.caption:"TAP A CHOICE BELOW";
        else text=active?m->behavior.badgeMood==0?"BOO!":m->behavior.badgeMood==1?"SWEET!":"HELLO!":"TAP ME!";
    } else text="TAP TO SAY HELLO";
    set(faceText,text);
}
void Ui::otaOverlay(const OtaState &s) {
    if(!otaPanel) {
        const int w=landscape()?480:320,h=landscape()?320:480;
        otaPanel=box(lv_layer_top(),0,0,w,h,background,0);
        // Swallow touches rather than letting them reach a page that cannot
        // respond until the transfer finishes.
        lv_obj_add_flag(otaPanel,LV_OBJ_FLAG_CLICKABLE);
        label(otaPanel,"P E T E Y",16,13,140,&lv_font_montserrat_12,accent());
        otaTitle=label(otaPanel,"",24,h/2-38,w-48,&lv_font_montserrat_16);
        otaBar=lv_bar_create(otaPanel);lv_obj_set_pos(otaBar,24,h/2+4);lv_obj_set_size(otaBar,w-48,6);
        lv_obj_set_style_bg_color(otaBar,color(line),LV_PART_MAIN);
        lv_obj_set_style_bg_color(otaBar,color(accent()),LV_PART_INDICATOR);
        otaDetail=label(otaPanel,"",24,h/2+24,w-48,&lv_font_montserrat_14,muted);
    }
    char text[64];
    if(s.phase==OtaPhase::Applying) snprintf(text,sizeof(text),"Restarting");
    else snprintf(text,sizeof(text),"Updating  %u%%",s.percent);
    set(otaTitle,text);
    lv_bar_set_value(otaBar,s.percent,LV_ANIM_OFF);
    set(otaDetail,s.phase==OtaPhase::Applying?"Image verified. Back in a moment."
                                             :"Keep power connected.");
    lv_refr_now(nullptr);
}
void Ui::otaDismiss() {
    if(!otaPanel) return;
    lv_obj_del(otaPanel);otaPanel=nullptr;otaTitle=otaDetail=otaBar=nullptr;
}
void Ui::update() {
    if(!m) return;
    if(composeClosing && composePanel) {lv_obj_del(composePanel);composePanel=textInput=nullptr;composeClosing=false;}
    if(labPageChanged || m->page!=builtPage || m->settings.mode!=builtMode || landscape()!=builtLandscape || m->selectedProject!=builtProject ||
       (m->page==Page::Timers && m->timers.selected!=builtTimer) || (m->page==Page::Play && m->play.revision!=builtPlayRevision) ||
       (m->page==Page::Tasks && m->settings.mode==Mode::Desk && tasksSignature()!=builtTasks) ||
       (m->page==Page::Patch && m->patch.revision!=builtPatchRevision) || (m->page==Page::Carve && m->treats.revision!=builtTreatsRevision) ||
       (m->settings.mode==Mode::Badge && builtLowBattery!=lowEventBattery(m->hardware.power)) ||
       (m->page==Page::Settings && m->settings.mode==Mode::Badge && builtEventConnected!=m->network.connected) ||
       (m->page==Page::Settings && m->settings.mode==Mode::Badge && config::halloweenBadge &&
        (m->settings.badgeBrightness!=builtBrightness || m->settings.badgeVolume!=builtVolume))) rebuild();
    // Bursts and the game animate at the panel's pace; the resting face needs 10 Hz.
    const bool gazing=fortuneText && m->treats.askedAt && m->now-m->treats.askedAt<crystalGazeMs;
    const bool carving=treatCanvas && !fortuneText && m->treats.carvedAt && m->now-m->treats.carvedAt<500;
    const bool moving=gearHeldAt || radar || (pumpkin && badgeBursting(*m)) || (patchField && m->patch.phase==PatchPhase::Playing) || gazing || carving;
    // The desk face eases between moods, and talks, at 20 Hz; at rest, 10 Hz.
    const bool expressive=deskFace && (deskEasing || moodMoves(deskMoodShown) || deskMood(*m)!=deskMoodShown);
    if(m->now-renderedAt<(moving?30u:expressive?50u:100u)) return;
    renderedAt=m->now;
    if(!m->sleeping) {animateFace();refreshText();refreshPlay();refreshPatch();refreshTreats();refreshGladiator();refreshCamera();}
    refreshGear();
}
void Ui::refreshText() {
    char text[1200];const auto &p=m->hardware.power;
    char power[32];
    if(p.present && p.battery && p.percent>=0) snprintf(power,sizeof(power),"%d%%%s",p.percent,p.charging?" +":"");
    else snprintf(power,sizeof(power),"%s",p.present&&p.usb?"USB":"Power --");
    if(m->settings.mode==Mode::Badge && config::halloweenBadge) {
        const bool low=p.present && p.battery && !p.usb && p.percent>=0 && p.percent<=10;
        if(low) snprintf(text,sizeof(text),"LOW %d%%",p.percent);
        else text[0]=0;
        // Written only on change: any style write repaints the whole panel, and
        // this runs ten times a second.
        const lv_color_t fill=color(darkBadgePage(*m)?badgeNavy:badgeWhite);
        const lv_opa_t opacity=low?LV_OPA_COVER:LV_OPA_TRANSP;
        if(lv_obj_get_style_bg_color(status,0).full!=fill.full) lv_obj_set_style_bg_color(status,fill,0);
        if(lv_obj_get_style_bg_opa(status,0)!=opacity) lv_obj_set_style_bg_opa(status,opacity,0);
    } else if(m->settings.mode==Mode::Badge) {
        if(p.present && (p.usb || (p.battery && p.percent>=0))) snprintf(text,sizeof(text),"PUBLIC  /  %s",power);
        else snprintf(text,sizeof(text),"PUBLIC DISPLAY");
    } else {
        // On battery, the charge sits beside the clock.
        char cell[12]="";if(p.present && p.battery && !p.usb && p.percent>=0) snprintf(cell,sizeof(cell),"%d%%  ",p.percent);
        snprintf(text,sizeof(text),"%s  %s%s",m->network.connected?"Wi-Fi":"Offline",cell,m->clock);
    }
    set(status,text);
    const unsigned statusColor=p.present && p.battery && !p.usb && p.percent>=0 && p.percent<=10?red:muted;
    if(lv_obj_get_style_text_color(status,0).full!=color(statusColor).full) lv_obj_set_style_text_color(status,color(statusColor),0);
    // On Petey's own page he says a timer is done himself, and his face is
    // what dismisses it.
    if(m->settings.mode==Mode::Desk && m->timers.alerts && !deskFace) {
        unsigned index=0;while(index<4 && !(m->timers.alerts&(1u<<index))) ++index;
        snprintf(text,sizeof(text),"%s timer complete\nTap to dismiss",m->timers.names[index]);set(noticeText,text);lv_obj_clear_flag(notice,LV_OBJ_FLAG_HIDDEN);
    } else if(m->settings.mode==Mode::Desk && !deskFace && m->notice[0] && m->now-m->noticeAt<5000) {set(noticeText,m->notice);lv_obj_clear_flag(notice,LV_OBJ_FLAG_HIDDEN);}
    else lv_obj_add_flag(notice,LV_OBJ_FLAG_HIDDEN);
    if(clockText) set(clockText,m->clock);if(dateText) set(dateText,m->date);
    if(m->settings.mode==Mode::Badge && detail && (m->page==Page::Home || deskOnly(m->page))) {
        static const char *const haunts[]={"I fix the tech that haunts you.","Haunted Wi-Fi? I'll exorcise it.",
            "Creepy-slow computer? I can help.","Ghosts in the printer? Call me.","Home & small-office tech help."};
        const char *publicText=config::halloweenBadge?haunts[(m->now/5000)%5]:"A little curiosity. A lot to explore.";
        for(const auto &n:m->notifications.items) if(m->notifications.visible(n,true,m->now,m->unixTime)) {
            snprintf(text,sizeof(text),"%s / %lus: %s",n.source,(unsigned long)((m->now-n.receivedAt)/1000),n.text);publicText=text;break;
        }
        set(detail,publicText);
    }
    if(deskFace) refreshCompanion();
    if(m->settings.mode==Mode::Desk && m->page==Page::Timers) {
        const auto &t=m->timers.current();unsigned seconds=(t.remaining+999)/1000;
        if(seconds>=3600) snprintf(text,sizeof(text),"%u:%02u:%02u",seconds/3600,(seconds/60)%60,seconds%60);
        else snprintf(text,sizeof(text),"%02u:%02u",seconds/60,seconds%60);
        set(readout,text);set(subtext,t.state==FocusTimer::Running?"DEEP WORK":t.state==FocusTimer::Paused?"PAUSED":t.state==FocusTimer::Done?"COMPLETE":"READY");
        if(timerArc) lv_arc_set_value(timerArc,t.duration?int(uint64_t(t.remaining)*1000/t.duration):0);
        set(timerButtonText,t.state==FocusTimer::Running?"Pause":"Start");
        unsigned elapsed=m->stopwatch.elapsed/1000;
        snprintf(text,sizeof(text),"Stopwatch  %02u:%02u:%02u",elapsed/3600,(elapsed/60)%60,elapsed%60);set(detail,text);
    }
    if(m->page==Page::Voice && m->settings.mode==Mode::Desk) {
        const char *answer=m->interaction.answer[0]?m->interaction.answer:m->voice.answer;
        const bool finished=!voiceBusy(m->voice.state) &&
            (m->interaction.state==Interaction::Reply || m->interaction.state==Interaction::Failed ||
             m->voice.state==VoiceState::Reply || m->voice.state==VoiceState::Error);
        set(subtext,finished && answer[0]?answer:m->interaction.state!=Interaction::Idle?interactionLabel(m->interaction.state):m->voice.message);
        set(readout,answer[0]?answer:"Tap Talk, then speak. Timers and touch controls work even without a bridge.");
        if(micBar) lv_bar_set_value(micBar,std::min(m->voice.rms/30,100u),LV_ANIM_OFF);
        snprintf(text,sizeof(text),"YOU SAID\n%s",m->voice.transcript[0]?m->voice.transcript:"Your words will appear here.");set(detail,text);
        lv_obj_update_layout(readout);lv_obj_set_y(detail,lv_obj_get_y(readout)+lv_obj_get_height(readout)+24);
    }
    if(m->settings.mode==Mode::Badge && m->page==Page::Settings && readout) {
        snprintf(text,sizeof(text),"%u%%",m->settings.badgeBrightness);set(readout,text);
    }
    if(m->settings.mode==Mode::Desk && m->page==Page::Settings && readout) {
        snprintf(text,sizeof(text),"%u%%",m->settings.deskBrightness);set(readout,text);
    }
    if(m->page==Page::Radio) refreshRadio();
    if(m->settings.mode==Mode::Desk && m->page==Page::System) refreshLab();
    if(m->settings.mode==Mode::Desk && m->page==Page::Utilities) refreshUtilities();
    if(m->settings.mode==Mode::Desk && m->page==Page::Tasks) refreshTasks();
}
}
