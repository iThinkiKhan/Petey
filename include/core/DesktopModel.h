#pragma once
#include "Character.h"
#include "Session.h"
#include "TimerBank.h"
#include "ClockAlarm.h"
#include "AssistantCommand.h"
#include "LocalCommands.h"
#include "ServiceState.h"
#include "LabMap.h"
#include "Aircraft.h"
#include "Weather.h"
#include "Battery.h"
#include <cstdio>
#include <cstring>

namespace desktop {
enum class ModelHeat {Unknown,Offline,Sleeping,Loading,Warm};
struct Model {
    Character character;
    Session session;
    TimerBank timers;
    Stopwatch stopwatch;
    ClockAlarm alarm;
    Radio radio;
    bool openRadio=false,openTimers=false,openCameras=false;
    int64_t wallTime=0;
    bool deskAlert() const {return timers.alerts || alarm.ringing;}
    void dismissDeskAlert() {timers.alerts=0;alarm.ringing=false;}
    uint32_t now=0;
    bool preview=false;
    NetworkSnapshot network;
    char clock[16]{},date[32]{};
    AudioSnapshot audio;
    LabMap lab;
    WeatherSnapshot weather;
    RadioSensors sensors;
    AircraftFeed aircraft;
    AircraftSelection selectedAircraft;
    int64_t labSeen=-1; // newest lab event already announced
    uint32_t labAlertAt=0;bool labAlertActive=false;
    uint32_t labAlertSeq=0;    // bumps once per bad lab event, for the alert chime
    int speakerVolume=defaultSpeakerVolume;
    int brightness=defaultBrightness;
    VitalsSnapshot vitals;
    BatterySnapshot battery;   // the 3000 mAh cell, from the board ADC
    uint8_t voiceLevel=0;      // live microphone or speaker envelope, 0-255
    bool voiceLive=false;      // the board is supplying voiceLevel
    bool wakeWord=false,wakeReady=false;char wakePhrase[24]{};
    bool wakeHold=false;       // a game or the Gladiator has the screen: don't listen for the wake word
    bool openAircraft=false;
    int hour=-1,minute=0;      // local wall clock; hour<0 until the clock syncs
    bool napping=false;        // idle nap: Petey dozes, the backlight dims
    bool quietHours() const {return hour>=22 || (hour>=0 && hour<6);}
    const char *greeting() const {
        if(hour<0) return "Good to see you, Jim.";
        if(hour<5) return "Up late, Jim?";
        if(hour<12) return "Good morning, Jim.";
        if(hour<17) return "Good afternoon, Jim.";
        if(hour<22) return "Good evening, Jim.";
        return "Up late, Jim?";
    }
    bool assistantConfigured=false,asrConfigured=false,ttsConfigured=false;
    ModelHeat modelHeat() const {
        if(!network.connected) return ModelHeat::Offline;
        if(!lab.ai.received || uint32_t(now-lab.ai.at)>=15000) return ModelHeat::Unknown;
        if(!lab.ai.ok) return ModelHeat::Offline;
        if(!std::strcmp(lab.ai.state,"loaded")) return ModelHeat::Warm;
        if(!std::strcmp(lab.ai.state,"loading")) return ModelHeat::Loading;
        if(!std::strcmp(lab.ai.state,"sleeping") || !std::strcmp(lab.ai.state,"unloaded")) return ModelHeat::Sleeping;
        return ModelHeat::Unknown;
    }
    const char *modelHeatLabel() const {
        switch(modelHeat()) {
        case ModelHeat::Warm:return "AI WARM / ready";
        case ModelHeat::Loading:return "AI WARMING / please wait";
        case ModelHeat::Sleeping:return "AI ASLEEP / first reply takes longer";
        case ModelHeat::Offline:return "AI OFFLINE";
        default:return "AI STATUS / waiting for live feed";
        }
    }
    char transcript[192]{},serviceNotice[96]{};
    void tick(uint32_t time) {
        now=time;const auto prior=timers.alerts;timers.tick(now);stopwatch.tick(now);
        if(!preview && !session.busy()) character.settle(now);
        if(timers.alerts!=prior && !alarm.ringing && !session.busy()) {character.set(Expression::Happy,now);say("Timer finished. Your desk can wait a moment.");}
        labAlerts();
    }
    // Announce new lab state changes once. The first feed only sets the baseline.
    void labAlerts() {
        if(!lab.received || lab.fromKuma) return;
        const int64_t newest=lab.eventCount?lab.events[0].ts:0;
        if(labSeen<0) {labSeen=newest;return;}
        if(newest<=labSeen) return;
        labSeen=newest;
        const auto &e=lab.events[0];
        if(session.busy() || alarm.ringing || preview || e.state==HostState::Asleep) return;
        const bool bad=e.state==HostState::Down || e.state==HostState::Warn;
        std::snprintf(session.reply,sizeof(session.reply),"%s%s.",bad?"Heads up: ":"Good news: ",e.text);
        session.state=TurnState::Reply;labAlertAt=now;labAlertActive=bad;
        if(bad) ++labAlertSeq;
        character.set(bad?Expression::Error:Expression::Happy,now);
    }
    void labStatus() {
        if(!lab.fresh(now,network.connected)) {say("My lab feed is stale or offline. Open Homelab to see the last readings.");return;}
        char names[160]{};unsigned listed=0;
        for(unsigned i=0;i<lab.hostCount && listed<4;++i) {
            const auto &h=lab.hosts[i];
            if(h.state!=HostState::Down && h.state!=HostState::Warn) continue;
            std::snprintf(names+std::strlen(names),sizeof(names)-std::strlen(names),"%s%s%s",listed?", ":"",h.name,h.state==HostState::Warn?" (degraded)":"");
            ++listed;
        }
        if(!listed) std::snprintf(session.reply,sizeof(session.reply),"All clear. %u of %u hosts are up and %u are asleep.%s%s%s",
            lab.up,lab.total,lab.asleep,lab.ai.ok?" The AI rig is ":"",lab.ai.ok?lab.ai.state:"",lab.ai.ok?".":"");
        else std::snprintf(session.reply,sizeof(session.reply),"%u of %u hosts are up. Needs attention: %s.",lab.up,lab.total,names);
        if(lab.pve.ok && lab.pve.missing) {
            const size_t at=std::strlen(session.reply);
            std::snprintf(session.reply+at,sizeof(session.reply)-at," Also, %u Proxmox guests aren't in any backup job.",lab.pve.missing);
        }
    }
    void say(const char *text) {std::snprintf(session.reply,sizeof(session.reply),"%s",text);}
    void radioCommand(const AssistantCommand::Result &request) {
        using namespace AssistantCommand;
        const auto tune=[&](RadioChannel channel) {
            radio.tune(channel);radio.play(now);openRadio=true;
            char frequency[16];radioFrequency(frequency,sizeof(frequency),channel);
            std::snprintf(session.reply,sizeof(session.reply),"Tuning to %s megahertz.",frequency);
        };
        switch(request.kind) {
        case RadioOpen:openRadio=true;say("Opening Radio.");break;
        case RadioPlay:tune(radio.prefs.current);break;
        case RadioStop:radio.stop();say("Radio off.");break;
        case RadioTune:tune(radioChannel(request.radioKhz));break;
        case RadioNext:case RadioPrevious:
            radio.browse(request.kind==RadioNext?1:-1);tune(radio.prefs.current);break;
        case AssistantCommand::RadioStatus:
            openRadio=true;say(radio.status==desktop::RadioStatus::Playing?"Radio is playing.":
                radio.status==desktop::RadioStatus::Busy?"The tower receiver is busy.":
                radio.active?"Radio is waiting for the tower.":"Radio is off.");break;
        case RadioSave:
            say(radio.favorite(radio.prefs.current)>=0 || radio.toggleFavorite()?"Station saved to favorites.":"Your radio favorites are full.");break;
        case RadioRemove:
            if(radio.favorite(radio.prefs.current)>=0) {radio.toggleFavorite();say("Station removed from favorites.");}
            else say("This station isn't a favorite.");
            break;
        case RadioFavorite:
            if(request.seconds<=radio.prefs.favoriteCount && request.seconds) tune(radio.prefs.favorites[request.seconds-1]);
            else say("I don't have that radio favorite.");
            break;
        case AssistantCommand::RadioSchedule:
            if(!wallTime) say("I'm waiting for the desk clock to sync.");
            else if(radio.schedule(wallTime,request.seconds,30,request.daily,
                                   request.radioKhz?radioChannel(request.radioKhz):radio.prefs.current)) {
                say(request.daily?"Radio scheduled daily for thirty minutes.":"Radio scheduled for thirty minutes.");openRadio=true;
            } else say("The radio schedule is full. Remove an entry first.");
            break;
        case RadioCancel:
            if(request.seconds && request.seconds<=RadioPrefs::scheduleLimit && radio.prefs.schedules[request.seconds-1].next) {
                radio.cancel(request.seconds-1);say("Radio schedule canceled.");
            } else say("I don't have that radio schedule.");
            break;
        default:break;
        }
    }
    void soilStatus() {
        if(!sensors.received || !sensors.checked) {say("I haven't received a soil sensor report from the tower yet.");return;}
        for(unsigned i=0;i<sensors.count;++i) {
            const auto &sensor=sensors.rows[i];
            if(sensor.kind!=RadioSensorKind::Soil) continue;
            const unsigned seconds=sensor.age+uint32_t(now-sensors.at)/1000;
            if(seconds>=14*86400) break;
            const unsigned elapsed=seconds>=86400?seconds/86400:seconds>=3600?seconds/3600:seconds/60;
            const char *unit=seconds>=86400?"day":seconds>=3600?"hour":"minute";
            char when[40]="less than a minute ago";
            if(elapsed) std::snprintf(when,sizeof(when),"%u %s%s ago",elapsed,unit,elapsed==1?"":"s");
            char temperature[65]{},moisture[65]="Soil moisture is unavailable.";
            if(sensor.temperature!=MissingReading)
                std::snprintf(temperature,sizeof(temperature)," The packet reported %d degrees Fahrenheit.",sensor.temperature);
            if(sensor.moisture!=MissingReading)
                std::snprintf(moisture,sizeof(moisture),"Soil moisture was %d percent.",sensor.moisture);
            std::snprintf(session.reply,sizeof(session.reply),"The tower last heard the Springfield soil sensor %s.%s %s",
                          when,temperature,moisture);
            return;
        }
        say("The tower hasn't heard a Springfield soil sensor in the last two weeks.");
    }
    bool command(const char *text,bool supersede=true) {
        // Typed local input supersedes old work just as a new spoken turn will.
        const auto command=AssistantCommand::parse(text);
        if(!isLocal(command.kind)) return false;
        if(supersede) session.stop();
        preview=false;
        if(!session.busy()) character.set(Expression::Idle,now);
        using namespace AssistantCommand;
        if(command.name[0] && command.kind!=SetTimer && command.kind!=TimerDuration && !timers.choose(command.name)) {say("I don't have a timer with that name.");return true;}
        switch(command.kind) {
        case RadioOpen:case RadioPlay:case RadioStop:case RadioTune:case AssistantCommand::RadioStatus:
        case RadioNext:case RadioPrevious:case RadioSave:case RadioRemove:case RadioFavorite:
        case AssistantCommand::RadioSchedule:case RadioCancel:radioCommand(command);break;
        case Time:say(clock[0]?clock:"I'm waiting for the desk clock to sync.");break;
        case Date:say(date[0]?date:"I'm waiting for the desk clock to sync.");break;
        case Lab:labStatus();break;
        case Weather:case Temperature:case Humidity:
            if(weather.hasObservation(now)) {
                const unsigned age=(weather.observationSeconds(now)+30)/60;
                char reading[128];
                const char *report=weather.observation;
                const char *source=weather.radio?"The local La Crosse sensor":"O'Hare";
                if(command.kind==Temperature && weather.temperature!=MissingReading) {
                    std::snprintf(reading,sizeof(reading),"%s reported %d degrees Fahrenheit.",source,weather.temperature);
                    report=reading;
                } else if(command.kind==Humidity && weather.humidity!=MissingReading) {
                    std::snprintf(reading,sizeof(reading),"%s reported %d percent humidity.",source,weather.humidity);
                    report=reading;
                } else if(command.kind==Humidity && weather.temperature!=MissingReading) {
                    say("My latest weather report doesn't include humidity.");break;
                }
                if(age<2) say(report);
                else std::snprintf(session.reply,sizeof(session.reply),"%s %s about %u minutes ago.",report,
                        weather.radio?"Local reading from":"Read",age);
            } else if(command.kind==Weather && weather.hasForecast(now)) say(weather.forecast);
            else say(weather.configured?"I don't have a recent weather report right now.":"My weather feed isn't set up yet.");
            break;
        case SoilMoisture:soilStatus();break;
        case Forecast:
            if(weather.hasForecast(now)) say(weather.forecast);
            else say(weather.configured?"I don't have a current forecast right now.":"My weather feed isn't set up yet.");
            break;
        case OpenAircraft:
            if(wakeHold) say("Close the current activity to view aircraft.");
            else {openAircraft=true;say("Opening Aircraft.");}
            break;
        case OpenCameras:
            if(wakeHold) say("Close the current activity to view Ring cameras.");
            else {openCameras=true;say("Opening Ring cameras.");}
            break;
        case Ip:case Status:
            if(network.connected) std::snprintf(session.reply,sizeof(session.reply),"I'm on the desk LAN at %s. Wi-Fi signal is %d dBm.",network.ip,network.rssi);
            else say("I'm offline. Your timers and stopwatch are available.");
            break;
        case SetTimer:if(timers.start(command.name,command.seconds,now)) {say("Timer started. I'll keep an eye on it.");if(!session.busy()) character.set(Expression::Happy,now);}else say("That timer is busy, or all four slots are named. Cancel a timer first.");break;
        case TimerDuration:say("Tell me how long. For example, set a timer for five minutes.");break;
        case SetAlarm:case ChangeAlarm:case AlarmStatus:case SnoozeAlarm:{
            if(command.kind==ChangeAlarm && !alarm.deadline && !alarm.ringing) {say("There is no alarm to change.");break;}
            if(command.kind==SnoozeAlarm) {
                if(!alarm.ringing) {say("There is no alarm ringing.");break;}
                if(!alarm.snooze(wallTime,command.seconds?command.seconds:300)) {say("Try snoozing for five minutes.");break;}
            } else if(command.kind!=AlarmStatus) {
                if(!wallTime) {say("I'm waiting for the desk clock to sync before setting an alarm.");break;}
                if(!alarm.set(wallTime,command.seconds)) {say("I couldn't schedule that alarm.");break;}
            }
            char when[40];
            if(alarm.describe(when,sizeof(when)))
                std::snprintf(session.reply,sizeof(session.reply),"Alarm set for %s.%s",when,
                              session.speakerMuted?" My speaker is muted.":"");
            else say(alarm.ringing?"Your alarm is ringing.":"There is no alarm scheduled.");
            break;
        }
        case CancelAlarm:
            if(!alarm.deadline && !alarm.ringing) {say("There is no alarm to cancel.");break;}
            alarm.cancel();say("Alarm cancelled.");break;
        case DismissAlarm:
            if(alarm.ringing) {alarm.ringing=false;say("Alarm dismissed.");}
            else say("There is no alarm ringing.");
            break;
        case AlarmTimePrompt:say("What time? Try saying set an alarm for two forty-three, or add AM for morning.");break;
        case PauseTimer:
            timers.tick(now);
            if(timers.current().state==FocusTimer::Running) {timers.current().pause(now);say("Timer paused.");}
            else say("That timer isn't running.");
            break;
        case ResumeTimer:
            if(timers.current().state==FocusTimer::Paused || timers.current().state==FocusTimer::Ready) {timers.current().resume(now);say("Timer running.");}
            else say(timers.current().state==FocusTimer::Running?"That timer is already running.":"That timer has finished.");
            break;
        case CancelTimer:timers.cancel(now);say("Timer cancelled.");break;
        case AddTimer:say(timers.add(command.seconds,now)?"Time added.":"Start a timer first, and keep it under 24 hours.");break;
        case SubtractTimer:say(timers.subtract(command.seconds,now)?"Time removed.":"Choose an active timer and an amount shorter than the time left.");break;
        case ChangeTimer:
            if(!command.seconds) say("Tell me how long. For example, change the timer to eight minutes.");
            else say(timers.replace(command.seconds,now)?"Timer updated.":"Start a timer before changing its remaining time.");
            break;
        case ListTimers:{
            if(!wakeHold) openTimers=true;
            unsigned running=0,paused=0,finished=0;
            for(const auto &timer:timers.timers) {
                running+=timer.state==FocusTimer::Running;
                paused+=timer.state==FocusTimer::Paused;
                finished+=timer.state==FocusTimer::Done;
            }
            if(!running && !paused && !finished) say("There are no active timers.");
            else std::snprintf(session.reply,sizeof(session.reply),"Timers: %u running, %u paused, %u finished.",running,paused,finished);
            break;
        }
        case Timer:case NextTimer:{
            if(command.kind==NextTimer) timers.next();
            const auto &timer=timers.current();
            if(timer.state==FocusTimer::Ready) say("This timer hasn't started yet.");
            else if(timer.state==FocusTimer::Done) std::snprintf(session.reply,sizeof(session.reply),"Your %s timer is finished.",timers.names[timers.selected]);
            else {
                const unsigned seconds=(timer.remaining+999)/1000;
                std::snprintf(session.reply,sizeof(session.reply),"%s timer: %u min %u sec remaining%s.",timers.names[timers.selected],seconds/60,seconds%60,timer.state==FocusTimer::Paused?", paused":"");
            }
            break;
        }
        case Dismiss:timers.alerts=0;say("Timer alert dismissed.");break;
        case StopwatchStart:stopwatch.start(now);say("Stopwatch running.");break;
        case StopwatchPause:stopwatch.pause(now);say("Stopwatch paused.");break;
        case StopwatchReset:stopwatch.reset(now);say("Stopwatch reset.");break;
        case StopwatchShow:say("The stopwatch is in desk tools.");break;
        case Help:say("Try: set a timer for five minutes, set an alarm for two forty-three, or show me the planes.");break;
        case Home:say("Welcome back. I'm right here.");break;
        default:return false;
        }
        return true;
    }
};
}
