#pragma once
#include "core/Model.h"
#include "core/SoundCues.h"
#include "core/BooDetector.h"
#include "services/I2cBus.h"
#include <Arduino.h>
#include <atomic>
#include <freertos/queue.h>
namespace petey {
class Voice {
public:
    bool begin(I2cBus &bus,bool allowed);
    bool request(bool networkAllowed=true);
    // Speaks one answer Petey composed itself. The recording comes from the SD
    // phrase library first and only then from a configured bridge synthesizer,
    // so a locally handled command still has a voice with the network down.
    // Dropped rather than queued while a recording is in flight: the reply to
    // the previous command must never talk over the next one.
    bool say(const char *text);
    // The original recording stays in this worker until App decides whether a
    // local handler consumed it. The generation prevents stale acknowledgments.
    void resolve(uint32_t expected,bool escalate) {if(expected==generation.load()) {decision=escalate?2:1;decisionGeneration.store(expected);}}
    void storage(bool mounted) {sdMounted=mounted;}
    void cancel() { ++generation;requested=false;if(speech) xQueueReset(speech); }
    void allow(bool value) { permitted=value;if(!value) chimeRequested=false;cancel(); }
    // Stamped here rather than in the worker so the console reports the wait
    // the user actually felt, including the part spent queued.
    void chime() { chimeAt=millis();chimeRequested=true; }
    // Dumps the codec registers so a silent speaker can be told apart from a
    // codec that was never actually configured.
    void inspect() { inspectRequested=true; }
    void micTest() { micRequested=true; }
    void testTone(unsigned ms,unsigned amplitude,uint8_t vol,unsigned hz) {
        toneMs=ms;toneAmp=amplitude;toneVol=vol;toneHz=hz;toneRequested=true;
    }
    void volume(uint8_t value) { level=value; }
    // Badge effects: queued from the loop task and mixed in this worker, up to
    // four at once. Separate from the microphone permission, which Badge Mode
    // keeps shut; turning effects off drops anything still queued.
    void effect(Sfx sound,uint8_t pitch=100,uint8_t variant=0);
    void effects(bool on) { effectsOn=on; }
    void effectVolume(uint8_t value) { effectLevel=value; }
    void reloadEffects() { reloadEffectsRequested=true; }
    // Badge BOO scare: while on, the worker measures the microphone between
    // sounds and counts each shouted BOO. Nothing heard is kept.
    void listen(bool on) { listening=on; }
    uint32_t scares() const { return scareCount.load(); }
    BooDetector::Stats booStats() const { return booSnapshot; }
    uint32_t epoch() const { return generation.load(); }
    // What the last spoken request's network steps returned, for the serial
    // status: HTTP codes (0 = not attempted, negative = no response) and the
    // transcript's length. Never the recording or the words.
    struct Steps { int asrHttp=0,localAiHttp=0;unsigned asrChars=0; };
    Steps steps() const { return {asrHttp.load(),localAiHttp.load(),asrChars.load()}; }
    void snapshot(VoiceSnapshot &out) { if(queue) xQueuePeek(queue,&out,0); }
private:
    std::atomic<bool> permitted{false},requested{false},chimeRequested{false},inspectRequested{false},micRequested{false},toneRequested{false};
    std::atomic<unsigned> toneMs{2000},toneAmp{26000},toneHz{440};std::atomic<uint8_t> toneVol{85};
    std::atomic<uint32_t> chimeAt{0};
    std::atomic<uint8_t> level{55},effectLevel{45};std::atomic<uint32_t> generation{1};
    std::atomic<uint32_t> decisionGeneration{0};std::atomic<unsigned> decision{0};std::atomic<bool> sdMounted{false};
    std::atomic<bool> networkAllowed{true},effectsOn{false},listening{false},reloadEffectsRequested{false};
    std::atomic<uint32_t> scareCount{0};BooDetector::Stats booSnapshot;
    std::atomic<int> asrHttp{0},localAiHttp{0};std::atomic<unsigned> asrChars{0};
    struct EffectRequest { uint8_t sound,pitch,variant; };
    QueueHandle_t effectQueue=nullptr;
    struct Utterance { char text[769]; };
    I2cBus *bus=nullptr;QueueHandle_t queue=nullptr,speech=nullptr;
    static void task(void *p);void run();
};
}
