#pragma once
#include <cstdint>
#include <cmath>
namespace petey {
// Badge celebration bursts. A particle is a pure function of the burst's seed,
// its index and the elapsed time, so the board and the host harness draw the
// same frame for the same instant and no per-particle state is ever stored.
enum class BurstKind : uint8_t { Pumpkins, Combo, Party, Candy, Ghosts, Sparkle, Peek, Bats, Finale, Scared };
enum class ParticleKind : uint8_t { Pumpkin, CandyCorn, Spark, Ghost, Bat };
struct BurstPlan { uint8_t pumpkins=0,candy=0,sparks=0,ghosts=0,bats=0; uint16_t duration=0; };
// The jack-in-the-box finale: a trembling head, the lid pops and a witch
// springs out and flies round, the whole screen is hers for a moment, then
// candy rains as the lid drops back on.
inline constexpr uint32_t finalePopMs=280,finaleFlyMs=700,finaleTakeoverMs=2300,finaleReturnMs=3500;
inline BurstPlan burstPlan(BurstKind kind) {
    switch(kind) {
        case BurstKind::Pumpkins:return {20,0,8,0,0,2800};
        case BurstKind::Combo:return {24,8,8,0,0,2300};
        case BurstKind::Party:return {36,14,10,0,0,2800};
        case BurstKind::Candy:return {5,24,0,0,0,2600};
        case BurstKind::Ghosts:return {4,0,10,8,0,3000};
        case BurstKind::Sparkle:return {6,0,20,0,0,2800};
        case BurstKind::Peek:return {7,0,0,0,0,1700};
        case BurstKind::Bats:return {4,0,4,0,14,2800};
        case BurstKind::Finale:return {16,20,14,0,10,5100};
        case BurstKind::Scared:return {6,0,12,0,0,2200};
    }
    return {};
}
// Half of the ordinary bursts get a surprise second wave, at a moment drawn
// from the seed. The particles and its sound both follow this.
inline bool burstEchoes(BurstKind burst,uint32_t seed) {
    return (seed>>16)&1 && (burst==BurstKind::Pumpkins || burst==BurstKind::Bats || burst==BurstKind::Ghosts || burst==BurstKind::Sparkle);
}
inline uint32_t burstEchoDelay(uint32_t seed) {return 240+(seed>>20)%300;}
inline unsigned burstParticles(BurstKind kind) {const auto p=burstPlan(kind);return p.pumpkins+p.candy+p.sparks+p.ghosts+p.bats;}
struct Particle {
    ParticleKind kind=ParticleKind::Pumpkin;
    bool visible=false;
    float x=0,y=0,size=0,spin=0,opacity=1;
};
struct BurstRandom {
    uint32_t state;
    explicit BurstRandom(uint32_t seed):state(seed?seed:0x9E3779B9u) {next();next();}
    uint32_t next() {state^=state<<13;state^=state>>17;state^=state<<5;return state;}
    float range(float low,float high) {return low+(high-low)*float(next()&0xFFFFFF)/16777216.0f;}
};
// Overshoots slightly past full size, then settles: reads as a pop.
inline float popScale(float x) {
    if(x>=1) return 1;
    if(x<=0) return 0;
    const float c=1.70158f,u=x-1;
    return 1+(c+1)*u*u*u+c*u*u;
}
// ox/oy is the centre of the head the burst leaves from and rx/ry its half
// size; screenW/H bound what counts as visible.
inline Particle burstParticle(BurstKind burst,uint32_t seed,unsigned index,uint32_t elapsed,float ox,float oy,
                              float rx=34,float ry=26,int screenW=320,int screenH=480) {
    const auto plan=burstPlan(burst);Particle p;
    if(index>=burstParticles(burst)) return p;
    unsigned first=plan.pumpkins;
    p.kind=index<first?ParticleKind::Pumpkin:index<(first+=plan.candy)?ParticleKind::CandyCorn:
           index<(first+=plan.sparks)?ParticleKind::Spark:index<(first+=plan.ghosts)?ParticleKind::Ghost:ParticleKind::Bat;
    BurstRandom r(seed^(index*0x9E3779B9u+0x7F4A7C15u));
    constexpr float pi=3.14159265f;
    // The party arrives as two waves so the screen stays full for longer.
    float delay=float(index%16)*7.0f;
    if(burst==BurstKind::Party && index%2) delay+=380;
    // The surprise second wave; the tap itself is always answered at once.
    if(burstEchoes(burst,seed) && index%2) delay+=float(burstEchoDelay(seed));
    const bool finale=burst==BurstKind::Finale;
    if(finale) delay=p.kind==ParticleKind::CandyCorn?float(finaleReturnMs):float(finalePopMs)+float(index%8)*9.0f;
    const float t=(float(elapsed)-delay)/1000.0f;
    if(t<0) return p;
    float x=ox,y=oy,vx=0,vy=0,gravity=1100,drag=2.5f;
    const float spinRate=r.range(-9,9),phase=r.range(0,2*pi);
    p.spin=phase+spinRate*t;
    // Thrown pieces leave from a point on the rim of the head, outward from
    // it, mostly upward. Air drag makes them shoot out, hang for a moment
    // and then fall, so they spread over the screen rather than off its edges.
    auto launch=[&](float low,float high) {
        // Within 60 degrees of vertical: flatter throws just leave by the sides.
        const float rim=r.range(0,1)<0.72f?r.range(-pi*5/6,-pi/6):r.range(pi/6,pi*5/6);
        const float speed=r.range(low,high);
        x+=std::cos(rim)*rx;y+=std::sin(rim)*ry;
        vx=std::cos(rim)*speed+r.range(-50,50);vy=std::sin(rim)*speed-r.range(0,120);
    };
    const bool party=burst==BurstKind::Party;
    // The finale throws everything from the lid, up out of the top of the head.
    if(finale && p.kind!=ParticleKind::CandyCorn) y-=ry;
    if(p.kind==ParticleKind::Pumpkin) {
        if(burst==BurstKind::Peek) {
            p.size=r.range(18,27);y-=ry;x+=r.range(-0.6f,0.6f)*rx;vx=r.range(-110,110);vy=-r.range(330,440);
        } else {p.size=r.range(22,42);launch(260,party?760:640);}
    } else if(p.kind==ParticleKind::CandyCorn) {
        p.size=r.range(15,23);
        if(burst==BurstKind::Candy || finale) {
            x=r.range(-8,float(screenW)+8);y=-24-r.range(0,finale?160:260);
            vx=r.range(-40,40);vy=r.range(60,190);gravity=640;drag=0;
        } else launch(240,party?720:600);
    } else if(p.kind==ParticleKind::Spark) {
        const float angle=r.range(0,2*pi),speed=r.range(260,640);
        p.size=r.range(6,12);vx=std::cos(angle)*speed;vy=std::sin(angle)*speed;gravity=240;drag=4;
        const float life=r.range(0.45f,0.75f);
        if(t>=life) return p;
        p.opacity=t<life*0.5f?1:1-(t-life*0.5f)/(life*0.5f);
    } else if(p.kind==ParticleKind::Bat) {
        // Bats flap out sideways with a flutter, rising a little, and leave by
        // the edges; spin is the wing beat.
        const float side=r.range(0,1)<0.5f?-1.0f:1.0f;
        p.size=r.range(26,40);x+=side*r.range(0.2f,0.9f)*rx;vx=side*r.range(170,320);vy=-r.range(40,220);
        gravity=-40;drag=0;y+=7*std::sin(t*16+phase);p.spin=phase+t*22;
    } else {
        // Ghosts drift up and sway instead of falling.
        p.size=r.range(34,50);x+=r.range(-1,1)*rx+10*std::sin(t*6+phase);
        vx=r.range(-150,150);vy=r.range(-260,-140);gravity=-70;drag=0;
        p.opacity=t<0.2f?t/0.2f:1;
    }
    if(drag>0) {
        // Closed form of motion under gravity with linear air drag.
        const float e=1-std::exp(-drag*t);
        p.x=x+vx/drag*e;p.y=y+vy/drag*e+gravity/drag*(t-e/drag);
    } else {p.x=x+vx*t;p.y=y+vy*t+0.5f*gravity*t*t;}
    const float scale=popScale(t/0.11f);p.size*=scale;
    const float margin=p.size;
    // Particles thrown above the top edge are only out of view; they fall back.
    p.visible=p.size>1 && p.opacity>0.02f && p.x>-margin && p.x<screenW+margin && p.y>-margin && p.y<screenH+margin;
    return p;
}
}
