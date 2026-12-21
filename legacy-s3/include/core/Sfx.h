#pragma once
#include "core/SoundCues.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace petey {
// Built-in badge sounds, generated rather than stored. The audio worker makes
// every variant once into PSRAM at start; WAVs named after an effect in
// /petey/sfx on the SD card replace its variants (see Voice.cpp).
//
// Most effects come in a few variants, and each play picks one at random and
// a musical pitch, so the sound is as unpredictable as what is on screen.
// Everything sits between about C4 and C6 and goes through a gentle low-pass:
// the first set's 2-3 kHz rings were uncomfortable on this speaker.
inline constexpr unsigned sfxRate=16000;
inline constexpr float sfxSeconds[]={0.35f,1.0f,0.95f,0.8f,0.9f,0.75f,0.3f,0.28f,1.25f,1.3f,
    0.25f,0.4f,0.35f,0.55f,0.55f,0.8f,1.1f,0.6f};
inline constexpr uint8_t sfxVariants[]={4,3,3,3,3,2,1,1,3,2,3,2,1,2,1,1,1,2};
// Built-in effects have up to four variants; a card may bring up to eight.
inline constexpr unsigned sfxMaxVariants=8;
static_assert(sizeof(sfxSeconds)/sizeof(sfxSeconds[0])==unsigned(Sfx::Count),"every effect has a length");
static_assert(sizeof(sfxVariants)/sizeof(sfxVariants[0])==unsigned(Sfx::Count),"every effect has a variant count");
inline size_t sfxSamples(Sfx s) {return size_t(sfxSeconds[unsigned(s)]*sfxRate);}
inline unsigned sfxVariantCount(Sfx s) {return sfxVariants[unsigned(s)];}
namespace sfxdsp {
constexpr float tau=6.2831853f,pi=3.14159265f;
// The whole set is a few million sines and exponentials. The library ones cost
// microseconds each on the board, which once stalled the screen for 14 s at
// boot; these cost a few multiplies and are plenty for cartoon effects.
inline float sine(float x) {
    x-=tau*float(int(x*(1/tau)+(x>=0?0.5f:-0.5f)));          // into [-pi, pi]
    const float y=1.2732395f*x-0.40528473f*x*std::fabs(x);  // parabola, ~0.1% after refining
    return 0.225f*(y*std::fabs(y)-y)+y;
}
inline float fastExp(float x) {
    if(x<-80) return 0;
    union {float f;int32_t i;} v;v.i=int32_t(12102203.0f*x)+1064866805;return v.f;
}
struct Noise {uint32_t s=0x1234567u;float next() {s^=s<<13;s^=s>>17;s^=s<<5;return float(int32_t(s))/2147483648.0f;}};
inline float decay(float t,float attack,float fall) {return t<0?0:t<attack?t/attack:fastExp(-(t-attack)/fall);}
inline float clamp01(float x) {return x<0?0:x>1?1:x;}
// Woody strike: a sine with a short bright click of its fourth harmonic.
inline float mallet(float u,float hz,float fall=0.16f) {
    return u<0?0:(sine(tau*hz*u)+0.3f*sine(tau*4*hz*u)*fastExp(-u/0.015f))*decay(u,0.002f,fall);
}
// Soft bell: inharmonic partials that die away faster the higher they are.
inline float bell(float u,float hz) {
    if(u<0) return 0;
    return clamp01(u/0.003f)*(sine(tau*hz*u)*fastExp(-u/0.45f)+0.3f*sine(tau*2*hz*u)*fastExp(-u/0.22f)+
                              0.15f*sine(tau*2.76f*hz*u)*fastExp(-u/0.1f));
}
// Brass-ish: five harmonics falling off like a sawtooth, with a slow vibrato.
inline float brass(float u,float hz,float length) {
    if(u<0 || u>length) return 0;
    const float env=clamp01(u/0.03f)*clamp01((length-u)/0.05f),wobble=1+0.01f*sine(tau*5.5f*u)*clamp01(u/0.15f);
    float x=0;for(unsigned h=1;h<=5;++h) x+=sine(tau*hz*wobble*h*u)/float(h);
    return x*env;
}
inline float organ(float u,float hz) {return sine(tau*hz*u)+0.5f*sine(tau*2*hz*u)+0.25f*sine(tau*3*hz*u);}
// Two-pole resonator, the building block of a vowel formant.
struct Resonator {
    float a1=0,a2=0,g=0,y1=0,y2=0;
    void tune(float hz,float width) {
        const float r=std::exp(-pi*width/sfxRate);a1=2*r*std::cos(tau*hz/sfxRate);a2=-r*r;g=1-r;
    }
    float step(float x) {const float y=g*x+a1*y1+a2*y2;y2=y1;y1=y;return y;}
};
struct Vowel {float f1,f2,f3;};
constexpr Vowel eh{550,1800,2500},ah{750,1200,2500},ee{320,2300,2900},oo{320,800,2300},oh{480,850,2400};
// A voice: a buzzy sawtooth source, tilted soft like a throat, through three
// formants, with breath noise for the "h" and a little pitch jitter.
struct Throat {
    Resonator f[3];float phase=0,tilt=0;Noise n;
    void vowel(const Vowel &v) {f[0].tune(v.f1,90);f[1].tune(v.f2,120);f[2].tune(v.f3,170);}
    float step(float hz,float voiced,float breath) {
        phase+=hz*(1+0.015f*n.next())/sfxRate;if(phase>=1) phase-=1;
        tilt+=0.45f*((2*phase-1)-tilt);
        const float x=voiced*tilt+breath*n.next();
        return 4*(f[0].step(x)+0.7f*f[1].step(x)+0.35f*f[2].step(x));
    }
};
struct Syllable {float start,length,from,to;Vowel vowel;};
// One laugh: each syllable opens on breath, then voices with a falling pitch.
inline void laugh(float *out,size_t n,const Syllable *syllables,unsigned count) {
    Throat voice;int current=-1;float lastHz=300;
    for(size_t i=0;i<n;++i) {
        const float t=float(i)/sfxRate;bool sounding=false;float v=0;
        for(unsigned k=0;k<count;++k) {
            const auto &s=syllables[k];const float u=t-s.start;
            if(u<0 || u>=s.length) continue;
            if(int(k)!=current) {voice.vowel(s.vowel);current=int(k);}
            const float f=u/s.length,hz=(s.from+(s.to-s.from)*f)*(1+0.04f*sine(tau*7*u));
            // A quick strike that falls away, "heh", released cleanly at the end.
            const float window=clamp01(u/0.015f)*fastExp(-u/(0.6f*s.length))*clamp01((s.length-u)/0.03f);
            v=voice.step(hz,clamp01((u-0.012f)/0.02f)*window,clamp01(1-u/0.03f)*0.9f+0.12f*window);
            lastHz=hz;sounding=true;
        }
        // Between syllables the formants ring out instead of stopping dead.
        if(!sounding && current>=0) v=voice.step(lastHz,0,0);
        out[i]=v;
    }
}
}
// Fills out[0..sfxSamples(s)) with one variant, using scratch of the same
// length, normalised to just over half scale so a few can overlap.
inline void synthesize(Sfx s,unsigned variant,int16_t *out,float *scratch) {
    using namespace sfxdsp;
    const size_t n=sfxSamples(s);const unsigned v=variant%sfxVariantCount(s);
    Noise noise;noise.s+=v*7919;float phase=0,low=0;Resonator sweep;Throat throat;
    if(s==Sfx::Cackle) {
        static const Syllable heh[]={{0,0.11f,470,430,eh},{0.16f,0.11f,450,410,eh},{0.32f,0.11f,430,390,eh},
                                     {0.48f,0.11f,410,370,eh},{0.66f,0.5f,520,320,ah}};
        static const Syllable aha[]={{0,0.12f,400,370,ah},{0.15f,0.12f,385,355,ah},{0.3f,0.12f,370,340,ah},
                                     {0.45f,0.12f,355,325,ah},{0.6f,0.12f,340,310,ah},{0.78f,0.42f,420,280,ah}};
        static const Syllable hee[]={{0,0.12f,560,520,ee},{0.17f,0.12f,540,500,ee},{0.34f,0.12f,520,480,ee},
                                     {0.54f,0.62f,620,360,eh}};
        if(v==0) laugh(scratch,n,heh,5);else if(v==1) laugh(scratch,n,aha,6);else laugh(scratch,n,hee,4);
    } else if(s==Sfx::Eek) {
        // Petey is scared: a rising "EEEK!" or a startled "AAH!".
        static const Syllable eek[]={{0,0.5f,520,980,ee}},aah[]={{0,0.56f,470,760,ah}};
        laugh(scratch,n,v==0?eek:aah,1);
    } else for(size_t i=0;i<n;++i) {
        const float t=float(i)/sfxRate;float x=0;
        switch(s) {
            case Sfx::Pop:
                if(v==0) {phase+=tau*(140+560*fastExp(-t/0.035f))/sfxRate;x=sine(phase)*decay(t,0.002f,0.05f);}
                else if(v==1) {phase+=tau*(90+60*fastExp(-t/0.03f))/sfxRate;x=mallet(t,392)+0.8f*sine(phase)*decay(t,0.002f,0.04f);}
                else if(v==2) {phase+=tau*(180+240*clamp01(t/0.2f))*(1+0.08f*sine(tau*22*t))/sfxRate;x=sine(phase)*decay(t,0.004f,0.16f);}
                else {
                    // A cork: starts just after the anti-click fade so its puff survives it.
                    const float u=t-0.005f;low+=0.3f*(noise.next()-low);
                    if(u>=0) phase+=tau*(260+260*fastExp(-u/0.02f))/sfxRate;
                    x=low*decay(u,0.001f,0.008f)*3+sine(phase)*decay(u,0.003f,0.06f);
                }
                break;
            case Sfx::Party:
                if(v==0) {
                    const float notes[]={262,330,392,523,659};
                    for(unsigned k=0;k<5;++k) x+=mallet(t-0.08f*k,notes[k]);
                    for(float hz:{523.0f,659.0f,784.0f}) x+=0.6f*mallet(t-0.45f,hz,0.4f);
                } else if(v==1) {
                    for(unsigned k=0;k<3;++k) x+=brass(t-0.14f*k,392,0.1f);
                    x+=brass(t-0.42f,523,0.55f);
                } else {
                    const float u=t-0.02f,hz=300+300*clamp01(u/0.25f);
                    low+=0.4f*(noise.next()-low);
                    x=brass(u,hz*(1+0.02f*sine(tau*30*t)),0.8f)+0.3f*low*clamp01(1-t/0.8f);
                }
                break;
            case Sfx::Boo:
                if(v==0) {
                    if(i==0) throat.vowel(oo);
                    const float hz=(200+60*sine(pi*t/0.95f))*(1+0.05f*sine(tau*5*t));
                    const float swell=t<0.25f?t/0.25f:t>0.65f?(0.95f-t)/0.3f:1;
                    x=throat.step(hz,swell,0.25f*swell);
                } else if(v==1) {
                    if(i==0) throat.vowel(oh);
                    const float hz=170+210*fastExp(-t/0.35f),swell=clamp01(t/0.1f)*clamp01((0.95f-t)/0.25f);
                    x=throat.step(hz*(1+0.04f*sine(tau*6*t)),swell,0.2f*swell);
                } else {
                    if(i%32==0) sweep.tune(t<0.45f?300+1300*t:885-600*(t-0.45f),160);
                    x=sweep.step(noise.next())*6*clamp01(t/0.2f)*clamp01((0.95f-t)/0.3f);
                }
                break;
            case Sfx::Candy:{
                static const float up[]={523,587,659,784,880,1047},box[]={659,784,1047,784,988},down[]={1047,880,784,659,523};
                if(v==0) for(unsigned k=0;k<6;++k) x+=mallet(t-0.07f*k,up[k]);
                else if(v==1) for(unsigned k=0;k<5;++k) x+=0.8f*bell(t-0.1f*k,box[k]);
                else for(unsigned k=0;k<5;++k) x+=mallet(t-0.075f*k,down[k],0.12f);
                break;}
            case Sfx::Sparkle:{
                static const float chord[]={523,659,784,1047},harp[]={262,294,330,392,440,523,587,659};
                static const float chimes[]={659,880,494,784,587},chimeAt[]={0,0.13f,0.22f,0.4f,0.55f};
                if(v==0) for(unsigned k=0;k<4;++k) x+=bell(t-0.06f*k,chord[k]);
                else if(v==1) for(unsigned k=0;k<8;++k) x+=mallet(t-0.035f*k,harp[k],0.3f);
                else for(unsigned k=0;k<5;++k) x+=0.8f*bell(t-chimeAt[k],chimes[k]);
                break;}
            case Sfx::Bats:
                if(v==0) {
                    low+=0.2f*(noise.next()-low);const float beat=0.5f+0.5f*sine(tau*18*t);
                    x=low*beat*beat*decay(t,0.01f,0.4f)*2.2f;
                    for(float at:{0.12f,0.38f}) {const float u=t-at;if(u>=0 && u<0.05f) x+=0.35f*sine(tau*(1600-6000*u)*u)*sine(pi*u/0.05f);}
                } else {
                    if(i==0) sweep.tune(260,220);
                    float flap=0;for(unsigned k=0;k<6;++k) flap+=decay(t-0.1f*k,0.004f,0.04f);
                    x=sweep.step(noise.next())*flap*8;
                }
                break;
            case Sfx::Peek:
                phase+=tau*(220+180*clamp01(t/0.3f))*(1+0.06f*sine(tau*20*t))/sfxRate;x=sine(phase)*decay(t,0.01f,0.15f);
                break;
            case Sfx::Crank:
                // The jack-in-the-box winds up: clicks that come faster and faster.
                for(float at:{0.0f,0.07f,0.13f,0.18f,0.22f,0.25f}) {const float u=t-at;if(u>=0 && u<0.01f) x+=noise.next()*fastExp(-u/0.003f);}
                phase+=tau*(200+1400*t)/sfxRate;x+=0.2f*sine(phase);
                break;
            case Sfx::Takeover:{
                // Thunder, then an organ that holds while the witch has the screen.
                const float bright=0.3f*fastExp(-t/0.15f)+0.03f;
                low+=bright*(noise.next()-low);x=2.5f*low*decay(t,0.005f,0.4f);
                const float fade=t>0.9f?(1.3f-t)/0.4f:1;
                if(v==0) {
                    if(t>=0.08f) {const float u=t-0.08f;for(float hz:{146.83f,174.61f,220.0f,293.66f}) x+=0.25f*organ(u,hz)*clamp01(u/0.06f)*fade;}
                } else {
                    // Dun, dun, DUNNN.
                    for(float at:{0.1f,0.32f}) {const float u=t-at;if(u>=0 && u<0.16f) for(float hz:{146.83f,220.0f}) x+=0.3f*organ(u,hz)*clamp01(u/0.02f)*clamp01((0.16f-u)/0.03f);}
                    if(t>=0.55f) {const float u=t-0.55f;for(float hz:{116.54f,146.83f,174.61f}) x+=0.3f*organ(u,hz)*clamp01(u/0.03f)*fade;}
                }
                break;}
            case Sfx::Smash:{
                const float top=v==0?160:v==1?120:220,bottom=v==0?55:v==1?45:80;
                phase+=tau*(bottom+(top-bottom)*fastExp(-t/0.04f))/sfxRate;
                low+=(v==2?0.35f:0.3f)*(noise.next()-low);
                x=sine(phase)*decay(t,0.002f,0.06f)+(v==2?1.0f:0.6f)*low*decay(t,0.001f,v==2?0.07f:0.04f);
                break;}
            case Sfx::Ghost:
                if(v==0) {
                    if(i%32==0) sweep.tune(400+2500*t,200);
                    phase+=tau*(350+1600*t)/sfxRate;
                    x=(0.5f*sine(phase)+4*sweep.step(noise.next()))*decay(t,0.03f,0.2f);
                } else {
                    if(i==0) throat.vowel(oo);
                    x=throat.step(250+170*clamp01(t/0.3f),clamp01(t/0.05f)*clamp01((0.4f-t)/0.1f),0.2f);
                }
                break;
            case Sfx::Buzz:
                phase+=tau*115/sfxRate;low+=0.3f*((sine(phase)>0?1.0f:-1.0f)-low);
                x=low*(0.6f+0.4f*sine(tau*12*t))*(t>0.3f?(0.35f-t)/0.05f:1);
                break;
            case Sfx::Golden:
                if(v==0) x=bell(t,880)+0.7f*bell(t-0.05f,1319);
                else x=bell(t,659)+bell(t-0.12f,988);
                break;
            case Sfx::Start:x=mallet(t,523,0.08f)*(t<0.18f)+mallet(t-0.2f,784,0.15f);break;
            case Sfx::End:x=mallet(t,784,0.1f)*(t<0.2f)+mallet(t-0.2f,659,0.1f)*(t<0.4f)+mallet(t-0.4f,523,0.25f);break;
            case Sfx::Best:{
                const float tune[]={262,330,392};
                for(unsigned k=0;k<3;++k) x+=brass(t-0.1f*k,tune[k],0.09f);
                x+=brass(t-0.3f,523,0.55f);
                if(t>=0.3f) x+=0.4f*mallet(t-0.3f-0.06f*int((t-0.3f)/0.06f),int((t-0.3f)/0.06f)%2?587:523,0.05f)*clamp01((1.1f-t)/0.3f);
                break;}
            case Sfx::Cackle:case Sfx::Eek:case Sfx::Count:break;
        }
        scratch[i]=x;
    }
    // A gentle low-pass, about 3 kHz. Match the SD effects' active loudness
    // and leave peak room for the codec's gain and overlapping sounds.
    float smooth=0,peak=0;
    for(size_t i=0;i<n;++i) {smooth+=0.7f*(scratch[i]-smooth);scratch[i]=smooth;peak=std::fmax(peak,std::fabs(smooth));}
    double energy=0;size_t active=0;
    for(size_t i=0;i<n;++i) if(std::fabs(scratch[i])>0.02f*peak) {energy+=double(scratch[i])*scratch[i];++active;}
    const float rms=active?float(std::sqrt(energy/active)):0;
    const float drive=peak>0?std::fmin(0.085f/std::fmax(rms,1e-6f),1.6f/peak):0;
    // Short fades at both ends so no effect starts or stops with a click.
    const size_t edge=sfxRate/400;
    for(size_t i=0;i<n;++i) {
        float y=scratch[i]*drive;const float a=std::fabs(y);
        if(a>0.28f) {const float u=(a-0.28f)/0.08f;y=(y>0?1:-1)*(0.28f+0.08f*u/(1+u));}
        if(i<edge) y*=float(i)/edge;
        if(n-1-i<edge) y*=float(n-1-i)/edge;
        out[i]=int16_t(std::lround(y*0.95f*32767));
    }
}
}
