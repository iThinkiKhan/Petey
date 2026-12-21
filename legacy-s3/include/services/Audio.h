#pragma once
#include "services/I2cBus.h"
#include <driver/i2s_std.h>
#include <atomic>
namespace petey {
// Audio worker is the sole caller after initialization. 16 kHz / 16 bit stereo bus,
// left-channel mono capture, duplicated mono playback; one codec clock domain.
class Audio {
public:
    bool begin(I2cBus &bus);
    void volume(uint8_t percent);
    // Badge effects use a quieter curve than speech; see effectVolumeRegister.
    void effectVolume(uint8_t percent);
    // Maximum PCM peak that leaves headroom after the ES8311's digital gain.
    static uint16_t effectPcmCeiling(uint8_t percent);
    bool captureStart();
    void captureStop();
    size_t read(int16_t *mono,size_t capacity);
    bool play(const uint8_t *pcm,size_t bytes,const std::atomic<uint32_t> &generation,uint32_t expected);
    bool chime(const std::atomic<uint32_t> &generation,uint32_t expected);
    // Stereo frames straight to the transmit queue, for the effect mixer,
    // which sets the volume itself. Blocks only while the DMA queue is full.
    bool write(const int16_t *stereo,size_t frames);
    void inspect();
    // Records briefly and reports level. The codec shares one clock domain for
    // capture and playback, so a working microphone proves I2C, I2S and the
    // codec, and narrows a silent speaker to the output side.
    void micTest();
    // Two seconds near full scale at maximum volume. If this is inaudible,
    // nothing the firmware can do will make the speaker sound.
    void testTone(unsigned ms=2000,unsigned amplitude=26000,uint8_t vol=85,unsigned hz=440);
private:
    I2cBus *bus=nullptr;void *codec=nullptr;
    void writeVolume(uint8_t reg,unsigned target);
    unsigned level=0;
    i2s_chan_handle_t tx=nullptr,rx=nullptr;
    bool recording=false;
};
}
