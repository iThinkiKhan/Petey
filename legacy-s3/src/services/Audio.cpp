#include "services/Audio.h"
#include "Board.h"
#include "Config.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <es8311.h>
#include <algorithm>
#include <cmath>
namespace petey {
bool Audio::begin(I2cBus &b) {
    bus=&b;
    i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    // The transmitter stays enabled and clocking silence, so anything written
    // queues behind whatever silence is still in the descriptors. That queue is
    // the floor on how fast a chime can answer a tap: six 256-frame descriptors
    // at 16 kHz is 96 ms of it. Four 128-frame descriptors is 32 ms.
    //
    // Paid for by the voice worker running above the Arduino loop task, where
    // LVGL renders. A shallower queue needs a writer that is scheduled inside
    // 32 ms, which a task below a full-screen redraw is not.
    channel.dma_desc_num=4;channel.dma_frame_num=128;channel.auto_clear=true;
    if(i2s_new_channel(&channel,&tx,&rx)!=ESP_OK) return false;
    i2s_std_config_t cfg{};
    cfg.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(config::sampleRate);
    cfg.clk_cfg.mclk_multiple=I2S_MCLK_MULTIPLE_256;
    cfg.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
    cfg.gpio_cfg.mclk=gpio_num_t(board::audioMclk);cfg.gpio_cfg.bclk=gpio_num_t(board::audioBclk);
    cfg.gpio_cfg.ws=gpio_num_t(board::audioWs);cfg.gpio_cfg.dout=gpio_num_t(board::audioDout);cfg.gpio_cfg.din=gpio_num_t(board::audioDin);
    // Both directions are enabled and stay enabled. Waveshare's factory board
    // support does the same with the note "For tx master using duplex mode":
    // the two channels share one clock generator on this port, and enabling
    // only the transmitter left the DAC configured, fed, and silent.
    if(i2s_channel_init_std_mode(tx,&cfg)!=ESP_OK || i2s_channel_init_std_mode(rx,&cfg)!=ESP_OK ||
       i2s_channel_enable(tx)!=ESP_OK || i2s_channel_enable(rx)!=ESP_OK) return false;
    BusLock lock(b,2000,"codec-init");if(!lock || !b.probe(board::codec)) return false;
    codec=es8311_create(I2C_NUM_0,ES8311_ADDRRES_0);if(!codec) return false;
    es8311_clock_config_t clock{};clock.mclk_from_mclk_pin=true;
    clock.mclk_frequency=config::sampleRate*256;clock.sample_frequency=config::sampleRate;
    if(es8311_init(codec,&clock,ES8311_RESOLUTION_16,ES8311_RESOLUTION_16)!=ESP_OK ||
       es8311_microphone_config(codec,false)!=ESP_OK ||
       es8311_microphone_gain_set(codec,ES8311_MIC_GAIN_24DB)!=ESP_OK) return false;
    return es8311_voice_volume_set(codec,0,nullptr)==ESP_OK;
}
// The codec's DAC volume register is logarithmic, half a decibel per step,
// with 0xBF as unity. es8311_voice_volume_set maps a percentage onto it
// linearly, which puts almost the whole slider below audibility: measured on
// this board, setting 85 gives 0xD8 and is clear, while 55 gives 0x8B, some
// 38 dB quieter, and cannot be heard at all. Listening tests placed the floor
// at 0xBF (barely audible), 0xD0 (audible) and 0xD8 (clear), so the usable
// span is the top quarter of the register. Map the setting across that instead.
static uint8_t codecVolumeRegister(unsigned percent) {
    if(!percent) return 0;                       // 0 is the register's own mute
    // Unity at the bottom, because below it nothing on this board can be heard,
    // up to the register's maximum. The gain above unity is digital, so loud
    // settings clip a full-scale tone; that is the only way this speaker gets
    // loud, and for a chime the harshness is an acceptable trade.
    constexpr unsigned floorReg=0xC0,ceilingReg=0xFF;
    return uint8_t(floorReg+(std::min(percent,100u)*(ceilingReg-floorReg))/100);
}
// Effects carry further than the chime these register levels were measured
// with. Jim found the speech
// curve's middle (0xE0) too loud for them. This one spans 0xBC, at the edge of
// hearing, to 0xE4, a little over that, for a noisy crowd.
static uint8_t effectVolumeRegister(unsigned percent) {
    if(!percent) return 0;
    constexpr unsigned floorReg=0xBC,ceilingReg=0xE4;
    return uint8_t(floorReg+(std::min(percent,100u)*(ceilingReg-floorReg))/100);
}
uint16_t Audio::effectPcmCeiling(uint8_t percent) {
    if(!percent) return 0;
    // The ES8311's 0x32 register is unity at 0xBF and changes 0.5 dB per
    // step. Cap the mixer before this digital gain can clip its input.
    const int steps=int(effectVolumeRegister(percent))-0xBF;
    const float gain=std::pow(10.0f,float(steps)/40.0f);
    return uint16_t(std::min(32767.0f,0.92f*32767.0f/gain));
}
void Audio::volume(uint8_t p) {
    const unsigned target=std::min(unsigned(p),100u);writeVolume(codecVolumeRegister(target),target);
}
void Audio::effectVolume(uint8_t p) {
    const unsigned target=std::min(unsigned(p),100u);writeVolume(effectVolumeRegister(target),target);
}
void Audio::writeVolume(uint8_t reg,unsigned target) {
    if(!codec) return;
    // begin() leaves the codec at volume zero on purpose, and chime/playback
    // set the real level immediately before sounding. A dropped write here is
    // therefore not a missing volume change but permanent silence, so do not
    // discard the result the way this once did: retry, then report.
    for(unsigned attempt=0;attempt<3;++attempt) {
        bool done=false;
        {
            BusLock lock(*bus,50,"codec-volume");
            if(lock && bus->write(board::codec,0x32,reg)) {
                level=target; done=true;
                // Read it back. Writing the register and believing the write is
                // how this stayed silent through several rounds of guessing.
                uint8_t written=0;
                if(reg && bus->read(board::codec,0x32,&written,1) && written!=reg)
                    Serial.printf("AUDIO: volume register held 0x%02X, not the 0x%02X just written.\n",written,reg);
            }
        }
        if(done) return;
        delay(5);
    }
    Serial.printf("AUDIO: codec volume %u could not be set; output stays silent.\n",target);
}
void Audio::inspect() {
    if(!bus) { Serial.println("CODEC: no bus"); return; }
    // Read back what the codec actually holds. Reset 0x00 should be 0x80,
    // 0x12 (DAC power) 0x00, 0x13 (output drive) 0x10, 0x31 (mute) clear of
    // bits 5 and 6, and 0x32 the volume. Anything else means the part is not
    // configured the way begin() believed it was.
    static const uint8_t regs[]={0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,
                                 0x09,0x0A,0x0D,0x0E,0x12,0x13,0x14,0x31,0x32,0x37,0x45};
    BusLock lock(*bus,200,"codec-dump");
    if(!lock) { Serial.println("CODEC: bus busy"); return; }
    Serial.printf("CODEC last_volume_set=%u regs",level);
    for(uint8_t reg : regs) {
        uint8_t value=0;
        if(bus->read(board::codec,reg,&value,1)) Serial.printf(" %02X=%02X",reg,value);
        else Serial.printf(" %02X=??",reg);
    }
    Serial.println();
}
void Audio::testTone(unsigned ms,unsigned amplitude,uint8_t vol,unsigned hz) {
    if(!codec) { Serial.println("TONE: no codec"); return; }
    captureStop();
    volume(vol);
    int16_t stereo[512];
    const unsigned total=std::min(config::sampleRate*ms/1000,config::sampleRate*10u);
    unsigned produced=0; bool ok=true;
    while(produced<total && ok) {
        const unsigned frames=std::min(256u,total-produced);
        for(unsigned i=0;i<frames;++i) {
            const unsigned at=produced+i;
            // Short fades only, so this is near full amplitude for almost all of it.
            const float envelope=std::min({1.0f,at/300.0f,(total-at)/300.0f});
            const auto sample=int16_t(std::sin(at*6.2831853f*hz/config::sampleRate)*float(amplitude)*envelope);
            stereo[2*i]=sample; stereo[2*i+1]=sample;
        }
        size_t sent=0;
        ok=i2s_channel_write(tx,stereo,frames*4,&sent,200)==ESP_OK && sent==frames*4;
        produced+=frames;
    }
    uint8_t reg32=0;
    { BusLock lock(*bus,100,"codec-dump"); if(lock) bus->read(board::codec,0x32,&reg32,1); }
    Serial.printf("TONE: %u ms, amplitude %u, volume %u (reg32 0x%02X), %u Hz, %u frames, %s\n",
        ms,amplitude,unsigned(vol),reg32,hz,produced,ok?"no I2S errors":"I2S write failed");
    volume(0);
}
void Audio::micTest() {
    if(!codec) { Serial.println("MIC: no codec"); return; }
    if(!captureStart()) { Serial.println("MIC: capture would not start"); return; }
    uint32_t frames=0,peak=0; uint64_t squares=0;
    const uint32_t until=millis()+1000;
    while(millis()<until) {
        int16_t chunk[256];
        const size_t n=read(chunk,256);
        if(!n) continue;
        for(size_t i=0;i<n;++i) {
            const int32_t sample=chunk[i];
            squares+=uint64_t(sample*sample);
            if(uint32_t(abs(sample))>peak) peak=abs(sample);
        }
        frames+=n;
    }
    captureStop();
    // Capture and playback share one clock domain, so frames arriving at all
    // proves I2C, I2S and the codec are alive and narrows silence to the output.
    Serial.printf("AUDIO: voice task stack free %lu bytes\n",
        (unsigned long)uxTaskGetStackHighWaterMark(nullptr));
    Serial.printf("MIC: %lu frames, rms=%lu peak=%lu -> %s\n",
        (unsigned long)frames,(unsigned long)(frames?sqrt(double(squares)/frames):0),
        (unsigned long)peak,frames?"codec clocking works":"no samples at all");
}
bool Audio::captureStart() {
    volume(0);
    // The receiver is never toggled now that the transmitter depends on it for
    // the shared clock, so a capture begins by discarding whatever accumulated
    // in the DMA buffers while nobody was listening.
    recording=true;
    int16_t scratch[256];for(int i=0;i<4;++i) read(scratch,256);
    return recording;
}
void Audio::captureStop() { recording=false; }
size_t Audio::read(int16_t *out,size_t capacity) {
    if(!recording) return 0;
    int16_t stereo[512];size_t bytes=0;capacity=std::min(capacity,size_t(256));
    if(i2s_channel_read(rx,stereo,capacity*4,&bytes,40)!=ESP_OK) return 0;
    for(size_t i=0;i<bytes/4;++i) out[i]=stereo[i*2];
    return bytes/4;
}
bool Audio::play(const uint8_t *pcm,size_t bytes,const std::atomic<uint32_t> &gen,uint32_t expected) {
    captureStop();int16_t stereo[512];size_t at=0;
    // Speech WAVs can peak near full scale. The ES8311 gain above 0xBF is
    // digital, so replaying them unchanged at an audible setting clips whole
    // syllables. Scale the PCM before that gain, leaving 8% headroom. Chimes
    // and effects keep their separate volume curves.
    const int boostSteps=std::max(0,int(codecVolumeRegister(level))-0xBF);
    const float speechScale=std::min(1.0f,0.92f/std::pow(10.0f,float(boostSteps)/40.0f));
    while(at+1<bytes && gen.load()==expected) {
        size_t frames=std::min((bytes-at)/2,size_t(256));
        for(size_t i=0;i<frames;++i) {
            int16_t sample=int16_t(unsigned(pcm[at+i*2])|(unsigned(pcm[at+i*2+1])<<8));
            sample=int16_t(float(sample)*speechScale);
            stereo[2*i]=sample;stereo[2*i+1]=sample;
        }
        size_t sent=0;const esp_err_t wrote=i2s_channel_write(tx,stereo,frames*4,&sent,100);
        if(wrote!=ESP_OK || sent!=frames*4) {
            Serial.printf("AUDIO: i2s write failed at %u/%u bytes, err=%d sent=%u\n",
                unsigned(at),unsigned(bytes),int(wrote),unsigned(sent));
            volume(0);return false;
        }
        at+=frames*2;
    }
    // Queue a short tail so the final syllable is not muted while still in DMA.
    memset(stereo,0,sizeof(stereo));
    for(int i=0;i<6 && gen.load()==expected;++i) {size_t n=0;i2s_channel_write(tx,stereo,sizeof(stereo),&n,60);}
    volume(0);return at==bytes && gen.load()==expected;
}
bool Audio::write(const int16_t *stereo,size_t frames) {
    size_t sent=0;return tx && i2s_channel_write(tx,stereo,frames*4,&sent,100)==ESP_OK && sent==frames*4;
}
bool Audio::chime(const std::atomic<uint32_t> &gen,uint32_t expected) {
    // Measured on the board: this speaker and its amplifier are quiet enough
    // that the original 2500 peak, about -22 dBFS, was inaudible at every codec
    // volume, while -6 dBFS is clear. Loudness is the codec volume's job, not
    // the sample amplitude's, so generate near full scale and let volume scale it.
    //
    // Synthesized a chunk at a time straight into the transmit buffer. A whole
    // tone as a local array put 9,600 bytes on this task's stack.
    captureStop();
    int16_t stereo[512];
    const unsigned total=4800;   // 300 ms at 16 kHz
    unsigned produced=0;
    while(produced<total && gen.load()==expected) {
        const unsigned frames=std::min(256u,total-produced);
        for(unsigned i=0;i<frames;++i) {
            const unsigned at=produced+i;
            const float envelope=std::min({1.0f,at/240.0f,(total-at)/700.0f});
            const auto sample=int16_t(std::sin(at*6.2831853f*880.0f/16000.0f)*16000.0f*envelope);
            stereo[2*i]=sample; stereo[2*i+1]=sample;
        }
        size_t sent=0;
        if(i2s_channel_write(tx,stereo,frames*4,&sent,200)!=ESP_OK || sent!=frames*4) {
            volume(0); return false;
        }
        produced+=frames;
    }
    // Queue silence so the tail is not cut off while still sitting in DMA.
    // These four blocks are 64 ms and must stay longer than the descriptor
    // queue configured in begin(), or volume(0) below mutes the last of the
    // tone while it is still waiting to be played.
    memset(stereo,0,sizeof(stereo));
    for(int i=0;i<4 && gen.load()==expected;++i) { size_t n=0; i2s_channel_write(tx,stereo,sizeof(stereo),&n,60); }
    volume(0);
    return produced==total;
}
}
