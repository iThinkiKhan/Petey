#include "ui/Arcade.h"
#include "ui/Theme.h"
#include "ui/ArcadePaint.h"
#include <cstdio>

namespace desktop {
namespace {
using namespace theme;
void visible(lv_obj_t *o,bool v){lv_obj_set_flag(o,LV_OBJ_FLAG_HIDDEN,!v);}
// One RGB565 image, shared by all three games. Integer spans keep the moving
// playfield to one LVGL draw rather than hundreds of scene objects.
struct Pixels:art::Paint {
    explicit Pixels(lv_draw_buf_t *buffer):art::Paint{buffer,2}{}
    void motorcycle(float x,float y,float lean,bool boost,float distance){
        const float bob=std::sin(distance*.12f)*.45f;y+=bob;
        ellipse(x,y+34,22,4,0x080A14);
        // Rear tire, chrome swing arm, twin exhausts and hot-pink bodywork.
        ellipse(x,y+27,5.5f,12,0x06070A);ellipse(x,y+28,3.8f,9,0x222730);
        for(int j=0;j<7;++j)line(x-2,y+20+j*2,x+2,y+21+j*2,0x454957);
        line(x-9,y+11,x-5,y+32,0x9AA1B5,3);line(x+9,y+11,x+5,y+32,0x9AA1B5,3);
        poly({{x-16,y+4},{x-11,y-3},{x-5,y+2},{x-6,y+26},{x-14,y+23},{x-19,y+11}},0xAF146A);
        poly({{x+16,y+4},{x+11,y-3},{x+5,y+2},{x+6,y+26},{x+14,y+23},{x+19,y+11}},0xFF48AD);
        poly({{x-15,y+3},{x-10,y},{x-8,y+20},{x-14,y+17}},0xFF55B7);
        poly({{x+14,y+2},{x+10,y},{x+9,y+17},{x+15,y+10}},0xFF91D1);
        line(x-15,y+5,x-11,y+1,0xFFD2EE,2);line(x+11,y+1,x+15,y+5,0xFFF0F8,2);
        ellipse(x,y+8,7,11,0xF1289B);ellipse(x-1,y+4,4,6,0xFF8CCE);
        rect(x-6,y+20,12,6,0x71194B);rect(x-5,y+21,10,2,0xFF8BCA);rect(x-3,y+24,6,1,0xFFF0F5);
        line(x-13,y+25,x-15,y+32,0xD3D5E4,3);line(x+13,y+25,x+15,y+32,0xD3D5E4,3);
        ellipse(x-14,y+32,2,1.5f,0x171B27);ellipse(x+14,y+32,2,1.5f,0x171B27);
        if(boost){poly({{x-16,y+33},{x-12,y+33},{x-14,y+42}},0x33DDFF);poly({{x+12,y+33},{x+16,y+33},{x+14,y+42}},0x33DDFF);}
        // The rider is deliberately black leather, with gray seam lighting,
        // a central zipper, armored shoulders, gloves, trousers and boots.
        const float rx=x+lean;
        line(rx-6,y+8,x-11,y+21,0x090A0E,8);line(rx+6,y+8,x+11,y+21,0x090A0E,8);
        line(x-12,y+20,x-14,y+27,0x161923,5);line(x+12,y+20,x+14,y+27,0x161923,5);
        line(rx-6,y+9,x-10,y+17,0x535969);line(rx+6,y+9,x+10,y+17,0x535969);
        poly({{rx-8,y-10},{rx+8,y-10},{rx+11,y-2},{rx+7,y+11},{rx-7,y+11},{rx-11,y-2}},0x090B10);
        poly({{rx-7,y-9},{rx,y-6},{rx-2,y+8},{rx-7,y+6}},0x262B36);
        poly({{rx+7,y-9},{rx+2,y-6},{rx+1,y+8},{rx+7,y+6}},0x171B25);
        line(rx,y-6,rx,y+9,0x727989);line(rx-6,y-8,rx-4,y-3,0x86909D);line(rx+6,y-8,rx+4,y-3,0x586170);
        line(rx-9,y-6,x-17,y+2,0x11131B,6);line(rx+9,y-6,x+17,y+2,0x11131B,6);
        line(rx-10,y-7,x-16,y+1,0x4A5260);line(rx+10,y-7,x+16,y+1,0x4A5260);
        ellipse(x-17,y+3,3,2,0x07080D);ellipse(x+17,y+3,3,2,0x07080D);
        line(x-18,y+2,x-22,y-1,0xAEBBD0);line(x+18,y+2,x+22,y-1,0xAEBBD0);
        ellipse(rx,y-17,7.5f,8,0x080A0F);ellipse(rx-1,y-18,6,6.5f,0x252A35);
        poly({{rx-6,y-19},{rx+6,y-19},{rx+5,y-15},{rx-5,y-15}},0x15142B);
        line(rx-5,y-19,rx+3,y-19,0x9A8DAC);line(rx-5,y-23,rx-1,y-24,0x747B89);
    }
    void effects(const games::Effects &fx){for(const auto &s:fx.sparks)if(s.life>0){line(int(s.x-s.vx*.025f),int(s.y-s.vy*.025f),int(s.x),int(s.y),s.color);dot(int(s.x),int(s.y),1,foreground);}}
    void car(int x,int y,int w,int h,uint32_t c,bool player=false){
        rect(x-w/2-2,y+h/3,3,h/2,0x030309);rect(x+w/2-1,y+h/3,3,h/2,0x030309);
        rect(x-w/2,y,w,h,c);rect(x-w/3,y+h/5,w*2/3,std::max(1,h/3),0x111B38);
        rect(x-w/2,y+h-3,std::max(2,w/4),2,player?neon:amber);rect(x+w/4,y+h-3,std::max(2,w/4),2,player?neon:amber);
        line(x-w/2,y,x+w/2,y,foreground);
    }
};
lv_obj_t *button(lv_obj_t *parent,const char *caption,int x,int y,int w,int h,lv_event_cb_t cb,void *self){
    auto *b=box(parent,x,y,w,h,raised,8);outline(b,ice,2);lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);
    auto *l=label(b,caption,8,12,w-16,&lv_font_montserrat_16,foreground);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,self);return b;
}
}
void Arcade::buildPlus(){
    // The image's scale changes its drawing, but LVGL's initial hit test still
    // uses its unscaled box. Route drags through the full-size stage instead.
    for(int i=4;i<count;++i){
        lv_obj_add_flag(stages_[i],LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(stages_[i],onPlayfield,LV_EVENT_ALL,this);
    }
    pixelBuffer_=lv_draw_buf_create(800,416,LV_COLOR_FORMAT_RGB565,0);
    if(pixelBuffer_){
        pixelImage_=lv_image_create(stages_[4]);lv_image_set_src(pixelImage_,pixelBuffer_);
        lv_image_set_pivot(pixelImage_,0,0);lv_image_set_scale(pixelImage_,256);lv_image_set_antialias(pixelImage_,false);
        lv_obj_remove_flag(pixelImage_,LV_OBJ_FLAG_CLICKABLE);
    }
    plusStatus_=label(layer_,"",12,68,772,&lv_font_montserrat_16,ice);
    plusHint_=label(layer_,"",14,451,770,&lv_font_montserrat_14,foreground);
    // Text never intercepts the drag surface below it.
    boostButton_=button(layer_,"HOLD BOOST",624,394,160,48,onHud,this);
    lv_obj_add_event_cb(boostButton_,onBoost,LV_EVENT_ALL,this);
    upgradePanel_=box(layer_,0,62,800,418,0x090C1A);lv_obj_set_style_bg_opa(upgradePanel_,LV_OPA_90,0);
    lv_obj_add_flag(upgradePanel_,LV_OBJ_FLAG_CLICKABLE);
    label(upgradePanel_,"EVOLVE YOUR LOADOUT",110,58,600,&lv_font_montserrat_32,ice);
    label(upgradePanel_,"Choose one. The swarm waits while you decide.",110,112,600,&lv_font_montserrat_16,muted);
    const char *choices[]={"RAPID FIRE\nShoot faster","HOT ROUNDS\nMore damage","FIELD REPAIR\n+2 hull / wider hits"};
    for(int i=0;i<3;++i)upgradeButtons_[i]=button(upgradePanel_,choices[i],40+i*248,180,224,100,onUpgrade,this);
    for(auto *o:{plusStatus_,plusHint_,boostButton_,upgradePanel_})visible(o,false);
}
void Arcade::aim(float x,float y,bool pressed){
    if(paused_ || !playing() || !lv_obj_has_flag(overPanel_,LV_OBJ_FLAG_HIDDEN))return;
    if(game_==Game::Drift)drift_.steer(x);
    else if(game_==Game::Reactor){reactor_.aim(x);if(pressed && reactor_.ready){reactor_.launch();sound(GameSound::Bounce);}}
    else if(game_==Game::Swarm && !swarm_.choosing)swarm_.aim(x,y);
}
void Arcade::chooseUpgrade(int index){if(game_==Game::Swarm && !paused_){const int before=swarm_.upgrade;swarm_.choose(index);if(swarm_.upgrade!=before)sound(GameSound::Power);visible(upgradePanel_,swarm_.choosing);}}
void Arcade::onPlayfield(lv_event_t *e){
    auto code=lv_event_get_code(e);if(code!=LV_EVENT_PRESSED && code!=LV_EVENT_PRESSING)return;
    auto *input=lv_event_get_indev(e);if(!input)return;
    lv_point_t p;lv_indev_get_point(input,&p);
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));self->aim(p.x*.5f,(p.y-62)*.5f,code==LV_EVENT_PRESSED);
}
void Arcade::onBoost(lv_event_t *e){
    auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));
    const auto code=lv_event_get_code(e);
    if(code==LV_EVENT_PRESSED){self->drift_.boost=!self->paused_ && self->game_==Game::Drift;if(self->drift_.boost)self->sound(GameSound::Boost);}
    if(code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST)self->drift_.boost=false;
}
void Arcade::onUpgrade(lv_event_t *e){auto *self=static_cast<Arcade*>(lv_event_get_user_data(e));for(int i=0;i<3;++i)if(lv_event_get_current_target_obj(e)==self->upgradeButtons_[i])self->chooseUpgrade(i);}
void Arcade::tickPlus(uint32_t now){
    if(!lv_obj_has_flag(overPanel_,LV_OBJ_FLAG_HIDDEN))return;
    uint32_t score=0;bool over=false;
    switch(game_){
    case Game::Drift:{
        const int hull=drift_.hull;const float charge=drift_.charge;drift_.update(now);
        if(drift_.hull<hull)sound(GameSound::Hurt);else if(drift_.charge-charge>10)sound(GameSound::Power);
        if(sound_)sound_->engine=drift_.over?0:unsigned(75+std::min(70.f,drift_.distance/200.f)+(drift_.boost && drift_.charge>0?100:0));
        score=drift_.score;over=drift_.over;break;}

    case Game::Reactor:{
        const auto bounce=reactor_.bounceId,power=reactor_.powerId;const int hull=reactor_.lives,wave=reactor_.wave;reactor_.update(now);
        if(reactor_.lives<hull)sound(GameSound::Hurt);else if(reactor_.wave>wave || reactor_.powerId!=power)sound(GameSound::Power);else if(reactor_.bounceId!=bounce)sound(GameSound::Bounce,unsigned(reactor_.combo));
        score=reactor_.score;over=reactor_.over;break;}

    case Game::Swarm:{
        const auto shots=swarm_.shotId;const int hull=swarm_.hull,kills=swarm_.kills,level=swarm_.level;swarm_.update(now);
        if(swarm_.hull<hull)sound(GameSound::Hurt);else if(swarm_.level>level)sound(GameSound::Power);else if(swarm_.kills>kills)sound(GameSound::Blast);else if(swarm_.shotId!=shots)sound(GameSound::Shot);
        score=swarm_.score;over=swarm_.over;visible(upgradePanel_,swarm_.choosing);break;}

    default:return;
    }
    char line[64];std::snprintf(line,sizeof(line),"%lu",(unsigned long)score);text(scoreLabel_,line);
    std::snprintf(line,sizeof(line),"BEST %lu",(unsigned long)best_[int(game_)]);text(bestLabel_,line);
    // 30 Hz art; simulation and touch still run at every UI tick.
    if(uint32_t(now-pixelAt_)>=33){pixelAt_=now;renderPlus();}
    if(over)gameOver(score);
}
void Arcade::renderPlus(){
    if(!pixelBuffer_){text(plusStatus_,"Playfield memory unavailable. Exit and restart Petey.");return;}
    Pixels p{pixelBuffer_};char info[128];
    if(game_==Game::Drift){
        const auto &g=drift_;
        for(int y=0;y<208;++y){const uint32_t c=y<85?(0x0C0922+uint32_t(y/6)*0x010103):0x101223;p.span(0,y,400,c);}
        for(int i=0;i<46;++i){int x=(i*97)%400,y=(i*31)%62;p.rect(x,y,.6f,.6f,i%3?0x6E7199:0xB8D9FF);}
        // Mountains and distant towers move at separate parallax depths.
        const float horizon=std::sin(g.distance*.0009f)*12;
        for(int i=0;i<7;++i){float x=i*75.f-40-horizon;p.poly({{x,84},{x+37,45.f+(i%3)*7},{x+86,84}},0x201A38);}

        p.dot(200,60,30,neon);for(int y=38;y<90;y+=7)p.rect(165,y,70,3,0x100E29);
        for(int i=0;i<22;++i){float x=float((i*73)%450)-25-horizon*.5f;int h=12+(i*37)%43,w=11+(i%3)*6;
            p.rect(x,84-h,w,h,0x0B0C1D);p.rect(x+w-2,84-h,2,h,0x29213F);
            for(int wy=88-h;wy<80;wy+=7)for(int wx=3;wx<w-3;wx+=5)if((i+wx+wy)%3)p.rect(x+wx,wy,1.5f,2,i%2?0x3A778D:0x8E376A);}

        for(int y=85;y<208;++y){float z=(y-85)/123.f,w=8+z*z*230;int center=200+int(g.curve(z));
            p.span(center-int(w)-4,y,int(w*2)+8,neon);p.span(center-int(w),y,int(w*2),uint32_t(0x171B29+((y%4)==0?0x020303:0)));
            if(w>12){p.span(center-int(w)+3,y,2,0x58233F);p.span(center+int(w)-5,y,2,0x58233F);}
            if(y>115 && (int(z*40-g.distance*.05f)%7)==0)p.span(center-int(w)+7,y,int(w*2)-14,0x262B3C);
            if((int(z*24-g.distance*.03f)&3)<2)for(int lane=-1;lane<=1;lane+=2)p.span(center+int(lane*w/3),y,std::max(1,int(z*2)),ice);
            if((int(z*24-g.distance*.04f)&1)==0){p.span(center-int(w)-4,y,4,ice);p.span(center+int(w),y,4,ice);}}
        // Far-to-near order is independent of recycled traffic slots.
        int order[12];for(int i=0;i<12;++i)order[i]=i;
        std::sort(order,order+12,[&](int a,int b){return g.traffic[a].z<g.traffic[b].z;});
        for(int i:order){const auto &t=g.traffic[i];if(!t.live)continue;float z=t.z;int y=85+int(z*z*123),x=200+int(g.curve(z)+t.lane*(8+z*z*230));
            if(t.cell){p.dot(x,y,std::max(2,int(z*7)),toxic);p.dot(x,y,std::max(1,int(z*3)),foreground);}
            else {const int w=std::max(4,int(z*29)),h=std::max(5,int(z*21));
                p.ellipse(x,y+h,w*.7f,h*.22f,0x080D18);p.car(x,y,w,h,i%2?amber:ice);
                if(z>.4f){p.line(x-w/3.f,y+h*.55f,x+w/3.f,y+h*.55f,0xBCD6E0);p.rect(x-w/3.f,y+h*.65f,w*.66f,std::max(.5f,z),0x303846);}}
}
        const float cx=200+g.curve(.88f)+g.x*186;
        if(g.invincible<=0 || int(g.invincible*12)%2)p.motorcycle(cx,164,(g.target-g.x)*15,g.boost && g.charge>0,g.distance);
        if(g.boost && g.charge>0)for(int i=0;i<12;++i){float z=float((i*37+int(g.distance*2))%120)/120;int side=i%2?-1:1;p.line(200+side*(80+130*z),95+100*z,200+side*(90+150*z),101+106*z,0x2D718A);}
        p.effects(g.fx);
        std::snprintf(info,sizeof(info),"HULL %d/3     %d km/h     PASSED %d     BOOST %d%%",g.hull,int(125+std::min(70.f,g.distance/200.f)+(g.boost && g.charge>0?105:0)),g.passed,int(g.charge));
        text(plusHint_,"Drag left / right to steer. Green cells repair and refill boost.");
    }else{
        for(int y=0;y<208;++y)p.span(0,y,400,y%24==0?0x203242:0x0A1220);
        for(int x=0;x<400;x+=24)p.rect(x,16,.5f,192,0x1A2B3B);
        for(int y=24;y<200;y+=24)for(int x=0;x<400;x+=24){p.rect(x+3,y+2,15,.5f,0x101E2D);p.rect(x+19,y+5,.5f,12,0x101E2D);}

        if(game_==Game::Reactor){const auto &g=reactor_;const uint32_t colors[]={neon,0xC95BFF,ice,toxic,amber,0xFF7C50};
            for(int r=0;r<6;++r)for(int c=0;c<12;++c)if(g.bricks[r][c]){int x=9+c*32,y=30+r*16;p.rect(x+1,y+2,29,13,0x030711);p.bevel(x,y,29,13,colors[r]);p.rect(x+3,y+4,23,6,0x24263A);
                p.line(x+5,y+6,x+23,y+6,colors[r]);p.rect(x+3,y+9,4,1,0x596776);p.rect(x+23,y+9,3,1,0x596776);
                if(g.bricks[r][c]>1){p.line(x+7,y+2,x+7,y+11,foreground);p.line(x+21,y+2,x+21,y+11,foreground);}}
            for(const auto &d:g.drops)if(d.live){p.ellipse(d.x,d.y+2,7,5,0x122C37);p.bevel(int(d.x)-5,int(d.y)-5,10,10,d.kind==0?ice:d.kind==1?neon:toxic);p.rect(d.x-3,d.y-1,6,2,foreground);if(d.kind==2)p.rect(d.x-1,d.y-3,2,6,foreground);}
            int w=g.wide>0?90:58;p.ellipse(g.paddle,191,w*.6f,5,0x112F3B);p.bevel(int(g.paddle)-w/2,183,w,8,ice);p.rect(g.paddle-w/2+4,185,w-8,3,0x355566);p.rect(g.paddle-8,185,16,2,foreground);
            p.rect(g.paddle-w/2,191,w,1,neon);for(int i=-1;i<=1;i+=2)p.rect(g.paddle+i*(w/2-4)-1,184,2,6,neon);
            for(const auto &b:g.balls)if(b.live){p.line(int(b.x-b.vx*.04f),int(b.y-b.vy*.04f),int(b.x),int(b.y),ice);p.ellipse(b.x,b.y,4.5f,4.5f,0x155367);p.ellipse(b.x,b.y,2.8f,2.8f,ice);p.ellipse(b.x-.7f,b.y-1,1.3f,1.3f,foreground);}
            if(g.ready) p.dot(int(g.paddle),178,3,foreground);
            p.effects(g.fx);
            std::snprintf(info,sizeof(info),"HULL %d     WAVE %d     BRICKS %d     COMBO x%d",g.lives,g.wave,g.left,1+std::min(g.combo,9));
            text(plusHint_,g.ready?"Tap to launch. Drag anywhere to aim the paddle.":"Drag to aim. Drops: cyan = wide / pink = multiball / green = repair.");
        }else{const auto &g=swarm_;
            for(const auto &e:g.enemies)if(e.hp){int x=int(e.x),y=int(e.y);uint32_t c=e.type?neon:toxic;p.ellipse(x,y+6,9,3,0x03090E);
                if(e.type){p.poly({{float(x),float(y-8)},{float(x+8),float(y)},{float(x+3),float(y+7)},{float(x-3),float(y+7)},{float(x-8),float(y)}},0x7C285F);p.poly({{float(x),float(y-6)},{float(x+5),float(y)},{float(x),float(y+5)},{float(x-5),float(y)}},c);}
                else{p.ellipse(x,y,7,7,0x305A22);p.ellipse(x,y-1,6,6,c);p.line(x-7,y-3,x-10,y-7,0x8DBD69);p.line(x+7,y-3,x+10,y-7,0x8DBD69);}
                p.ellipse(x-2,y-2,1.7f,2,0x0D1821);p.ellipse(x+2,y-2,1.7f,2,0x0D1821);p.line(x-2,y+3,x+2,y+3,0xD5FFAD);
                if(e.hp>1)p.rect(x-4,y+8,8,1,foreground);}
            for(const auto &s:g.shots)if(s.live)p.line(int(s.x-s.vx*.025f),int(s.y-s.vy*.025f),int(s.x),int(s.y),amber);
            int x=int(g.x),y=int(g.y);if(g.immune<=0 || int(g.immune*14)%2){p.ellipse(x,y+8,12,4,0x03090F);p.ellipse(x,y,12,12,0x15384B);p.bevel(x-6,y-7,12,14,ice);p.rect(x-4,y-4,8,4,0x072635);p.line(x-3,y-3,x+1,y-3,foreground);p.rect(x-9,y-3,3,8,0x50758B);p.rect(x+6,y-3,3,8,0x50758B);p.rect(x-6,y+6,4,4,neon);p.rect(x+2,y+6,4,4,neon);p.rect(x-3,y+2,6,2,amber);}
            p.effects(g.fx);p.rect(0,205,400*g.kills/g.nextLevel,3,toxic);
            std::snprintf(info,sizeof(info),"HULL %d     LEVEL %d     KILLS %d/%d     %d:%02d",g.hull,g.level,g.kills,g.nextLevel,int(g.elapsed)/60,int(g.elapsed)%60);
            text(plusHint_,"Drag to move. Weapons auto-aim. Stay mobile and earn upgrades.");
        }
    }
    text(plusStatus_,info);lv_draw_buf_flush_cache(pixelBuffer_,nullptr);lv_obj_invalidate(pixelImage_);
}
}
