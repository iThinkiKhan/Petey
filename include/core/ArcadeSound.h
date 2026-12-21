#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace desktop {
enum class GameSound:uint8_t {Start,Tap,Merge,Pair,Miss,Blast,Hurt,Power,Shot,Bounce,Signal,Win,Lose,Boost};
// Single UI producer / audio-worker consumer. No codec calls or waiting in a
// touch callback. Session tags prevent old hits playing after Exit or Again.
class ArcadeSoundBus {
public:
    struct Event {GameSound kind;uint8_t pitch;uint32_t session;};
    void begin(){session_.fetch_add(1);engine=0;active=true;}
    void stop(){active=false;engine=0;session_.fetch_add(1);}
    bool push(GameSound kind,unsigned pitch=0){
        if(!active.load())return false;
        const auto w=write_.load(std::memory_order_relaxed),r=read_.load(std::memory_order_acquire);
        if(w-r>=capacity)return false;
        queue_[w%capacity]={kind,uint8_t(std::min(255u,pitch)),session_.load()};
        write_.store(w+1,std::memory_order_release);return true;
    }
    bool pop(Event &e){const auto r=read_.load(std::memory_order_relaxed);if(r==write_.load(std::memory_order_acquire))return false;e=queue_[r%capacity];read_.store(r+1,std::memory_order_release);return true;}
    uint32_t session() const{return session_.load();}
    std::atomic<bool> active{false};
    std::atomic<unsigned> engine{0}; // 0 = off, otherwise exhaust frequency in Hz
private:
    static constexpr unsigned capacity=32;
    Event queue_[capacity]{};
    std::atomic<uint32_t> read_{0},write_{0},session_{1};
};
// Six voices at 16 kHz. A wavetable and integer envelopes keep trigonometry out
// of the real-time sample loop. Output is deliberately below speech volume.
class ArcadeMixer {
public:
    static constexpr unsigned rate=16000;
    ArcadeMixer(){for(unsigned i=0;i<256;++i)sine_[i]=int16_t(std::sin(i*6.28318530718/256)*32767);}
    void reset(ArcadeSoundBus &bus){for(auto &v:voices_)v=Voice{};ArcadeSoundBus::Event e;while(bus.pop(e)){};session_=bus.session();enginePhase_=0;engineGain_=0;}
    void render(ArcadeSoundBus &bus,int16_t *out,size_t frames){
        if(!bus.active.load()){reset(bus);std::fill(out,out+frames,0);return;}
        if(session_!=bus.session()){for(auto &v:voices_)v=Voice{};session_=bus.session();engineGain_=0;}
        ArcadeSoundBus::Event e;while(bus.pop(e))if(e.session==session_)trigger(e.kind,e.pitch);
        const unsigned hz=std::min(500u,bus.engine.load());
        for(size_t i=0;i<frames;++i){
            int sum=0;
            for(auto &v:voices_)if(v.age<v.frames || v.carryLeft){
                int value=0;
                if(v.age<v.frames){
                    const unsigned remaining=v.frames-v.age,attack=std::min<uint32_t>(96,v.age);
                    const int envelope=int(std::min(remaining,240u))*int(attack)/96;
                    value=int(int64_t(oscillator(v.phase))*v.amplitude*envelope/(32768*240));
                    v.phase+=v.step;v.step=uint32_t(std::clamp<int64_t>(int64_t(v.step)+v.sweep,1000,800000000));++v.age;
                }
                // Fade the previous sample over 5 ms when a busy voice is
                // reused. Abrupt replacement used to click during rapid hits.
                if(v.carryLeft){value+=v.carry*int(v.carryLeft)/80;--v.carryLeft;}
                v.last=value;sum+=value;
            }
            engineGain_+=std::clamp((hz?600:0)-engineGain_,-3,3);
            enginePhase_+=uint32_t(uint64_t(hz)*4294967296ull/rate);
            if(engineGain_)sum+=(oscillator(enginePhase_)+oscillator(enginePhase_*2)/3)*engineGain_/32768;
            out[i]=int16_t(std::clamp(sum,-12000,12000));
        }
    }
private:
    struct Voice {uint32_t phase=0,step=0,age=0,frames=0;int sweep=0,amplitude=0,last=0,carry=0;unsigned carryLeft=0;};
    Voice voices_[6]{};int16_t sine_[256]{};uint32_t session_=0,enginePhase_=0;int engineGain_=0;
    int oscillator(uint32_t phase) const {
        const unsigned index=phase>>24,fraction=(phase>>8)&65535;
        const int first=sine_[index],second=sine_[(index+1)&255];
        return first+(second-first)*int(fraction)/65536;
    }
    void note(unsigned hz,unsigned ms,int amp,int sweep=0){
        Voice *slot=&voices_[0];for(auto &v:voices_){if(v.age>=v.frames){slot=&v;break;}if(v.frames-v.age<slot->frames-slot->age)slot=&v;}
        const int carry=slot->last;
        *slot={0,uint32_t(uint64_t(hz)*4294967296ull/rate),0,ms*16,sweep,amp,carry,carry,80};
    }
    void trigger(GameSound sound,unsigned pitch){
        switch(sound){
        case GameSound::Start:note(523,130,1400,6000);note(784,180,900);break;
        case GameSound::Tap:note(660,45,1000);break;
        case GameSound::Merge:note(220+std::min(12u,pitch)*55,110,1800,18000);break;
        case GameSound::Pair:note(880,120,1200);note(1320,180,1000);break;
        case GameSound::Miss:note(210,120,1100,-9000);break;
        case GameSound::Blast:note(180,170,1700,-8500);note(320,80,700,-7000);break;
        case GameSound::Hurt:note(330,190,1500,-11000);note(165,130,700,-5000);break;
        case GameSound::Power:note(660,200,1400,35000);note(990,240,1000,23000);break;
        case GameSound::Shot:note(1600,35,650,-250000);break;
        case GameSound::Bounce:note(480+std::min(12u,pitch)*65,55,1500,10000);break;
        case GameSound::Signal:note(1760,160,1900);break;
        case GameSound::Win:note(523,450,1100);note(659,430,1000);note(784,480,1100);break;
        case GameSound::Lose:note(330,400,1400,-14000);note(165,450,900,-5000);break;
        case GameSound::Boost:note(180,220,1000,60000);break;
        }
    }
};
}
