#include <Arduino.h>
#include "App.h"
#include "Config.h"
#include "Board.h"
#include "core/AssistantCommand.h"
#include "core/SpeechLibrary.h"
#include "core/Projects.h"
#include "core/Experience.h"
#include "core/EventPolicy.h"
#include <time.h>
#include <esp_system.h>
#include <esp_log.h>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <vector>
#include <NetworkClient.h>
#include <NetworkUdp.h>
namespace petey {
// Why this boot happened, for status: the boot line itself is usually missed.
static const char *bootCause="unknown";
// Every task's unused stack and where its stack lives, so stacks can be sized
// from measurements and internal RAM spent where it is needed.
static void listTasks() {
    std::vector<TaskStatus_t> tasks(uxTaskGetNumberOfTasks()+4);
    const UBaseType_t n=uxTaskGetSystemState(tasks.data(),tasks.size(),nullptr);
    for(UBaseType_t i=0;i<n;++i) {
        const auto &t=tasks[i];
        Serial.printf("task %-16s prio=%u core=%d stack_free=%lu stack_in=%s\n",t.pcTaskName,unsigned(t.uxCurrentPriority),
            t.xCoreID==tskNO_AFFINITY?-1:int(t.xCoreID),(unsigned long)t.usStackHighWaterMark,
            esp_ptr_external_ram(pxTaskGetStackStart(t.xHandle))?"psram":"internal");
    }
}
void App::begin() {
    Serial.begin(115200);Serial.println("Petey / Waveshare ESP32-S3-Touch-LCD-3.5B");
    // ESP-IDF's own error logs (its I2C driver's timeouts among them) go to
    // UART0, which nothing on this board is listening to. Send them here.
    esp_log_set_vprintf([](const char *format,va_list args)->int {
        char line[192];const int n=vsnprintf(line,sizeof(line),format,args);
        if(n>0) Serial.write(reinterpret_cast<const uint8_t*>(line),std::min<size_t>(size_t(n),sizeof(line)-1));
        return n;
    });
    // A reset that leaves no panic message still says why it happened. Without
    // this a brownout, a task watchdog and a stack overflow all look identical
    // to a board that simply started up.
    static const char *const causes[]={"unknown","power on","external pin","software",
        "panic","interrupt watchdog","task watchdog","other watchdog","deep sleep",
        "brownout","SDIO","USB","JTAG","efuse error","power glitch","CPU lockup"};
    const esp_reset_reason_t cause=esp_reset_reason();
    bootCause=causes[cause<sizeof(causes)/sizeof(*causes)?cause:0];
    Serial.printf("Reset reason: %s\n",causes[cause<sizeof(causes)/sizeof(*causes)?cause:0]);
    m.settings=preferences.load();preferences.loadTally(m.tally);m.lastInput=millis();m.now=millis();
    applyEventBuild(m.settings);
    if(!psramFound() || !bus.begin() || !display.begin(bus)) {
        Serial.println("BOOT ERROR: PSRAM / I2C / LCD initialization failed; no network or audio started.");return;
    }
    m.displayReady=true;m.touchReady=display.touchPresent;
    display.setLandscape(m.settings.mode==Mode::Desk && m.settings.deskLandscape);
    ui.begin(m,this,receive,receiveText);display.tick(m.now);display.brightness(targetBrightness(m));ready=true;
    if(!hardware.begin(bus)) notice("Sensor worker could not start");
    network.publicMode(m.settings.mode==Mode::Badge);
    if(!network.begin(usesEventNetwork(m.settings))) notice("Network worker could not start");
    if(!camera.begin()) notice("Camera viewer unavailable; LiDAR ready");
    if(!ble.begin()) notice("BLE worker could not start");
    if(!voice.begin(bus,m.settings.mode==Mode::Desk)) notice("Voice worker could not start");
    voice.volume(m.settings.muted?0:m.settings.volume);
    if(!local_ai.begin()) notice("Local AI worker could not start; local tools ready");
    ota.begin(PETEY_OTA_HOSTNAME,PETEY_OTA_PASSWORD,this,otaChanged);
    Serial.printf("UI ready in %lu ms. No bridge is required. Type help.\n",(unsigned long)millis());
}
void App::receive(void *p,Action a) {
    auto &self=*static_cast<App*>(p);unsigned next=(self.head+1)%12;
    if(next!=self.tail) {self.actions[self.head]=a;self.head=next;}
}
void App::receiveText(void *p,const char *text) {auto &self=*static_cast<App*>(p);if(text && strlen(text)<sizeof(self.pendingText)) snprintf(self.pendingText,sizeof(self.pendingText),"%s",text);}
void App::otaChanged(void *p,const OtaState &state) {
    auto &self=*static_cast<App*>(p);
    const OtaPhase previous=self.m.ota.phase;
    self.m.ota=state;
    const bool transferring=state.phase==OtaPhase::Receiving || state.phase==OtaPhase::Applying;
    const bool wasTransferring=previous==OtaPhase::Receiving || previous==OtaPhase::Applying;
    if(transferring && !wasTransferring) {
        // Everything that shares the I2C bus or waits on the UI loop has to be
        // told now. It cannot discover this for itself: tick() will not run
        // again until the transfer is over.
        self.hardware.busEnabled(false);
        self.voice.cancel();self.voice.allow(false);
        self.m.lastInput=self.m.now;self.display.brightness(60);
    }
    if(transferring) {
        // The only chance the screen gets to say why it has stopped.
        self.ui.otaOverlay(state);self.display.tick(millis());return;
    }
    if(wasTransferring) {
        self.ui.otaDismiss();self.hardware.busEnabled(true);
        self.voice.allow(self.m.settings.mode==Mode::Desk);
        self.display.brightness(targetBrightness(self.m));
        if(state.phase==OtaPhase::Failed) self.notice(state.message);
    }
}
void App::notice(const char *text) {strlcpy(m.notice,text,sizeof(m.notice));m.noticeAt=m.now;}
void App::save() {settingsTouched=true;settingsDirty=true;saveAt=m.now;durableDirty=true;durableAt=m.now;++durableRevision;m.durableSaved=false;}
void App::mode(Mode mode) {
    if(config::eventOnly && mode==Mode::Desk) return;
    if(m.settings.mode==mode) {m.page=Page::Home;ui.rebuild();return;}
    voice.allow(mode==Mode::Desk);m.voice={};m.voice.generation=voice.epoch();
    local_ai.cancel();m.interaction={};
    m.notice[0]=0;m.settings.mode=mode;m.page=Page::Home;m.lastInput=m.now;save();
    network.publicMode(mode==Mode::Badge);network.profile(usesEventNetwork(m.settings));
    // Timers remain alive. Badge never displays private alerts or late assistant replies.
}
void App::dispatch(Action a) {
    const auto result=interact(InteractionInput::touch(a));
    if(result.route!=Route::Suppressed && a.type==ActionType::Navigate) ui.rebuild();
}
void App::perform(Action a) {
    const bool badge=m.settings.mode==Mode::Badge;
    switch(a.type) {
        case ActionType::ModeDesk:mode(Mode::Desk);break;
        case ActionType::ModeBadge:mode(Mode::Badge);break;
        case ActionType::WifiScan: network.scan();notice("Wi-Fi scan queued. A few seconds...");break;
        case ActionType::BleScan: ble.scan();notice("BLE scan queued. A few seconds...");break;
        case ActionType::NetworkCheck: network.check();break;
        case ActionType::NetworkProfile:
            local_ai.cancel();m.interaction={};
            voice.cancel();if(!badge) m.settings.eventNetwork=!m.settings.eventNetwork;
            network.profile(usesEventNetwork(m.settings));save();ui.rebuild();
            notice(badge?"Rejoining event Wi-Fi; badge works offline":m.settings.eventNetwork?"Using event Wi-Fi profile":"Using desk Wi-Fi profile");break;
        case ActionType::Talk:
            // Tapping Petey's face is how the Desk home asks him something.
            // Without anyone to hear it, say so, and say what does work.
            if(!m.voice.configured && m.voice.audio) companionReact(m,DeskMood::Surprised,"I can't hear yet: no voice service is set up. Tap the keyboard to type.",5000);
            else if(!m.voice.audio) notice("The audio codec is unavailable.");
            else {m.interaction={};m.interaction.state=Interaction::Listening;m.interaction.started=m.now;voice.request(m.page!=Page::Play);}break;
        case ActionType::CancelVoice: voice.cancel();local_ai.cancel();m.interaction={};notice("Voice cancelled");break;
        case ActionType::Brightness:
            if(m.settings.mode==Mode::Desk) m.settings.deskBrightness=constrain(a.value,10,100);
            else m.settings.badgeBrightness=constrain(a.value,10,100);save();break;
        case ActionType::Volume: m.settings.volume=constrain(a.value,0,100);voice.volume(m.settings.muted?0:m.settings.volume);save();break;
        case ActionType::Mute: m.settings.muted=!m.settings.muted;if(m.settings.muted) voice.cancel();voice.volume(m.settings.muted?0:m.settings.volume);save();ui.rebuild();break;
        case ActionType::AutoDim: m.settings.autoDim=!m.settings.autoDim;save();ui.rebuild();break;
        case ActionType::BadgeSounds: m.settings.badgeSounds=!m.settings.badgeSounds;save();ui.rebuild();break;
        case ActionType::BadgeListen: m.settings.badgeListen=!m.settings.badgeListen;save();ui.rebuild();break;
        // Letting go of the slider plays a pop at the new level.
        case ActionType::BadgeVolume: m.settings.badgeVolume=constrain(a.value,0,100);save();m.cues.push(Sfx::Pop,m.now);break;
        case ActionType::DeskOrientation:
            if(!badge) {m.settings.deskLandscape=!m.settings.deskLandscape;save();
                display.setLandscape(m.settings.deskLandscape);ui.rebuild();}
            break;
        case ActionType::Chime:
            // Every reason the chime stays silent used to be silent itself, so
            // "Test chime" on a muted device was indistinguishable from a dead
            // speaker. Say which one it is.
            if(badge) notice("Sound is quiet in Badge Mode.");
            else if(m.settings.muted) notice("Sound is off. Switch it on to hear the chime.");
            else if(!m.settings.volume) notice("Volume is all the way down.");
            else if(!m.voice.audio) notice("The audio codec is unavailable.");
            else voice.chime();
            break;
        default:break;
    }
}
InteractionOutcome App::interact(const InteractionInput &input,bool escalate) {
    const bool keepWaiting=keepsLocalAiWaiting(m,input);
    if(input.source==InputSource::Touch || input.source==InputSource::Text) {
        voice.cancel();if(!keepWaiting) {local_ai.cancel();m.interaction={};}
    }
    const Settings before=m.settings;
    const auto out=routeInput(m,input,escalate && local_ai.configured() && m.network.connected);
    // A local validation error may itself answer (e.g. replacing a running timer).
    // In that case its answer wins and the old remote request is retired.
    if(keepWaiting && m.interaction.state!=Interaction::AskingLocalAi) local_ai.cancel();
    if(out.route==Route::Suppressed) return out;
    if(out.effect) perform(out.action);
    if(out.route==Route::Local AI && escalate) {
        // Petey's own face shows him thinking and then answering; from any
        // other page, the conversation page does.
        m.interaction.generation=local_ai.request(input.text);m.interaction.started=m.now;if(m.page!=Page::Home) m.page=Page::Voice;
    } else if((!keepWaiting || m.interaction.state!=Interaction::AskingLocalAi) && (input.source==InputSource::Text || input.source==InputSource::Touch) && m.page!=Page::Play && m.interaction.answer[0]) notice(m.interaction.answer);
    if(memcmp(&before,&m.settings,sizeof(before))) {save();voice.volume(m.settings.muted?0:m.settings.volume);}
    if(out.changed) {durableDirty=true;durableAt=m.now;++durableRevision;m.durableSaved=false;}
    return out;
}
void App::command(const char *phrase,bool escalate) {interact(InteractionInput::words(phrase),escalate);}
void App::status() {
    Serial.printf("petey=1 board=waveshare-3.5b mode=%s orientation=%s ui=%d touch=%d display_fault=%s heap=%lu psram=%lu wifi=%d audio=%d pmic=%d imu=%d rtc=%d sd=%d brightness=%u\n",
        m.settings.mode==Mode::Desk?"desk":"badge",display.landscape()?"landscape":"portrait",m.displayReady,m.touchReady,display.fault(),(unsigned long)ESP.getFreeHeap(),(unsigned long)ESP.getFreePsram(),
        m.network.connected,m.voice.audio,m.hardware.power.present,m.hardware.motion.valid,m.hardware.rtcValid,m.hardware.sd,m.brightness);
    Serial.printf("boot_diag reset=%s\n",bootCause);
    // Bluetooth's controller needs one large block of internal RAM when it
    // starts; total free internal RAM says nothing about whether it exists.
    Serial.printf("heap_diag internal_free=%lu internal_largest=%lu internal_min_ever=%lu dma_largest=%lu\n",
        (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
        (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
        (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
        (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
    Serial.printf("badge_diag popped=%lu best_tonight=%u sounds=%d volume=%u tally_saved=%d\n",
        (unsigned long)m.tally.popped,unsigned(tonightBest(m)),m.settings.badgeSounds,m.settings.badgeVolume,m.tally.revision==tallySaved);
    const auto boo=voice.booStats();
    Serial.printf("boo_diag listening=%d heard=%lu too_short=%lu too_long=%lu not_voiced=%lu too_quiet=%lu floor=%.0f last_peak=%.0f\n",
        m.settings.badgeListen,(unsigned long)boo.heard,(unsigned long)boo.tooShort,(unsigned long)boo.tooLong,
        (unsigned long)boo.notVoiced,(unsigned long)boo.tooQuiet,boo.floor,boo.lastPeak);
    uint32_t gearPresses=0,gearLongest=0;ui.gearStats(gearPresses,gearLongest);
    Serial.printf("gear_diag presses=%lu longest_hold_ms=%lu\n",(unsigned long)gearPresses,(unsigned long)gearLongest);
    Serial.printf("battery_diag rows=%lu drops=%lu card=%d\n",
        (unsigned long)batteryRows,(unsigned long)batteryDrops,m.hardware.sd);
    Serial.printf("power_diag key_off_ready=%d battery=%d usb=%d percent=%d millivolts=%d\n",
        m.hardware.power.buttonOffReady,m.hardware.power.battery,m.hardware.power.usb,
        m.hardware.power.percent,m.hardware.power.millivolts);
    // Which network Petey is actually on, not just whether it joined one.
    // A board on a different segment from the workstation can be pinged
    // from it and still have no route back, which is invisible from wifi=1.
    Serial.printf("event_diag profile=%s private_http=%d low_battery=%d boo_active=%d\n",
        usesEventNetwork(m.settings)?"event":"desk",radio::privateNetworkAllowed.load(),lowEventBattery(m.hardware.power),badgeListeningAllowed(m));
    Serial.printf("net_diag ssid=%s ip=%s gateway=%s mask=%s dns=%s rssi=%d\n",
        m.network.ssid,m.network.ip,m.network.gateway,m.network.mask,m.network.dns,m.network.rssi);
    Serial.printf("camera_diag host=%s http=%d attempts=%lu frames=%lu dropped=%lu errors=%lu decode_ms=%lu age_ms=%lu work=%s decoder=%s\n",m.network.gladiator.cameraIp,m.camera.http,(unsigned long)m.camera.attempts,(unsigned long)m.camera.frames,(unsigned long)m.camera.dropped,(unsigned long)m.camera.errors,(unsigned long)m.camera.decodeMs,(unsigned long)(m.now-m.camera.at),m.camera.workInternal?"internal":"psram",m.camera.decoder?"jpegdec":"tjpgd");
    Serial.printf("gladiator_diag host=%s live=%d grid=%d age_ms=%lu grid_age_ms=%lu\n",m.network.gladiatorIp,
        gladiatorFresh(m.network.gladiator,m.network.connected,m.now),gladiatorGridFresh(m.network.gladiator,m.network.connected,m.now),
        (unsigned long)(m.now-m.network.gladiator.at),(unsigned long)(m.now-m.network.gladiator.gridAt));
    char updateLine[128];otaSummary(m.ota,updateLine,sizeof(updateLine));
    Serial.printf("ota_diag %s attempts=%u\n",updateLine,m.ota.attempts);
    const auto d=display.diagnostics();
    Serial.printf("touch_diag samples=%lu lock_misses=%lu write_errors=%lu read_errors=%lu pressed=%lu max_gap_ms=%lu max_flush_us=%lu queue_drops=%lu bus_failures=%lu bus_recoveries=%lu\n",
        (unsigned long)d.samples,(unsigned long)d.lockMisses,(unsigned long)d.writeErrors,(unsigned long)d.readErrors,
        (unsigned long)d.pressed,(unsigned long)d.maxReadGapMs,(unsigned long)d.maxFlushUs,(unsigned long)d.queueDrops,
        (unsigned long)bus.failures(),(unsigned long)d.recoveries);
    // The state label and levels distinguish a silent capture from a rejected
    // speech service without exposing the recording or recognized words.
    Serial.printf("audio_diag volume=%u muted=%d codec=%d voice_state=%d samples=%lu rms=%u message=%s\n",
        m.settings.volume,m.settings.muted,m.voice.audio,int(m.voice.state),
        (unsigned long)m.voice.samples,m.voice.rms,m.voice.message);
    const auto steps=voice.steps();
    Serial.printf("speech_diag asr_http=%d asr_chars=%u local_ai_audio_http=%d\n",steps.asrHttp,steps.asrChars,steps.localAiHttp);
    // Verify real integration without printing prompts, answers or credentials.
    const auto &core=m.network.lab.items[7];
    Serial.printf("local_ai_diag configured=%d state=%s generation=%lu answer_bytes=%u telemetry_received=%d telemetry_cached=%d telemetry_age_ms=%lu deferred=%d elapsed_ms=%lu\n",
        local_ai.configured(),interactionLabel(m.interaction.state),(unsigned long)m.interaction.generation,
        unsigned(strlen(m.interaction.answer)),core.received,core.cachedOnly,
        (unsigned long)(core.received && !core.cachedOnly?m.now-core.at:0),m.interaction.deferred,
        (unsigned long)(m.interaction.state==Interaction::AskingLocalAi?m.now-m.interaction.started:0));
    Serial.printf("bus_diag longest_hold_ms=%lu during=%s blocked_by=%s\n",
        (unsigned long)bus.longestHoldMs(),bus.longestHolder(),bus.lastBlocker());
    // The peak resets per report, so each reading describes the interval just
    // measured rather than boot initialization holding the bus for a second.
    bus.resetPeak(); display.resetPeak();
    lv_mem_monitor_t gui{}; lv_mem_monitor(&gui);
    Serial.printf("render_diag buffer_rows=%lu flushes=%lu frames=%lu mean_frame_us=%lu mean_flush_us=%lu mean_wait_us=%lu mean_pixels=%lu max_handler_us=%lu lv_used_pct=%u lv_frag_pct=%u lv_largest_free=%lu loop_stack_free=%lu\n",
        (unsigned long)d.bufferRows,(unsigned long)d.flushes,(unsigned long)d.frames,(unsigned long)d.meanFrameUs,(unsigned long)d.meanFlushUs,
        (unsigned long)d.meanWaitUs,(unsigned long)d.meanPixels,
        (unsigned long)d.maxHandlerUs,gui.used_pct,gui.frag_pct,
        (unsigned long)gui.free_biggest_size,(unsigned long)uxTaskGetStackHighWaterMark(nullptr));
    Serial.printf("panel_diag requested_khz=%ld actual_khz=%d held=%u\n",(long)(board::lcdClockHz/1000),display.panelKHz(),unsigned(display.frameHeld()));
    Serial.printf("live_diag uptime_ms=%lu loops=%lu sampler=%s sampler_idle_ms=%lu sampler_stack_free=%lu\n",
        (unsigned long)m.now,(unsigned long)loops,d.samplerState,
        (unsigned long)(d.sampledAt?m.now-d.sampledAt:0),(unsigned long)d.samplerStack);
}
// Times whole-screen frames on the panel with parts of the event badge switched
// off, so the cost of each is measured on the board instead of guessed.
void App::bench(bool party) {
    if(m.page!=Page::Home && m.page!=Page::Moods) {Serial.println("BENCH: open the badge home or Meet Petey first.");return;}
    // Particles are drawn as the UI last placed them; step its clock past
    // the 30 ms pace so it places the party now.
    if(party) {auto &b=m.behavior;m.now+=40;b.burstKind=uint8_t(BurstKind::Party);b.burstSeed=0x5EED1u;b.burstAt=m.now-450;b.combo=5;ui.update();}
    static const uint8_t masks[]={0,1,2,4,8,15};
    static const char *const names[]={"everything","no sky","no body","no features","no particles","page only"};
    auto measure=[&](const char *name) {
        const uint64_t flushBefore=display.flushTime(),waitBefore=display.waitTime();const uint32_t started=micros();
        for(unsigned f=0;f<8;++f) {lv_obj_invalidate(lv_scr_act());lv_refr_now(nullptr);}
        const uint32_t frame=(micros()-started)/8,flush=uint32_t((display.flushTime()-flushBefore)/8);
        const uint32_t wait=uint32_t((display.waitTime()-waitBefore)/8);
        // With the transfer overlapped, a frame is the longer of drawing and
        // sending; drawing is the frame less the time spent waiting to send.
        Serial.printf("BENCH %-13s frame %6lu us  drawing %6lu us  transfer %6lu us\n",name,
            (unsigned long)frame,(unsigned long)(frame-std::min(frame,wait)),(unsigned long)flush);
    };
    for(unsigned i=0;i<6;++i) {badgeDrawSkip=masks[i];measure(names[i]);}
    // The page itself, taken apart: every label hidden, every button hidden,
    // then nothing but the page's own background.
    std::vector<lv_obj_t*> hidden;
    auto hide=[&](auto &&self,lv_obj_t *o,const lv_obj_class_t *kind)->void {
        for(uint32_t i=0;i<lv_obj_get_child_cnt(o);++i) {
            lv_obj_t *child=lv_obj_get_child(o,i);
            if((!kind || lv_obj_check_type(child,kind)) && !lv_obj_has_flag(child,LV_OBJ_FLAG_HIDDEN)) {lv_obj_add_flag(child,LV_OBJ_FLAG_HIDDEN);hidden.push_back(child);}
            else self(self,child,kind);
        }
    };
    auto restore=[&]() {for(auto *o:hidden) lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN);hidden.clear();};
    lv_obj_t *page=lv_obj_get_child(lv_scr_act(),0);
    hide(hide,page,&lv_label_class);measure("page no text");restore();
    hide(hide,page,&lv_btn_class);measure("page no btns");restore();
    hide(hide,page,nullptr);measure("bare page");restore();
    badgeDrawSkip=0;if(party) {m.now+=40;m.behavior.burstSeed=0;ui.update();}lv_obj_invalidate(lv_scr_act());
}
// Times whole-screen frames of the finale: the witch flying round the page,
// then the moon takeover, each frozen at one moment.
void App::benchFinale() {
    if(m.page!=Page::Home && m.page!=Page::Moods) {Serial.println("BENCH: open the badge home or Meet Petey first.");return;}
    auto &b=m.behavior;
    static const uint32_t moments[]={2030,finaleTakeoverMs+600};
    static const char *const names[]={"witch flight","takeover"};
    for(unsigned i=0;i<2;++i) {
        // The UI animates at most every 30 ms of model time; step the clock so
        // it takes this moment (loop() reloads it from millis() anyway).
        m.now+=40;b.burstKind=uint8_t(BurstKind::Finale);b.burstSeed=0x5EED1u;b.burstAt=m.now-moments[i];
        ui.update();
        const uint64_t flushBefore=display.flushTime(),waitBefore=display.waitTime();const uint32_t started=micros();
        for(unsigned f=0;f<8;++f) {lv_obj_invalidate(lv_scr_act());lv_refr_now(nullptr);}
        const uint32_t frame=(micros()-started)/8,flush=uint32_t((display.flushTime()-flushBefore)/8);
        const uint32_t wait=uint32_t((display.waitTime()-waitBefore)/8);
        Serial.printf("BENCH %-13s frame %6lu us  drawing %6lu us  transfer %6lu us\n",names[i],
            (unsigned long)frame,(unsigned long)(frame-std::min(frame,wait)),(unsigned long)flush);
    }
    m.now+=40;b.burstSeed=0;ui.update();lv_obj_invalidate(lv_scr_act());
}
void App::serial() {
    for(unsigned budget=0;budget<64 && Serial.available();++budget) {
        const char c=Serial.read();if(c=='\r') continue;
        if(c=='\n') {
            serialLine[serialUsed]=0;
            if(serialOverflow) Serial.println("Command too long; discarded.");
            else if(!strcmp(serialLine,"status")) status();
            else if(!strcmp(serialLine,"help")) {
                Serial.println("status | desk | badge | portrait | landscape | talk | cancel | wifi | ble | chime | say <phrase>");
                Serial.println("gladiator <private IPv4> | gladiator off: save event robot address; explore: LiDAR view; camera: live video");
                Serial.println("speak <text>: play the phrase library / bridge recording for that answer");
                Serial.println("sfx <name> [variant 1-8] [pitch 70-130]: audition one badge effect; sfxvol <0-100>: set its volume");
                Serial.println("fxbegin/fxchunk/fxend: transfer prepared WAVs over USB; fxreload: load transferred sounds");
                Serial.println("bus diagnosis: radio on|off | sensors on|off | recover on|off | i2cclear on|off | i2clog | sensorms <ms> | touchms <ms> | settleus <us>");
                Serial.println("ota: report the Wi-Fi update port and why it is open or shut");
                Serial.println("batterylog: print /sdcard/petey/battery.csv from the run just finished");
                Serial.println("probe <address> <port>: open one TCP connection and time it");
                Serial.println("udpprobe <udp port> <tcp port>: dial the sender of a UDP packet, as ArduinoOTA does");
            }
            else if(ready) {
                if(!strcmp(serialLine,"desk")) dispatch({ActionType::ModeDesk});
                else if(!strcmp(serialLine,"badge")) dispatch({ActionType::ModeBadge});
                else if(!strcmp(serialLine,"portrait") && m.settings.mode==Mode::Desk && m.settings.deskLandscape) dispatch({ActionType::DeskOrientation});
                else if(!strcmp(serialLine,"landscape") && m.settings.mode==Mode::Desk && !m.settings.deskLandscape) dispatch({ActionType::DeskOrientation});
                else if(!strcmp(serialLine,"talk")) dispatch({ActionType::Talk});
                else if(!strcmp(serialLine,"cancel")) dispatch({ActionType::CancelVoice});
                else if(!strcmp(serialLine,"wifi")) dispatch({ActionType::WifiScan});
                else if(!strcmp(serialLine,"radio off")) {network.radioEnabled(false);Serial.println("Radio off.");}
                else if(!strcmp(serialLine,"radio on")) {network.radioEnabled(true);Serial.println("Radio on.");}
                else if(!strcmp(serialLine,"recover off")) {bus.allowRecovery(false);Serial.println("Bus recovery off.");}
                else if(!strcmp(serialLine,"recover on")) {bus.allowRecovery(true);Serial.println("Bus recovery on.");}
                else if(!strcmp(serialLine,"i2cclear off")) {bus.allowBusClear(false);Serial.println("Bus clear off.");}
                else if(!strcmp(serialLine,"i2cclear on")) {bus.allowBusClear(true);Serial.println("Bus clear on.");}
                else if(!strcmp(serialLine,"sensors off")) {hardware.busEnabled(false);Serial.println("Sensor bus traffic off.");}
                else if(!strcmp(serialLine,"sensors on")) {hardware.busEnabled(true);Serial.println("Sensor bus traffic on.");}
                else if(!strncmp(serialLine,"sensorms ",9)) {
                    hardware.interval(atoi(serialLine+9));
                    Serial.printf("Sensor period %lu ms.\n",(unsigned long)hardware.interval());
                }
                else if(!strncmp(serialLine,"settleus ",9)) {
                    bus.settleTime(atoi(serialLine+9));
                    Serial.printf("Address-change settle %lu us.\n",(unsigned long)bus.settleTime());
                }
                else if(!strncmp(serialLine,"touchms ",8)) {
                    display.pollInterval(atoi(serialLine+8));
                    Serial.printf("Touch poll %lu ms.\n",(unsigned long)display.pollInterval());
                }
                else if(!strcmp(serialLine,"ble")) dispatch({ActionType::BleScan});
                else if(!strcmp(serialLine,"bench")) bench(false);
                else if(!strcmp(serialLine,"bench party")) bench(true);
                else if(!strcmp(serialLine,"bench finale")) benchFinale();
                else if(!strcmp(serialLine,"i2clog")) bus.printFailures(Serial);
                else if(!strcmp(serialLine,"tasks")) listTasks();
                else if(!strcmp(serialLine,"lcd hold")) {
                    display.holdFrame(true);Serial.println("LCD held: no further screen writes; use lcd resume.");
                }
                else if(!strcmp(serialLine,"lcd test")) {
                    display.testPattern();Serial.println("LCD static RGB grid sent once using vendor pixel path; screen writes held. Use lcd resume.");
                }
                else if(!strcmp(serialLine,"lcd resume")) {
                    display.holdFrame(false);Serial.println("LCD refresh resumed.");
                }
                else if(!strcmp(serialLine,"lcd factory") || !strcmp(serialLine,"lcd slow") || !strcmp(serialLine,"lcd stock")) {
                    const bool factory=strcmp(serialLine,"lcd stock")!=0;
                    const uint32_t hz=!strcmp(serialLine,"lcd slow")?1000000:20000000;
                    const bool ok=display.recoverPanel(factory,hz);
                    Serial.printf("LCD reinit %s table=%s init_hz=1000000 transfer_hz=%lu\n",ok?"ok":"FAILED",factory?"Waveshare factory":"Arduino",(unsigned long)hz);
                }
                else if(!strcmp(serialLine,"lcd power")) display.powerRegisters(Serial);
                else if(!strncmp(serialLine,"lcd light ",10)) {
                    int value=101;char extra=0;
                    if(sscanf(serialLine+10,"%d %c",&value,&extra)==1 && value>=-1 && value<=100) {
                        display.diagnosticLight(value);Serial.printf("LCD temporary backlight override=%d; -1 restores normal. Not saved.\n",value);
                    } else Serial.println("Use lcd light <-1..100>");
                }
                else if(!strcmp(serialLine,"tap")) dispatch({ActionType::Pet,-1});
                else if(!strncmp(serialLine,"gladiator ",10)) {
                    const char *ip=serialLine+10;const bool ok=network.gladiatorHost(!strcmp(ip,"off")?"":ip);
                    Serial.println(ok?"Gladiator read-only event address saved.":"Use: gladiator <private IPv4> or gladiator off");
                }
                else if(!strcmp(serialLine,"camera")) dispatch({ActionType::Navigate,int(Page::Camera)});
                else if(!strcmp(serialLine,"explore")) dispatch({ActionType::Navigate,int(Page::Gladiator)});
                else if(!strcmp(serialLine,"settings")) dispatch({ActionType::Navigate,int(Page::Settings)});
                else if(!strcmp(serialLine,"boo")) badgeScared(m);
                else if(!strcmp(serialLine,"finale")) {m.behavior.finaleIn=1;dispatch({ActionType::Pet,-1});}
                else if(!strcmp(serialLine,"fxreload")) {voice.reloadEffects();Serial.println("FX reload requested");}
                else if(!strncmp(serialLine,"fxbegin ",8) || !strncmp(serialLine,"fxchunk ",8) ||
                        !strcmp(serialLine,"fxend") || !strcmp(serialLine,"fxabort"))
                    sfxTransfer.command(serialLine,m.hardware.sd);
                else if(!strncmp(serialLine,"sfxvol ",7)) {
                    unsigned value=101;char extra=0;
                    if(sscanf(serialLine+7,"%u %c",&value,&extra)==1 && value<=100) {
                        dispatch({ActionType::BadgeVolume,int(value)});
                        Serial.printf("SFX volume %u%% (saved); a reference pop will play in Badge Mode.\n",value);
                    } else Serial.println("Use: sfxvol <0-100>");
                }
                else if(!strncmp(serialLine,"sfx ",4)) {
                    char name[16]={};unsigned variant=1,pitch=100;char extra=0;
                    const int fields=sscanf(serialLine+4,"%15s %u %u %c",name,&variant,&pitch,&extra);
                    unsigned which=unsigned(Sfx::Count);
                    for(unsigned i=0;i<unsigned(Sfx::Count);++i) if(!strcmp(name,sfxNames[i])) {which=i;break;}
                    if(fields<1 || fields>3 || which==unsigned(Sfx::Count) || variant<1 || variant>8 || pitch<70 || pitch>130)
                        Serial.println("Use: sfx <name> [variant 1-8] [pitch 70-130]; names are in docs/SOUNDS.md");
                    else if(m.settings.mode!=Mode::Badge || !m.settings.badgeSounds || !m.settings.badgeVolume)
                        Serial.println("SFX refused: enter Badge Mode, turn sounds on, and set volume above zero.");
                    else {
                        voice.effect(Sfx(which),uint8_t(pitch),uint8_t(variant-1));
                        Serial.printf("SFX %s variant %u pitch %u%% queued at volume %u%%\n",name,variant,pitch,m.settings.badgeVolume);
                    }
                }
                else if(!strcmp(serialLine,"chime")) {
                    // A refusal reaches the screen as a notice. The console has
                    // no screen, so echo it rather than answering with silence.
                    char before[sizeof(m.notice)]; strlcpy(before,m.notice,sizeof(before));
                    dispatch({ActionType::Chime});
                    if(strcmp(before,m.notice)) Serial.printf("CHIME refused: %s\n",m.notice);
                }
                else if(!strcmp(serialLine,"ota")) {
                    char line[128];otaSummary(m.ota,line,sizeof(line));
                    Serial.printf("OTA %s / attempts %u / host %s / running slot %s\n",line,m.ota.attempts,m.ota.host,m.ota.slot);
                }
                else if(!strncmp(serialLine,"probe ",6)) {
                    // An update that never starts cannot say whether this board
                    // failed to dial out or the workstation refused to answer.
                    // One deliberate connection, timed, separates the two.
                    char address[41]={};unsigned port=0;
                    if(sscanf(serialLine+6,"%40s %u",address,&port)==2 && port && port<65536) {
                        NetworkClient probe;const uint32_t started=millis();
                        const bool ok=probe.connect(address,uint16_t(port),4000);
                        Serial.printf("probe %s:%u %s after %lu ms\n",address,port,
                            ok?"CONNECTED":"failed",(unsigned long)(millis()-started));
                        probe.stop();
                    } else Serial.println("Use: probe <address> <port>");
                }
                else if(!strncmp(serialLine,"udpprobe ",9)) {
                    // ArduinoOTA takes its address from a UDP packet rather than
                    // from a name, and then dials it. "probe" reaches a listener
                    // that ArduinoOTA cannot, so the address itself is the only
                    // thing left that differs. This prints it, and its type.
                    unsigned udpPort=0,tcpPort=0;
                    if(sscanf(serialLine+9,"%u %u",&udpPort,&tcpPort)==2 && udpPort && tcpPort && udpPort<65536 && tcpPort<65536) {
                        NetworkUDP listener;
                        if(!listener.begin(uint16_t(udpPort))) Serial.println("udpprobe: could not bind");
                        else {
                            Serial.printf("udpprobe waiting up to 10s for a packet on %u\n",udpPort);
                            const uint32_t deadline=millis()+10000;bool arrived=false;
                            while(int32_t(millis()-deadline)<0 && !arrived) {if(listener.parsePacket()>0) arrived=true;else delay(10);}
                            if(!arrived) Serial.println("udpprobe: no packet arrived");
                            else {
                                const IPAddress from=listener.remoteIP();
                                Serial.printf("udpprobe packet from %s type=%s\n",
                                    from.toString().c_str(),from.type()==IPv6?"IPv6":"IPv4");
                                NetworkClient dial;const uint32_t started=millis();
                                const bool ok=dial.connect(from,uint16_t(tcpPort),4000);
                                Serial.printf("udpprobe tcp %s:%u %s after %lu ms\n",
                                    from.toString().c_str(),tcpPort,ok?"CONNECTED":"failed",
                                    (unsigned long)(millis()-started));
                                dial.stop();
                            }
                            listener.stop();
                        }
                    } else Serial.println("Use: udpprobe <udp port> <tcp port>");
                }
                else if(!strcmp(serialLine,"batterylog")) {
                    if(storageStarted) storage.dumpBattery();
                    else Serial.println("battery_csv: no card mounted");
                }
                else if(!strcmp(serialLine,"codec")) voice.inspect();
                else if(!strcmp(serialLine,"mic")) voice.micTest();
                else if(!strncmp(serialLine,"tone",4)) {
                    // tone [ms] [amplitude] [volume] [hz]; defaults are the loud
                    // two-second 440 Hz tone that was the first audible output.
                    unsigned ms=2000,amplitude=26000,vol=85,hz=440;
                    sscanf(serialLine+4,"%u %u %u %u",&ms,&amplitude,&vol,&hz);
                    voice.testTone(ms,amplitude,uint8_t(vol),hz);
                }
                else if(!strncmp(serialLine,"volume ",7)) {
                    dispatch({ActionType::Volume,atoi(serialLine+7)});
                    Serial.printf("Volume %u, muted %d\n",m.settings.volume,m.settings.muted);
                }
                else if(!strcmp(serialLine,"mute")) {
                    dispatch({ActionType::Mute});
                    Serial.printf("Volume %u, muted %d\n",m.settings.volume,m.settings.muted);
                }
                else if(!strncmp(serialLine,"say ",4)) command(serialLine+4);
                else if(!strncmp(serialLine,"speak ",6)) {
                    // Names the file it will look for, so a phrase that stays
                    // silent can be told from one whose recording is missing.
                    char file[128];
                    Serial.printf("speak %s -> %s\n",serialLine+6,
                        speech::path(serialLine+6,file,sizeof(file))?file:"(no usable file name)");
                    if(!voice.say(serialLine+6)) Serial.println("speak: refused (muted, volume zero, Badge Mode, or a recording in flight)");
                }
                else Serial.println("Unknown command. Type help.");
            }
            serialUsed=0;serialOverflow=false;
        } else if(c>=32 && c<=126) {
            if(serialUsed<sizeof(serialLine)-1) serialLine[serialUsed++]=c;else serialOverflow=true;
        }
    }
}
void App::tick() {
    ++loops;m.now=millis();serial();if(!ready) {delay(20);return;}
    if(pendingText[0]) {command(pendingText);pendingText[0]=0;}
    if(display.lastTouch()!=0 && int32_t(display.lastTouch()-m.lastInput)>0) m.lastInput=display.lastTouch();
    while(tail!=head) {const Action a=actions[tail];tail=(tail+1)%12;dispatch(a);}
    // The IMU is the bus's most frequent talker, and measured on the board its
    // transfer rate is what sets the controller fault rate: 100 ms costs about
    // six times the failures of 400 ms, in both orderings of the experiment.
    // Only the Motion page shows live acceleration; elsewhere this drives a
    // slow eye drift that nobody can see updating at 2.5 Hz.
    hardware.interval(400);
    network.gladiatorView(m.settings.mode==Mode::Badge && (m.page==Page::Gladiator || m.page==Page::Camera) && !m.sleeping);
    hardware.snapshot(m.hardware);network.snapshot(m.network);ble.snapshot(m.ble);voice.storage(m.hardware.sd);
    camera.view(m.settings.mode==Mode::Badge && usesEventNetwork(m.settings) && m.page==Page::Camera && !m.sleeping && m.network.connected && m.network.gladiator.received && uint32_t(m.now-m.network.gladiator.at)<1500,m.network.gladiator.cameraIp);
    camera.snapshot(m.camera);
    if(m.hardware.sd && !storageStarted) {storageStarted=true;if(!storage.begin()) notice("Storage worker unavailable; built-in tools ready");}
    if(storage.take(storageResult)) {
        m.storage=storageResult.state;cachedLab=storageResult.cached;ui.asset(storageResult.art);
        batteryRows=storageResult.batteryRows;batteryDrops=storageResult.batteryDrops;
        m.durableReady=storageResult.ready && !durableBlocked;
        if(!storageLoaded) {
            storageLoaded=true;m.library=storageResult.library;
            if(storageResult.hasSaved) {
                // Preserve edits made during asynchronous SD startup. Merge live
                // entries into free slots rather than silently replacing them.
                const auto live=m.utilities;const auto progress=m.play.progress;
                const bool restoreSettings=!preferences.available && !settingsTouched;
                restorePersistent(m,storageResult.saved,restoreSettings);
                if(restoreSettings) applyEventBuild(m.settings);
                bool full=false;
                for(const auto &n:live.notes) if(n.used) {
                    bool found=false;for(const auto &old:m.utilities.notes) if(old.used && !strcmp(old.text,n.text)) found=true;
                    if(!found) {for(auto &slot:m.utilities.notes) if(!slot.used) {slot=n;found=true;break;}full|=!found;}
                }
                for(const auto &r:live.reminders) if(r.used) {
                    bool found=false;for(const auto &old:m.utilities.reminders) if(old.used && !strcmp(old.text,r.text)) found=true;
                    if(!found) {for(auto &slot:m.utilities.reminders) if(!slot.used) {slot=r;found=true;break;}full|=!found;}
                }
                m.play.progress.rounds+=progress.rounds;m.play.progress.stars+=progress.stars;
                if(progress.level!=1) m.play.progress.level=progress.level;
                if(full) {m.utilities=live;notice("SD tools are full. Live edits kept; previous save retained.");m.durableReady=false;durableBlocked=true;}
                if(restoreSettings) {voice.allow(m.settings.mode==Mode::Desk);voice.volume(m.settings.muted?0:m.settings.volume);
                    network.publicMode(m.settings.mode==Mode::Badge);network.profile(usesEventNetwork(m.settings));
                    display.setLandscape(m.settings.mode==Mode::Desk && m.settings.deskLandscape);ui.rebuild();save();}
            }
            durableDirty=true;durableAt=m.now;++durableRevision;
        }
        if(storageResult.savedRevision==durableRevision && storageResult.savedRevision) {
            m.durableSaved=storageResult.saveOk;
            if(!storageResult.saveOk) {durableDirty=true;durableAt=m.now+4300;}
        }
    }
    if(m.network.lab.revision==0 && cachedLab.revision) m.network.lab=cachedLab;
    if(storageStarted && m.network.lab.revision!=cacheRevision && m.now-cacheAt>=30000) {
        cacheAt=m.now;cacheRevision=m.network.lab.revision;storage.cache(m.network.lab);
    }
    if(notificationRevision!=m.network.lab.revision) {
        notificationRevision=m.network.lab.revision;
        m.notifications.expire(m.now,m.unixTime);
        for(const auto &n:m.network.notifications.items) if(n.used) m.notifications.put(n);
    }
    VoiceSnapshot current;voice.snapshot(current);
    if(current.generation==voice.epoch()) m.voice=current;
    else {m.voice.state=m.voice.configured?VoiceState::Idle:VoiceState::Disabled;m.voice.answer[0]=m.voice.transcript[0]=0;strlcpy(m.voice.message,"Voice cancelled",sizeof(m.voice.message));}
    if(m.settings.mode==Mode::Badge) {m.voice.answer[0]=m.voice.transcript[0]=0;m.voice.state=VoiceState::Disabled;}
    else if(current.generation==voice.epoch() && current.state==VoiceState::Routing && current.result && current.result!=lastResult) {
        lastResult=current.result;
        const auto source=current.transcript[0]?(current.localTranscript?InputSource::LocalSpeech:InputSource::NetworkSpeech):InputSource::Recording;
        const auto out=interact(InteractionInput::words(current.transcript,source),false);
        m.interaction.generation=current.generation;
        bool escalate=out.route==Route::Local AI || out.route==Route::Unavailable;
        if(escalate && current.transcript[0] && local_ai.configured() && m.network.connected) {
            // Words recognized but not handled here go to Local AI as text, the
            // way typed questions do: Local AI's service answers text and turns
            // audio away with 415. The recording is released now. Only a
            // recording nobody could transcribe still goes as audio.
            voice.resolve(current.generation,false);escalate=false;
            m.interaction={};m.interaction.state=Interaction::AskingLocalAi;m.interaction.started=m.now;
            m.interaction.generation=local_ai.request(current.transcript);speakGeneration=m.interaction.generation;
            snprintf(m.interaction.answer,sizeof(m.interaction.answer),"Let me ask Local AI. Your desk tools are still ready.");
        } else {
            if(escalate) {m.interaction.state=Interaction::AskingLocalAi;m.interaction.externalVoice=true;m.interaction.started=m.now;snprintf(m.interaction.answer,sizeof(m.interaction.answer),"Asking Local AI with your original recording...");}
            voice.resolve(current.generation,escalate);
        }
        // A spoken command deserves a spoken answer. The router's reply lives
        // in the model, not in the worker, so it has to be handed back; a reply
        // the worker produced itself is spoken by the worker. Answers to touch
        // stay silent, because nobody asked Petey out loud.
        // A recognized question may have started a deferred Local AI text job.
        // Speaking its temporary acknowledgement changes the voice snapshot to
        // Speaking; that used to replace AskingLocalAi in the model and discard
        // the eventual answer. Keep the acknowledgement on screen only.
        if(!escalate && m.interaction.answer[0] && m.interaction.state!=Interaction::AskingLocalAi)
            voice.say(m.interaction.answer);
    }
    if(current.generation==voice.epoch() && m.settings.mode==Mode::Desk && current.answer[0] &&
       (current.state==VoiceState::Reply || current.state==VoiceState::Speaking) && voiceCompleted!=current.generation) {
        const auto result=routeInput(m,InteractionInput::reply(current.generation,current.answer),false);
        if(result.route==Route::Local AI) voiceCompleted=current.generation;
    }
    const unsigned prior=m.timers.alerts;m.timers.tick(m.now);m.stopwatch.tick(m.now);
    if(m.timers.alerts!=prior) react(m,BehaviorEvent::Success);
    LocalAiResult localAiResult;
    if(local_ai.take(localAiResult) && !m.interaction.externalVoice && localAiResult.generation==m.interaction.generation && m.settings.mode==Mode::Desk && m.interaction.state==Interaction::AskingLocalAi) {
        if(localAiResult.pending) acceptLocalAiPending(m,localAiResult.generation);
        // A question asked out loud gets its answer out loud too, where a
        // recording or a synthesizer for it exists.
        else if(localAiResult.ok) {if(acceptLocalAiReply(m,localAiResult.reply) && localAiResult.generation==speakGeneration) voice.say(m.interaction.answer);}
        else {m.interaction.state=Interaction::Failed;snprintf(m.interaction.answer,sizeof(m.interaction.answer),"Local AI is unavailable. Your local tools still work.");react(m,BehaviorEvent::Error);}
    }
    if(m.voice.state==VoiceState::Listening) {m.interaction.state=Interaction::Listening;m.interaction.externalVoice=true;}
    else if(m.voice.state==VoiceState::LocalProcessing || m.voice.state==VoiceState::Recognizing) {m.interaction.state=Interaction::LocalProcessing;m.interaction.externalVoice=true;}
    else if(m.voice.state==VoiceState::Processing) {m.interaction.state=Interaction::AskingLocalAi;m.interaction.externalVoice=true;}
    else if(m.voice.state==VoiceState::Speaking) m.interaction.state=Interaction::Speaking;
    else if(m.voice.state==VoiceState::Reply && m.interaction.externalVoice) {m.interaction.state=Interaction::Reply;m.interaction.externalVoice=false;}
    else if(m.voice.state==VoiceState::Error && m.interaction.externalVoice) {m.interaction.state=Interaction::Failed;snprintf(m.interaction.answer,sizeof(m.interaction.answer),"%s",m.voice.message);m.interaction.externalVoice=false;}
    unsigned reminderBefore=0;for(unsigned i=0;i<4;++i) if(m.utilities.reminders[i].done) reminderBefore|=1u<<i;
    tickBehavior(m);tickUtilities(m);tickPlay(m);tickCompanion(m);
    // Badge effects: only an event badge with sounds on plays them, and a cue
    // that comes due while they are off is simply dropped.
    voice.effects(m.settings.mode==Mode::Badge && config::halloweenBadge && m.settings.badgeSounds);
    voice.effectVolume(m.settings.badgeVolume);
    voice.listen(config::halloweenBadge && badgeListeningAllowed(m));
    if(voice.scares()!=scaresSeen) {scaresSeen=voice.scares();m.lastInput=m.now;badgeScared(m);}
    // The ghost detector sweeps on its own while it is open, taking Wi-Fi and
    // Bluetooth turns so the radios are never asked for both at once.
    if(eventBadge(m) && m.page==Page::Radio && !m.network.scanning && !m.ble.scanning &&
       !lowEventBattery(m.hardware.power) && m.now-ghostScanAt>=ghostScanInterval(m.hardware.power)) {
        ghostScanAt=m.now;if(ghostBle) ble.scan();else network.scan();ghostBle=!ghostBle;
    }
    for(SoundCue cue;m.cues.due(m.now,cue);) voice.effect(cue.sound,cue.pitch,cue.variant);
    // The tally is saved once taps pause for a couple of seconds, and at least
    // every 20 s through a long run of them, so a battery swap loses little.
    if(m.tally.revision!=tallySaved && (m.now-m.tally.changedAt>=2500 || m.now-tallySavedAt>=20000)) {
        if(!preferences.saveTally(m.tally)) Serial.println("TALLY: NVS write failed; will retry");
        else tallySaved=m.tally.revision;
        tallySavedAt=m.now;
    }
    unsigned reminderAfter=0;for(unsigned i=0;i<4;++i) if(m.utilities.reminders[i].done) reminderAfter|=1u<<i;
    if(reminderBefore!=reminderAfter) {durableDirty=true;durableAt=m.now;++durableRevision;m.durableSaved=false;}
    if(storageLoaded && m.durableReady && durableDirty && int32_t(m.now-durableAt)>=700) {
        durableDirty=false;storage.persist(persistentSnapshot(m),durableRevision);
    }
    if(m.settings.mode==Mode::Desk && m.timers.alerts!=prior) {m.lastInput=m.now;voice.chime();}
    m.freeHeap=ESP.getFreeHeap();m.freePsram=ESP.getFreePsram();
    if(m.now-lastClock>=1000) {
        lastClock=m.now;time_t t=time(nullptr);struct tm local{};
        if(t>=1704067200) {if(!m.unixTime) {durableDirty=true;durableAt=m.now;++durableRevision;}m.unixTime=uint64_t(t);}
        if(t>=1704067200) {localtime_r(&t,&local);strftime(m.clock,sizeof(m.clock),"%I:%M",&local);strftime(m.date,sizeof(m.date),"%a, %B %d",&local);
            m.hour=int8_t(local.tm_hour);m.minute=int8_t(local.tm_min);}
    }
    if(settingsDirty && m.now-saveAt>=700) {
        settingsDirty=false;if(!preferences.save(m.settings)) notice("Setting changed, but could not be saved.");
    }
    OtaConditions update;
    update.passwordSet=ota.configured();
    update.eventProfile=usesEventNetwork(m.settings);
    update.publicBadge=m.settings.mode==Mode::Badge;
    update.connected=m.network.connected;
    update.usb=m.hardware.power.present && m.hardware.power.usb;
    update.batteryKnown=m.hardware.power.present && m.hardware.power.battery && m.hardware.power.percent>=0;
    update.batteryPercent=m.hardware.power.percent;
    update.busy=voiceBusy(m.voice.state) || m.interaction.state==Interaction::AskingLocalAi || m.network.scanning || m.ble.scanning;
    ota.tick(update,m.now);m.ota=ota.state();
    // A battery run is only worth doing if it produces a number. One line a
    // minute is enough to size a runtime curve from, and cheap enough to leave
    // on: the console never carries credentials or conversations.
    if(m.now-batteryLogAt>=60000) {
        batteryLogAt=m.now;const auto &cell=m.hardware.power;
        Serial.printf("battery_log uptime_s=%lu percent=%d mv=%d usb=%d charging=%d brightness=%u heap=%lu mode=%s\n",
            (unsigned long)(m.now/1000),cell.percent,cell.millivolts,cell.usb,cell.charging,
            m.brightness,(unsigned long)m.freeHeap,m.settings.mode==Mode::Desk?"desk":"badge");
        // The console above only exists while the USB cable is in, which is the
        // one condition a battery run does not have. The card is where the
        // measurement actually survives.
        if(storageStarted) {
            BatterySample reading;
            reading.uptimeSeconds=m.now/1000;reading.unixTime=m.unixTime;
            reading.percent=cell.percent;reading.millivolts=cell.millivolts;
            reading.usb=cell.usb;reading.charging=cell.charging;
            reading.brightness=m.brightness;reading.freeHeap=m.freeHeap;
            reading.badge=m.settings.mode==Mode::Badge;
            storage.sample(reading);
        }
    }
    m.brightness=targetBrightness(m);m.sleeping=m.brightness==0;display.brightness(m.brightness);
    display.setLandscape(m.settings.mode==Mode::Desk && m.settings.deskLandscape);
    ui.update();display.tick(m.now);delay(4);
}
}
