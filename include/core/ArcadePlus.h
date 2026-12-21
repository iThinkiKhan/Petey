#pragma once
#include "core/Games.h"
#include <cmath>
#include <new>

namespace desktop::games {
// Fixed-size simulations, in a 400 x 208 playfield. Time is supplied by Arcade's
// pause-aware clock. Substeps bound collision travel even after a slow frame.
struct Spark {float x=0,y=0,vx=0,vy=0,life=0;uint32_t color=0;};
struct Effects {
    Spark sparks[96]{};Rng rng;
    void burst(float x,float y,uint32_t color,int count=14) {
        for(auto &p:sparks) if(p.life<=0 && count-->0) {
            p={x,y,float(rng.range(-90,90)),float(rng.range(-90,90)),.45f,color};
        }
    }
    void update(float dt){for(auto &p:sparks) if(p.life>0){p.x+=p.vx*dt;p.y+=p.vy*dt;p.life-=dt;}}
};
struct DriftGame {
    struct Traffic {float lane=0,z=0;bool live=false,cell=false;};
    Traffic traffic[12]{};Effects fx;Rng rng;
    float x=0,target=0,distance=0,charge=100,spawnIn=1,invincible=0;
    int hull=3,passed=0;uint32_t score=0,last=0;bool over=false,boost=false;
    // Construct in place: a whole-game temporary would consume several KB of
    // the LVGL input task's 8 KB stack when the player taps Again.
    void reset(uint32_t seed,uint32_t now){new(this) DriftGame{};rng.seed(seed);last=now;}
    void steer(float px){target=std::clamp((px-200)/140.f,-1.f,1.f);}
    float curve(float z) const {return std::sin(distance*.0009f+z*2.4f)*48*z*z;}
    void update(uint32_t now) {
        float dt=std::min(.05f,uint32_t(now-last)/1000.f);last=now;if(over)return;
        fx.update(dt);invincible=std::max(0.f,invincible-dt);
        const bool turbo=boost && charge>0;charge=std::clamp(charge+(turbo?-40.f:15.f)*dt,0.f,100.f);
        const float speed=(turbo?230.f:125.f)+std::min(70.f,distance/200.f);
        distance+=speed*dt;x+=(target-x)*std::min(1.f,dt*9);
        score=uint32_t(distance/10)+uint32_t(passed*25);
        spawnIn-=dt;if(spawnIn<=0) {
            for(auto &t:traffic) if(!t.live){t={rng.range(-1,1)*.67f,0,true,rng.next()%5==0};break;}
            spawnIn=std::max(.42f,1.1f-distance/30000.f);
        }
        for(auto &t:traffic) if(t.live) {
            const float before=t.z;t.z+=speed/330.f*dt;
            if(before<.88f && t.z>=.88f) {
                if(std::abs(t.lane-x)<.30f) {
                    if(t.cell){charge=std::min(100.f,charge+35);hull=std::min(3,hull+1);passed+=2;fx.burst(200+curve(.88f)+x*186,176,0x8CFF4F);}
                    else if(invincible<=0){--hull;invincible=1.25f;fx.burst(200+x*140,176,0xFF3D5A,28);if(hull<=0)over=true;}
                } else if(!t.cell) ++passed;
            }
            if(t.z>1.15f)t.live=false;
        }
    }
};

struct ReactorGame {
    struct Ball {float x=200,y=179,vx=0,vy=-115;bool live=false;};
    struct Drop {float x=0,y=0;int kind=0;bool live=false;};
    Ball balls[5]{};Drop drops[6]{};uint8_t bricks[6][12]{};Effects fx;Rng rng;
    float paddle=200,target=200,wide=0;int lives=3,wave=1,left=0,combo=0;
    uint32_t last=0,score=0;bool over=false,ready=true;
    uint32_t bounceId=0,powerId=0;
    void layout(){left=72;for(int r=0;r<6;++r)for(int c=0;c<12;++c)bricks[r][c]=uint8_t(1+(r<2 && wave>1));}
    void reset(uint32_t seed,uint32_t now){new(this) ReactorGame{};rng.seed(seed);last=now;layout();}
    void aim(float px){target=std::clamp(px,30.f,370.f);}
    void launch(){if(ready && !over){ready=false;balls[0]={paddle,179,40,-125,true};}}
    void power(int kind){
        ++powerId;
        if(kind==0)wide=14;
        else if(kind==1){for(auto &b:balls)if(!b.live){b={paddle,178,float(rng.range(-85,85)),-135,true};}}
        else lives=std::min(5,lives+1);
    }
    void step(float dt) {
        paddle+=(target-paddle)*std::min(1.f,dt*22);wide=std::max(0.f,wide-dt);fx.update(dt);
        for(auto &d:drops)if(d.live){d.y+=55*dt;if(d.y>181 && std::abs(d.x-paddle)<(wide>0?45:29)){power(d.kind);d.live=false;}if(d.y>210)d.live=false;}
        for(auto &b:balls) if(b.live) {
            const float oldY=b.y;b.x+=b.vx*dt;b.y+=b.vy*dt;
            if(b.x<5 || b.x>395){b.x=std::clamp(b.x,5.f,395.f);b.vx=-b.vx;}
            if(b.y<17){b.y=17;b.vy=std::abs(b.vy);}
            if(b.vy>0 && oldY<181 && b.y>=181 && std::abs(b.x-paddle)<(wide>0?47:31)) {
                b.y=180;const float offset=std::clamp((b.x-paddle)/(wide>0?45.f:29.f),-1.f,1.f);
                b.vx=offset*155;b.vy=-std::sqrt(std::max(3600.f,22500-b.vx*b.vx));combo=0;fx.burst(b.x,b.y,0x3DF0FF,5);
                ++bounceId;
            }
            bool hit=false;
            for(int r=0;r<6 && !hit;++r)for(int c=0;c<12 && !hit;++c)if(bricks[r][c]) {
                const float bx=9+c*32,by=30+r*16;
                if(b.x>=bx-3 && b.x<=bx+32 && b.y>=by-3 && b.y<=by+16) {
                    if(oldY<by-3 || oldY>by+16){b.vy=-b.vy;b.y=oldY<by-3?by-3.1f:by+16.1f;}
                    else{b.vx=-b.vx;b.x=b.vx<0?bx-3.1f:bx+32.1f;}
                    if(--bricks[r][c]==0){--left;score+=10*uint32_t(1+std::min(++combo,9));fx.burst(bx+15,by+6,0xFF3EA5);
                        if(rng.next()%6==0)for(auto &d:drops)if(!d.live){d={bx+15,by,int(rng.next()%3),true};break;}}
                    else score+=5;
                    hit=true;
                    ++bounceId;
                }
            }
            if(b.y>215)b.live=false;
        }
        if(!left){++wave;layout();for(auto &b:balls)b.live=false;for(auto &d:drops)d.live=false;ready=true;score+=500;}
        bool any=false;for(auto &b:balls)any|=b.live;
        if(!ready && !any){if(--lives<=0)over=true;else ready=true;combo=0;}
    }
    void update(uint32_t now){float dt=std::min(.05f,uint32_t(now-last)/1000.f);last=now;if(over)return;while(dt>0 && !over){float s=std::min(.008f,dt);step(s);dt-=s;}}
};

struct SwarmGame {
    struct Enemy {float x=0,y=0;int hp=0,type=0;};
    struct Shot {float x=0,y=0,vx=0,vy=0;bool live=false;};
    Enemy enemies[64]{};Shot shots[48]{};Effects fx;Rng rng;
    float x=200,y=110,tx=200,ty=110,elapsed=0,spawnIn=.6f,fireIn=0,immune=0;
    int hull=5,kills=0,level=1,nextLevel=12,upgrade=0,damage=1,rate=0,magnet=0;
    uint32_t score=0,last=0;bool over=false,choosing=false;
    uint32_t shotId=0;
    void reset(uint32_t seed,uint32_t now){new(this) SwarmGame{};rng.seed(seed);last=now;}
    void aim(float px,float py){tx=std::clamp(px,12.f,388.f);ty=std::clamp(py,24.f,194.f);}
    void choose(int index){if(!choosing || index<0 || index>2)return;if(index==0)++rate;else if(index==1)++damage;else{hull=std::min(8,hull+2);++magnet;}choosing=false;++upgrade;}
    void update(uint32_t now) {
        float dt=std::min(.05f,uint32_t(now-last)/1000.f);last=now;if(over || choosing)return;
        elapsed+=dt;fx.update(dt);immune=std::max(0.f,immune-dt);
        float dx=tx-x,dy=ty-y,d=std::sqrt(dx*dx+dy*dy);if(d>0){float k=std::min(1.f,110*dt/d);x+=dx*k;y+=dy*k;}
        spawnIn-=dt;if(spawnIn<=0){for(auto &e:enemies)if(!e.hp){int side=rng.range(0,3);e={side<2?float(side?410:-10):float(rng.range(0,400)),side>=2?float(side==2?-10:218):float(rng.range(20,200)),1+int(elapsed/45),rng.range(0,4)==0?1:0};break;}spawnIn=std::max(.13f,.65f-elapsed*.003f);}
        fireIn-=dt;if(fireIn<=0){
            Enemy *nearest=nullptr;float best=1e9f;for(auto &e:enemies)if(e.hp){float dd=(e.x-x)*(e.x-x)+(e.y-y)*(e.y-y);if(dd<best){best=dd;nearest=&e;}}
            if(nearest){float dd=std::max(1.f,std::sqrt(best));for(auto &s:shots)if(!s.live){s={x,y,(nearest->x-x)/dd*245,(nearest->y-y)/dd*245,true};++shotId;break;}}
            fireIn=std::max(.07f,.34f-rate*.045f);
        }
        for(auto &e:enemies)if(e.hp){float ex=x-e.x,ey=y-e.y,ed=std::max(1.f,std::sqrt(ex*ex+ey*ey));float speed=(e.type?44.f:25.f)+std::min(25.f,elapsed*.15f);e.x+=ex/ed*speed*dt;e.y+=ey/ed*speed*dt;
            if(ed<11 && immune<=0){--hull;immune=1.1f;fx.burst(x,y,0xFF3D5A,22);e.x-=ex/ed*25;e.y-=ey/ed*25;if(hull<=0)over=true;}}
        for(auto &s:shots)if(s.live){s.x+=s.vx*dt;s.y+=s.vy*dt;if(s.x<0 || s.x>400 || s.y<14 || s.y>208){s.live=false;continue;}
            for(auto &e:enemies)if(e.hp && std::abs(e.x-s.x)<9+magnet && std::abs(e.y-s.y)<9+magnet){s.live=false;e.hp=std::max(0,e.hp-damage);if(!e.hp){++kills;score+=e.type?25:10;fx.burst(e.x,e.y,e.type?0xFF3EA5:0x8CFF4F,10);}break;}}
        if(kills>=nextLevel){++level;nextLevel+=10+level*3;choosing=true;}
    }
};
}
