#include "services/AssistantRuntime.h"
#include "ServiceConfig.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "bsp/esp-bsp.h"
#include "freertos/task.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>

namespace desktop {
bool AssistantRuntime::begin(Model &model) {
    model_=&model;model.assistantConfigured=PETEY_LOCAL_AI_URL[0] && PETEY_BRIDGE_TOKEN[0];
    http_.configure(PETEY_BRIDGE_TOKEN,PETEY_ROOT_CA);
    model.asrConfigured=PETEY_TRANSCRIBE_URL[0] && PETEY_BRIDGE_TOKEN[0];model.ttsConfigured=PETEY_TTS_URL[0] && PETEY_BRIDGE_TOKEN[0];
    setenv("TZ",PETEY_TIMEZONE,1);
    tzset();
    uint8_t flags=1; // Factory default: push-to-talk enabled, speaker unmuted.
    preferencesReady_=nvs_flash_init()==ESP_OK;
    nvs_handle_t prefs;
    if(preferencesReady_ && nvs_open("petey",NVS_READONLY,&prefs)==ESP_OK) {
        uint8_t stored;
        if(nvs_get_u8(prefs,"audio",&stored)==ESP_OK && stored<=7) flags=stored;
        if(nvs_get_u8(prefs,"bright",&stored)==ESP_OK && stored>=minBrightness && stored<=maxBrightness)
            model.brightness=stored;
        if(nvs_get_u8(prefs,"volume",&stored)==ESP_OK && stored>=minSpeakerVolume && stored<=maxSpeakerVolume)
            model.speakerVolume=stored;
        int64_t deadline=0;
        if(nvs_get_i64(prefs,"alarm_at",&deadline)==ESP_OK && deadline>=0) model.alarm.deadline=savedAlarm_=deadline;
        RadioPrefs stationPrefs{};size_t stationBytes=sizeof(stationPrefs);
        if(nvs_get_blob(prefs,"radio",&stationPrefs,&stationBytes)==ESP_OK &&
           stationBytes==sizeof(stationPrefs) && stationPrefs.valid()) model.radio.prefs=stationPrefs;
        nvs_close(prefs);
    }
    // This requested phrase change opts into hands-free once. Later toggles
    // remain saved, and a saved microphone-off preference is respected.
    if(preferencesReady_ && nvs_open("petey",NVS_READWRITE,&prefs)==ESP_OK) {
        uint8_t phrase=0;nvs_get_u8(prefs,"wakephrase",&phrase);
        if(phrase<1) {if(flags&1) flags|=4;nvs_set_u8(prefs,"audio",flags);nvs_set_u8(prefs,"wakephrase",1);nvs_commit(prefs);}
        nvs_close(prefs);
    }
    model.session.microphoneEnabled=flags&1;
    model.session.speakerMuted=flags&2;
    model.wakeWord=flags&4;wakeEnabled_=model.wakeWord;
    model.voiceLive=true;
    micEnabled_=model.session.microphoneEnabled;
    muted_=model.session.speakerMuted;
    audio_.setVolume(model.speakerVolume);
    ESP_LOGI("petey","Speaker volume %d%%, %s",model.speakerVolume,model.session.speakerMuted?"muted":"on");
    if(!wifi_.begin()) model.network.phase=NetworkPhase::Failed;
    requests_=xQueueCreate(1,sizeof(Work));events_=xQueueCreate(8,sizeof(FlowEvent));audioStatus_=xQueueCreate(1,sizeof(AudioSnapshot));
    radioReports_=xQueueCreate(1,sizeof(RadioReport));
    if(!requests_ || !events_ || !audioStatus_ || !radioReports_) return false;
    workerReady_=xTaskCreate(task,"petey-assistant",24576,this,2,nullptr)==pdPASS;
    if(!workerReady_) {model.say("The assistant worker couldn't start. Local tools are ready.");return false;}
    return true;
}
void AssistantRuntime::task(void *self){static_cast<AssistantRuntime*>(self)->run();}
uint32_t AssistantRuntime::nowMs() const{return static_cast<uint32_t>(esp_timer_get_time()/1000);}
bool AssistantRuntime::wait(uint32_t ms,uint32_t token) {
    const auto start=nowMs();
    while(current(token) && uint32_t(nowMs()-start)<ms) vTaskDelay(pdMS_TO_TICKS(20));
    return current(token);
}
void AssistantRuntime::publish(const FlowEvent &event) {
    while(current(event.token)) if(xQueueSend(events_,&event,pdMS_TO_TICKS(20))==pdTRUE) break;
}
bool AssistantRuntime::exchange(const char *method,const char *url,const char *type,const uint8_t *body,size_t size,uint8_t *out,size_t capacity,HttpResult &result,uint32_t token,unsigned timeoutMs,bool deferred,bool cleanup) {
    return wifi_.online() && http_.exchange(method,url,type,body,size,out,capacity,result,generation_,token,timeoutMs,deferred,cleanup);
}
size_t AssistantRuntime::capture(uint8_t *wav,size_t capacity,uint32_t token,bool diagnostic) {
    // A wake word with nothing after it gives up after four seconds, quietly.
    const bool handsFree=handsFree_.load() && !diagnostic;
    const size_t bytes=audio_.capture(wav,capacity,generation_,token,micEnabled_,diagnostic,handsFree?64000:0);
    if(!bytes && handsFree && current(token)) quietMiss_=true;
    // A short falling blip says "got it" without looking at the screen.
    if(bytes && !diagnostic && !muted_.load()) {
        struct Turn {AssistantRuntime *self;uint32_t token;} turn{this,token};
        audio_.chime(Chime::Heard,[](void *c){auto *t=static_cast<Turn*>(c);return t->self->current(t->token) && !t->self->muted_.load();},&turn);
    }
    return bytes;
}
// Between turns: ring the timer alarm or lab alert the UI asked for.
void AssistantRuntime::idle() {
    const Chime wanted=chime_.exchange(Chime::None);
    if(wanted!=Chime::None && !muted_.load()) {
        radioSilence();
        arcadeMixer_.reset(arcadeSound_);
        audio_.chime(wanted,[](void *c){auto *self=static_cast<AssistantRuntime*>(c);
            return uxQueueMessagesWaiting(self->requests_)==0 && !self->muted_.load();},this);
        arcadeMixer_.reset(arcadeSound_);return;
    }
    if(arcadeSound_.active.load() && !muted_.load()) {
        radioSilence();
        if(!audio_.arcadeBlock(arcadeSound_,arcadeMixer_))vTaskDelay(pdMS_TO_TICKS(20));
        return;
    }
    audio_.arcadeStop();arcadeMixer_.reset(arcadeSound_);
    if(const auto khz=radioWanted_.load()) {radioIdle(khz);return;}
    radioSilence();
    // Hands-free: while idle, both microphones feed the wake engine one block
    // at a time. The blocking read (about 32 ms) paces this loop.
    if(wake_.ready() && wakeBlock_ && wakeEnabled_.load() && micEnabled_.load()) {
        const bool resumed=!audio_.listening();
        if(audio_.listenStart()) {
            if(resumed) wake_.reset();
            if(audio_.listenRead(wakeBlock_,wake_.blockFrames())) wake_.feed(wakeBlock_);
            else {audio_.listenStop();vTaskDelay(pdMS_TO_TICKS(100));}
        } else vTaskDelay(pdMS_TO_TICKS(100));
    } else if(audio_.listening()) audio_.listenStop();
}
void AssistantRuntime::radioSilence() {
    radioStream_.close();audio_.radioStop();
}

void AssistantRuntime::radioIdle(uint32_t khz) {
    const bool frame=radioStream_.read(khz,nowMs());
    if(radioWanted_.load()!=khz || uxQueueMessagesWaiting(requests_)) {radioSilence();return;}
    RadioReport report;report.khz=khz;report.status=radioStream_.status();
    if(frame) {
        if(audio_.radioBlock(radioStream_.pcm())) radioStream_.spectrum(report.signal);
        else {report.status=RadioStatus::Paused;radioSilence();vTaskDelay(pdMS_TO_TICKS(100));}
    } else {
        if(report.status!=RadioStatus::Playing) audio_.radioStop();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    xQueueOverwrite(radioReports_,&report);
}
// Ease the backlight toward what the desk needs: Jim's level while awake, a
// fraction of it while Petey naps, and less again during quiet hours.
void AssistantRuntime::backlight() {
    const auto &m=*model_;
    int target=m.brightness;
    if(m.napping) target=std::max(4,m.brightness*(m.quietHours()?10:35)/100);
    if(target==backlight_) return;
    backlight_+=std::clamp(target-backlight_,-2,3);
    const bool ok=bsp_display_brightness_set(backlight_)==ESP_OK;
    if(!backlightLogged_ && backlight_>=std::min(target,20)) {
        backlightLogged_=true;
        if(ok) ESP_LOGI("petey","Home ready, display backlight enabled (%d%%)",m.brightness);
        else ESP_LOGW("petey","Display backlight did not enable");
    }
}
bool AssistantRuntime::play(const uint8_t *pcm,size_t bytes,uint32_t token){
    const bool played=audio_.play(pcm,bytes,generation_,token,muted_);
    ESP_LOGI("petey","PCM playback %s (%u samples)",played?"completed":"interrupted",unsigned(bytes/2));
    return played;
}
void AssistantRuntime::run() {
    auto status=audio_.begin();
    auto *buffer=static_cast<uint8_t*>(heap_caps_calloc(1,config::maxSpeechBytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!buffer) {status.microphone=false;status.speaker=false;}
    ESP_LOGI("petey","Audio startup: microphone %s, speaker %s",status.microphone?"ready":"unavailable",status.speaker?"ready":"unavailable");
    xQueueOverwrite(audioStatus_,&status);
    // Starting the wake engine loads a neural model from flash. If that ever
    // crashes, the marker left in NVS makes the next boot skip it once, so a
    // bad model cannot put Petey in a restart loop.
    bool tryWake=status.microphone;
    nvs_handle_t prefs;
    if(tryWake && preferencesReady_ && nvs_open("petey",NVS_READWRITE,&prefs)==ESP_OK) {
        uint8_t starting=0;nvs_get_u8(prefs,"wakeboot",&starting);
        if(starting) {tryWake=false;ESP_LOGW("petey","Wake word skipped this boot: the last start did not finish");}
        nvs_set_u8(prefs,"wakeboot",tryWake?1:0);nvs_commit(prefs);nvs_close(prefs);
    }
    if(tryWake && wake_.begin()) {
        wakeBlock_=static_cast<int16_t*>(heap_caps_malloc(wake_.blockFrames()*2*sizeof(int16_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
        wakeReady_=wakeBlock_!=nullptr;
    }
    if(tryWake && preferencesReady_ && nvs_open("petey",NVS_READWRITE,&prefs)==ESP_OK) {
        nvs_set_u8(prefs,"wakeboot",0);nvs_commit(prefs);nvs_close(prefs);
    }
    AssistantFlow flow(*this,{PETEY_TRANSCRIBE_URL,PETEY_LOCAL_AI_URL,PETEY_TTS_URL},buffer,buffer?config::maxSpeechBytes:0);
    Work work;
    for(;;) {
        if(xQueueReceive(requests_,&work,(audio_.listening() || radioWanted_.load() || (arcadeSound_.active.load() && !muted_.load()))?0:pdMS_TO_TICKS(40))!=pdTRUE) {idle();continue;}
        radioSilence();
        audio_.arcadeStop();arcadeMixer_.reset(arcadeSound_);
        if(current(work.token)) {
            switch(work.kind) {
            case WorkKind::Voice:handsFree_=work.handsFree;flow.voice(work.token);handsFree_=false;break;
            case WorkKind::Text:flow.text(work.text,work.token,false);break;
            case WorkKind::Speech:flow.speech(work.text,work.token);break;
            case WorkKind::MicrophoneCheck:flow.microphoneCheck(work.token);break;
            case WorkKind::Tone:{
                FlowEvent event;event.token=work.token;event.state=TurnState::Speaking;
                std::snprintf(event.text,sizeof(event.text),"Playing a short speaker check...");publish(event);
                const bool played=audio_.tone(generation_,work.token,muted_);
                event.state=played?TurnState::Reply:TurnState::Error;
                std::snprintf(event.text,sizeof(event.text),"%s",played?"Speaker check finished. Did you hear the tone?":"Speaker check failed or was muted.");publish(event);break;
            }
            }
        }
        arcadeMixer_.reset(arcadeSound_); // discard hits queued while speech owned the codec
        std::memset(work.text,0,sizeof(work.text));work.token=0;
        if(buffer) std::memset(buffer,0,config::maxSpeechBytes);
    }
}
void AssistantRuntime::synchronize(){generation_.store(model_->session.generation());}
void AssistantRuntime::submit(WorkKind kind,TurnState state,const char *text,bool handsFree) {
    auto &m=*model_;
    if(!workerReady_) {m.say("The assistant worker is unavailable. Local tools are ready.");return;}
    Work request;request.kind=kind;request.handsFree=handsFree;request.token=m.session.begin(state);synchronize();
    quietMiss_=false;
    std::snprintf(request.text,sizeof(request.text),"%s",text);xQueueOverwrite(requests_,&request);
    m.preview=false;m.serviceNotice[0]=0;
    m.say(state==TurnState::Listening?"I'm listening...":"Let me think about that...");stateExpression();
}
void AssistantRuntime::stop() {model_->session.stop();synchronize();model_->preview=false;model_->serviceNotice[0]=0;model_->character.set(Expression::Idle,model_->now);}
void AssistantRuntime::text(const char *words) {
    stop();auto &m=*model_;m.transcript[0]=0;
    if(!protocol::printable(words,192)) {m.say("Please keep requests to 191 printable characters.");return;}
    if(m.command(words)) {synchronize();return;}
    if(!wifi_.online() || !m.assistantConfigured) {m.say("My assistant connection is unavailable. Timers and stopwatch are ready.");return;}
    submit(WorkKind::Text,TurnState::Thinking,words);
}
void AssistantRuntime::talk() {listen(false);}
void AssistantRuntime::listen(bool handsFree) {
    auto &m=*model_;stop();m.transcript[0]=0;
    if(!m.session.microphoneEnabled) {m.say("The microphone is off. Turn it on in Settings to talk.");return;}
    if(!m.audio.microphone) {m.say("The microphone isn't ready. You can still type.");return;}
    if(!wifi_.online() || !m.asrConfigured) {m.say("Speech recognition needs my LAN connection. You can still type local commands.");return;}
    submit(WorkKind::Voice,TurnState::Listening,"",handsFree);
}
void AssistantRuntime::toggleMicrophone() {
    auto &m=*model_;const bool enabled=!m.session.microphoneEnabled;micEnabled_=enabled;
    if(!enabled) {m.session.disableMicrophone();synchronize();m.preview=false;m.character.set(Expression::Idle,m.now);}
    else m.session.microphoneEnabled=true;
    saveAudioPreferences();
}
void AssistantRuntime::saveAudioPreferences() {
    nvs_handle_t prefs;
    bool saved=false;
    if(preferencesReady_ && nvs_open("petey",NVS_READWRITE,&prefs)==ESP_OK) {
        const uint8_t flags=(model_->session.microphoneEnabled?1:0) | (model_->session.speakerMuted?2:0) | (model_->wakeWord?4:0);
        saved=nvs_set_u8(prefs,"audio",flags)==ESP_OK &&
              nvs_set_u8(prefs,"volume",model_->speakerVolume)==ESP_OK &&
              nvs_set_u8(prefs,"bright",model_->brightness)==ESP_OK && nvs_commit(prefs)==ESP_OK;
        nvs_close(prefs);
    }
    if(!saved) {
        ESP_LOGW("petey","Audio preferences could not be saved");
        std::snprintf(model_->serviceNotice,sizeof(model_->serviceNotice),"Settings apply until restart. Storage is unavailable.");
    }
}
void AssistantRuntime::setSpeakerVolume(int level) {
    if(level<minSpeakerVolume || level>maxSpeakerVolume || level==model_->speakerVolume) return;
    model_->speakerVolume=level;
    audio_.setVolume(level);
    saveAudioPreferences();
}
// Called once a second. epoch is 0 until the desk clock has synced.
void AssistantRuntime::persistTimers(int64_t epoch) {
    auto &m=*model_;
    if(!preferencesReady_) return;
    nvs_handle_t prefs;
    if(!timersRestored_) {
        // Deadlines need the wall clock: wait for it, but not beyond 30 seconds.
        if(!epoch && nowMs()<30000) return;
        timersRestored_=true;
        SavedTimers stored;size_t size=sizeof(stored);
        if(timersPristine(m.timers,m.stopwatch) && nvs_open("petey",NVS_READONLY,&prefs)==ESP_OK) {
            if(nvs_get_blob(prefs,"timers",&stored,&size)==ESP_OK && size==sizeof(stored) && stored.magic==SavedTimers::magicValue) {
                const unsigned finished=restoreTimers(m.timers,m.stopwatch,stored,epoch,m.now);
                m.timers.alerts|=finished;
                if(finished && !m.session.busy()) {m.say("A timer ran out while I was restarting.");m.character.set(Expression::Happy,m.now);}
                unsigned live=0;
                for(const auto &timer:m.timers.timers) live+=timer.state==FocusTimer::Running || timer.state==FocusTimer::Paused;
                ESP_LOGI("petey","Timers restored: %u live, %s finished while off, stopwatch %s",live,finished?"one or more":"none",m.stopwatch.running?"running":"stopped");
            }
            nvs_close(prefs);
        }
        savedTimers_=saveTimers(m.timers,m.stopwatch,epoch);
        return;
    }
    const SavedTimers next=saveTimers(m.timers,m.stopwatch,epoch);
    if(!timersChanged(savedTimers_,next)) return;
    if(nvs_open("petey",NVS_READWRITE,&prefs)!=ESP_OK) return;
    if(nvs_set_blob(prefs,"timers",&next,sizeof(next))==ESP_OK && nvs_commit(prefs)==ESP_OK) savedTimers_=next;
    else ESP_LOGW("petey","Timers could not be saved");
    nvs_close(prefs);
}
void AssistantRuntime::persistAlarm() {
    const auto deadline=model_->alarm.deadline;
    if(!preferencesReady_ || deadline==savedAlarm_) return;
    nvs_handle_t prefs;
    if(nvs_open("petey",NVS_READWRITE,&prefs)!=ESP_OK) return;
    if(nvs_set_i64(prefs,"alarm_at",deadline)==ESP_OK && nvs_commit(prefs)==ESP_OK) savedAlarm_=deadline;
    else ESP_LOGW("petey","Clock alarm could not be saved");
    nvs_close(prefs);
}
void AssistantRuntime::setBrightness(int level) {
    if(level<minBrightness || level>maxBrightness || level==model_->brightness) return;
    model_->brightness=level;
    saveAudioPreferences();
}
void AssistantRuntime::toggleWakeWord() {
    auto &m=*model_;
    if(!m.wakeReady) {m.say("Hands-free listening isn't installed in this build. Tap me to talk.");return;}
    m.wakeWord=!m.wakeWord;
    ESP_LOGI("petey","Wake word %s",m.wakeWord?"on":"off");
    saveAudioPreferences();
}
void AssistantRuntime::toggleSpeaker() {
    auto &m=*model_;m.session.speakerMuted=!m.session.speakerMuted;muted_=m.session.speakerMuted;
    if(m.session.state==TurnState::Speaking) {char answer[769];std::snprintf(answer,sizeof(answer),"%s",m.session.reply);stop();m.session.state=TurnState::Reply;m.say(answer);}
    saveAudioPreferences();
}
void AssistantRuntime::audioTest(bool microphone) {
    auto &m=*model_;stop();m.transcript[0]=0;
    if(microphone && (!m.audio.microphone || !m.session.microphoneEnabled)) {m.say("Enable a working microphone before running this check.");return;}
    if(!microphone && (!m.audio.speaker || m.session.speakerMuted)) {m.say("Enable a working speaker before running this check.");return;}
    submit(microphone?WorkKind::MicrophoneCheck:WorkKind::Tone,microphone?TurnState::Listening:TurnState::Thinking);
}
void AssistantRuntime::stateExpression() {
    auto &m=*model_;Expression expression=Expression::Idle;
    switch(m.session.state) {
    case TurnState::Listening:expression=Expression::Listening;break;
    case TurnState::Transcribing:case TurnState::Thinking:expression=Expression::Thinking;break;
    case TurnState::Speaking:expression=Expression::Speaking;break;
    case TurnState::Error:expression=Expression::Error;break;
    case TurnState::Reply:expression=Expression::Happy;break;
    default:break;
    }
    m.character.set(expression,m.now);
}
void AssistantRuntime::poll() {
    auto &m=*model_;wifi_.poll(m.network);
    const uint32_t second=nowMs()/1000;
    const bool updateClock=second!=lastClockSecond_;
    if(updateClock) {
        lastClockSecond_=second;
        const time_t epoch=std::time(nullptr);
        struct tm local{};
        m.wallTime=0;
        if(epoch>=1704067200 && localtime_r(&epoch,&local)) {
            if(!m.clock[0]) ESP_LOGI("petey","Desk clock synchronized");
            m.wallTime=epoch;
            std::snprintf(m.clock,sizeof(m.clock),"%d:%02d %s",(local.tm_hour+11)%12+1,local.tm_min,local.tm_hour<12?"AM":"PM");
            m.hour=local.tm_hour;m.minute=local.tm_min;
            std::strftime(m.date,sizeof(m.date),"%a, %b %d",&local);
        }
        persistTimers(m.wallTime);
        if(m.alarm.tick(m.wallTime)) {
            stop();m.transcript[0]=0;
            m.session.state=TurnState::Reply;
            m.say("Your alarm is ringing.");
            stateExpression();
            alarmActive_=false;
            ESP_LOGI("petey","Clock alarm due");
        }
        persistAlarm();
    }
    if(audioStatus_) xQueueReceive(audioStatus_,&m.audio,0);
    m.voiceLevel=audio_.level();
    backlight();
    if(!m.wakeReady && wakeReady_.load()) {m.wakeReady=true;std::snprintf(m.wakePhrase,sizeof(m.wakePhrase),"%s",wake_.phrase());}
    wakeEnabled_=m.wakeReady && m.wakeWord && !m.wakeHold && m.radio.status!=RadioStatus::Playing;
    // The wake word starts a turn exactly as a tap on Petey does.
    if(wake_.detected() && wakeEnabled_.load() && !m.session.busy() && wifi_.deskOnline()) listen(true);
    // A clock alarm or finished timer rings for about a minute and a half.
    const uint32_t now=nowMs();
    if(m.deskAlert()) {
        if(!alarmActive_) {alarmActive_=true;alarmRings_=0;alarmAt_=now-4000;}
        if(!m.session.busy() && alarmRings_<24 && uint32_t(now-alarmAt_)>=3800) {chime_=Chime::Alarm;alarmAt_=now;++alarmRings_;}
    } else if(alarmActive_) {
        alarmActive_=false;
        auto pending=Chime::Alarm;
        chime_.compare_exchange_strong(pending,Chime::None);
    }
    if(m.labAlertSeq!=labAlertSeen_) {
        labAlertSeen_=m.labAlertSeq;
        if(!m.quietHours() && !m.deskAlert()) chime_=Chime::Alert;
    }
    FlowEvent event;
    for(unsigned count=0;events_ && count<8 && xQueueReceive(events_,&event,0)==pdTRUE;++count) {
        if(!m.session.current(event.token) || !m.session.busy()) continue;
        if(event.kind==FlowEventKind::Transcript) {std::snprintf(m.transcript,sizeof(m.transcript),"%.*s",191,event.text);continue;}
        if(event.kind==FlowEventKind::LocalCommand) {
            if(m.command(event.text)) {
                synchronize();
                char answer[769];std::snprintf(answer,sizeof(answer),"%s",m.session.reply);
                if(!m.session.speakerMuted && m.audio.speaker && wifi_.online() && m.ttsConfigured) submit(WorkKind::Speech,TurnState::Thinking,answer);
                else m.session.state=TurnState::Reply;
            }
            continue;
        }
        // Wake word with no request after it: go back to idle without the error face.
        if(event.state==TurnState::Error && quietMiss_.exchange(false)) {stop();m.say("I'm here when you need me.");continue;}
        if(event.state==m.session.state) m.say(event.text);
        else if(!m.session.accept(event.token,event.state,event.text)) continue;
        std::snprintf(m.serviceNotice,sizeof(m.serviceNotice),"%s",event.notice);stateExpression();
    }
    pollRadio(updateClock);
}

void AssistantRuntime::pollRadio(bool second) {
    auto &m=*model_;auto &radio=m.radio;
    if(radio.tick(nowMs(),m.wallTime,!m.wakeHold && !m.session.busy())) m.openRadio=true;
    const auto idleStatus=!workerReady_ || !PETEY_RADIO_URL[0] || !PETEY_RADIO_TOKEN[0]?RadioStatus::Configuration:
        !wifi_.deskOnline()?RadioStatus::Offline:
        m.session.speakerMuted || m.wakeHold || m.session.busy() || m.deskAlert() || !m.audio.speaker?RadioStatus::Paused:
        RadioStatus::Connecting;
    const uint32_t wanted=radio.active && idleStatus==RadioStatus::Connecting?radio.prefs.current.khz:0;
    const auto before=radioWanted_.exchange(wanted);
    RadioReport report;
    const bool received=radioReports_ && xQueueReceive(radioReports_,&report,0)==pdTRUE;
    if(!wanted) {radio.status=radio.active?idleStatus:RadioStatus::Stopped;radio.signal={};}
    else if(before!=wanted) {radio.status=RadioStatus::Connecting;radio.signal={};}
    else if(received && report.khz==wanted) {
        if(radio.status!=report.status)
            ESP_LOGI("petey","Radio %lu kHz: %s",(unsigned long)wanted,
                     report.status==RadioStatus::Playing?"playing":report.status==RadioStatus::Busy?"receiver busy":
                     report.status==RadioStatus::NoReceiver?"receiver unavailable":report.status==RadioStatus::NoSignal?"stream ended":"connecting");
        radio.status=report.status;
        if(report.signal.serial) radio.signal=report.signal;
        else if(report.status!=RadioStatus::Playing) radio.signal={};
    }
    if(second && preferencesReady_ && radioSaved_!=radio.changed) {
        nvs_handle_t prefs;
        if(nvs_open("petey",NVS_READWRITE,&prefs)==ESP_OK) {
            if(nvs_set_blob(prefs,"radio",&radio.prefs,sizeof(radio.prefs))==ESP_OK && nvs_commit(prefs)==ESP_OK)
                radioSaved_=radio.changed;
            nvs_close(prefs);
        }
    }
}
}
