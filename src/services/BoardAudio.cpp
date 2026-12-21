#include "services/BoardAudio.h"
#include "bsp/esp-bsp.h"
#include "ServiceConfig.h"
#include "core/AudioSamples.h"
#include "core/Wav.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cmath>

namespace desktop {
namespace {
esp_codec_dev_sample_info_t format(){esp_codec_dev_sample_info_t info{};info.bits_per_sample=16;info.channel=2;info.channel_mask=3;info.sample_rate=16000;info.mclk_multiple=256;return info;}
// Mean absolute sample level to a 0-255 meter. The square root keeps quiet
// syllables visible; `full` is the level that pins the meter.
uint8_t meter(unsigned mean,unsigned full) {
    const float v=std::sqrt(std::min(1.0f,float(mean)/float(full)));
    return uint8_t(v*255.0f);
}
constexpr size_t chimeCapacity=16000*2; // one second of mono PCM16
struct Note {float hz;unsigned startMs,lengthMs;float amplitude;};
// Bell-like notes: a 4 ms attack, exponential decay and a soft octave partial.
size_t synthesize(uint8_t *pcm,const Note *notes,size_t count) {
    unsigned endMs=0;
    for(size_t n=0;n<count;++n) endMs=std::max(endMs,notes[n].startMs+notes[n].lengthMs);
    const size_t frames=std::min<size_t>(chimeCapacity/2,size_t(endMs)*16);
    for(size_t i=0;i<frames;++i) {
        float sum=0;
        for(size_t n=0;n<count;++n) {
            const auto &note=notes[n];const size_t first=size_t(note.startMs)*16,length=size_t(note.lengthMs)*16;
            if(i<first || i>=first+length) continue;
            const float t=(i-first)/16000.0f,life=float(i-first)/float(length);
            const float attack=std::min(1.0f,t/0.004f),decay=std::exp(-4.5f*life)*(1.0f-life*life*life);
            const float phase=6.2831853f*note.hz*t;
            sum+=note.amplitude*attack*decay*(std::sin(phase)+0.22f*std::sin(2*phase));
        }
        const auto sample=uint16_t(int16_t(std::clamp(sum,-30000.0f,30000.0f)));
        pcm[2*i]=uint8_t(sample);pcm[2*i+1]=uint8_t(sample>>8);
    }
    return frames*2;
}
}
AudioSnapshot BoardAudio::begin() {
    // This worker alone initializes and operates codecs. The BSP owns the I2C bus
    // shared with touch, and the codec library serializes its own operations.
    speaker_=bsp_audio_codec_speaker_init();microphone_=bsp_audio_codec_microphone_init();
    AudioSnapshot result;result.initialized=true;
    result.speaker=openSpeaker();result.microphone=openMicrophone();silence();return result;
}
bool BoardAudio::openSpeaker() {
    if(speakerOpen_) return true;
    auto info=format();
    if(!speaker_ || esp_codec_dev_open(speaker_,&info)!=ESP_CODEC_DEV_OK) return false;
    speakerOpen_=true;
    appliedVolume_=-1;
    if(!applyVolume() || esp_codec_dev_set_out_mute(speaker_,true)!=ESP_CODEC_DEV_OK) {esp_codec_dev_close(speaker_);speakerOpen_=false;return false;}
    return true;
}
bool BoardAudio::applyVolume() {
    const int desired=volume_.load();
    if(appliedVolume_==desired) return true;
    if(esp_codec_dev_set_out_vol(speaker_,desired)!=ESP_CODEC_DEV_OK) return false;
    appliedVolume_=desired;
    return true;
}
bool BoardAudio::openMicrophone() {
    if(microphoneOpen_) return true;
    auto info=format();
    if(!microphone_ || esp_codec_dev_open(microphone_,&info)!=ESP_CODEC_DEV_OK) return false;
    microphoneOpen_=true;
    if(esp_codec_dev_set_in_gain(microphone_,PETEY_MIC_GAIN_DB)!=ESP_CODEC_DEV_OK || esp_codec_dev_set_in_mute(microphone_,true)!=ESP_CODEC_DEV_OK) {esp_codec_dev_close(microphone_);microphoneOpen_=false;return false;}
    return true;
}
void BoardAudio::silence() {
    arcadeLive_=false;
    if(radioLive_) level_.store(0,std::memory_order_relaxed);
    radioLive_=false;
    micLive_=false;
    if(speakerOpen_) esp_codec_dev_set_out_mute(speaker_,true);
    if(microphoneOpen_) esp_codec_dev_set_in_mute(microphone_,true);
}
size_t BoardAudio::capture(uint8_t *wav,size_t capacity,const std::atomic<uint32_t> &generation,uint32_t token,const std::atomic<bool> &enabled,bool diagnostic,unsigned leadFrames) {
    if(capacity<256044 || !enabled.load() || generation.load()!=token || !openMicrophone()) return 0;
    // Already listening for the wake word: the microphones are settled, so keep
    // every sample. Otherwise unmute and skip the first 100 ms.
    const bool warm=micLive_;
    if(!warm) {
        silence();
        if(esp_codec_dev_set_in_mute(microphone_,false)!=ESP_CODEC_DEV_OK) {ESP_LOGW("petey","Microphone unmute failed");return 0;}
    }
    int16_t stereo[640]{},mono[320]{};samples::CaptureGate gate;
    int readResult=ESP_CODEC_DEV_OK;
    unsigned discarded=warm?1600:0,peakLevel=0,otherPeak=0;
    while(generation.load()==token && enabled.load()) {
        readResult=esp_codec_dev_read(microphone_,stereo,sizeof(stereo));
        if(readResult!=ESP_CODEC_DEV_OK) break;
        if(discarded<1600) {discarded+=320;continue;}
        otherPeak=std::max(otherPeak,samples::mono(stereo,320,1-config::microphoneChannel,mono));
        const auto level=samples::mono(stereo,320,config::microphoneChannel,mono);
        peakLevel=std::max(peakLevel,level);
        level_.store(meter(level,3500),std::memory_order_relaxed);
        // Write little-endian PCM explicitly, independent of host alignment.
        for(unsigned i=0;i<320;++i) {const auto sample=uint16_t(mono[i]);const size_t at=44+2*(gate.totalFrames+i);wav[at]=uint8_t(sample);wav[at+1]=uint8_t(sample>>8);}
        const bool done=gate.add(320,level,PETEY_CAPTURE_THRESHOLD);
        if((diagnostic && gate.totalFrames>=48000) || (!diagnostic && done)) break;
        if(leadFrames && !gate.speech && gate.totalFrames>=leadFrames) break;
    }
    silence();std::memset(stereo,0,sizeof(stereo));std::memset(mono,0,sizeof(mono));
    level_.store(0,std::memory_order_relaxed);
    ESP_LOGI("petey","Capture %u ms, active %u ms, level %u, other mic %u, threshold %u, codec %d",
             gate.totalFrames/16,gate.activeFrames/16,peakLevel,otherPeak,gate.thresholdUsed,readResult);
    if(readResult!=ESP_CODEC_DEV_OK || generation.load()!=token || !enabled.load() || (!diagnostic && !gate.useful())) return 0;
    const size_t bytes=gate.totalFrames*2;petey::wav::header(wav,static_cast<uint32_t>(bytes));return bytes+44;
}
template<class Keep> bool BoardAudio::stream(const uint8_t *pcm,size_t bytes,Keep keep) {
    if(!pcm || !bytes || bytes%2 || !keep() || !openSpeaker()) return false;
    silence();
    if(!applyVolume() || esp_codec_dev_set_out_mute(speaker_,false)!=ESP_CODEC_DEV_OK) return false;
    int16_t stereo[640]{};size_t at=0;bool ok=true;
    // The I2S DMA queue plays roughly four 20 ms blocks behind this loop, so the
    // meter is delayed to match what is leaving the speaker.
    uint8_t delayed[4]{};unsigned slot=0;
    while(at<bytes && keep()) {
        const size_t frames=std::min<size_t>(320,(bytes-at)/2);samples::stereo(pcm+at,frames,stereo);
        uint32_t energy=0;
        for(size_t i=0;i<frames;++i) energy+=uint32_t(std::abs(int(stereo[2*i])));
        level_.store(delayed[slot],std::memory_order_relaxed);
        delayed[slot]=meter(frames?energy/frames:0,5000);slot=(slot+1)%4;
        if(!applyVolume() || esp_codec_dev_write(speaker_,stereo,static_cast<int>(frames*4))!=ESP_CODEC_DEV_OK) {ok=false;break;}
        at+=frames*2;
    }
    std::memset(stereo,0,sizeof(stereo));
    // A short silent tail lets the final syllable leave DMA before muting.
    for(unsigned i=0;i<4 && ok && keep();++i) {
        level_.store(delayed[slot],std::memory_order_relaxed);delayed[slot]=0;slot=(slot+1)%4;
        ok=esp_codec_dev_write(speaker_,stereo,sizeof(stereo))==ESP_CODEC_DEV_OK;
    }
    level_.store(0,std::memory_order_relaxed);
    silence();return ok && at==bytes && keep();
}
bool BoardAudio::play(const uint8_t *pcm,size_t bytes,const std::atomic<uint32_t> &generation,uint32_t token,const std::atomic<bool> &muted) {
    return stream(pcm,bytes,[&]{return generation.load()==token && !muted.load();});
}
bool BoardAudio::arcadeBlock(ArcadeSoundBus &bus,ArcadeMixer &mixer) {
    if(!bus.active.load() || !openSpeaker())return false;
    if(!arcadeLive_){silence();if(!applyVolume() || esp_codec_dev_set_out_mute(speaker_,false)!=ESP_CODEC_DEV_OK)return false;arcadeLive_=true;arcadeBlocks_=arcadeMaxRenderUs_=arcadeMaxGapUs_=0;arcadeLastWrite_=0;}
    const int64_t started=esp_timer_get_time();
    if(arcadeLastWrite_)arcadeMaxGapUs_=std::max(arcadeMaxGapUs_,uint32_t(started-arcadeLastWrite_));
    int16_t mono[320],stereo[640];mixer.render(bus,mono,320);
    for(unsigned i=0;i<320;++i)stereo[2*i]=stereo[2*i+1]=mono[i];
    arcadeMaxRenderUs_=std::max(arcadeMaxRenderUs_,uint32_t(esp_timer_get_time()-started));
    if(!applyVolume() || esp_codec_dev_write(speaker_,stereo,sizeof(stereo))!=ESP_CODEC_DEV_OK){silence();return false;}
    arcadeLastWrite_=esp_timer_get_time();++arcadeBlocks_;
    if(arcadeBlocks_==50 || arcadeBlocks_%750==0){
        ESP_LOGI("petey","Arcade audio: %u blocks, synth max %u us, scheduling gap max %u us",unsigned(arcadeBlocks_),unsigned(arcadeMaxRenderUs_),unsigned(arcadeMaxGapUs_));
        arcadeMaxRenderUs_=arcadeMaxGapUs_=0;
    }
    return true;
}
bool BoardAudio::radioBlock(const uint8_t *pcm) {
    if(!openSpeaker()) return false;
    if(!radioLive_) {
        silence();
        if(esp_codec_dev_set_out_mute(speaker_,false)!=ESP_CODEC_DEV_OK) return false;
        radioLive_=true;
    }
    int16_t stereo[640];
    samples::stereo(pcm,320,stereo);
    if(applyVolume() && esp_codec_dev_write(speaker_,stereo,sizeof(stereo))==ESP_CODEC_DEV_OK) return true;
    silence();return false;
}
bool BoardAudio::chime(Chime kind,bool (*keep)(void *),void *context) {
    if(!chimeBuffer_) chimeBuffer_=static_cast<uint8_t*>(heap_caps_malloc(chimeCapacity,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!chimeBuffer_) return false;
    size_t bytes=0;
    switch(kind) {
    case Chime::Heard:{const Note n[]={{988,0,70,2600},{740,60,110,2600}};bytes=synthesize(chimeBuffer_,n,2);break;}
    case Chime::Wake:{const Note n[]={{740,0,70,2600},{1109,60,120,2600}};bytes=synthesize(chimeBuffer_,n,2);break;}
    case Chime::Alert:{const Note n[]={{392,0,220,5200},{311,190,360,5200}};bytes=synthesize(chimeBuffer_,n,2);break;}
    case Chime::Alarm:{const Note n[]={{1047,0,420,4600},{1319,130,420,4600},{1568,260,420,4600},{2093,390,600,5200}};bytes=synthesize(chimeBuffer_,n,4);break;}
    default:return false;
    }
    return stream(chimeBuffer_,bytes,[&]{return keep(context);});
}
bool BoardAudio::listenStart() {
    if(micLive_) return true;
    if(!openMicrophone()) return false;
    if(speakerOpen_) esp_codec_dev_set_out_mute(speaker_,true);
    micLive_=esp_codec_dev_set_in_mute(microphone_,false)==ESP_CODEC_DEV_OK;
    return micLive_;
}
bool BoardAudio::listenRead(int16_t *stereo,size_t frames) {
    return microphoneOpen_ && esp_codec_dev_read(microphone_,stereo,static_cast<int>(frames*4))==ESP_CODEC_DEV_OK;
}
bool BoardAudio::tone(const std::atomic<uint32_t> &generation,uint32_t token,const std::atomic<bool> &muted) {
    uint8_t pcm[9600];
    for(unsigned i=0;i<4800;++i) {const auto sample=uint16_t(int16_t(5000*std::sin(i*2*3.141592653589793*440/16000)));pcm[2*i]=uint8_t(sample);pcm[2*i+1]=uint8_t(sample>>8);}
    const bool ok=play(pcm,sizeof(pcm),generation,token,muted);std::memset(pcm,0,sizeof(pcm));return ok;
}
}
