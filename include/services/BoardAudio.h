#pragma once
#include "core/ServiceState.h"
#include "core/ArcadeSound.h"
#include "esp_codec_dev.h"
#include <atomic>
#include <cstddef>
#include <cstdint>
namespace desktop {
// Short synthesized sounds. No samples are stored in flash.
enum class Chime : uint8_t {None,Heard,Alarm,Alert,Wake};
class BoardAudio {
public:
    AudioSnapshot begin();
    void setVolume(int level){volume_.store(level);}
    // leadFrames: give up when no speech has started within this many frames (0: no limit).
    size_t capture(uint8_t *wav,size_t capacity,const std::atomic<uint32_t> &generation,uint32_t token,
        const std::atomic<bool> &enabled,bool diagnostic=false,unsigned leadFrames=0);
    bool play(const uint8_t *pcm,size_t bytes,const std::atomic<uint32_t> &generation,uint32_t token,
        const std::atomic<bool> &muted);
    bool tone(const std::atomic<uint32_t> &generation,uint32_t token,const std::atomic<bool> &muted);
    // Plays until finished or until keep(context) returns false.
    bool chime(Chime kind,bool (*keep)(void *),void *context);
    bool arcadeBlock(ArcadeSoundBus &bus,ArcadeMixer &mixer);
    void arcadeStop(){if(arcadeLive_)silence();}
    bool radioBlock(const uint8_t *pcm);
    void radioStop(){if(radioLive_)silence();}
    // Live envelope of what the board is hearing or saying right now, 0-255.
    // Drives Petey's voice grill and the Home waveform.
    uint8_t level() const {return level_.load(std::memory_order_relaxed);}
    // Hands-free listening: unmute the microphones and read interleaved stereo frames.
    bool listenStart();
    bool listenRead(int16_t *stereo,size_t frames);
    void listenStop(){silence();}
    bool listening() const {return micLive_;}
private:
    esp_codec_dev_handle_t speaker_=nullptr,microphone_=nullptr;
    bool speakerOpen_=false,microphoneOpen_=false;
    bool micLive_=false; // microphones unmuted for wake listening
    bool arcadeLive_=false;
    bool radioLive_=false;
    uint32_t arcadeBlocks_=0,arcadeMaxRenderUs_=0,arcadeMaxGapUs_=0;
    int64_t arcadeLastWrite_=0;
    std::atomic<int> volume_{defaultSpeakerVolume};
    std::atomic<uint8_t> level_{0};
    int appliedVolume_=-1;
    uint8_t *chimeBuffer_=nullptr;
    bool applyVolume();
    bool openSpeaker();bool openMicrophone();void silence();
    template<class Keep> bool stream(const uint8_t *pcm,size_t bytes,Keep keep);
};
}
