#pragma once
#include "services/AssistantActions.h"
#include "services/WifiService.h"
#include "services/BoardAudio.h"
#include "services/HttpTransport.h"
#include "services/WakeEngine.h"
#include "services/RadioStream.h"
#include "core/AssistantFlow.h"
#include "core/DesktopModel.h"
#include "core/TimerStore.h"
#include <atomic>
namespace desktop {
class AssistantRuntime final:public AssistantActions,private FlowIo {
public:
    bool begin(Model &model);
    void poll();
    WifiService &wifi(){return wifi_;}
    ArcadeSoundBus &arcadeSound(){return arcadeSound_;}
    void talk() override;void text(const char *words) override;void stop() override;
    void toggleMicrophone() override;void toggleSpeaker() override;void audioTest(bool microphone) override;
    void setSpeakerVolume(int level) override;
    void setBrightness(int level) override;void toggleWakeWord() override;
private:
    enum class WorkKind {Voice,Text,Speech,Tone,MicrophoneCheck};
    struct Work {WorkKind kind=WorkKind::Text;uint32_t token=0;bool handsFree=false;char text[769]{};};
    Model *model_=nullptr;WifiService wifi_;BoardAudio audio_;HttpTransport http_;
    ArcadeSoundBus arcadeSound_;ArcadeMixer arcadeMixer_;
    RadioStream radioStream_;
    struct RadioReport {uint32_t khz=0;RadioStatus status=RadioStatus::Stopped;RadioSignal signal{};};
    QueueHandle_t radioReports_=nullptr;
    std::atomic<uint32_t> radioWanted_{0};
    uint32_t radioSaved_=0;
    void radioIdle(uint32_t khz);
    void radioSilence();
    void pollRadio(bool second);
    QueueHandle_t requests_=nullptr,events_=nullptr,audioStatus_=nullptr;
    std::atomic<uint32_t> generation_{1};std::atomic<bool> micEnabled_{true},muted_{false};
    bool workerReady_=false;
    bool preferencesReady_=false;
    uint32_t lastClockSecond_=UINT32_MAX;
    // Sounds the worker plays between turns: timer alarm, lab alert.
    std::atomic<Chime> chime_{Chime::None};
    bool alarmActive_=false;unsigned alarmRings_=0;uint32_t alarmAt_=0,labAlertSeen_=0;
    int backlight_=0;bool backlightLogged_=false;
    std::atomic<bool> wakeEnabled_{false},wakeReady_{false},handsFree_{false},quietMiss_{false};
    WakeEngine wake_;
    int16_t *wakeBlock_=nullptr;
    void listen(bool handsFree);
    // Timers and stopwatch are written to NVS when they change and restored after a restart.
    SavedTimers savedTimers_{};bool timersRestored_=false;
    int64_t savedAlarm_=0;
    void persistTimers(int64_t epoch);
    void persistAlarm();
    void idle();
    void backlight();
    void saveAudioPreferences();
    static void task(void *self);void run();
    void submit(WorkKind kind,TurnState state,const char *text="",bool handsFree=false);
    void synchronize();void stateExpression();
    bool current(uint32_t token) const override{return generation_.load()==token;}
    bool muted() const override{return muted_.load();}
    uint32_t nowMs() const override;bool wait(uint32_t ms,uint32_t token) override;
    void publish(const FlowEvent &event) override;
    bool exchange(const char *method,const char *url,const char *type,const uint8_t *body,size_t size,uint8_t *out,size_t capacity,HttpResult &result,uint32_t token,unsigned timeoutMs,bool deferred=false,bool cleanup=false) override;
    size_t capture(uint8_t *wav,size_t capacity,uint32_t token,bool diagnostic=false) override;
    bool play(const uint8_t *pcm,size_t bytes,uint32_t token) override;
};
}
