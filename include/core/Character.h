#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace desktop {
enum class Expression { Idle, Listening, Thinking, Speaking, Happy, Sleepy, Error };
inline const char *expressionName(Expression expression) {
    constexpr const char *names[]={"Idle", "Listening", "Thinking", "Speaking", "Happy", "Sleepy", "Error"};
    return names[static_cast<unsigned>(expression)];
}
// A procedural 2D rig. No asset decoding or allocations occur during a frame.
// Pose time is relative to the last expression change; transitions ease in.
struct Pose { float bob=0, lean=0, lookX=0, lookY=0, eyeOpen=1, mouth=0.12f, leftArm=0, rightArm=0, antenna=0, bodyBob=0, rightReach=0; };
class Character {
public:
    Expression expression() const { return expression_; }
    void settle(uint32_t now) {
        if((expression_==Expression::Happy || expression_==Expression::Error) && uint32_t(now-changed_)>4500) set(Expression::Idle,now);
    }
    void set(Expression expression, uint32_t now) {
        if(expression==expression_) return;
        from_=sample(now); expression_=expression; changed_=now;
    }
    // Look toward a point of interest (a touch) for a moment. x,y are eye offsets in pixels.
    void glance(float x,float y,uint32_t now) {glanceX_=x;glanceY_=y;glanceAt_=now;glancing_=true;}
    // voice: live speech envelope 0..1 from the speaker, or negative to use the
    // built-in mouth pattern (previews and host renders).
    Pose sample(uint32_t now,float voice=-1) const {
        const uint32_t elapsed=now-changed_;
        const float t=elapsed/1000.0f;
        Pose p;
        p.bodyBob=1.5f*std::sin(t*1.8f);
        p.bob=2.5f*std::sin(t*1.8f);
        p.lookX=5*std::sin(t*0.65f);p.antenna=2*std::sin(t*2.1f);
        const uint32_t blink=elapsed%4700;
        if(blink>4400 && blink<4600) p.eyeOpen=0.08f+0.92f*std::abs(int(blink)-4500)/100.0f;
        switch(expression_) {
        case Expression::Listening:p.lean=-4;p.lookX=0;p.lookY=-2;p.rightArm=-24;p.bob=2*std::sin(t*3);break;
        case Expression::Thinking:p.lookX=9*std::sin(t*.9f);p.lookY=-6;p.lean=3;p.leftArm=-38;p.mouth=0.06f;break;
        case Expression::Speaking:
            p.mouth=voice>=0?0.08f+0.88f*std::min(1.0f,voice):0.2f+0.55f*std::abs(std::sin(t*10)*std::cos(t*3));
            p.rightArm=-18+12*std::sin(t*4);p.lean=2*std::sin(t*2);break;
        case Expression::Happy:p.bob=4*std::sin(t*5);p.eyeOpen=0.65f;p.leftArm=-25;p.rightArm=-48+8*std::sin(t*13);p.rightReach=6*std::sin(t*13);p.mouth=0.5f;break;
        case Expression::Sleepy:p.eyeOpen=0.25f;p.bob=std::sin(t);p.lookY=5;break;
        case Expression::Error:p.lean=-5;p.lookX=0;p.mouth=0.05f;break;
        case Expression::Idle:{
            // A long cycle leaves breathing room between a glance, wrist check,
            // friendly wave and stretch. No allocation or random frame jitter.
            const float cycle=(elapsed%52000)/1000.0f;
            if(cycle>=8 && cycle<12) {
                const float ease=std::sin((cycle-8)*3.14159265f/4);
                p.lookX=-11*ease;p.lean=-3*ease;
            } else if(cycle>=20 && cycle<24) {
                const float ease=std::sin((cycle-20)*3.14159265f/4);
                p.lookY=8*ease;p.lookX=8*ease;p.rightArm=-28*ease;p.mouth=.08f;
            } else if(cycle>=32 && cycle<35) {
                const float ease=std::sin((cycle-32)*3.14159265f/3);
                p.rightArm=(-45+7*std::sin(t*12))*ease;p.rightReach=8*std::sin(t*12)*ease;
                p.mouth=.35f;p.lean=-2*ease;
            } else if(cycle>=45 && cycle<49) {
                const float ease=std::sin((cycle-45)*3.14159265f/4);
                p.leftArm=-35*ease;p.rightArm=-35*ease;p.bob-=3*ease;
            }
            break;
        }
        }
        const float blend=std::min(1.0f,elapsed/220.0f);
        const float ease=blend*blend*(3-2*blend);
        auto mix=[ease](float a,float b){return a+(b-a)*ease;};
        Pose out{mix(from_.bob,p.bob),mix(from_.lean,p.lean),mix(from_.lookX,p.lookX),mix(from_.lookY,p.lookY),
            mix(from_.eyeOpen,p.eyeOpen),mix(from_.mouth,p.mouth),mix(from_.leftArm,p.leftArm),
            mix(from_.rightArm,p.rightArm),mix(from_.antenna,p.antenna),
            mix(from_.bodyBob,p.bodyBob),mix(from_.rightReach,p.rightReach)};
        // A glance eases in fast, holds, then drifts back to the pose's own gaze.
        const uint32_t since=now-glanceAt_;
        if(glancing_ && since<1700 && expression_!=Expression::Sleepy) {
            float k=since<120?since/120.0f:since>1100?(1700-since)/600.0f:1.0f;
            k=k*k*(3-2*k);
            out.lookX+=(glanceX_-out.lookX)*k;out.lookY+=(glanceY_-out.lookY)*k;
        }
        return out;
    }
private:
    Expression expression_=Expression::Idle;
    uint32_t changed_=0;
    Pose from_{};
    float glanceX_=0,glanceY_=0;uint32_t glanceAt_=0;bool glancing_=false;
};
}
