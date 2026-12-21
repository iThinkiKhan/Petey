#include "ui/DesktopUi.h"
#include "core/Wav.h"
#include "core/TimerStore.h"
#include "flow_checks.h"
#include "pilot_checks.h"
#include "lab_checks.h"
#include "game_checks.h"
#include "arcade_audio_checks.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static std::vector<unsigned char> frame(800*480*3);
static void flush(lv_display_t *display,const lv_area_t *area,uint8_t *pixels) {
    for(int y=area->y1;y<=area->y2;++y) for(int x=area->x1;x<=area->x2;++x) {
        auto *out=&frame[(y*800+x)*3];out[2]=*pixels++;out[1]=*pixels++;out[0]=*pixels++;++pixels;
    }
    lv_display_flush_ready(display);
}
static void capture(const char *name) {
    lv_refr_now(nullptr);char path[160];std::snprintf(path,sizeof(path),"evidence/%s.ppm",name);
    auto *file=std::fopen(path,"wb");assert(file);std::fprintf(file,"P6\n800 480\n255\n");
    assert(std::fwrite(frame.data(),1,frame.size(),file)==frame.size());std::fclose(file);
}
static lv_obj_t *findButton(lv_obj_t *root,const char *caption,bool clickable=false,bool visible=false) {
    if(visible && lv_obj_has_flag(root,LV_OBJ_FLAG_HIDDEN)) return nullptr;
    for(uint32_t i=0;i<lv_obj_get_child_count(root);++i) {
        auto *child=lv_obj_get_child(root,i);
        if(lv_obj_check_type(child,&lv_label_class) && !std::strcmp(lv_label_get_text(child),caption) &&
           (!clickable || lv_obj_has_flag(root,LV_OBJ_FLAG_CLICKABLE))) return root;
        if(auto *found=findButton(child,caption,clickable,visible)) return found;
    }
    return nullptr;
}
static bool findPrefix(lv_obj_t *root,const char *prefix) {
    for(uint32_t i=0;i<lv_obj_get_child_count(root);++i) {
        auto *child=lv_obj_get_child(root,i);
        if(lv_obj_check_type(child,&lv_label_class) && !std::strncmp(lv_label_get_text(child),prefix,std::strlen(prefix))) return true;
        if(findPrefix(child,prefix)) return true;
    }
    return false;
}
static void click(desktop::DesktopUi &ui,const char *caption) {
    auto *button=findButton(ui.screen(),caption,true,true);
    if(!button || lv_obj_has_flag(button,LV_OBJ_FLAG_HIDDEN)) std::printf("missing or hidden button: %s\n",caption);
    assert(button && !lv_obj_has_flag(button,LV_OBJ_FLAG_HIDDEN));
    lv_obj_send_event(button,LV_EVENT_CLICKED,nullptr);
}
struct ControlProbe:desktop::AssistantActions {
    desktop::Model &model;unsigned talks=0,stops=0,texts=0,mics=0,speakers=0,tones=0,checks=0;
    explicit ControlProbe(desktop::Model &m):model(m){}
    void talk() override{++talks;model.session.begin(desktop::TurnState::Listening);model.character.set(desktop::Expression::Listening,model.now);model.say("Listening state fixture; no microphone is connected.");}
    void text(const char *words) override{++texts;if(!model.command(words)) {model.session.begin(desktop::TurnState::Thinking);model.say("Thinking state fixture; no model request was sent.");}}
    void stop() override{++stops;model.session.stop();}
    void toggleMicrophone() override{++mics;if(model.session.microphoneEnabled) model.session.disableMicrophone();else model.session.microphoneEnabled=true;}
    void toggleSpeaker() override{++speakers;model.session.speakerMuted=!model.session.speakerMuted;}
    void setSpeakerVolume(int level) override{model.speakerVolume=level;}
    void audioTest(bool microphone) override{if(microphone) ++checks;else ++tones;}
    void setBrightness(int level) override{model.brightness=level;}
    void toggleWakeWord() override{model.wakeWord=!model.wakeWord;}
};
struct RingProbe:desktop::RingActions {
    bool active=false;
    desktop::RingView state;
    std::vector<uint8_t> pixels;
    void open(bool enabled) override {
        active=enabled;
        state=desktop::RingView{};
        if(active) {state.count=2;state.status=desktop::RingStatus::Connecting;}
    }
    unsigned selects=0;
    void select(unsigned index) override {
        assert(active && index<state.count);
        ++selects;
        state.selected=int(index);
        state.status=desktop::RingStatus::Connecting;state.pixels=nullptr;
        std::strcpy(state.name,index==0?"Front door":"Garage");
    }
    desktop::RingView view() override {return state;}
    void showFrame(const std::vector<uint8_t> &fixture) {
        constexpr unsigned width=desktop::RingView::width,height=desktop::RingView::height;
        pixels.resize(width*height*2);
        for(unsigned y=0;y<height;++y) for(unsigned x=0;x<width;++x) {
            const unsigned source=((30+y*180/height)*320+x*320/width)*2;
            std::memcpy(&pixels[(y*width+x)*2],&fixture[source],2);
        }
        state.pixels=pixels.data();++state.frame;state.status=desktop::RingStatus::Live;
    }
};
static void checks() {
    using namespace desktop;
    {
        // Battery: resting curve, filtering, plug-in step, slow climb, unplug, missing cell.
        assert(batteryPercent(3300)==0 && batteryPercent(4250)==100 && batteryPercent(3840)==50);
        assert(batteryPercent(3995)>=75 && batteryPercent(3995)<=80);
        BatteryGauge g;uint32_t at=0;
        for(int i=0;i<60;++i) g.add(at+=1000,3800+(i%2?12:-12)); // noisy 3.80 V on battery
        assert(g.snapshot().valid && g.snapshot().present && !g.snapshot().charging);
        assert(g.snapshot().millivolts>=3790 && g.snapshot().millivolts<=3810 && g.snapshot().percent==40);
        for(int i=0;i<70;++i) g.add(at+=1000,3900);                // USB arrives: +100 mV step
        assert(g.snapshot().charging);
        for(int i=0;i<70;++i) g.add(at+=1000,3800);                // pulled out: back down
        assert(!g.snapshot().charging);
        // Measured on the board while charging: about +1.2 mV a minute, with last-bit noise.
        BatteryGauge slow;at=0;
        for(int i=0;i<300;++i) slow.add(at+=1000,3960+uint32_t(i)/50+(i%3==0?2:0));
        assert(!slow.snapshot().charging);                         // five minutes: still deciding
        for(int i=300;i<480;++i) slow.add(at+=1000,3960+uint32_t(i)/50+(i%3==0?2:0));
        assert(slow.snapshot().charging && slow.trend()>0.8f && slow.trend()<1.6f);
        // On battery: falling about 2 mV a minute, with speech dips and recoveries.
        BatteryGauge drain;at=0;
        for(int i=0;i<900;++i) drain.add(at+=1000,3900-uint32_t(i)/30-((i/40)%3==0?25:0));
        assert(!drain.snapshot().charging && drain.trend()<-0.5f);
        // Flat and noisy holds the last decision rather than flickering.
        BatteryGauge flat;at=0;
        for(int i=0;i<900;++i) flat.add(at+=1000,3850+(i%7==0?3:0));
        assert(!flat.snapshot().charging);
        BatteryGauge full;at=0;for(int i=0;i<40;++i) full.add(at+=1000,4200);
        assert(full.snapshot().charging && full.snapshot().percent==100);
        BatteryGauge none;none.add(1000,150);
        assert(none.snapshot().valid && !none.snapshot().present && none.snapshot().percent==0);
    }
    Model model;model.tick(0xFFFFFF00u);model.command("set tea timer for two seconds");
    {
        Model heat;heat.now=1000;
        assert(heat.modelHeat()==ModelHeat::Offline);
        heat.network.connected=true;assert(heat.modelHeat()==ModelHeat::Unknown);
        heat.lab.received=heat.lab.available=heat.lab.ai.ok=heat.lab.ai.received=true;heat.lab.at=heat.lab.ai.at=1000;
        std::strcpy(heat.lab.ai.state,"loaded");assert(heat.modelHeat()==ModelHeat::Warm);
        std::strcpy(heat.lab.ai.state,"loading");assert(heat.modelHeat()==ModelHeat::Loading);
        std::strcpy(heat.lab.ai.state,"sleeping");assert(heat.modelHeat()==ModelHeat::Sleeping);
        std::strcpy(heat.lab.ai.state,"loaded");heat.now=100000;assert(heat.modelHeat()==ModelHeat::Unknown);
        heat.now=1000;heat.lab.ai.received=false;assert(heat.modelHeat()==ModelHeat::Unknown);
    }
    assert(model.timers.current().state==FocusTimer::Running);
    model.tick(0x000002E8u);assert(model.timers.current().remaining==1000);
    model.tick(0x000006D0u);assert(model.timers.current().state==FocusTimer::Done && model.timers.alerts);
    model.command("dismiss timer");assert(!model.timers.alerts);
    model.command("set focus timer for twenty five minutes");assert(model.timers.current().remaining==1500000);
    model.command("pause focus timer");model.tick(model.now+10000);assert(model.timers.current().remaining==1500000);
    model.command("add one minute to focus timer");assert(model.timers.current().remaining==1560000);
    model.command("set timer for 25 hours");assert(model.timers.current().remaining==1560000);
    model.command("change my focus timer to ten minutes");
    assert(model.timers.current().state==FocusTimer::Paused && model.timers.current().remaining==600000);
    model.command("take two minutes from my focus timer");
    assert(model.timers.current().remaining==480000);
    model.command("remove nine minutes from my focus timer");
    assert(model.timers.current().remaining==480000);
    model.command("show timers");assert(model.openTimers && model.timers.selected==0);
    model.wallTime=1796508000;
    model.command("set an alarm for 7:30 am");assert(model.alarm.deadline>model.wallTime);
    const auto firstAlarm=model.alarm.deadline;
    model.command("move my alarm to 8:15 a.m.");assert(model.alarm.deadline==firstAlarm+45*60);
    model.wallTime=model.alarm.deadline;
    assert(model.alarm.tick(model.wallTime));
    model.command("snooze the alarm for nine minutes");
    assert(!model.alarm.ringing && model.alarm.deadline==model.wallTime+540);
    model.command("cancel my alarm");assert(!model.alarm.deadline);
    assert(AssistantCommand::parse("booth mode").kind==AssistantCommand::Unknown);
    assert(AssistantCommand::parse("show qr code").kind==AssistantCommand::Unknown);
    assert(AssistantCommand::parse("set tea timer for 1.5 minutes").kind==AssistantCommand::Unknown);
    Session session;const auto first=session.begin(TurnState::Thinking);session.stop();
    assert(!session.accept(first,TurnState::Reply,"late"));
    const auto second=session.begin(TurnState::Thinking);assert(second!=first);
    assert(session.accept(second,TurnState::Reply,"current"));
    assert(!session.accept(second,TurnState::Speaking,"late audio"));
    auto muted=session.begin(TurnState::Thinking);session.speakerMuted=true;
    assert(!session.accept(muted,TurnState::Speaking,"silent"));
    assert(session.accept(muted,TurnState::Reply,"text still works"));
    auto disabled=session.begin(TurnState::Listening);session.disableMicrophone();
    assert(!session.current(disabled) && !session.microphoneEnabled);
    auto thinking=session.begin(TurnState::Thinking);std::string longReply(769,'x');
    assert(!session.accept(thinking,TurnState::Reply,longReply.c_str()));
    assert(!session.accept(thinking,TurnState::Listening,"invalid stage"));
    Character character;
    for(unsigned state=0;state<7;++state) {
        character.set(static_cast<Expression>(state),0xFFFFFF00);
        for(uint32_t t=0;t<104000;t+=33) {const auto p=character.sample(0xFFFFFF00+t);assert(std::isfinite(p.bob) && p.eyeOpen>=0 && p.eyeOpen<=1.01f && p.mouth>=0 && p.mouth<=1);}
    }
    {
        // Timers and the stopwatch survive a restart through a saved snapshot.
        TimerBank bank;Stopwatch watch;const int64_t epoch=1794000000;
        assert(timersPristine(bank,watch));
        assert(bank.start("tea",300,1000) && bank.start("egg",60,1000));bank.current().pause(1000);
        assert(bank.start("nap",10,1000));watch.start(1000);
        bank.tick(6000);watch.tick(6000);
        const auto saved=saveTimers(bank,watch,epoch);
        assert(!timersPristine(bank,watch) && saved.slots[1].deadline==epoch+295 && !saved.slots[2].deadline);
        // A second of countdown is not worth a flash write; a real change is.
        bank.tick(7000);watch.tick(7000);
        assert(!timersChanged(saved,saveTimers(bank,watch,epoch+1)));
        bank.choose("tea");bank.current().pause(7000);
        assert(timersChanged(saved,saveTimers(bank,watch,epoch+1)));
        // Thirty seconds off: tea lost 30 s, egg is still paused, nap ran out, the stopwatch kept counting.
        TimerBank after;Stopwatch afterWatch;
        const unsigned finished=restoreTimers(after,afterWatch,saved,epoch+30,500);
        assert(finished==1u<<3 && after.timers[3].state==FocusTimer::Done);
        assert(!std::strcmp(after.names[1],"tea") && after.timers[1].state==FocusTimer::Running && after.timers[1].remaining==265000);
        assert(after.timers[2].state==FocusTimer::Paused && after.timers[2].remaining==60000);
        assert(afterWatch.running && afterWatch.elapsed==35000);
        after.tick(1500);afterWatch.tick(1500);
        assert(after.timers[1].remaining==264000 && afterWatch.elapsed==36000 && after.timers[2].remaining==60000);
        // Saved before the clock synced: the countdown resumes from where it was written.
        TimerBank blind;Stopwatch blindWatch;
        assert(!restoreTimers(blind,blindWatch,saveTimers(bank,watch,0),epoch+30,500) || true);
        assert(blind.timers[3].state==FocusTimer::Running && blind.timers[3].remaining==4000);
        SavedTimers corrupt=saved;corrupt.magic=0;TimerBank untouched;Stopwatch untouchedWatch;
        assert(!restoreTimers(untouched,untouchedWatch,corrupt,epoch,0) && timersPristine(untouched,untouchedWatch));
    }
    uint8_t wav[46]{};petey::wav::header(wav,2);assert(petey::wav::parse(wav,sizeof(wav)).bytes==2);
    wav[24]=0;assert(!petey::wav::parse(wav,sizeof(wav)).data);
    std::puts("PASS: local timer routing/rollover, timers restored after a restart, retired commands, session cancellation/stages/mute, character bounds, WAV contract");
}
int main(int argc,char **argv) {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    if(argc>1 && (!std::strcmp(argv[1],"--validate-live") || !std::strcmp(argv[1],"--validate-live-audio"))) {
        auto load=[](const char *name){auto *f=std::fopen(name,"rb");assert(f);std::fseek(f,0,SEEK_END);const long size=std::ftell(f);assert(size>0 && size<=769024);std::rewind(f);std::vector<uint8_t> bytes(size);assert(std::fread(bytes.data(),1,bytes.size(),f)==bytes.size());std::fclose(f);return bytes;};
        auto asr=load("evidence/live-services/transcript.json");char transcript[192]{};
        assert(desktop::protocol::transcript(asr.data(),asr.size(),4201,transcript));
        assert(AssistantCommand::parse(transcript).kind==AssistantCommand::SetTimer);
        assert(AssistantCommand::parse(transcript).seconds==300);
        auto speech=load("evidence/live-services/speech.wav");assert(petey::wav::parse(speech.data(),speech.size()).bytes);
        if(!std::strcmp(argv[1],"--validate-live-audio")) {std::puts("PASS: live ASR/Piper responses accepted by firmware parsers; recognized timer routes locally; Local AI inference not covered");return 0;}
        auto local_ai=load("evidence/live-services/answer.json");char answer[769]{};
        assert(desktop::protocol::answer(local_ai.data(),local_ai.size(),4202,answer));
        std::puts("PASS: live ASR, Local AI and Piper responses accepted by the exact firmware parsers; recognized timer routes locally");return 0;
    }
    checks();flow_checks::check();game_checks::check();arcade_audio_checks::check();lv_init();auto *display=lv_display_create(800,480);
    static std::vector<uint32_t> draw(800*480);
    lv_display_set_color_format(display,LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(display,draw.data(),nullptr,draw.size()*4,LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display,flush);
    std::puts("CHECK: building native UI");
    desktop::Model model;ControlProbe controls(model);pilot_checks::CameraProbe pilot;RingProbe ring;
    desktop::DesktopUi ui;ui.begin(model,&controls,&pilot,&ring);
    std::puts("CHECK: native UI built");
    desktop::ArcadeSoundBus gameAudio;desktop::ArcadeMixer gameMixer;ui.arcade().setSound(&gameAudio);
    ui.setMotion(false); // captures show settled pages; the slide-in is checked separately below
    ui.setTextInterval(0);
    auto step=[&](uint32_t now){ui.tick(now);lv_tick_inc(33);lv_timer_handler();int16_t audio[320];gameMixer.render(gameAudio,audio,320);};
    step(250);capture("boot");ui.dismissBoot();
    std::puts("CHECK: native boot rendered");
    assert(findButton(ui.screen(),"Clock syncing"));
    assert(model.command("what time is it") && std::strstr(model.session.reply,"sync"));
    model.network={desktop::NetworkPhase::Online,true,-53,"192.0.2.17"};
    std::strcpy(model.clock,"9:41 AM");std::strcpy(model.date,"Sat, Nov 14");
    model.hour=9;model.minute=41;
    model.wakeReady=true;model.wakeWord=true;std::strcpy(model.wakePhrase,"Hey computer");
    model.audio={true,true,true};
    model.assistantConfigured=model.asrConfigured=model.ttsConfigured=true;
    model.session.microphoneEnabled=true;
    assert(model.command("what is my ip") && std::strstr(model.session.reply,"192.0.2.17"));
    assert(model.command("what time is it") && !std::strcmp(model.session.reply,"9:41 AM"));
    model.session=desktop::Session{};model.session.microphoneEnabled=true;
    desktop::labmap::fromKuma(lab_checks::fixture(),model.lab);model.lab.at=251;
    step(251);capture("home");
    // Battery gauge in the header: hidden until measured, then level, colour, charging bolt.
    assert(!findButton(ui.screen(),"78%"));
    model.battery.valid=model.battery.present=true;model.battery.millivolts=3995;model.battery.percent=78;
    step(252);assert(findButton(ui.screen(),"78%"));capture("home-battery");
    model.battery.percent=14;model.battery.millivolts=3712;step(253);assert(findButton(ui.screen(),"14%"));capture("home-battery-low");
    model.battery.charging=true;model.battery.percent=62;model.battery.millivolts=3880;step(254);capture("home-battery-charging");
    model.battery=desktop::BatterySnapshot{};model.battery.valid=true;step(255);assert(findButton(ui.screen(),"NO CELL"));
    model.battery=desktop::BatterySnapshot{};model.battery.valid=model.battery.present=true;model.battery.millivolts=3995;model.battery.percent=78;
    step(256);
    assert(findButton(ui.screen(),"Good morning, Jim.") && findButton(ui.screen(),"> SAY \"HEY COMPUTER\" OR TAP PETEY"));
    {
        const auto prior=model.lab.ai;
        model.lab.ai.received=model.lab.ai.ok=true;model.lab.ai.at=252;
        std::strcpy(model.lab.ai.state,"loaded");step(267);capture("home-ai-warm");
        assert(findButton(ui.screen(),"AI WARM / ready"));
        std::strcpy(model.lab.ai.state,"loading");step(283);capture("home-ai-loading");
        assert(findButton(ui.screen(),"AI WARMING / please wait"));
        std::strcpy(model.lab.ai.state,"sleeping");step(299);capture("home-ai-asleep");
        assert(findButton(ui.screen(),"AI ASLEEP / first reply takes longer"));
        model.lab.ai=prior;
    }
    click(ui,"Type");step(313);capture("keyboard");
    lv_textarea_set_text(ui.commandInput(),"set tea timer for five minutes");click(ui,"Send");step(346);
    assert(model.timers.find("tea")>=0 && model.timers.current().state==FocusTimer::Running);
    assert(findButton(ui.screen(),"tea   /   00:05:00   /   running"));
    click(ui,"Tools");step(350);capture("tools");
    {
        constexpr char fixture[]=R"({"v":1,"state":"live","range_nm":30,"total":5,"aircraft":[{"id":"N318SP","nm":1.5,"bearing":295,"alt_ft":900,"kind":"helicopter","course":35,"gs_kt":0},{"id":"UAL641","hex":"A1C2D3","callsign":"UAL641","nm":3.7,"bearing":32,"alt_ft":1400,"kind":"plane","course":147,"gs_kt":286,"heading":143,"heading_magnetic":false},{"id":"SWA294","nm":4.5,"bearing":165,"alt_ft":24000,"kind":"plane","course":253,"heading":251,"heading_magnetic":true},{"id":"A359DE","nm":6.1,"bearing":245,"alt_ft":null},{"id":"FDX192","nm":8.6,"bearing":122,"alt_ft":4600,"kind":"plane","course":293}]})";
        auto &feed=model.aircraft;
        assert(desktop::parseAircraft(reinterpret_cast<const uint8_t*>(fixture),sizeof(fixture)-1,351,feed));
        assert(feed.count==5 && feed.tracks[0].bearing==295 && !feed.tracks[3].hasAltitude);
        assert(feed.tracks[0].icon.kind==desktop::AircraftKind::Helicopter && feed.tracks[0].icon.course==35);
        assert(feed.tracks[1].icon.kind==desktop::AircraftKind::Plane && feed.tracks[3].icon.kind==desktop::AircraftKind::Unknown);
        assert(feed.tracks[0].groundSpeed==0 && feed.tracks[0].heading<0);
        assert(feed.tracks[1].groundSpeed==286 && feed.tracks[1].heading==143 && !feed.tracks[1].magneticHeading);
        assert(feed.tracks[2].groundSpeed<0 && feed.tracks[2].heading==251 && feed.tracks[2].magneticHeading);
        assert(feed.fresh(15350,true) && !feed.fresh(15351,true) && !feed.fresh(351,false));
        constexpr char malformed[]=R"({"v":1,"state":"live","range_nm":30,"total":1,"aircraft":[{"id":"N318SP","nm":5.1,"bearing":360}]})";
        assert(!desktop::parseAircraft(reinterpret_cast<const uint8_t*>(malformed),sizeof(malformed)-1,351,feed));
        assert(feed.count==5);
        click(ui,"Homelab");step(351);assert(ui.labCommand().visible());
        assert(model.command("Show me the planes."));step(352);
        auto *track=findButton(ui.screen(),"N318SP");
        assert(ui.aircraftOpen() && !ui.labCommand().visible() && track && !lv_obj_has_flag(track,LV_OBJ_FLAG_HIDDEN));
        assert(findButton(ui.screen(),"Auto 10 NM") && findButton(ui.screen(),"10 NM"));
        const auto altitude=findButton(ui.screen(),"900 ft");
        assert(altitude && lv_color_eq(lv_obj_get_style_text_color(lv_obj_get_child(altitude,2),LV_PART_MAIN),lv_color_hex(0xFF7373)));
        const auto nextBand=findButton(ui.screen(),"1400 ft");
        assert(nextBand && lv_color_eq(lv_obj_get_style_text_color(lv_obj_get_child(nextBand,2),LV_PART_MAIN),lv_color_hex(0xDDE96F)));
        const auto amberBand=findButton(ui.screen(),"4600 ft");
        assert(amberBand && lv_color_eq(lv_obj_get_style_text_color(lv_obj_get_child(amberBand,2),LV_PART_MAIN),lv_color_hex(0xFFB000)));
        assert(findButton(ui.screen(),"<1k") && findButton(ui.screen(),"1-<2k") && findButton(ui.screen(),"2-<5k"));
        capture("aircraft");
        auto *marker=findButton(ui.screen(),"2",true,true);
        assert(marker && lv_obj_has_flag(marker,LV_OBJ_FLAG_CLICKABLE) && !lv_obj_has_flag(marker,LV_OBJ_FLAG_HIDDEN));
        lv_obj_send_event(marker,LV_EVENT_PRESSED,nullptr);
        lv_obj_send_event(marker,LV_EVENT_CLICKED,nullptr);
        auto &selection=model.selectedAircraft;
        assert(selection.open && !std::strcmp(selection.track.address,"A1C2D3") && selection.route.state==desktop::RouteState::Loading);
        step(353);assert(findButton(ui.screen(),"Looking up the route..."));
        constexpr char route[]=R"({"v":1,"state":"ready","flight":"UA641","carrier":"United Airlines","origin":{"code":"ORD","place":"Chicago"},"destination":{"code":"LAX","place":"Los Angeles"}})";
        assert(desktop::parseAircraftRoute(reinterpret_cast<const uint8_t*>(route),sizeof(route)-1,selection.route));
        step(603);assert(findButton(ui.screen(),"UA641") && findButton(ui.screen(),"ORD") && findButton(ui.screen(),"LAX"));
        assert(findButton(ui.screen(),"Ground speed 329 mph  |  Track 147° SE") && findButton(ui.screen(),"Heading 143° true"));
        capture("aircraft-details");
        click(ui,"List");step(604);assert(!selection.open && ui.aircraftOpen());
        click(ui,"Auto 10 NM");step(605);
        assert(findButton(ui.screen(),"5 NM range") && findButton(ui.screen(),"Live | Showing 3 of 5 aircraft"));
        assert(lv_obj_has_flag(findButton(ui.screen(),"FDX192"),LV_OBJ_FLAG_HIDDEN));
        feed.at=606u-15000;click(ui,"Tools");step(606);assert(!ui.aircraftOpen());
        click(ui,"Aircraft");step(607);
        assert(findButton(ui.screen(),"Aircraft feed is stale") && lv_obj_has_flag(track,LV_OBJ_FLAG_HIDDEN));
        feed=desktop::AircraftFeed{};
        click(ui,"Tools");step(608);click(ui,"Timers & alarms");step(609);capture("timers");
        auto *cancel=findButton(ui.screen(),"Cancel timer");
        assert(cancel && !lv_obj_has_flag(lv_obj_get_parent(lv_obj_get_parent(cancel)),LV_OBJ_FLAG_HIDDEN));
        assert(model.timers.current().state==FocusTimer::Running && !ui.aircraftOpen());
        click(ui,"+ New timer");step(609);assert(findButton(ui.screen(),"New timer",false,true));
        capture("timer-editor");
        auto *editor=findButton(ui.screen(),"New timer",false,true);
        auto *keypad=lv_obj_get_child(editor,-1);
        assert(lv_obj_check_type(keypad,&lv_buttonmatrix_class));
        for(unsigned key:{10,9,8,10}) {
            lv_buttonmatrix_set_selected_button(keypad,key);
            lv_obj_send_event(keypad,LV_EVENT_VALUE_CHANGED,nullptr);
        }
        click(ui,"Save");step(609);
        assert(model.timers.current().state==FocusTimer::Running && model.timers.current().remaining==30000);
        click(ui,"Cancel timer");step(609);
        assert(model.timers.choose("tea") && model.timers.current().state==FocusTimer::Running);
        model.command("show me my cameras");step(609);step(609);
        assert(ui.camerasOpen() && ring.active && ring.state.selected==0 && findButton(ui.screen(),"Front door",false,true));
        auto *exit=findButton(ui.screen(),"Exit fullscreen",true);
        auto *viewport=lv_obj_get_parent(exit);
        auto *video=lv_obj_get_child(viewport,0);
        pilot_checks::Finger left,right;
        auto tapVideo=[&]{left.touch(260,200,true);left.touch(260,200,false);step(609);lv_obj_update_layout(ui.screen());};
        tapVideo();assert(lv_obj_has_flag(exit,LV_OBJ_FLAG_HIDDEN));
        ring.showFrame(pilot.pixels);step(609);lv_obj_update_layout(ui.screen());
        assert(lv_image_get_scale(video)==256);
        capture("ring-cameras");
        left.touch(180,200,true);right.touch(280,200,true);
        left.touch(130,200,true);right.touch(330,200,true);
        assert(lv_image_get_scale(video)==512);
        left.touch(130,200,false);right.touch(330,200,false);step(609);
        assert(lv_obj_has_flag(exit,LV_OBJ_FLAG_HIDDEN));
        tapVideo();
        assert(lv_obj_get_parent(viewport)==ui.screen() && !lv_obj_has_flag(exit,LV_OBJ_FLAG_HIDDEN));
        assert(lv_image_get_scale(video)==800 && ring.state.selected==0);
        left.touch(250,240,true);right.touch(550,240,true);
        left.touch(350,240,true);right.touch(450,240,true);
        left.touch(350,240,false);right.touch(450,240,false);step(609);
        assert(lv_obj_get_parent(viewport)==ui.screen() && lv_image_get_scale(video)==400);
        capture("ring-fullscreen");
        left.touch(350,240,true);right.touch(450,240,true);
        left.touch(300,240,true);right.touch(500,240,true);
        left.touch(300,240,false);right.touch(500,240,false);step(609);
        assert(lv_image_get_scale(video)==800);
        lv_obj_update_layout(ui.screen());
        const int oldX=lv_obj_get_x(video);
        left.touch(300,240,true);left.touch(350,240,true);left.touch(350,240,false);step(609);
        lv_obj_update_layout(ui.screen());
        assert(lv_obj_get_parent(viewport)==ui.screen() && lv_obj_get_x(video)>oldX);
        tapVideo();assert(lv_obj_has_flag(exit,LV_OBJ_FLAG_HIDDEN) && lv_image_get_scale(video)==512);
        tapVideo();click(ui,"Exit fullscreen");step(609);assert(lv_obj_has_flag(exit,LV_OBJ_FLAG_HIDDEN));
        click(ui,"Next " LV_SYMBOL_RIGHT);step(609);
        assert(ring.state.selected==1 && lv_image_get_scale(video)==256 && findButton(ui.screen(),"Garage",false,true));
        click(ui,"Tools");step(609);assert(!ui.camerasOpen() && !ring.active);
        std::puts("PASS: Ring video tap, pinch and pan in both layouts, zoom retained across layouts, reset on camera switch");
        std::puts("PASS: radar tap, speed, ground track, heading, route details, range and stale-track removal");
    }
    {
        constexpr char fixture[]=R"({"v":1,"checked":true,"total":5,"sensors":[{"name":"Springfield Soil","description":"Soil temperature and moisture probe","reading":"55 F  |  Moisture unavailable","heard":1796298458,"age":95400,"kind":"soil"},{"name":"La Crosse TX141TH-Bv2","description":"Nearby temperature and humidity sensor","reading":"51 F  |  90% humidity","heard":1796393070,"age":440,"kind":"weather"},{"name":"AcuRite 515","description":"Refrigerator or freezer thermometer","reading":"38 F","heard":1796392870,"age":640,"kind":"sensor"},{"name":"Hyundai / VDO TPMS","description":"Wireless tire-pressure sensor","reading":"34 psi","heard":1796392270,"age":1240,"kind":"sensor"},{"name":"DSC Security","description":"Home alarm radio activity","reading":"Packet received","heard":1796297970,"age":95640,"kind":"sensor"}]})";
        assert(desktop::parseRadioSensors(reinterpret_cast<const uint8_t*>(fixture),sizeof(fixture)-1,610,model.sensors));
        click(ui,"Tools");step(610);click(ui,"Local Sensors");step(611);
        assert(ui.sensorsOpen() && findButton(ui.screen(),"Springfield Soil") && findButton(ui.screen(),"55 F  |  Moisture unavailable"));
        assert(findButton(ui.screen(),"La Crosse TX141TH-Bv2") && findButton(ui.screen(),"7 min ago"));
        capture("local-sensors");
        std::puts("PASS: Local Sensors navigation, soil and temperature readings, descriptions, and last-heard age");
    }
    click(ui,"Settings");step(633);capture("settings");
    for(unsigned i=0;i<4;++i) {click(ui,LV_SYMBOL_VOLUME_MAX);step(634+i);}
    assert(model.speakerVolume==100 && findButton(ui.screen(),"Volume 100%") && lv_obj_has_state(findButton(ui.screen(),LV_SYMBOL_VOLUME_MAX),LV_STATE_DISABLED));
    for(unsigned i=0;i<10;++i) {click(ui,LV_SYMBOL_VOLUME_MID);step(640+i);}
    assert(model.speakerVolume==10 && lv_obj_has_state(findButton(ui.screen(),LV_SYMBOL_VOLUME_MID),LV_STATE_DISABLED));
    click(ui,"Expressions");step(666);step(750);capture("listening");
    for(unsigned i=0;i<144;++i) {
        const uint32_t now=1000+i*33;
        if(i==0) model.character.set(desktop::Expression::Idle,now);
        if(i==36) model.character.set(desktop::Expression::Happy,now);
        if(i==72) model.character.set(desktop::Expression::Thinking,now);
        if(i==108) model.character.set(desktop::Expression::Speaking,now);
        step(now);char name[40];std::snprintf(name,sizeof(name),"animation-%03u",i);capture(name);
    }
    // Route keyboard contents through the same bounded action path as the device.
    click(ui,"Type");step(6000);lv_textarea_set_text(ui.commandInput(),"pause tea timer");
    click(ui,"Send");step(6033);assert(model.timers.current().state==FocusTimer::Paused);
    for(unsigned i=0;i<12;++i) ui.enqueue(desktop::UiAction::Home);
    assert(!ui.enqueue(desktop::UiAction::Talk));step(6066);
    click(ui,"Talk");step(6100);assert(controls.talks==1 && model.session.state==desktop::TurnState::Listening);
    model.preview=false;capture("voice-listening");
    const auto token=model.session.generation();click(ui,"Stop");step(6133);assert(!model.session.current(token));
    click(ui,"Settings");step(6166);click(ui,"Mic on");step(6200);assert(controls.mics==1 && !model.session.microphoneEnabled);
    click(ui,"Speaker on");step(6233);assert(controls.speakers==1 && model.session.speakerMuted);
    click(ui,"Speaker check");step(6266);assert(controls.tones==1);
    click(ui,"Settings");step(6300);click(ui,"Mic check");step(6333);assert(controls.checks==1);
    assert(controls.texts==2);
    std::puts("PASS: actual LVGL 9 UI renders at 800x480; type-to-timer path; bounded UI queue");
    std::puts("PASS: Talk/Stop/mic/speaker/local audio checks dispatch to the injected assistant controller");
    pilot_checks::protocol();
    click(ui,"Gladiator");step(6400);assert(pilot.opened && !pilot.armed);
    capture("gladiator-controller");
    click(ui,"Arm mast");step(6405);assert(pilot.mast && !pilot.armed);
    {
        pilot_checks::Finger left,right;
        left.touch(124,345,true);step(6410);
        assert(!pilot.pan && !pilot.tilt && !pilot.left && !pilot.right);
        left.touch(141,326,true);step(6412);
        assert(pilot.pan>0 && pilot.tilt>0 && !pilot.left && !pilot.right);
        left.touch(141,345,true);step(6413);
        assert(pilot.pan>0 && !pilot.tilt && !pilot.left && !pilot.right);
        left.touch(124,326,true);step(6414);
        assert(!pilot.pan && pilot.tilt>0 && !pilot.left && !pilot.right);
        left.touch(141,326,false);step(6415);assert(!pilot.pan && !pilot.tilt);
        click(ui,"Arm");step(6416);assert(pilot.armed && pilot.mast);
        left.touch(124,345,true);right.touch(712,335,true);step(6417);
        left.touch(141,326,true);step(6418);
        assert(pilot.pan>0 && pilot.tilt>0 && pilot.left>0 && pilot.right>0);
        left.touch(141,326,false);step(6419);
        assert(!pilot.pan && !pilot.tilt && pilot.left>0 && pilot.right>0);
        right.touch(712,335,false);
    }
    click(ui,"Tank mode");step(6420);assert(!pilot.mast && !pilot.armed);
    click(ui,"Arm");step(6433);assert(pilot.armed);
    {
        pilot_checks::Finger left,right,stop;
        left.touch(88,331,true);right.touch(712,422,true);step(6466);
        assert(pilot.left==100 && pilot.right==-100 && pilot.power==25);
        right.touch(712,422,false);step(6499);assert(pilot.left==100 && !pilot.right);
        stop.touch(334,436,true);step(6532);assert(!pilot.armed && !pilot.left);
        left.touch(88,331,false);stop.touch(334,436,false);
    }
    click(ui,"25%");step(6565);assert(pilot.power==50);
    pilot.live=false;step(6598);assert(lv_obj_has_state(findButton(ui.screen(),"Arm"),LV_STATE_DISABLED));
    click(ui,"Exit");step(6631);assert(!pilot.opened && !pilot.armed);
    std::puts("PASS: fullscreen camera, simultaneous track touches, independent release, STOP, power, offline, exit, field ownership and stale frame");
    {
        // A real jumpbox labwatch sweep (2026-11-15) through the firmware parser.
        auto *f=std::fopen("tools/fixtures/labwatch-live.json","rb");assert(f);
        std::vector<uint8_t> body(65536);const size_t n=std::fread(body.data(),1,body.size(),f);std::fclose(f);
        static desktop::LabMap parsed,scratch;
        assert(desktop::labmap::parse(body.data(),n,parsed,7000));
        assert(parsed.total==38 && parsed.up==31 && parsed.asleep==7 && parsed.groupCount==6);
        assert(parsed.pve.ok && parsed.pve.guests==20 && parsed.pve.running==17 && parsed.pve.nodeCount==3 && parsed.pve.covered==4 && parsed.pve.missing==16);
        assert(parsed.ai.ok && !std::strcmp(parsed.ai.model,"Qwen3.6 35B") && parsed.ups.ok && parsed.kumaUp==6);
        const char bad[]=R"({"v":1,"groups":[{"name":"x"}],"hosts":[{"n":"a","g":3}]})";
        assert(!desktop::labmap::parse(reinterpret_cast<const uint8_t*>(bad),sizeof(bad)-1,scratch,0));
        assert(!desktop::labmap::parse(body.data(),n-20,scratch,0));
        model.lab=parsed;model.labSeen=-1;
        click(ui,"Homelab");step(7000);assert(ui.labCommand().visible());capture("lab-command");
        int core=-1,jelly=-1;
        for(unsigned i=0;i<parsed.hostCount;++i) {if(!std::strcmp(parsed.hosts[i].name,"AI host")) core=int(i);if(!std::strcmp(parsed.hosts[i].name,"Jellyfin")) jelly=int(i);}
        assert(core>=0 && jelly>=0);
        ui.labCommand().select(core);step(7033);assert(ui.labCommand().detail()==desktop::LabCommand::Detail::Host && findButton(ui.screen(),"Piper"));capture("lab-host");
        click(ui,"AI STACK");step(7066);assert(ui.labCommand().detail()==desktop::LabCommand::Detail::Ai);capture("lab-ai");
        click(ui,"POWER");step(7099);assert(findButton(ui.screen(),"Battery health"));capture("lab-power");
        click(ui,"PROXMOX");step(7101);assert(ui.labCommand().detail()==desktop::LabCommand::Detail::Proxmox);capture("lab-proxmox");
        click(ui,"BACKUPS");step(7103);assert(findButton(ui.screen(),"16 guests in no job:"));capture("lab-backups");
        // Jellyfin drops: Petey announces it once and the home glance flags it.
        auto &lab=model.lab;auto &h=lab.hosts[jelly];
        h.state=desktop::HostState::Down;h.checks[1].ok=false;h.checks[0].ok=false;--lab.up;++lab.down;++lab.groups[h.group].down;--lab.groups[h.group].up;
        lab.events[0]={lab.ts+60,desktop::HostState::Down,"Jellyfin","Jellyfin stopped answering"};lab.eventCount=1;
        click(ui,LV_SYMBOL_LEFT " Desk");step(7132);assert(!ui.labCommand().visible());
        assert(std::strstr(model.session.reply,"Heads up: Jellyfin stopped answering"));
        assert(model.character.expression()==desktop::Expression::Error);
        step(7165);assert(findButton(ui.screen(),"> LAB ALERT: Jellyfin DOWN"));assert(findButton(ui.screen(),"LAB / 1 DOWN"));
        capture("lab-alert");
        step(7200);assert(std::strstr(model.session.reply,"Heads up"));   // announced once, not repeated
        model.session.stop();assert(model.command("lab status") && std::strstr(model.session.reply,"Needs attention: Jellyfin") && std::strstr(model.session.reply,"16 Proxmox guests"));
        lab.available=false;click(ui,"Homelab");step(7400);assert(findButton(ui.screen(),"FEED OFFLINE / LAST KNOWN"));capture("lab-stale");
        click(ui,LV_SYMBOL_LEFT " Desk");step(7433);
        // Jim's real job after 2026-11-16: all nodes, Vote boxes excluded on purpose.
        {
            std::string doc(reinterpret_cast<const char*>(body.data()),n);
            const std::string from=R"("covered":4,"missing":16,"miss":["MatrixSynapse","Usenet","joplin-server","adguard","Jellyfin","Work-srv","AI host","CAD"],)";
            const auto at=doc.find(from);assert(at!=std::string::npos);
            doc.replace(at,from.size(),R"("covered":17,"missing":0,"miss":[],"skip":3,"skipped":["vote-code-box","vote-test-box","vote-service-"],)");
            static desktop::LabMap skipped;
            assert(desktop::labmap::parse(reinterpret_cast<const uint8_t*>(doc.data()),doc.size(),skipped,7433));
            assert(skipped.pve.covered==17 && !skipped.pve.missing && skipped.pve.skip==3 && skipped.pve.skipCount==3);
            model.lab=skipped;model.labSeen=-1;
            model.session.stop();assert(model.command("lab status") && !std::strstr(model.session.reply,"backup job"));
            click(ui,"Homelab");step(7440);click(ui,"BACKUPS");step(7445);
            assert(findButton(ui.screen(),"COVERED") && findButton(ui.screen(),"Excluded by you") && findButton(ui.screen(),"3 skipped") && findButton(ui.screen(),"vote-test-box"));
            assert(!findButton(ui.screen(),"guests in no job:"));
            capture("lab-backups-skipped");
            click(ui,LV_SYMBOL_LEFT " Desk");step(7450);
        }
        model.lab=parsed;model.lab.at=7433;click(ui,"Home");step(7466);
        std::puts("PASS: real labwatch sweep parsed (38 hosts, Proxmox nodes/guests/backups, AI, UPS, Kuma); malformed/truncated feeds rejected; Lab Command map, host/AI/power details, stale feed; one-shot lab alert, home glance, spoken lab status");
    }

    model.preview=false;model.session=desktop::Session{};
    model.character.set(desktop::Expression::Idle,8000);
    for(unsigned i=0;i<120;++i) {
        step(8000+int(31000+i*33));
        char name[40];std::snprintf(name,sizeof(name),"idle-wave-%03u",i);capture(name);
    }

    {
        using namespace desktop;
        uint32_t t=45000;
        model.session.microphoneEnabled=true;
        // Speaking: the voice trace and one-word state replace the old "Speaking..." line.
        const auto token=model.session.begin(TurnState::Thinking);
        std::strcpy(model.transcript,"how's the lab");
        assert(model.session.accept(token,TurnState::Speaking,"All clear. 31 of 38 hosts are up and 7 are asleep. The AI rig is zz."));
        model.character.set(Expression::Speaking,t);
        for(unsigned i=0;i<40;++i) step(t+=33);
        assert(findButton(ui.screen(),"Speaking"));capture("voice-speaking");
        model.session.stop();model.transcript[0]=0;model.character.set(Expression::Idle,t);step(t+=33);
        // A live speaker envelope moves the voice grill; silence closes it.
        {
            Character speaker,plain;speaker.set(Expression::Speaking,1000);plain.set(Expression::Speaking,1000);
            assert(speaker.sample(2000,0.0f).mouth<0.1f && speaker.sample(2000,1.0f).mouth>0.9f);
            // A glance holds on the touch, then hands the eyes back to the pose.
            speaker.glance(10,-4,2000);const auto looked=speaker.sample(2400,0.5f);
            assert(looked.lookX>9.5f && looked.lookY<-3.5f);
            assert(std::fabs(speaker.sample(4000,0.5f).lookX-plain.sample(4000,0.5f).lookX)<0.01f);
        }
        // A finished timer shows on Home, and Stop silences it.
        assert(model.command("set egg timer for one second"));step(t+=33);step(t+=1100);
        assert(model.timers.alerts && findButton(ui.screen(),"Your timer is ready."));
        click(ui,"Stop");step(t+=33);assert(!model.timers.alerts);
        model.command("cancel egg timer");step(t+=33);
        // Settings: brightness steps and limits, wake word switch, System vitals.
        click(ui,"Settings");step(t+=33);
        assert(model.brightness==defaultBrightness && findButton(ui.screen(),"Brightness 80%"));
        click(ui,LV_SYMBOL_PLUS);step(t+=33);click(ui,LV_SYMBOL_PLUS);step(t+=33);
        assert(model.brightness==100 && lv_obj_has_state(findButton(ui.screen(),LV_SYMBOL_PLUS),LV_STATE_DISABLED));
        for(unsigned i=0;i<10;++i) {click(ui,LV_SYMBOL_MINUS);step(t+=33);}
        assert(model.brightness==minBrightness && lv_obj_has_state(findButton(ui.screen(),LV_SYMBOL_MINUS),LV_STATE_DISABLED));
        for(unsigned i=0;i<6;++i) {click(ui,LV_SYMBOL_PLUS);step(t+=33);}
        assert(model.brightness==defaultBrightness);
        click(ui,"Wake word on");step(t+=33);assert(!model.wakeWord && findButton(ui.screen(),"Wake word off"));
        click(ui,"Wake word off");step(t+=33);assert(model.wakeWord);
        model.speakerVolume=80;step(t+=33);
        capture("settings");
        // P4 Core: a minute of plausible vitals through the real panel.
        auto &v=model.vitals;v.valid=true;v.revision=302;v.renderTenths=31;v.uiTenths=6;v.tempTenths=478;
        v.internalFree=268u*1024;v.internalTotal=590u*1024;v.internalLow=201u*1024;v.psramFree=30100u*1024;v.psramTotal=32768u*1024;
        for(unsigned i=0;i<60;++i) {
            v.uptime=7890+i;v.fps=uint16_t(i==41?52:58+(i*7)%3);v.load[0]=uint8_t(22+(i*5)%13+(i==41?30:0));v.load[1]=uint8_t(34+(i*11)%19);
            step(t+=33);
        }
        model.voiceLevel=96;
        click(ui,"System vitals");step(t+=33);assert(ui.systemPanel().visible());step(t+=300);
        assert(findButton(ui.screen(),"60 fps") && findButton(ui.screen(),"47.8 C") && findButton(ui.screen(),"Wake word \"Hey computer\" listening"));
        capture("system");
        click(ui,LV_SYMBOL_LEFT " Back");step(t+=33);assert(!ui.systemPanel().visible());
        model.voiceLevel=0;
        // Nap: three idle minutes put Petey to sleep with the clock up; activity wakes him.
        click(ui,"Home");step(t+=33);assert(!ui.napping() && !model.napping);
        assert(model.command("resume tea timer",false));
        model.lab.at=t+DesktopUi::napAfterMs;
        step(t+=DesktopUi::napAfterMs);assert(ui.napping() && model.napping && model.character.expression()==Expression::Sleepy);
        for(unsigned i=0;i<30;++i) step(t+=66);
        assert(findButton(ui.screen(),"LAB 31/38 ONLINE  /  ALL CLEAR") && findPrefix(ui.screen(),"TIMER tea  00:01:"));
        capture("nap");
        ui.enqueue(UiAction::Home);step(t+=33);
        assert(!ui.napping() && !model.napping && model.character.expression()==Expression::Happy);
        // "Nap now" works at once, and a lab alert wakes him.
        click(ui,"Settings");step(t+=33);click(ui,"Nap now");step(t+=33);step(t+=33);assert(ui.napping());
        step(t+=2000);assert(ui.napping());
        ++model.labAlertSeq;step(t+=33);assert(!ui.napping());
        // Page change eases in from the right, then settles exactly in place.
        ui.setMotion(true);click(ui,"Tools");step(t+=33);
        auto *toolsPage=lv_obj_get_parent(findButton(ui.screen(),"Aircraft"));
        assert(lv_obj_get_style_translate_x(toolsPage,LV_PART_MAIN)>0);
        for(unsigned i=0;i<10;++i) step(t+=33);
        assert(lv_obj_get_style_translate_x(toolsPage,LV_PART_MAIN)==0);
        ui.setMotion(false);click(ui,"Home");step(t+=33);
        model.session=Session{};model.session.microphoneEnabled=true;model.character.set(Expression::Idle,t);
        std::puts("PASS: speaking trace and live voice grill, touch glance, timer alarm + Stop, brightness limits, wake word switch, P4 Core vitals panel, nap/wake rules, page slide-in");
    }

    // Bunker Arcade: launch each game through its menu card and drive the same
    // handlers the touch events call.
    {
        using Game=desktop::Arcade::Game;
        auto &arcade=ui.arcade();uint32_t t=60000;
        click(ui,"Arcade");step(t+=33);capture("arcade");
        click(ui,"Meteor Storm");step(t+=33);assert(arcade.playing() && arcade.game()==Game::Meteor);
        step(t+=1000);const auto beforePause=arcade.meteor().last;
        click(ui,"Pause");assert(arcade.paused());step(t+=33);
        for(unsigned i=0;i<200;++i) step(t+=33);
        assert(arcade.meteor().last==beforePause);capture("arcade-paused");
        click(ui,"Resume");step(t+=33);assert(!arcade.paused());
        assert(uint32_t(arcade.meteor().last-beforePause)<150);
        for(unsigned i=0;i<150;++i) step(t+=33);
        for(int hits=0,i=0;i<desktop::games::MeteorGame::maxMeteors && hits<2;++i)
            if(arcade.meteor().meteors[i].live) {arcade.meteor().meteors[i].hp=1;arcade.tapMeteor(i);++hits;}
        assert(arcade.meteor().score>0);step(t+=33);step(t+=33);step(t+=33);capture("meteor");
        for(unsigned i=0;i<4000 && !arcade.meteor().over;++i) step(t+=33);
        assert(arcade.meteor().over);step(t+=33);capture("meteor-over");
        assert(arcade.best(Game::Meteor)==arcade.meteor().score);
        click(ui,"Menu");step(t+=33);assert(!arcade.playing() && !gameAudio.active.load());
        click(ui,"Scrap Merge");step(t+=33);assert(arcade.game()==Game::Merge);
        arcade.swipe(desktop::games::Direction::Left);arcade.swipe(desktop::games::Direction::Up);
        const auto preUndo=arcade.merge();arcade.swipe(desktop::games::Direction::Right);arcade.undoMerge();
        assert(!std::memcmp(arcade.merge().cell,preUndo.cell,sizeof(preUndo.cell)) && arcade.merge().score==preUndo.score);
        const desktop::games::Direction dirs[]={desktop::games::Direction::Left,desktop::games::Direction::Down,desktop::games::Direction::Right,desktop::games::Direction::Down};
        for(unsigned i=0;i<60;++i) {arcade.swipe(dirs[i%4]);step(t+=33);}
        assert(arcade.merge().score>0);step(t+=400);capture("merge");
        click(ui,LV_SYMBOL_LEFT " Exit");step(t+=33);
        click(ui,"Mutant Match");step(t+=33);assert(arcade.game()==Game::Match);
        arcade.peek();arcade.tapCard(0);assert(arcade.match().first<0 && !arcade.match().moves);
        for(unsigned i=0;i<40;++i) step(t+=33);
        assert(!arcade.match().moves);
        {
            auto &g=arcade.match();int seen[8][2];for(auto &s:seen) s[0]=s[1]=-1;
            for(int i=0;i<16;++i) (seen[g.face[i]][0]<0?seen[g.face[i]][0]:seen[g.face[i]][1])=i;
            for(int f=0;f<3;++f) {arcade.tapCard(seen[f][0]);arcade.tapCard(seen[f][1]);step(t+=33);}
            arcade.tapCard(seen[3][0]);arcade.tapCard(seen[4][0]);step(t+=33);capture("match");
            for(int f=3;f<8;++f) {arcade.tapCard(seen[f][0]);arcade.tapCard(seen[f][1]);step(t+=33);}
            assert(g.over && g.moves==9);
            for(unsigned i=0;i<25;++i) step(t+=33);
            assert(arcade.best(Game::Match)==9);capture("match-over");
        }
        click(ui,"Menu");step(t+=33);
        click(ui,"Quick Draw");step(t+=33);assert(arcade.game()==Game::Duel && arcade.duel().cpu);
        arcade.tapDuel(0);step(t+=33);
        for(unsigned i=0;i<200 && arcade.duel().phase!=desktop::games::DuelGame::Phase::Draw;++i) step(t+=33);
        assert(arcade.duel().phase==desktop::games::DuelGame::Phase::Draw);
        arcade.tapDuel(0);step(t+=33);assert(arcade.duel().score[0]==1);capture("duel");
        click(ui,LV_SYMBOL_LEFT " Exit");step(t+=33);assert(!arcade.playing());
        click(ui,"Neon Drift");step(t+=33);assert(arcade.game()==Game::Drift);
        for(int i=0;i<90;++i){arcade.aim(190,160);step(t+=33);}
        capture("drift");assert(arcade.drift().distance>0 && model.wakeHold && gameAudio.active.load() && gameAudio.engine.load()>0);
        {
            pilot_checks::Finger turbo,steer;
            turbo.touch(700,418,true);assert(arcade.drift().boost);
            steer.touch(120,300,true);assert(arcade.drift().target==-1 && arcade.drift().boost);
            steer.touch(400,300,true);assert(arcade.drift().target==0);
            turbo.touch(700,418,false);assert(!arcade.drift().boost);
            steer.touch(400,300,false);
        }
        click(ui,"Pause");assert(!gameAudio.active.load());const float frozen=arcade.drift().distance;
        for(int i=0;i<20;++i)step(t+=33);
        assert(arcade.drift().distance==frozen);arcade.aim(0,100);assert(arcade.drift().target>-.5f);
        click(ui,"Resume");step(t+=33);assert(arcade.drift().distance>frozen && gameAudio.active.load());
        arcade.drift().over=true;step(t+=33);assert(arcade.best(Game::Drift)==arcade.drift().score);
        click(ui,"Play again");step(t+=33);assert(!arcade.drift().over && arcade.drift().hull==3);
        click(ui,LV_SYMBOL_LEFT " Exit");step(t+=33);
        click(ui,"Reactor Break");step(t+=33);assert(arcade.game()==Game::Reactor && arcade.reactor().ready);
        {
            pilot_checks::Finger finger;
            finger.touch(700,360,true);step(t+=33);assert(!arcade.reactor().ready && arcade.reactor().target==350);
            finger.touch(100,360,true);step(t+=33);assert(arcade.reactor().target==50);
            finger.touch(100,360,false);
        }
        arcade.reactor().power(1);for(int i=0;i<30;++i)step(t+=33);capture("reactor");
        click(ui,LV_SYMBOL_LEFT " Exit");step(t+=33);
        click(ui,"Swarm Protocol");step(t+=33);assert(arcade.game()==Game::Swarm);
        for(int i=0;i<160;++i){arcade.aim(200+80*std::sin(i*.03f),100+45*std::cos(i*.03f));step(t+=33);}
        capture("swarm");arcade.swarm().kills=arcade.swarm().nextLevel;step(t+=33);
        assert(arcade.swarm().choosing);capture("swarm-upgrade");
        const float survived=arcade.swarm().elapsed;step(t+=1000);assert(arcade.swarm().elapsed==survived);
        click(ui,"RAPID FIRE\nShoot faster");assert(!arcade.swarm().choosing && arcade.swarm().rate==1);
        step(t+=33);arcade.swarm().over=true;step(t+=33);
        assert(arcade.best(Game::Swarm)==arcade.swarm().score);
        click(ui,"Menu");step(t+=33);assert(!arcade.playing() && !gameAudio.active.load());
        click(ui,"Home");step(t+=33);
        std::puts("PASS: seven-game Arcade menu, original games, Drift pause/restart/record, Reactor full-screen finger drag, Swarm upgrades/frozen choice/record");
    }
    {
        using AssistantCommand::parse;
        assert(parse("tune to ninety eight point seven").radioKhz==98700);
        assert(parse("listen to 162.550 MHz").radioKhz==162550);
        assert(parse("tune to one oh one point one").radioKhz==101100);
        const auto scheduled=parse("play WFMT at 7:30 am every day");
        assert(scheduled.kind==AssistantCommand::RadioSchedule && scheduled.radioKhz==98700 && scheduled.seconds==450 && scheduled.daily);
        assert(parse("schedule radio at 07:30").seconds==450 && parse("schedule radio at 19:30").seconds==1170);
        assert(parse("play 200 MHz").kind==AssistantCommand::Unknown);
        assert(parse("set an alarm at 7:30 am").kind==AssistantCommand::SetAlarm);

        constexpr int64_t wall=1796508000;
        const auto channel=desktop::radioChannel(98700);
        desktop::Radio schedule;
        assert(schedule.schedule(wall,450,15,true,channel));
        const auto due=schedule.prefs.schedules[0].next;
        assert(!schedule.tick(100,due,false));
        assert(schedule.tick(200,due+20,true));
        assert(schedule.active && schedule.prefs.current==channel && schedule.prefs.schedules[0].next>due);
        assert(!schedule.tick(900201,due+921,true) && !schedule.active);
        assert(schedule.schedule(wall,420,30,false,channel));
        const auto missed=schedule.prefs.schedules[1].next;
        assert(!schedule.tick(10,missed+91,true) && !schedule.prefs.schedules[1].next);

        desktop::Model receiver;
        desktop::DesktopUi tuner;
        lv_obj_clean(lv_screen_active());
        RingProbe ring;
        tuner.begin(receiver,nullptr,nullptr,&ring);tuner.setMotion(false);tuner.dismissBoot();
        receiver.wallTime=wall;
        click(tuner,"Radio");tuner.tick(50000);
        click(tuner,"WFMT   98.7 MHz");tuner.tick(50010);
        assert(receiver.radio.active && receiver.radio.prefs.current==channel);
        click(tuner,"Save");tuner.tick(50020);assert(receiver.radio.favorite(channel)==0);
        click(tuner,"Favorites");tuner.tick(50030);
        click(tuner,"Schedule");tuner.tick(50040);
        click(tuner,"Schedule this station");tuner.tick(50050);
        const char *keys[]={"0","7",":","3","0"};
        const char *entries[]={"0","07","07:","07:3","07:30"};
        for(unsigned i=0;i<std::size(keys);++i) {
            click(tuner,keys[i]);tuner.tick(receiver.now+10);
            assert(findButton(tuner.screen(),entries[i],false,true));
        }
        click(tuner,"Apply");tuner.tick(receiver.now+10);
        assert(receiver.radio.prefs.schedules[0].next>wall && receiver.radio.prefs.schedules[0].minute==450);
        click(tuner,"Stations");tuner.tick(50200);
        receiver.radio.status=desktop::RadioStatus::Playing;
        for(unsigned i=0;i<45;++i) {
            for(unsigned j=0;j<desktop::RadioSignal::bins;++j)
                receiver.radio.signal.levels[j]=uint8_t(34+(i*47+j*19)%24+160/(1+std::abs(32-int(j))));
            receiver.radio.signal.serial=i+1;tuner.tick(50400+i*180);
        }
        capture("radio");
        assert(tuner.radioOpen() && receiver.radio.active);
        click(tuner,"Home");tuner.tick(receiver.now+30);
        assert(!tuner.radioOpen() && !receiver.radio.active);
        std::puts("PASS: radio voice grammar, scheduled starts and expiry, touchscreen tuner, favorites, daily schedules and live spectrum layout");
        // Ring ends Live View on its own: Petey reconnects, or rotates through the cameras.
        using desktop::RingStatus;
        std::vector<uint8_t> fixture(320*240*2,0x5a);
        uint32_t t=receiver.now+100;
        auto need=[&](int line,bool ok){if(!ok){std::printf("FAIL ring keepalive line %d: status %d selected %d selects %u\n",line,int(ring.state.status),ring.state.selected,ring.selects);std::fflush(stdout);std::exit(1);}};
        auto tick=[&](uint32_t dt){tuner.tick(t+=dt);lv_tick_inc(33);lv_timer_handler();};
        tuner.setTextInterval(0);
        click(tuner,"Cameras");tick(33);tick(33);
        need(__LINE__,tuner.camerasOpen() && ring.state.selected==0 && findButton(tuner.screen(),"Mode: Stay live",true,true));
        ring.showFrame(fixture);tick(33);
        tick(60000);need(__LINE__,ring.state.selected==0 && ring.selects==1); // Stay live never switches
        ring.state.status=RingStatus::Ended;tick(33);
        need(__LINE__,findButton(tuner.screen(),"Live View ended. Reconnecting...",false,true));
        tick(1500);need(__LINE__,ring.selects==1);
        tick(600);need(__LINE__,ring.selects==2 && ring.state.selected==0 && ring.state.status==RingStatus::Connecting);
        ring.state.status=RingStatus::Unavailable;tick(33);tick(14000);need(__LINE__,ring.selects==2);
        tick(1100);need(__LINE__,ring.selects==3 && ring.state.selected==0);
        // Fullscreen swipes: left for the next camera, right for the previous one.
        ring.showFrame(fixture);tick(33);
        pilot_checks::Finger swipe;
        auto drag=[&](int x0,int y0,int x1,int y1){swipe.touch(x0,y0,true);swipe.touch((x0+x1)/2,(y0+y1)/2,true);swipe.touch(x1,y1,true);swipe.touch(x1,y1,false);tick(33);tick(33);};
        drag(260,200,260,200);
        auto *exitButton=findButton(tuner.screen(),"Exit fullscreen",true,true);
        need(__LINE__,exitButton!=nullptr);
        drag(600,240,300,250);
        need(__LINE__,ring.state.selected==1 && findButton(tuner.screen(),"Garage",false,true));
        need(__LINE__,findButton(tuner.screen(),"Exit fullscreen",true,true)!=nullptr); // still fullscreen
        drag(300,240,420,300); // too short and too steep: no change
        need(__LINE__,ring.state.selected==1);
        drag(200,240,600,230); // works while the camera is still opening
        need(__LINE__,ring.state.selected==0 && findButton(tuner.screen(),"Front door",false,true));
        ring.showFrame(fixture);tick(33);
        click(tuner,"Exit fullscreen");tick(33);
        need(__LINE__,!findButton(tuner.screen(),"Exit fullscreen",true,true));
        const unsigned beforeModes=ring.selects;
        ring.state.status=RingStatus::Connecting;tick(33);ring.showFrame(fixture);tick(33);
        need(__LINE__,ring.selects==beforeModes);
        click(tuner,"Mode: Stay live");tick(33);
        need(__LINE__,findButton(tuner.screen(),"Mode: Rotate 30 s",true,true));
        ring.showFrame(fixture);tick(33);
        tick(29000);need(__LINE__,ring.state.selected==0);
        tick(1100);need(__LINE__,ring.state.selected==1 && findButton(tuner.screen(),"Garage",false,true));
        tick(20100);need(__LINE__,ring.state.selected==0); // a camera that never opens is skipped
        ring.showFrame(fixture);tick(33);ring.state.status=RingStatus::Ended;tick(33);tick(2100);
        need(__LINE__,ring.state.selected==1); // an ended call moves on in Rotate mode
        click(tuner,"Home");tick(33);need(__LINE__,!ring.active);
        std::puts("PASS: Ring Live View reconnects after Ring ends it; Rotate mode cycles every 30 s and skips a stuck camera; swipe changes camera in fullscreen");
    }
    lv_deinit();return 0;
}
