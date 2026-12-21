#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Experience.h"
#include "ui/SoitLogo.h"
#include "BadgeArt.h"
#include "Sprites.h"
#include "Config.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
namespace petey {
using namespace theme;
uint8_t badgeDrawSkip=0;
using namespace art;
void Ui::pumpkinFace(lv_obj_t *parent,int x,int y,int w,int h,const lv_area_t &body,bool large) {
    face=box(parent,x,y,w,h,badgeNavy,large?0:18);
    // The home sky is the page itself; skip a redundant full-width fill.
    if(large) lv_obj_set_style_bg_opa(face,LV_OPA_TRANSP,0);
    lv_obj_add_flag(face,LV_OBJ_FLAG_CLICKABLE);bind(face,{ActionType::Pet,-1});
    lv_obj_add_event_cb(face,drawPumpkin,LV_EVENT_DRAW_MAIN,this);
    head=body;pumpkin=true;largePumpkin=large;shownPose={};shownPose.eyes=0xFF;
    lv_obj_update_layout(face);lv_area_t a;lv_obj_get_coords(face,&a);
    burstX=a.x1+(body.x1+body.x2)/2;burstY=a.y1+(body.y1+body.y2)/2;
}
void Ui::drawPumpkin(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const Painter p{lv_event_get_draw_ctx(e)};
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    if(ui.largePumpkin) {
        if(!(badgeDrawSkip&1)) drawSky(p,a);
        if(ui.bubble) {
            // The speech bubble's tail points down at Petey's head.
            const float bx=lv_obj_get_x(ui.bubble)+a.x1,by=lv_obj_get_y(ui.bubble)+a.y1+lv_obj_get_height(ui.bubble);
            p.triangle(bx+16,by-4,bx+42,by-4,bx+4,by+16,ui.bubbleIdle?badgeWhite:badgeOrange);
        }
    }
    drawHead(p,a.x1+ui.head.x1,a.y1+ui.head.y1,lv_area_get_width(&ui.head),lv_area_get_height(&ui.head),ui.pose,ui.largePumpkin);
}
namespace {
// Everything drawWitch can touch: the corners of her local extent (broom tail
// to nose, hat tip to straw), mirrored by her direction and turned by the tilt.
lv_area_t witchBounds(float x,float y,float s,float dir,float tilt) {
    const float c=std::cos(tilt),sn=std::sin(tilt);
    float x1=1e9f,y1=1e9f,x2=-1e9f,y2=-1e9f;
    for(float lx:{-0.9f,0.62f}) for(float ly:{-0.74f,0.36f}) {
        const float fx=lx*dir,px=x+s*(fx*c-ly*sn),py=y+s*(fx*sn+ly*c);
        x1=std::min(x1,px);y1=std::min(y1,py);x2=std::max(x2,px);y2=std::max(y2,py);
    }
    return {lv_coord_t(std::floor(x1)-3),lv_coord_t(std::floor(y1)-3),lv_coord_t(std::ceil(x2)+3),lv_coord_t(std::ceil(y2)+3)};
}
constexpr unsigned trailSparks=4;constexpr uint32_t trailStepMs=45;
}
// The face object is the whole sky, 320 x 262 on the home page, and resting
// Petey changes pose several times a second: a blink, a glance as the badge
// tilts, a candle flicker. Each touches only part of the carving, so repaint
// just that part; only a change of shape (a squash, a shake, the lid, lights
// out) repaints the head. The extents follow drawHead in BadgeArt.h.
void Ui::invalidatePose(const PumpkinPose &was,const PumpkinPose &now) {
    if(was.eyes==0xFF) {lv_obj_invalidate(face);return;}   // first paint
    lv_area_t a;lv_obj_get_coords(face,&a);
    const float w0=lv_area_get_width(&head),h0=lv_area_get_height(&head),bottom=a.y1+head.y1+h0;
    auto mark=[&](float x1,float y1,float x2,float y2) {
        const lv_area_t r={lv_coord_t(std::floor(x1)-4),lv_coord_t(std::floor(y1)-4),lv_coord_t(std::ceil(x2)+4),lv_coord_t(std::ceil(y2)+4)};
        lv_obj_invalidate_area(face,&r);
    };
    auto frame=[&](const PumpkinPose &q,float &cx,float &by,float &w,float &h) {
        const float s=q.stretch/100.0f;
        cx=a.x1+head.x1+w0/2+q.shake;w=w0*(1-0.07f*s);h=h0*(1+0.08f*s);by=bottom-h;
    };
    if(was.stretch!=now.stretch || was.shake!=now.shake || was.lid!=now.lid || was.dark!=now.dark) {
        for(const auto *q:{&was,&now}) {
            float cx,by,w,h;frame(*q,cx,by,w,h);
            mark(cx-w/2,by-0.16f*h+(q->lid>-400?std::min(0,int(q->lid)):0),cx+w/2,bottom);
        }
        return;
    }
    float cx,by,w,h;frame(now,cx,by,w,h);
    const bool glow=was.glow!=now.glow;
    if(glow || was.eyes!=now.eyes || was.lookX!=now.lookX || was.lookY!=now.lookY)
        mark(cx-0.35f*w,by+0.10f*h,cx+0.35f*w,by+0.52f*h);
    if(glow || was.nose!=now.nose) {
        const float ny=by+0.535f*h;
        mark(cx-0.24f*w,ny-0.09f*w,cx+0.24f*w,ny+0.09f*w);
    }
    if(glow || was.mouth!=now.mouth) mark(cx-0.35f*w,by+0.36f*h,cx+0.35f*w,bottom);
}
void Ui::drawBurst(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const auto &b=ui.m->behavior;
    // Only over Petey's own pages: leaving for settings ends the show.
    if(!ui.pumpkin || !ui.burstShown || (badgeDrawSkip&8)) return;
    const Painter p{lv_event_get_draw_ctx(e)};
    const BurstKind kind=BurstKind(b.burstKind);const uint32_t elapsed=ui.burstElapsed;
    const lv_area_t &clip=*p.ctx->clip_area;
    for(unsigned i=0;i<ui.burstCount;++i) {
        const auto &q=ui.burstNow[i];
        // Most particles miss most of the areas being repainted.
        const float h=q.size*0.75f+4;
        if(q.x+h<clip.x1 || q.x-h>clip.x2 || q.y+h<clip.y1 || q.y-h>clip.y2) continue;
        const lv_opa_t opa=lv_opa_t(std::clamp(q.opacity,0.0f,1.0f)*255);
        switch(q.kind) {
            // A pre-rendered sprite where one fits; live shapes while tiny.
            case ParticleKind::Pumpkin:
                if(auto *s=pumpkinSprite(q.size,0.55f+0.45f*std::fabs(std::cos(q.spin)))) drawSprite(p,*s,q.x,q.y);
                else drawMiniPumpkin(p,q.x,q.y,q.size,q.spin);
                break;
            case ParticleKind::CandyCorn:
                if(auto *s=candySprite(q.size,q.spin*0.45f)) drawSprite(p,*s,q.x,q.y);else drawCandyCorn(p,q.x,q.y,q.size,q.spin);
                break;
            case ParticleKind::Spark:drawSpark(p,q.x,q.y,q.size,opa);break;
            case ParticleKind::Ghost:
                if(auto *s=ghostSprite(q.size)) drawSprite(p,*s,q.x,q.y,opa);else drawGhost(p,q.x,q.y,q.size,opa);
                break;
            case ParticleKind::Bat:
                if(auto *s=batSprite(q.size,q.spin)) drawSprite(p,*s,q.x,q.y);else drawBat(p,q.x,q.y,q.size,q.spin,batBody);
                break;
        }
    }
    float x,y,dx,dy,scale;
    const float headTop=ui.burstY-0.5f*lv_area_get_height(&ui.head),size=ui.largePumpkin?70:56;
    if(kind==BurstKind::Finale && witchAt(elapsed,ui.burstX,headTop,x,y,dx,dy,scale)) {
        // A short trail of sparkles marks where she has just been.
        for(unsigned k=1;k<=trailSparks;++k) {
            float tx,ty,tdx,tdy,ts;
            if(elapsed>k*trailStepMs && witchAt(elapsed-k*trailStepMs,ui.burstX,headTop,tx,ty,tdx,tdy,ts))
                drawSpark(p,tx-(tdx>=0?1:-1)*0.5f*size,ty+0.1f*size,12-2.0f*k,lv_opa_t(255-50*k));
        }
        const float dir=dx>=0?1:-1,tilt=std::clamp(std::atan2(dy,std::fabs(dx)),-0.45f,0.45f)*dir;
        drawWitch(p,x,y,size*scale,dir,tilt,false,elapsed/1000.0f);
    }
}
// A full-screen repaint costs about 45 ms on the board, 13 of it just filling
// the background, so a burst repaints only the 40 px tiles its particles (and
// the witch) cover this frame or covered last frame, row by row.
void Ui::invalidateBurst(bool bursting) {
    constexpr int tile=40,columns=8,rows=12;
    uint8_t now[rows]={};
    auto mark=[&](float x,float y,float half) {
        const int c0=std::clamp(int((x-half)/tile),0,columns-1),c1=std::clamp(int((x+half)/tile),0,columns-1);
        const int r0=std::clamp(int((y-half)/tile),0,rows-1),r1=std::clamp(int((y+half)/tile),0,rows-1);
        for(int r=r0;r<=r1;++r) for(int c=c0;c<=c1;++c) now[r]|=uint8_t(1u<<c);
    };
    constexpr unsigned most=64;
    if(!burstNow) burstNow=static_cast<Particle*>(artMemory(most*sizeof(Particle)));
    const auto &b=m->behavior;burstCount=0;
    if(bursting && burstNow) {
        const BurstKind kind=BurstKind(b.burstKind);const uint32_t elapsed=burstElapsed=m->now-b.burstAt;
        const float rx=0.42f*lv_area_get_width(&head),ry=0.4f*lv_area_get_height(&head);
        for(unsigned i=0;i<std::min(burstParticles(kind),most);++i) {
            const auto q=burstParticle(kind,b.burstSeed,i,elapsed,burstX,burstY,rx,ry);
            if(q.visible) {mark(q.x,q.y,q.size*0.75f+4);burstNow[burstCount++]=q;}
        }
        // The witch, and her sparkle trail up to 180 ms behind her: as
        // drawBurst places them.
        float x,y,dx,dy,scale;const float headTop=burstY-0.5f*lv_area_get_height(&head),size=largePumpkin?70:56;
        if(kind==BurstKind::Finale && witchAt(elapsed,burstX,headTop,x,y,dx,dy,scale)) {
            const float dir=dx>=0?1:-1,tilt=std::clamp(std::atan2(dy,std::fabs(dx)),-0.45f,0.45f)*dir;
            const lv_area_t w=witchBounds(x,y,size*scale,dir,tilt);
            mark((w.x1+w.x2)/2.0f,(w.y1+w.y2)/2.0f,0.5f*std::max(lv_area_get_width(&w),lv_area_get_height(&w)));
            for(unsigned k=1;k<=trailSparks;++k) {
                float tx,ty,tdx,tdy,ts;
                if(elapsed>k*trailStepMs && witchAt(elapsed-k*trailStepMs,burstX,headTop,tx,ty,tdx,tdy,ts))
                    mark(tx-(tdx>=0?1:-1)*0.5f*size,ty+0.1f*size,12-2.0f*k+4);
            }
        }
    }
    // Each row repaints its runs of tiles, not the span from first to last:
    // a party scatters particles with gaps between, and every pixel repainted
    // costs the page, the sky and Petey beneath it.
    for(int r=0;r<rows;++r) {
        const uint8_t both=uint8_t(now[r]|burstTiles[r]);
        for(int c=0;c<columns;) {
            if(!(both&(1u<<c))) {++c;continue;}
            int end=c;while(end+1<columns && (both&(1u<<(end+1)))) ++end;
            const lv_area_t area={lv_coord_t(c*tile),lv_coord_t(r*tile),lv_coord_t(end*tile+tile-1),lv_coord_t(r*tile+tile-1)};
            lv_obj_invalidate_area(root,&area);c=end+1;
        }
    }
    memcpy(burstTiles,now,sizeof(burstTiles));
}
void Ui::finaleScreen() {
    takeover=box(root,0,0,lv_obj_get_width(root),lv_obj_get_height(root),nightPurple,0);
    // Taps during the takeover land here rather than on a button beneath it.
    lv_obj_add_flag(takeover,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(takeover,LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(takeover,drawTakeover,LV_EVENT_DRAW_MAIN,this);
    auto *cheer=label(takeover,"HAPPY HALLOWEEN!",0,318,320,&lv_font_montserrat_28,badgeOrange);
    lv_obj_set_style_text_align(cheer,LV_TEXT_ALIGN_CENTER,0);
    auto *from=label(takeover,"from Jim & Petey",0,356,320,&lv_font_montserrat_16,badgeWhite);
    lv_obj_set_style_text_align(from,LV_TEXT_ALIGN_CENTER,0);
    auto *logo=lv_img_create(takeover);lv_img_set_src(logo,&soitLogoLight64);lv_obj_set_pos(logo,128,392);
}
namespace {
constexpr uint32_t flashMs=70;constexpr float moonWitchSize=96,moonBatSize=30;
constexpr float moonBats[][3]={{50,90,0},{270,70,1.7f},{80,260,3.1f},{250,250,4.4f}};
// The witch's crossing of the moon, u ms into the takeover.
void moonWitch(uint32_t u,float &x,float &y,float &tilt) {
    const float f=float(u)/float(finaleReturnMs-finaleTakeoverMs);
    x=-70+470*f;y=190-70*std::sin(3.14159f*f);
    tilt=std::clamp(std::atan(-70*3.14159f*std::cos(3.14159f*f)/470),-0.45f,0.45f);
}
}
void Ui::drawTakeover(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const Painter p{lv_event_get_draw_ctx(e)};
    // The moment the scene was last invalidated for, not the clock now.
    const uint32_t u=ui.takeoverU,t=u+finaleTakeoverMs;
    // A lightning flash, then the witch crosses a huge moon.
    if(u<flashMs) {p.rect(0,0,320,480,badgeWhite);return;}
    const int stars[][2]={{24,40},{290,30},{60,300},{300,280},{150,22},{250,300},{20,200},{306,170}};
    for(const auto &s:stars) p.circle(s[0],s[1],1.5f,badgeWhite);
    p.circle(160,180,118,moonGold);
    p.circle(118,140,16,0xF2C451);p.circle(206,222,22,0xF2C451);p.circle(196,128,10,0xF2C451);
    const float time=t/1000.0f;float x,y,tilt;moonWitch(u,x,y,tilt);
    drawWitch(p,x,y,moonWitchSize,1,tilt,true,time);
    for(const auto &b:moonBats) drawBat(p,b[0]+14*std::sin(time*3+b[2]),b[1]+10*std::cos(time*4+b[2]),moonBatSize,time*20+b[2],shadow);
}
// The moon, stars and greeting hold still, and a whole-screen repaint costs
// 13 ms in the fill alone: after the flash and one whole paint, repaint only
// the witch, where she is and where she was, and the four bats' small beats.
void Ui::invalidateTakeover(uint32_t u) {
    takeoverU=u;
    if(u<flashMs || !takeoverPainted) {lv_obj_invalidate(takeover);takeoverPainted=u>=flashMs;witchShown={};return;}
    float x,y,tilt;moonWitch(u,x,y,tilt);
    const lv_area_t witch=witchBounds(x,y,moonWitchSize,1,tilt);
    lv_obj_invalidate_area(takeover,&witch);
    if(witchShown.x2>witchShown.x1) lv_obj_invalidate_area(takeover,&witchShown);
    witchShown=witch;
    // A bat wanders 14 px either way and 10 up or down, and a wing reaches
    // 0.58 of its size out and 0.4 up or down.
    const int reachX=14+int(0.58f*moonBatSize)+3,reachY=10+int(0.45f*moonBatSize)+3;
    for(const auto &b:moonBats) {
        const lv_area_t area={lv_coord_t(b[0]-reachX),lv_coord_t(b[1]-reachY),lv_coord_t(b[0]+reachX),lv_coord_t(b[1]+reachY)};
        lv_obj_invalidate_area(takeover,&area);
    }
}
void Ui::animatePumpkin() {
    const auto &b=m->behavior;PumpkinPose next;
    float x=float(b.lookX)*2,y=float(b.lookY)*3;
    if(m->hardware.motion.valid) {x=std::clamp(m->hardware.motion.x*12.0f,-10.0f,10.0f);y=std::clamp(-m->hardware.motion.y*8.0f,-6.0f,6.0f);}
    next.lookX=int8_t(x);next.lookY=int8_t(y);
    next.eyes=int32_t(b.blinkUntil-m->now)>0?EyesBlink:EyesTriangle;next.mouth=MouthGrin;
    if(candleFlicker) {
        // Half the time the steady flame, otherwise a brighter or duller one.
        uint32_t slot=m->now/flickerMs;slot^=slot>>3;slot*=0x45D9F3Bu;
        static constexpr uint8_t flame[]={0,0,1,2};next.glow=flame[(slot>>13)&3];
    }
    const bool bursting=badgeBursting(*m);
    const BurstKind kind=BurstKind(b.burstKind);const uint32_t t=m->now-b.burstAt;
    if(bursting && kind==BurstKind::Finale) {
        next.reacting=true;
        if(t<finalePopMs) {
            // Something is coming: the head trembles and looks up.
            next.eyes=EyesRound;next.mouth=MouthFlat;next.lookX=0;next.lookY=-6;
            next.shake=int8_t((t/35)%2?3:-3);next.stretch=int8_t((t/45)%2?20:-20);
        } else if(t<finaleReturnMs) {
            next.eyes=EyesRound;next.mouth=MouthO;
            next.lid=int16_t(-std::min<uint32_t>(600,(t-finalePopMs)*9/10));
            next.stretch=int8_t(t<finalePopMs+200?100-(t-finalePopMs)/2:0);
            // Petey's eyes follow the witch round the screen.
            float wx,wy,dx,dy,scale;
            if(witchAt(t,burstX,burstY-0.5f*lv_area_get_height(&head),wx,wy,dx,dy,scale)) {
                next.lookX=int8_t(std::clamp((wx-burstX)/10.0f,-10.0f,10.0f));
                next.lookY=int8_t(std::clamp((wy-burstY)/12.0f,-6.0f,6.0f));
            }
        } else {
            // The lid drops back on and bounces once.
            const uint32_t u=t-finaleReturnMs;
            next.lid=int16_t(u<300?-220*(1-u/300.0f)*(1-u/300.0f):u<420?-10*std::sin(3.14159f*(u-300)/120.0f):0);
            next.eyes=EyesHappy;next.mouth=MouthLaugh;
        }
    } else if(bursting && kind==BurstKind::Scared) {
        // Jumps, then shakes with wide eyes darting about, then a shaky grin.
        next.reacting=true;
        if(t<1300) {
            next.eyes=EyesRound;next.mouth=MouthO;
            next.stretch=int8_t(t<160?100-int(t)*120/160:0);
            next.shake=int8_t(t>=160?((t/30)%2?4:-4):0);
            next.lookX=int8_t((t/170)%2?9:-9);next.lookY=-4;
        } else {next.eyes=EyesSquint;next.mouth=MouthGrin;}
    } else if(bursting) {
        next.reacting=kind!=BurstKind::Peek;
        // How long the surprise lasts and what follows it are drawn from the
        // seed, so no two taps end quite the same way.
        const unsigned variant=(b.burstSeed>>8)%3;const uint32_t surprised=450+(b.burstSeed>>12)%400;
        if(kind==BurstKind::Peek) {
            next.eyes=EyesWink;next.stretch=int8_t(t<600?std::sin(t/600.0f*6.2832f)*40:0);
        } else if(t<90) {
            // Anticipation: squash and squeeze shut, then pop.
            next.eyes=EyesSquint;next.mouth=MouthFlat;next.stretch=-100;
        } else if(kind==BurstKind::Candy) {
            next.eyes=EyesHappy;next.mouth=MouthLaugh;next.stretch=int8_t(t<300?100-(t-90)/2:0);
        } else if(t<(kind==BurstKind::Ghosts?1500u:surprised)) {
            next.eyes=EyesRound;next.mouth=MouthO;next.stretch=int8_t(t<300?100-(t-90)/2:0);
            next.lookX=kind==BurstKind::Bats?int8_t((t/260)%2?10:-10):0;next.lookY=kind==BurstKind::Ghosts?-6:0;
        } else if(variant==1) {next.eyes=EyesWink;next.mouth=MouthGrin;}
        else if(variant==2) {
            // Dizzy: pupils roll round wide eyes.
            next.eyes=EyesRound;next.mouth=MouthGrin;
            next.lookX=int8_t(10*std::cos(t*0.012f));next.lookY=int8_t(6*std::sin(t*0.012f));
        } else {next.eyes=EyesHappy;next.mouth=MouthLaugh;}
    }
    pose=next;
    if(pose!=shownPose) {invalidatePose(shownPose,pose);shownPose=pose;}
    // Particles cover the whole screen: repaint while they fly, then once
    // more to clear the last frame.
    if(bursting || burstShown) invalidateBurst(bursting);
    burstShown=bursting;
    if(takeover) {
        const bool cover=bursting && kind==BurstKind::Finale && t>=finaleTakeoverMs && t<finaleReturnMs;
        if(cover==lv_obj_has_flag(takeover,LV_OBJ_FLAG_HIDDEN)) {
            if(cover) lv_obj_clear_flag(takeover,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(takeover,LV_OBJ_FLAG_HIDDEN);
        }
        // The moon scene is animated: the flash, the witch crossing, the bats.
        // Only repainting what particles touch left it frozen on the flash.
        if(cover) invalidateTakeover(t-finaleTakeoverMs);else takeoverPainted=false;
    }
    if(faceText) {
        char text[48];bool idle=false,milestone=false;
        if(m->page==Page::Moods) {snprintf(text,sizeof(text),"%s",int32_t(b.until-m->now)>0?b.caption:"TAP A CHOICE BELOW");milestone=true;}
        else if(bursting && kind==BurstKind::Peek) snprintf(text,sizeof(text),"Psst... tap me!");
        else if(bursting && kind==BurstKind::Finale) {
            snprintf(text,sizeof(text),"%s",t<finalePopMs?"Uh oh...":t<finaleReturnMs?"Hee hee hee!":"HAPPY HALLOWEEN!");milestone=true;
        } else if(bursting) {
            milestone=kind==BurstKind::Party || (b.combo>=3 && kind==BurstKind::Combo);
            if(b.combo>=3 && kind==BurstKind::Combo) snprintf(text,sizeof(text),"Combo x%u!",b.combo);
            else snprintf(text,sizeof(text),"%s",burstCaption(b));
        } else {
            static const char *const quips[]={"Tap my face!","Trick or tech?","Tap for pumpkins!",
                "I'm Petey. Jim built me!","Psst... tap me!","Happy Halloween!"};
            // While listening, every other line invites a shout.
            const bool invite=m->settings.badgeListen && (m->now/6000)%2;
            snprintf(text,sizeof(text),"%s",invite?"Shout BOO at me!":quips[(m->now/6000)%6]);idle=true;
        }
        // Settle rather than churn: a reaction replaces an idle line at once,
        // but another reaction waits until this one has been readable for a
        // moment. Combo counts, the party and the finale always come through.
        if(strcmp(text,bubbleText) && (milestone || bubbleIdle || m->now-bubbleAt>=1800)) {
            snprintf(bubbleText,sizeof(bubbleText),"%s",text);bubbleAt=m->now;bubbleIdle=idle;set(faceText,text);
        }
    }
    if(bubble) {
        const unsigned c=bubbleIdle?badgeWhite:badgeOrange;
        if(lv_obj_get_style_bg_color(bubble,0).full!=color(c).full) {
            lv_obj_set_style_bg_color(bubble,color(c),0);
            // The tail is drawn by the face, outside the bubble: recolour it too.
            lv_area_t b;lv_obj_get_coords(bubble,&b);
            const lv_area_t tail={lv_coord_t(b.x1),lv_coord_t(b.y2-6),lv_coord_t(b.x1+46),lv_coord_t(b.y2+20)};
            lv_obj_invalidate_area(face,&tail);
        }
    }
    const uint32_t popped=m->tally.popped;
    if(popCount && popped!=shownPopped) {
        char text[48];shownPopped=popped;
        if(!popped) snprintf(text,sizeof(text),"BE THE FIRST TO POP A PUMPKIN");
        else if(popped<1000) snprintf(text,sizeof(text),"%lu PUMPKINS POPPED",(unsigned long)popped);
        else snprintf(text,sizeof(text),"%lu,%03lu PUMPKINS POPPED",(unsigned long)(popped/1000),(unsigned long)(popped%1000));
        set(popCount,text);
    }
}
}
