#pragma once
#include "core/ArcadeSound.h"
#include "core/Wav.h"
#include <cassert>
#include <cstdio>
#include <vector>
namespace arcade_audio_checks {
inline void check(){
    using namespace desktop;
    ArcadeSoundBus bus;ArcadeMixer mix;int16_t block[320];
    assert(!bus.push(GameSound::Tap));bus.begin();
    for(int i=0;i<32;++i)assert(bus.push(GameSound::Shot));assert(!bus.push(GameSound::Win));
    mix.render(bus,block,320);assert(bus.push(GameSound::Win));
    // Session changes discard queued sounds and active voices, including on Pause.
    bus.stop();mix.render(bus,block,320);for(int v:block)assert(v==0);
    bus.begin();mix.render(bus,block,320);for(int v:block)assert(v==0);
    std::vector<uint8_t> pcm;
    for(int cue=0;cue<=int(GameSound::Boost);++cue){
        mix.reset(bus);assert(bus.push(GameSound(cue),3));int peak=0;
        int previous=0;int64_t energy=0,difference=0;
        for(int n=0;n<25;++n){mix.render(bus,block,320);for(int v:block){energy+=int64_t(v)*v;difference+=int64_t(v-previous)*(v-previous);previous=v;peak=std::max(peak,std::abs(v));assert(std::abs(v)<=12000);uint16_t sample=uint16_t(int16_t(v));pcm.push_back(uint8_t(sample));pcm.push_back(uint8_t(sample>>8));}}
        assert(peak>100);
        // Raw noise made these effects sound like radio static. A tonal impact
        // must have much less sample-to-sample energy than that old waveform.
        if(GameSound(cue)==GameSound::Blast || GameSound(cue)==GameSound::Hurt)assert(difference*16<energy);
        for(int v:block)assert(v==0); // every cue is finite, with a silent tail
    }
    // Arbitrary transport block boundaries must not change any PCM sample.
    for(int cue=0;cue<=int(GameSound::Boost);++cue){
        ArcadeSoundBus one,split;ArcadeMixer whole,chunks;one.begin();split.begin();one.engine=split.engine=137;
        one.push(GameSound(cue),2);split.push(GameSound(cue),2);
        std::vector<int16_t> a(8192),b(8192);whole.render(one,a.data(),a.size());
        const unsigned sizes[]={1,17,320,7,113,640};size_t at=0;unsigned k=0;
        while(at<b.size()){size_t n=std::min<size_t>(sizes[k++%6],b.size()-at);chunks.render(split,b.data()+at,n);at+=n;}
        assert(a==b);
    }
    // At voice saturation, replacing one oscillator must preserve its current
    // amplitude at the handoff instead of cutting it off and clicking.
    {
        ArcadeSoundBus a,b;ArcadeMixer replace,control;a.begin();b.begin();
        for(int i=0;i<6;++i){a.push(GameSound::Boost);b.push(GameSound::Boost);}
        int16_t x=0,y=0;bool loud=false;
        for(int i=0;i<1000;++i){replace.render(a,&x,1);control.render(b,&y,1);if(std::abs(x)>3000){loud=true;break;}}
        assert(loud);a.push(GameSound::Tap);replace.render(a,&x,1);control.render(b,&y,1);assert(std::abs(int(x)-int(y))<200);
    }
    bus.engine=160;mix.render(bus,block,320);int peak=0;for(int v:block)peak=std::max(peak,std::abs(v));assert(peak>100 && peak<1500);
    bus.engine=0;for(int n=0;n<3;++n)mix.render(bus,block,320);for(int v:block)assert(v==0);
    bus.push(GameSound::Blast);bus.stop();bus.begin();mix.render(bus,block,320);for(int v:block)assert(v==0);
    uint8_t header[44];petey::wav::header(header,uint32_t(pcm.size()));
    auto *out=std::fopen("evidence/arcade-sounds.wav","wb");assert(out);assert(std::fwrite(header,1,44,out)==44);assert(std::fwrite(pcm.data(),1,pcm.size(),out)==pcm.size());std::fclose(out);
    std::puts("PASS: all 14 game cues, clean tonal impacts, sample-exact block continuity, smooth voice replacement, amplitude/tail bounds, engine fade, queue saturation, pause/exit/session rejection; saved arcade-sounds.wav");
}
}
