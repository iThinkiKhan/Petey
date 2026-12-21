#include "core/GladiatorProtocol.h"
#include "core/Mjpeg.h"
#include "core/CameraJpeg.h"
#include "ui/Ui.h"
#include "core/TouchPacket.h"
#include "core/Wav.h"
#include "core/BridgeProtocol.h"
#include "core/Telemetry.h"
#include "core/AssistantCommand.h"
#include "core/SpeechLibrary.h"
#include "Board.h"
#include "core/Utc.h"
#include "core/OtaPolicy.h"
#include "core/EventPolicy.h"
#include "core/PersistentState.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace petey;
static int passed=0,failed=0;
static void check(bool yes,const char *name) {std::printf("%s %s\n",yes?"PASS":"FAIL",name);yes?++passed:++failed;}
static lv_color_t framebuffer[320*480],drawbuffer[320*480],drawbuffer2[320*480];
// Direct mode hands over the whole frame with the area that changed in it;
// full refresh hands over the whole frame for the whole screen.
static void flush(lv_disp_drv_t *driver,const lv_area_t *area,lv_color_t *pixels) {
    const int width=lv_disp_get_hor_res(lv_disp_get_default());
    for(int y=area->y1;y<=area->y2;++y) for(int x=area->x1;x<=area->x2;++x) framebuffer[y*width+x]=pixels[y*width+x];
    lv_disp_flush_ready(driver);
}
static void capture(const char *name) {
    lv_tick_inc(100);lv_timer_handler();lv_refr_now(nullptr);
    char path[200];std::snprintf(path,sizeof(path),"evidence/%s.ppm",name);FILE *file=std::fopen(path,"wb");
    const int width=lv_disp_get_hor_res(lv_disp_get_default()),height=lv_disp_get_ver_res(lv_disp_get_default());
    if(!file) std::exit(2);std::fprintf(file,"P6\n%d %d\n255\n",width,height);
    for(int i=0;i<width*height;++i) {uint32_t rgb=lv_color_to32(framebuffer[i]);uint8_t bytes[]={uint8_t(rgb>>16),uint8_t(rgb>>8),uint8_t(rgb)};std::fwrite(bytes,1,3,file);}
    std::fclose(file);
}
// Partial redraws must leave the same picture as a full repaint. Anything that
// changes on screen without invalidating its area shows up here, which on the
// board would be a stale patch left behind.
static bool matchesFullRepaint(const char *what) {
    lv_refr_now(nullptr);
    static lv_color_t before[320*480];
    const int w=lv_disp_get_hor_res(nullptr),h=lv_disp_get_ver_res(nullptr);
    std::memcpy(before,framebuffer,sizeof(lv_color_t)*w*h);
    lv_obj_invalidate(lv_scr_act());lv_refr_now(nullptr);
    int x1=w,y1=h,x2=-1,y2=-1;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) if(before[y*w+x].full!=framebuffer[y*w+x].full) {
        x1=std::min(x1,x);y1=std::min(y1,y);x2=std::max(x2,x);y2=std::max(y2,y);
    }
    if(x2>=0) std::printf("  %s: stale pixels in %d,%d-%d,%d\n",what,x1,y1,x2,y2);
    return x2<0;
}
static Action lastAction{ActionType::Pet};static unsigned actionCount=0;
static void action(void*,Action a) {lastAction=a;++actionCount;}
static lv_obj_t *findText(lv_obj_t *o,const char *text) {
    if(lv_obj_check_type(o,&lv_label_class) && !std::strcmp(lv_label_get_text(o),text)) return o;
    for(unsigned i=0;i<lv_obj_get_child_cnt(o);++i) if(auto *found=findText(lv_obj_get_child(o,i),text)) return found;
    return nullptr;
}
static void click(const char *text) {
    auto *l=findText(lv_scr_act(),text);check(l!=nullptr,text);if(l) lv_event_send(lv_obj_get_parent(l),LV_EVENT_CLICKED,nullptr);
}
static lv_disp_draw_buf_t buffer;static lv_disp_drv_t driver;
// The board's two geometries (Display.cpp): portrait draws what changed into
// two alternating frames; landscape draws what changed into one logical
// 480x320 frame. Areas pending from the old geometry are dropped, as there.
static void wideDisplay(bool wide) {
    lv_disp_draw_buf_init(&buffer,drawbuffer,wide?nullptr:drawbuffer2,320*480);
    driver.direct_mode=1;driver.full_refresh=0;driver.hor_res=wide?480:320;driver.ver_res=wide?320:480;
    lv_disp_drv_update(lv_disp_get_default(),&driver);_lv_inv_area(lv_disp_get_default(),nullptr);lv_obj_invalidate(lv_scr_act());
}
#include "experience_checks.h"
#include "desk_checks.h"
#include "badge_review.h" // Badge layout checks follow the active seasonal geometry.
#include "interaction_checks.h"
int main() {
    if(config::eventOnly) {
        lv_init();lv_disp_draw_buf_init(&buffer,drawbuffer,drawbuffer2,320*480);
        lv_disp_drv_init(&driver);driver.hor_res=320;driver.ver_res=480;driver.draw_buf=&buffer;
        driver.flush_cb=flush;driver.direct_mode=1;lv_disp_drv_register(&driver);
        Model worn;applyEventBuild(worn.settings);worn.now=1000;worn.lastInput=worn.now;
        Ui ui;ui.begin(worn,nullptr,action);capture("event-home");
        check(worn.settings.mode==Mode::Badge && usesEventNetwork(worn.settings),"event image opens the public identity");
        click("Explore");check(lastAction.type==ActionType::Navigate&&lastAction.value==int(Page::Gladiator),"Explore opens the robot display");
        uint8_t frameBuffer[8];unsigned parsedFrames=0;
        Mjpeg mjpeg(frameBuffer,sizeof(frameBuffer),[](void *p,const uint8_t*,size_t n){if(n==4)++*static_cast<unsigned*>(p);},&parsedFrames);
        const std::string part="--frame\r\nContent-Type: image/jpeg\r\nContent-Length: 4\r\n\r\n"+std::string("\xff\xd8\xff\xd9",4)+"\r\n";
        for(auto c:part)mjpeg.feed(reinterpret_cast<const uint8_t*>(&c),1);
        check(parsedFrames==1,"camera multipart works across arbitrary TCP splits");
        const std::string tooBig="--frame\r\nContent-Length: 9\r\n\r\n123456789\r\n";
        mjpeg.feed(reinterpret_cast<const uint8_t*>(tooBig.data()),tooBig.size());mjpeg.feed(reinterpret_cast<const uint8_t*>(part.data()),part.size());
        check(parsedFrames==2&&mjpeg.errors==1,"oversize camera frame is skipped and next boundary recovers");
        mjpeg.reset();mjpeg.feed(reinterpret_cast<const uint8_t*>(part.data()),part.size()-3);check(parsedFrames==2,"truncated JPEG is never displayed");
        mjpeg.reset();mjpeg.feed(reinterpret_cast<const uint8_t*>(part.data()),part.size());check(parsedFrames==3,"camera reconnect resets partial frame");
        GladiatorState g;const char *live=R"({"schema":1,"fresh":true,"mode":"greeting","state":"SAFE","battery":"OK","nearestMm":850,"present":true,"volts":12.1})";
        check(parseGladiator(live,strlen(live),g,1000)&&g.rangeValid&&g.nearestMm==850,"real robot visual snapshot parses");
        check(gladiatorFresh(g,true,2499)&&!gladiatorFresh(g,true,2500)&&!gladiatorFresh(g,false,1000),"robot display expires at 1500ms and on Wi-Fi loss");
        check(gladiatorAddress("172.20.0.123")&&!gladiatorAddress("8.8.8.8")&&!gladiatorAddress("127.0.0.1")&&!gladiatorAddress("172.20.0.1/path")&&!gladiatorAddress("172.20.0.256"),"event feed accepts private IPv4 only");
        const char *empty=R"({"schema":1,"fresh":true,"mode":"ready","state":"SAFE","battery":"OK","nearestMm":null,"present":null,"volts":null})";
        GladiatorState cameraState;
        const char *cameraLive=R"({"schema":1,"fresh":true,"mode":"ready","state":"SAFE","battery":"OK","cameraIp":"172.20.0.111","streamUrl":"http://evil.example"})";
        check(parseGladiator(cameraLive,strlen(cameraLive),cameraState,1000)&&!strcmp(cameraState.cameraIp,"172.20.0.111"),"camera uses validated LAN IP, never arbitrary stream URL");
        GladiatorState unavailable;check(parseGladiator(empty,strlen(empty),unavailable,1000)&&!unavailable.rangeValid&&!unavailable.presenceValid&&!unavailable.voltsValid,"missing sensors stay unknown");
        const char *stale=R"({"schema":1,"fresh":false,"mode":"greeting","state":"SAFE","battery":"OK","nearestMm":25,"present":true,"volts":12})";
        check(parseGladiator(stale,strlen(stale),unavailable,1000)&&!unavailable.rangeValid&&!unavailable.presenceValid&&!strcmp(unavailable.mode,"offline"),"offline controller suppresses old readings");
        check(!parseGladiator("{}",2,unavailable,1000)&&!parseGladiator(live,1537,unavailable,1000),"malformed and oversized robot snapshots rejected");
        JsonDocument gridDoc;deserializeJson(gridDoc,live);gridDoc["grid"]["fresh"]=true;gridDoc["grid"]["ageMs"]=100;gridDoc["grid"]["order"]="sensor-native";
        auto zones=gridDoc["grid"]["mm"].to<JsonArray>();for(unsigned i=0;i<64;++i)zones.add(i<3?0:300+unsigned((i*131)%3300));
        zones[0]=nullptr;zones[1]=4000;zones[2]=-1;std::string gridBody;serializeJson(gridDoc,gridBody);
        check(parseGladiator(gridBody.data(),gridBody.size(),g,1000)&&g.gridValid&&g.zones[0]==0&&g.zones[1]==0&&g.zones[2]==0&&g.zones[3]==693,"crowd grid preserves 64 real zones and rejects invalid/no-return cells");
        check(gladiatorGridFresh(g,true,1500)&&!gladiatorGridFresh(g,true,2500)&&!gladiatorGridFresh(g,false,1000),"crowd grid ages independently and stops on disconnect");
        gridDoc["grid"]["ageMs"]=2500;gridBody.clear();serializeJson(gridDoc,gridBody);GladiatorState badGrid;
        check(parseGladiator(gridBody.data(),gridBody.size(),badGrid,1000)&&!badGrid.gridValid,"old grid cannot become fresh when HTTP is received");
        gridDoc["grid"]["ageMs"]=100;zones.remove(63);gridBody.clear();serializeJson(gridDoc,gridBody);
        check(parseGladiator(gridBody.data(),gridBody.size(),badGrid,1000)&&!badGrid.gridValid,"short grid does not invent missing cells");
        worn.page=Page::Gladiator;worn.network.connected=true;worn.network.gladiator=g;ui.update();capture("event-gladiator-live");
        check(findText(lv_scr_act(),"Gladiator sees company!")&&findText(lv_scr_act(),"LASER RANGE  /  0.85 m"),"live robot page renders measured range");
        worn.now=2600;ui.update();capture("event-gladiator-stale");
        check(findText(lv_scr_act(),"LASER RANGE  /  waiting for sensor")!=nullptr,"stale robot page removes measured range");
        worn.now=1000;worn.page=Page::Gladiator;ui.update();click("Camera");check(lastAction.value==int(Page::Camera),"Camera button opens dedicated viewer");
        std::vector<uint8_t> jpeg;FILE *jf=fopen("tools/fixtures/camera-test.jpg","rb");if(jf){int v;while((v=fgetc(jf))!=EOF)jpeg.push_back(uint8_t(v));fclose(jf);}
        std::vector<uint16_t> decoded(320*240);std::vector<uint8_t> jpegWork(32768);
        const bool decodedOk=decodeCameraJpeg(jpeg.data(),jpeg.size(),jpegWork.data(),jpegWork.size(),decoded.data());
        check(decodedOk,"production JPEG decoder accepts real baseline QVGA JPEG");
        const uint16_t red=decoded[120*320+40];const uint16_t native=uint16_t((red>>8)|(red<<8));
        check((native&0xf800)>0xe000&&(native&0x7e0)<0x100,"camera RGB565 matches panel byte order");
        check(!decodeCameraJpeg(reinterpret_cast<const uint8_t*>("broken"),6,jpegWork.data(),jpegWork.size(),decoded.data()),"invalid JPEG cannot publish a frame");
        worn.page=Page::Camera;worn.camera.pixels=decoded.data();worn.camera.at=1000;worn.camera.sequence=1;worn.camera.available=true;
        ui.update();capture("event-camera-test");check(findText(lv_scr_act(),"Gladiator's view")!=nullptr,"camera page displays decoded frame");
        worn.now=1600;ui.update();capture("event-camera-stale");check(findText(lv_scr_act(),"Gladiator's view")==nullptr,"camera hides frozen video after 600ms");
        snprintf(worn.network.gladiator.cameraIp,sizeof(worn.network.gladiator.cameraIp),"172.20.0.111");worn.camera.http=503;worn.now+=100;ui.update();
        check(findText(lv_scr_act(),"Camera busy / close other viewer")!=nullptr,"camera explains single-viewer contention");
        worn.camera.http=-1;worn.now+=100;ui.update();check(findText(lv_scr_act(),"Camera not reachable on Opal")!=nullptr,"camera connection failure is actionable in the field");
        click("LiDAR");check(lastAction.value==int(Page::Gladiator),"LiDAR remains one tap away");
        worn.now=1000;worn.page=Page::Settings;ui.update();capture("event-settings");
        check(findText(lv_scr_act(),"EVENT LOCKED") && !findText(lv_scr_act(),"Desk Mode"),"event settings cannot expose Desk");
        worn.network.connected=true;ui.update();
        check(findText(lv_scr_act(),"Wi-Fi: online")!=nullptr,"event connection status refreshes when Wi-Fi joins");
        worn.settings.badgeListen=true;worn.hardware.power={true,true,false,false,10,3500};ui.update();capture("event-low-battery");
        check(findText(lv_scr_act(),"BOO: paused")!=nullptr,"critical battery explains paused BOO listening");
        worn.page=Page::Home;ui.update();
        check(!findText(lv_scr_act(),"SAY BOO!"),"low battery removes the invitation to a paused microphone");
        worn.page=Page::Website;ui.update();capture("event-connect");
        std::printf("EVENT RESULT %d passed / %d failed.\n",passed,failed);return failed?1:0;
    }
    experienceCoreChecks();
    interactionChecks();
    deskCoreChecks();
    Settings eventSettings;
    check(!usesEventNetwork(eventSettings),"Desk retains its chosen home profile");
    eventSettings.mode=Mode::Badge;
    check(usesEventNetwork(eventSettings) && !eventSettings.eventNetwork,"Badge always selects event Wi-Fi without changing the saved Desk choice");
    eventSettings.mode=Mode::Desk;eventSettings.eventNetwork=true;
    check(usesEventNetwork(eventSettings),"Desk can explicitly use event Wi-Fi");
    check(privateServicesAllowed(false,false) && !privateServicesAllowed(true,false) &&
          !privateServicesAllowed(false,true) && !privateServicesAllowed(true,true),
          "private HTTP is permitted only for Desk on its private profile");
    check(!eventCredentialsValid("Event-Field","") && !eventCredentialsValid("Event-Field","short") &&
          !eventCredentialsValid("","password"),"event credentials fail closed instead of joining an open lookalike");
    check(eventCredentialsValid("Event-Field","test-only-password") &&
          eventCredentialsValid("Event-Field","0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef") &&
          !eventCredentialsValid("Event-Field","z123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"),
          "event password accepts WPA passphrases and only hexadecimal raw PSKs");
    EventJoinBackoff backoff;backoff.reset(0xfffff000u);
    check(!backoff.exhausted(0xfffff000u+14999u) && backoff.exhausted(0xfffff000u+15000u),
          "event connection attempt is finite across millis rollover");
    backoff.rest(0xfffff000u);
    check(!backoff.exhausted(0xfffff000u+15000u) && !backoff.retryDue(0xfffff000u+29999u) &&
          backoff.retryDue(0xfffff000u+30000u),"event radio rests for 30 seconds, including across rollover");
    backoff.retry(50);check(!backoff.resting && backoff.pauseMs==60000,"first failed event retry increases the next rest");
    for(unsigned i=0;i<12;++i) {backoff.rest(100);backoff.retry(200);}
    check(backoff.pauseMs==120000,"missing event network never retries faster as time passes or overflows the backoff");
    backoff.reset(300);check(!backoff.resting && backoff.pauseMs==30000,"successful connection or profile change resets event retry timing");
    Model listening;listening.settings.mode=Mode::Badge;listening.settings.badgeListen=true;
    check(badgeListeningAllowed(listening),"optional local BOO listening works on the public face");
    listening.hardware.power={true,true,false,false,10,3500};
    check(!badgeListeningAllowed(listening),"critical battery pauses the public microphone");
    listening.hardware.power.usb=true;
    check(badgeListeningAllowed(listening),"USB power restores optional BOO listening");
    listening.page=Page::Website;check(!badgeListeningAllowed(listening),"contact QR never opens the microphone");
    check(ghostScanInterval(PowerState{})==20000 && ghostScanInterval(listening.hardware.power)==8000,
          "ghost detector takes fewer radio snapshots off USB");
    FocusTimer t;check(t.start(2,0xffffff00),"timer starts near millis wrap");t.tick(0x2e8);check(t.remaining==1000,"timer rollover counts elapsed correctly");
    t.pause(0x2e8);t.tick(0x4e8);check(t.remaining==1000,"paused timer stays paused");t.resume(0x4e8);t.tick(0x8d0);check(t.state==FocusTimer::Done,"timer finishes once");
    check(!t.start(0,0) && !t.start(86401,0),"timer duration bounds");
    TimerBank bank;check(bank.start("tea",60,10),"named timer starts");check(!bank.start("tea",10,20),"live timer cannot be replaced");
    check(bank.add(30,1010) && bank.current().remaining==89000,"timer adjustment deducts elapsed time first");
    bank.tick(90010);check(bank.alerts!=0,"completion survives page and mode changes");bank.cancel(90010);check(bank.find("tea")==-1,"cancel frees a named slot");
    Stopwatch sw;sw.start(0xffffff00);sw.tick(0x100);sw.pause(0x200);check(sw.elapsed==768,"stopwatch wraps safely");
    using namespace AssistantCommand;
    check(parse("Set tea timer for five minutes").seconds==300,"legacy spoken timer grammar");
    check(parse("set timer 1.5 minutes").kind==AssistantCommand::Unknown,"fractional duration rejected");
    check(parse("set timer 25 hours").kind==AssistantCommand::Unknown,"oversize spoken duration rejected");
    check(parse("set timer 1 minute and 2 hours").kind==AssistantCommand::Unknown,"ambiguous unit order rejected");
    check(!publicAllowed(AssistantCommand::SetTimer) && publicAllowed(Website),"public command allowlist");
    uint8_t packet[14]={};packet[1]=1;packet[2]=0;packet[3]=0;packet[4]=0;packet[5]=0;
    check(decodeTouch(packet,14).pressed,"touch accepts origin edge");packet[1]=0;check(!decodeTouch(packet,14).pressed,"empty touch clears previous press");
    packet[1]=1;packet[2]=0x41;check(!decodeTouch(packet,14).pressed,"release event clears press");
    packet[2]=1;packet[3]=64;check(!decodeTouch(packet,14).pressed,"out-of-bounds touch rejected");check(!decodeTouch(packet,13).pressed,"short I2C packet rejected");
    check(orientTouch({true,0,0},true).x==479 && orientTouch({true,0,0},true).y==0 &&
          orientTouch({true,319,479},true).x==0 && orientTouch({true,319,479},true).y==319,
          "landscape touch maps physical corners into 480x320");
    PersistentState saved;saved.settings.deskLandscape=true;
    uint8_t stateBytes[4096];const size_t stateSize=encodeState(saved,stateBytes,sizeof(stateBytes));
    PersistentState restored;
    check(stateSize && decodeState(stateBytes,stateSize,restored) && restored.settings.deskLandscape,
          "manual Desk orientation survives the SD settings round trip");
    std::vector<uint8_t> wave(364);wav::header(wave.data(),320);check(wav::parse(wave.data(),wave.size()).bytes==320,"PCM WAV round trip");
    wave[24]=0;check(!wav::parse(wave.data(),wave.size()).data,"wrong sample rate rejected");wav::header(wave.data(),320);wave[40]=0xff;check(!wav::parse(wave.data(),wave.size()).data,"truncated data rejected");
    check(speechPath("/speech/abc-1.wav"),"same-origin speech path accepted");
    check(!speechPath("https://other.test/a.wav") && !speechPath("/speech/../a.wav") && !speechPath("//evil.test/a.wav"),"speech origin and traversal constrained");
    VoiceSnapshot voice;char path[101];const char *reply="{\"activation\":\"reply\",\"transcript\":\"set timer 5 minutes\",\"answer\":\"Sure\"}";
    check(bridgeReply(reply,strlen(reply),voice,path,sizeof(path)),"legacy bridge reply accepted without audio extension");
    const char *bad="{\"activation\":\"wake\",\"transcript\":\"x\",\"answer\":\"x\"}";check(!bridgeReply(bad,strlen(bad),voice,path,sizeof(path)),"unsolicited wake activation rejected");
    const char *tel="{\"version\":2,\"age_ms\":9000,\"services\":{\"up\":2,\"total\":3,\"check\":\"tcp_connect\"}}";
    TelemetryState ts;check(parseTelemetry(tel,strlen(tel),ts,12000) && ts.at==3000,"telemetry preserves upstream age");
    Model model;model.network.connected=true;model.network.telemetry=ts;model.now=18000;check(!telemetryFresh(model),"old observations expire");
    model.settings.mode=Mode::Desk;model.now=200000;model.lastInput=0;check(targetBrightness(model)==0,"desk idle turns backlight off");
    model.settings.mode=Mode::Badge;check(targetBrightness(model)==12,"badge remains visible while idle");
    model.settings.autoDim=false;model.hardware.power={true,true,false,false,8,3500};check(targetBrightness(model)==20,"low battery caps brightness");
    model.hardware.power.percent=-1;check(targetBrightness(model)==50,"unknown gauge is not zero percent");
    check(deskOnly(Page::Voice) && deskOnly(Page::System) && !deskOnly(Page::Radio),"mode page boundaries");
    char spoken[128],other[128];
    check(speech::path("Timer started",spoken,sizeof(spoken)) &&
          !strncmp(spoken,"/sdcard/petey/library/speech/timer-started-",42) &&
          !strcmp(spoken+strlen(spoken)-4,".wav"),"an answer names a readable recording");
    speech::fileName("Sound off",spoken,sizeof(spoken));speech::fileName("  SOUND OFF!  ",other,sizeof(other));
    check(!strcmp(spoken,other),"case, spacing and punctuation do not split one recording");
    speech::fileName("Sound on",other,sizeof(other));
    check(strcmp(spoken,other)!=0,"different answers name different recordings");
    // Two answers can share their first forty characters. The fingerprint is
    // taken over the whole phrase precisely so truncation cannot merge them.
    speech::fileName("Use done 1 through 8 for an existing note, or nothing at all",spoken,sizeof(spoken));
    speech::fileName("Use done 1 through 8 for an existing note, which is different",other,sizeof(other));
    check(strcmp(spoken,other)!=0,"truncated names stay distinct");
    check(strlen(spoken)<=speech::readableLimit+13,"a recording name fits a FAT directory entry");
    check(!speech::fileName("",spoken,sizeof(spoken)) && !speech::fileName("...",spoken,sizeof(spoken)) &&
          !speech::fileName("Timer started",spoken,8),"empty, unpronounceable and cramped names are refused");
    // The provisioning tool derives the same names in Python. Nothing proves
    // the two agree except deriving them again from the library it wrote: a
    // drift here is a card full of recordings the firmware never looks for.
    unsigned rows=0,wrong=0;
    if(FILE *index=std::fopen("evidence/sd-ready/petey/library/speech/index.txt","rb")) {
        char line[1024];
        while(std::fgets(line,sizeof(line),index)) {
            if(line[0]=='#') continue;
            char *tab=std::strchr(line,'\t');if(!tab) continue;
            *tab=0;char *text=tab+1;
            for(char *p=text;*p;++p) if(*p=='\n' || *p=='\r') *p=0;
            ++rows;
            if(!speech::fileName(text,spoken,sizeof(spoken)) || strcmp(spoken,line)) {
                ++wrong;
                if(wrong<=3) std::printf("     %s wanted, %s rendered, for \"%s\"\n",spoken,line,text);
            }
        }
        std::fclose(index);
    }
    check(rows>0 && !wrong,"every rendered recording is named what the firmware asks for");
    check(board::uniquePins(),"3.5B pin map has no peripheral collisions");
    check(utcEpoch(2024,1,1,0,0,0)==1704067200,"RTC UTC conversion ignores local timezone");
    check(utcEpoch(2024,2,29,0,0,0)==1709164800,"RTC leap day accepted");
    check(!utcEpoch(2025,2,29,0,0,0) && !utcEpoch(2026,0,1,0,0,0) && !utcEpoch(2026,9,13,24,0,0),"invalid RTC fields rejected");
    check(utcEpoch(2099,12,31,23,59,59)==4102444799LL,"RTC post-2038 time preserved");
    OtaConditions ready;ready.passwordSet=true;ready.connected=true;ready.usb=true;
    check(otaGate(ready)==OtaGate::Armed,"configured desk profile opens the update port");
    OtaConditions blank=ready;blank.passwordSet=false;
    check(otaGate(blank)==OtaGate::NoPassword,"unconfigured password keeps the update port shut");
    OtaConditions event=ready;event.eventProfile=true;
    check(otaGate(event)==OtaGate::EventProfile,"event profile refuses updates even on USB");
    OtaConditions worn=ready;worn.publicBadge=true;
    check(otaGate(worn)==OtaGate::PublicBadge,"wearing Badge Mode closes OTA even if the saved profile is Desk");
    OtaConditions offline=ready;offline.connected=false;
    check(otaGate(offline)==OtaGate::Offline,"updates need Wi-Fi");
    OtaConditions flat=ready;flat.usb=false;flat.batteryKnown=true;flat.batteryPercent=12;
    check(otaGate(flat)==OtaGate::BatteryLow,"a low cell refuses an update it might not finish");
    OtaConditions charging=flat;charging.usb=true;
    check(otaGate(charging)==OtaGate::Armed,"USB power overrides the battery floor");
    OtaConditions unknownCell=ready;unknownCell.usb=false;unknownCell.batteryKnown=false;unknownCell.batteryPercent=-1;
    check(otaGate(unknownCell)==OtaGate::Armed,"unknown gauge is not treated as a low one");
    OtaConditions edge=ready;edge.usb=false;edge.batteryKnown=true;edge.batteryPercent=otaMinimumBatteryPercent;
    check(otaGate(edge)==OtaGate::Armed,"battery floor is inclusive");
    OtaConditions talking=ready;talking.busy=true;
    check(otaGate(talking)==OtaGate::Busy,"an update waits for a request already in flight");
    OtaConditions nothingSet;
    check(otaGate(nothingSet)==OtaGate::NoPassword,"a missing password outranks every other reason");
    OtaState updateState;char updateLine[128];
    updateState.gate=OtaGate::Armed;strcpy(updateState.host,"petey");strcpy(updateState.slot,"app0");
    otaSummary(updateState,updateLine,sizeof(updateLine));
    check(strstr(updateLine,"petey.local:3232") && strstr(updateLine,"app0"),"armed summary names the host and running slot");
    updateState.phase=OtaPhase::Receiving;updateState.percent=42;otaSummary(updateState,updateLine,sizeof(updateLine));
    check(strstr(updateLine,"42%") && strstr(updateLine,"keep power on"),"a transfer in flight outranks the gate text");
    updateState.phase=OtaPhase::Failed;strcpy(updateState.message,"wrong update password");
    otaSummary(updateState,updateLine,sizeof(updateLine));
    check(strstr(updateLine,"wrong update password"),"a failed attempt keeps its reason");
    // Portrait redraws only what changed, as the board's direct mode does.
    lv_init();lv_disp_draw_buf_init(&buffer,drawbuffer,drawbuffer2,320*480);
    lv_disp_drv_init(&driver);driver.hor_res=320;driver.ver_res=480;driver.draw_buf=&buffer;driver.flush_cb=flush;driver.direct_mode=1;lv_disp_drv_register(&driver);
    model={};model.now=11000;strcpy(model.clock,"09:41");strcpy(model.date,"Sunday, September 13");model.displayReady=true;model.touchReady=true;
    Ui ui;ui.begin(model,nullptr,action);capture("desk-home");
    check(findText(lv_scr_act(),"TASKS")!=nullptr && findText(lv_scr_act(),"HOMELAB")!=nullptr,"the Desk home is Petey with his glance tiles");
    model.hardware.power={true,true,false,false,8,3500};model.now+=200;ui.update();
    check(findText(lv_scr_act(),"Offline  8%  09:41")!=nullptr,"on battery the charge sits beside the clock");
    model.hardware.power={};model.lastInput=model.now;ui.update();
    model.page=Page::Timers;ui.update();capture("desk-timers");click("+5 min");check(lastAction.type==ActionType::TimerAdd && lastAction.value==300,"timer touch action");
    model.page=Page::Radio;model.network.connected=true;model.network.rssi=-52;strcpy(model.network.ssid,"SOIT Office");ui.update();capture("desk-radio");
    model.page=Page::Settings;ui.update();capture("desk-setup");
    model.page=Page::Voice;ui.update();capture("desk-voice");
    model.settings.mode=Mode::Badge;model.page=Page::Home;ui.update();capture("badge-home");
    model.page=Page::Website;ui.update();capture("badge-qr");
    model.page=Page::Projects;ui.update();capture("badge-projects");
    model.page=Page::Moods;ui.update();capture("badge-moods");
    model.page=Page::Radio;model.network.scanValid=true;model.network.scanAt=9000;model.network.count=2;
    strcpy(model.network.aps[0].ssid,"SOIT Booth (test fixture)");model.network.aps[0].channel=6;model.network.aps[0].rssi=-42;
    strcpy(model.network.aps[1].ssid,"Maker guest (test fixture)");model.network.aps[1].channel=11;model.network.aps[1].rssi=-71;
    ui.update();capture("badge-radio-fixture");
    model.page=Page::Settings;ui.update();capture("settings");
    unsigned before=actionCount;click("Desk Mode");check(actionCount==before,"badge exit awaits explicit confirmation");
    capture("badge-exit");click("Go to Desk");check(lastAction.type==ActionType::ModeDesk,"confirmed mode change emits action");
    experienceScreens(ui,model);
    badgeReview(ui,model);
    interactionScreens(ui,model);
    model.settings.mode=Mode::Desk;model.page=Page::Home;ui.rebuild();
    OtaState transfer;transfer.phase=OtaPhase::Receiving;transfer.percent=64;
    ui.otaOverlay(transfer);
    check(findText(lv_layer_top(),"Updating  64%")!=nullptr,"the update screen says what is happening");
    check(findText(lv_layer_top(),"Keep power connected.")!=nullptr,"the update screen says what not to do");
    capture("experience-updating");
    // The overlay lives on the top layer precisely so a page rebuild
    // underneath - which is all tick() would do - cannot silently remove it.
    ui.rebuild();check(findText(lv_layer_top(),"Updating  64%")!=nullptr,"a page rebuild cannot remove the update screen");
    transfer.phase=OtaPhase::Applying;transfer.percent=100;ui.otaOverlay(transfer);
    check(findText(lv_layer_top(),"Restarting")!=nullptr,"the restart step is visible too");
    ui.otaDismiss();check(findText(lv_layer_top(),"Restarting")==nullptr,"dismissing the update screen gives the board back");
    lv_mem_monitor_t overlayStart{},overlayEnd{};lv_mem_monitor(&overlayStart);
    for(unsigned i=0;i<50;++i) {ui.otaOverlay(transfer);ui.otaDismiss();}
    lv_mem_monitor(&overlayEnd);
    check(overlayEnd.free_size>=overlayStart.free_size-1024,"50 update overlays do not leak LVGL objects");
    ui.otaDismiss();
    lv_mem_monitor_t start{},end{};model.page=Page::Home;ui.rebuild();lv_mem_monitor(&start);
    for(unsigned i=0;i<150;++i) {model.page=Page(i%(int(lastPage)+1));ui.rebuild();model.now+=100;ui.update();lv_tick_inc(100);lv_timer_handler();}
    model.page=Page::Home;ui.rebuild();lv_mem_monitor(&end);check(end.free_size>=start.free_size-1024,"150 screen changes do not leak LVGL objects");
    model.settings.mode=Mode::Desk;model.page=Page::Home;ui.rebuild();
    deskCompanionScreens(ui,model,wideDisplay);
    model.settings.mode=Mode::Desk;model.settings.deskLandscape=true;model.page=Page::Home;
    wideDisplay(true);ui.rebuild();
    capture("desk-landscape-home");
    model.page=Page::Timers;ui.update();capture("desk-landscape-timers");
    model.page=Page::Voice;ui.update();capture("desk-landscape-voice");
    click("Talk");check(lastAction.type==ActionType::Talk,"landscape voice Talk control");
    model.page=Page::Radio;ui.update();capture("desk-landscape-signal");
    model.page=Page::System;ui.update();
    check(findText(lv_scr_act(),"Local AI") && findText(lv_scr_act(),"Core services"),"landscape Homelab starts with a defined card pair");
    click("More");ui.update();
    check(findText(lv_scr_act(),"Proxmox nodes") && findText(lv_scr_act(),"LXCs / VMs") &&
          !findText(lv_scr_act(),"Local AI"),"landscape Homelab More shows the next card pair");
    click("Previous");ui.update();
    check(findText(lv_scr_act(),"Local AI") && findText(lv_scr_act(),"Core services"),"landscape Homelab Previous restores the first pair");
    for(unsigned i=0;i<4;++i) {click("More");ui.update();}
    check(findText(lv_scr_act(),"Check gateway / DNS") && !findText(lv_scr_act(),"Local AI"),
          "landscape Homelab ends on the network and storage view");
    click("More");ui.update();
    check(findText(lv_scr_act(),"Local AI"),"landscape Homelab More wraps to cards instead of blank space");
    model.page=Page::Settings;ui.update();capture("desk-landscape-setup");
    click("Landscape: on");check(lastAction.type==ActionType::DeskOrientation,"landscape setup toggles orientation");
    model.settings.deskLandscape=false;wideDisplay(false);ui.rebuild();
    model.settings.deskLandscape=true;model.settings.mode=Mode::Badge;model.page=Page::Home;ui.rebuild();
    check(findText(lv_scr_act(),"Scan to connect")!=nullptr && findText(lv_scr_act(),"Talk")==nullptr,
          "saved Desk landscape leaves the public badge portrait and private voice hidden");
    std::printf("RESULT %d passed / %d failed. Captures are rendered firmware UI; radio values are labeled fixtures.\n",passed,failed);
    return failed?1:0;
}

