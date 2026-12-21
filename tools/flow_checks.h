#pragma once
#include "core/AssistantFlow.h"
#include "core/AudioSamples.h"
#include "core/DesktopModel.h"
#include <cassert>
#include <string>
#include <vector>

namespace flow_checks {
using namespace desktop;
struct FakeIo:FlowIo {
    struct Step {std::string method,url,body;int status=200;bool ok=true,cancel=false;};
    std::vector<Step> steps;
    std::vector<std::string> calls;
    std::vector<FlowEvent> events;
    unsigned index=0,plays=0,captures=0;uint32_t clock=0;bool active=true,mute=false,cancelCapture=false,cancelWait=false;
    bool cancelTranscript=false;
    bool current(uint32_t id) const override{return active && id==7;}
    bool muted() const override{return mute;}
    uint32_t nowMs() const override{return clock;}
    bool wait(uint32_t ms,uint32_t) override{clock+=ms;if(cancelWait) active=false;return active;}
    void publish(const FlowEvent &e) override{events.push_back(e);if(cancelTranscript && e.kind==FlowEventKind::Transcript) active=false;}
    bool exchange(const char *method,const char *url,const char *,const uint8_t *body,size_t size,uint8_t *out,size_t cap,HttpResult &r,uint32_t id,unsigned,bool deferred,bool cleanup) override {
        assert(id==7);assert(active || cleanup);calls.emplace_back(std::string(method)+" "+url);
        assert(index<steps.size());const auto &step=steps[index++];assert(step.method==method && step.url==url);
        if(step.method=="POST" && step.url=="http://local/local_ai") {
            assert(deferred);JsonDocument doc;assert(!deserializeJson(doc,body,size));assert(doc["capabilities"]=="text.reply");assert(doc["request_id"]==7);
        }
        r.status=step.status;r.bytes=step.body.size();assert(r.bytes<=cap);
        if(r.bytes) std::memcpy(out,step.body.data(),r.bytes);
        if(step.cancel) active=false;
        return step.ok;
    }
    size_t capture(uint8_t *wav,size_t capacity,uint32_t,bool) override {
        ++captures;assert(capacity>=3244);petey::wav::header(wav,3200);std::memset(wav+44,1,3200);if(cancelCapture) active=false;return 3244;
    }
    bool play(const uint8_t *,size_t n,uint32_t) override{assert(active && !mute && n==2);++plays;return true;}
};
inline const char *transcript="{\"version\":1,\"request_id\":7,\"kind\":\"transcript\",\"text\":\"set tea timer for five minutes\"}";
inline const char *question="{\"version\":1,\"request_id\":7,\"kind\":\"transcript\",\"text\":\"tell me something interesting\"}";
inline const char *answer="{\"version\":1,\"request_id\":7,\"kind\":\"answer\",\"privacy\":\"private\",\"text\":\"A short answer.\"}";
inline const char *pending="{\"version\":1,\"request_id\":7,\"kind\":\"pending\",\"privacy\":\"private\",\"job_id\":\"0123456789abcdef0123456789abcdef\",\"retry_after_ms\":500}";
inline const char *job="http://local/local_ai/jobs/0123456789abcdef0123456789abcdef";
inline std::string wav(){uint8_t data[46]{};petey::wav::header(data,2);return {reinterpret_cast<char*>(data),sizeof(data)};}
inline void check() {
    std::vector<uint8_t> audio(769024,0x55);
    auto flow=[&](FakeIo &io){return AssistantFlow(io,{"http://local/asr","http://local/local_ai","http://local/tts"},audio.data(),audio.size());};
    {
        FakeIo io;io.steps={{"POST","http://local/asr",transcript}};flow(io).voice(7);
        assert(io.calls.size()==1 && io.events.back().kind==FlowEventKind::LocalCommand && !io.plays);
        for(auto c:audio) assert(!c);
    }
    {
        Model model;
        auto sayLocally=[&](const char *words){
            JsonDocument response;
            response["version"]=1;response["request_id"]=7;response["kind"]="transcript";response["text"]=words;
            std::string payload;serializeJson(response,payload);
            FakeIo io;io.steps={{"POST","http://local/asr",payload}};flow(io).voice(7);
            assert(io.calls.size()==1 && io.events.back().kind==FlowEventKind::LocalCommand);
            assert(model.command(io.events.back().text));
        };
        sayLocally("Set a timer.");
        assert(model.timers.current().state==FocusTimer::Ready && std::strstr(model.session.reply,"how long"));
        sayLocally("Could you please set a five-minute timer?");
        assert(model.timers.current().state==FocusTimer::Running && model.timers.current().remaining==300000);
        sayLocally("Pause the timer.");
        assert(model.timers.current().state==FocusTimer::Paused);
        sayLocally("Add a minute to my timer.");
        assert(model.timers.current().remaining==360000);
        sayLocally("Resume my timer.");
        assert(model.timers.current().state==FocusTimer::Running);
        sayLocally("Cancel the timer.");
        assert(model.timers.current().state==FocusTimer::Ready);
        sayLocally("Start the tea timer for 25 seconds.");
        assert(model.timers.find("tea")>=0 && model.timers.current().remaining==25000);
        sayLocally("Cancel my tea timer.");
        assert(model.timers.find("tea")<0);
        sayLocally("Start the stopwatch.");
        assert(model.stopwatch.running);
        sayLocally("Reset my stopwatch.");
        assert(!model.stopwatch.running && model.stopwatch.elapsed==0);
        sayLocally("Show me the planes.");
        assert(model.openAircraft);
        constexpr char weather[]=R"({"v":1,"observation":"The O'Hare airport weather station reported 31 degrees Fahrenheit.","observation_age":600,"forecast":"The National Weather Service forecast for Wood Dale. Today, slight chance of snow, 33 degrees Fahrenheit.","forecast_age":120})";
        assert(parseWeather(reinterpret_cast<const uint8_t*>(weather),sizeof(weather)-1,model.now,model.weather));
        sayLocally("What's the weather?");
        assert(std::strstr(model.session.reply,"31 degrees Fahrenheit") && std::strstr(model.session.reply,"10 minutes ago"));
        sayLocally("What's the forecast?");
        assert(std::strstr(model.session.reply,"Wood Dale") && std::strstr(model.session.reply,"slight chance of snow"));
        constexpr char localWeather[]=R"({"v":1,"radio":true,"observation":"Local La Crosse readings and wind from O'Hare.","observation_age":600,"temperature_f":51,"humidity_pct":90,"forecast":"","forecast_age":0})";
        assert(parseWeather(reinterpret_cast<const uint8_t*>(localWeather),sizeof(localWeather)-1,model.now,model.weather));
        sayLocally("What's the temp outside?");
        assert(std::strstr(model.session.reply,"La Crosse sensor reported 51 degrees Fahrenheit"));
        sayLocally("How humid is it outside?");
        assert(std::strstr(model.session.reply,"La Crosse sensor reported 90 percent humidity"));
        assert(!model.weather.hasObservation(model.now+3000000));
        constexpr char airportWeather[]=R"({"v":1,"observation":"O'Hare airport report.","observation_age":60,"temperature_f":52,"humidity_pct":100,"forecast":"","forecast_age":0})";
        assert(parseWeather(reinterpret_cast<const uint8_t*>(airportWeather),sizeof(airportWeather)-1,model.now,model.weather));
        sayLocally("What's the humidity?");
        assert(std::strstr(model.session.reply,"O'Hare reported 100 percent humidity"));
        constexpr char soilFeed[]=R"({"v":1,"checked":true,"total":1,"sensors":[{"name":"Springfield Soil","description":"Soil probe","reading":"55 F  |  Moisture unavailable","heard":1796298458,"age":95400,"kind":"soil","temperature_f":55,"moisture_pct":130}]})";
        assert(parseRadioSensors(reinterpret_cast<const uint8_t*>(soilFeed),sizeof(soilFeed)-1,model.now,model.sensors));
        sayLocally("What's the soil moisture?");
        assert(std::strstr(model.session.reply,"1 day ago") && std::strstr(model.session.reply,"55 degrees Fahrenheit") &&
               std::strstr(model.session.reply,"Soil moisture is unavailable.") && !std::strstr(model.session.reply,"130"));
        model.sensors.rows[0].moisture=48;
        sayLocally("How wet is the soil?");
        assert(std::strstr(model.session.reply,"48 percent"));
        const auto at=[](int day,int hour,int minute,int second=0){
            std::tm local{};local.tm_year=126;local.tm_mon=11;local.tm_mday=day;
            local.tm_hour=hour;local.tm_min=minute;local.tm_sec=second;local.tm_isdst=-1;
            return int64_t(std::mktime(&local));
        };
        sayLocally("Set an alarm for 243.");
        assert(!model.alarm.deadline && std::strstr(model.session.reply,"clock to sync"));
        model.wallTime=at(3,13,0);
        sayLocally("Set an alarm for 243.");
        assert(model.alarm.deadline==at(3,14,43) && std::strstr(model.session.reply,"2:43 PM"));
        assert(!model.alarm.tick(at(3,14,42,59)));
        ClockAlarm rebooted{model.alarm.deadline};
        assert(rebooted.tick(at(3,14,43)) && rebooted.ringing && !rebooted.deadline);
        assert(!rebooted.tick(at(3,14,43,1)));
        model.alarm.tick(at(3,14,43));
        sayLocally("Stop the alarm.");
        assert(!model.deskAlert());
        model.wallTime=at(3,15,0);
        sayLocally("Set an alarm for two forty-three.");
        assert(model.alarm.deadline==at(4,14,43));
        sayLocally("Set my alarm for 2:43 a.m.");
        assert(model.alarm.deadline==at(4,2,43) && std::strstr(model.session.reply,"2:43 AM"));
        sayLocally("Set an alarm for 2:67.");
        assert(model.alarm.deadline==at(4,2,43));
        sayLocally("Cancel my alarm.");
        assert(!model.alarm.deadline && !model.alarm.ringing);
        assert(AssistantCommand::parse("Set an alarm for 14:43.").seconds==883);
        assert(AssistantCommand::parse("Set an alarm for two four three.").seconds==883);
        assert(AssistantCommand::parse("Set an alarm for 2 43.").seconds==883);
        assert(AssistantCommand::parse("Set an alarm for 2.43am.").seconds==163);
        assert(AssistantCommand::parse("Set an alarm for midnight.").kind==AssistantCommand::SetAlarm);
        assert(AssistantCommand::parse("Set a timer for 1.5 minutes.").kind==AssistantCommand::Unknown);
        assert(AssistantCommand::parse("Set a -5-minute timer.").kind==AssistantCommand::Unknown);
        assert(AssistantCommand::parse("Cancel the timer and restart Proxmox.").kind==AssistantCommand::Unknown);
    }
    {
        FakeIo io;io.steps={{"POST","http://local/asr",question},{"POST","http://local/local_ai",answer},{"POST","http://local/tts",wav()}};flow(io).voice(7);
        assert(io.calls.size()==3 && io.plays==1 && io.events.back().state==TurnState::Reply);
        assert(!std::strcmp(io.events.back().text,"A short answer."));
    }
    {
        FakeIo io;io.steps={{"POST","http://local/local_ai",answer}};flow(io).text("A typed question",7);
        assert(!io.captures && !io.plays && io.calls.size()==1 && io.events.back().state==TurnState::Reply);
    }
    {
        FakeIo io;io.steps={{"POST","http://local/local_ai",pending,202},{"GET",job,answer},{"DELETE",job,"",204}};flow(io).text("A longer question",7);
        assert(io.clock==500 && io.calls.size()==3 && io.events.back().state==TurnState::Reply);
    }
    {
        FakeIo io;io.cancelWait=true;io.steps={{"POST","http://local/local_ai",pending,202},{"DELETE",job,"",204}};flow(io).text("Cancel me",7);
        assert(io.calls.size()==2 && io.events.size()==1 && !io.active);
    }
    {
        FakeIo io;std::string changed=pending;changed[changed.find("0123456789abcdef")]='1';
        io.steps={{"POST","http://local/local_ai",pending,202},{"GET",job,changed,202},{"DELETE",job,"",204}};flow(io).text("Changed job",7);
        assert(io.events.back().state==TurnState::Error);
    }
    {
        FakeIo io;io.steps.push_back({"POST","http://local/local_ai",pending,202});
        for(unsigned i=0;i<219;++i) io.steps.push_back({"GET",job,pending,202});
        io.steps.push_back({"DELETE",job,"",204});flow(io).text("Absolute deadline",7);
        assert(io.clock==110000 && io.calls.size()==221 && io.events.back().state==TurnState::Error);
    }
    {
        FakeIo io;io.cancelCapture=true;flow(io).voice(7);assert(io.calls.empty() && io.events.empty());
    }
    {
        FakeIo io;io.cancelTranscript=true;io.steps={{"POST","http://local/asr",question}};flow(io).voice(7);
        assert(io.calls.size()==1 && !io.plays && io.events.back().kind==FlowEventKind::Transcript);
    }
    {
        FakeIo io;io.steps={{"POST","http://local/tts",wav(),200,true,true}};flow(io).speech("A spoken answer.",7);
        assert(!io.plays && io.events.size()==1);
    }
    {
        FakeIo io;io.steps={{"POST","http://local/tts","not WAV"}};flow(io).speech("Still readable.",7);
        assert(!io.plays && io.events.back().state==TurnState::Reply && !std::strcmp(io.events.back().text,"Still readable.") && io.events.back().notice[0]);
    }
    {
        FakeIo io;io.mute=true;flow(io).speech("A muted answer.",7);assert(io.calls.empty() && !io.plays && io.events.back().state==TurnState::Reply);
    }
    {
        char out[192]{};const std::string wrong="{\"version\":1,\"request_id\":8,\"kind\":\"transcript\",\"text\":\"bad\"}";
        assert(!protocol::transcript(reinterpret_cast<const uint8_t*>(wrong.data()),wrong.size(),7,out));
        const std::string nul="{\"version\":1,\"request_id\":7,\"kind\":\"transcript\",\"text\":\"bad\\u0000hidden\"}";
        assert(!protocol::transcript(reinterpret_cast<const uint8_t*>(nul.data()),nul.size(),7,out));
        char reply[769]{};std::string actions=answer;actions.pop_back();actions+=",\"actions\":[\"bad\"]}";
        assert(!protocol::answer(reinterpret_cast<const uint8_t*>(actions.data()),actions.size(),7,reply));
        char url[384];assert(!protocol::jobUrl("http://local/local_ai","../../etc/passwd",url));
        assert(protocol::jobUrl("http://local/local_ai/?q=x","0123456789abcdef0123456789abcdef",url) && std::string(url)==job);
    }
    {
        int16_t stereo[]={-32768,123,32767,-456},mono[2]{};
        assert(samples::mono(stereo,2,0,mono)==32767 && mono[0]==-32768 && mono[1]==32767);
        samples::CaptureGate gate;for(unsigned i=0;i<25;++i) assert(!gate.add(320,500,450));
        uint8_t speech[]={0x00,0x80,0xff,0x7f,0,0};
        samples::trimSpeech(speech,sizeof(speech));
        const uint8_t trimmed[]={0x00,0xc0,0xff,0x3f,0,0};
        assert(std::memcmp(speech,trimmed,sizeof(speech))==0);
        for(unsigned i=0;i<49;++i) assert(!gate.add(320,0,450));
        assert(gate.add(320,0,450) && gate.useful());
        samples::CaptureGate quiet;
        assert(!quiet.add(320,520,450)); // tap transient
        for(unsigned i=0;i<65;++i) assert(!quiet.add(320,30,450));
        assert(!quiet.useful());
        for(unsigned i=0;i<15;++i) assert(!quiet.add(320,130,450)); // desk-distance speech
        for(unsigned i=0;i<49;++i) assert(!quiet.add(320,30,450));
        assert(quiet.add(320,30,450) && quiet.useful());
        samples::CaptureGate silence;
        for(unsigned i=0;i<399;++i) assert(!silence.add(320,15,450));
        assert(silence.add(320,15,450) && !silence.useful());
        assert(reconnectDelay(0)==1000 && reconnectDelay(5)==30000 && reconnectDelay(100)==30000);
        Model m;auto token=m.session.begin(TurnState::Thinking);m.say("Pending answer.");
        assert(m.command("set tea timer for one second",false) && m.session.current(token) && m.session.busy());
        m.say("Pending answer.");m.tick(2000);assert(!std::strcmp(m.session.reply,"Pending answer."));
    }
    std::puts("PASS: actual ASR/local/Local AI/Piper flow; deferred cleanup; cancellation boundaries; mute/text fallback; protocol rejection; PCM/VAD; pending tools");
}
}
