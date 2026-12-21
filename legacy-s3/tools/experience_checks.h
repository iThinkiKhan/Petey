#include "core/Experience.h"
#include "core/LabProtocol.h"
#include "core/LocalAiProtocol.h"
#include "core/Storage.h"
#include "services/FileCache.h"
#include "../experiments/offline-speech/CommandGate.h"
#include <map>
#include <string>
struct FakeDisk {
    std::map<std::string,std::vector<uint8_t>> files;bool failWrite=false,failRemove=false;
    static bool scan(void *p,CacheEntry *out,unsigned cap,unsigned &count) {
        auto &self=*static_cast<FakeDisk*>(p);count=0;
        for(const auto &e:self.files) {if(count>=cap) return false;auto &v=out[count++];snprintf(v.name,sizeof(v.name),"%s",e.first.c_str());v.bytes=e.second.size();v.owned=true;v.touched=count;}
        return true;
    }
    static bool write(void *p,const char *key,const uint8_t *bytes,size_t size) {auto &d=*static_cast<FakeDisk*>(p);if(d.failWrite) return false;d.files[key]={bytes,bytes+size};return true;}
    static size_t read(void *p,const char *key,uint8_t *out,size_t cap) {auto &d=*static_cast<FakeDisk*>(p);auto it=d.files.find(key);if(it==d.files.end() || it->second.size()>cap) return 0;memcpy(out,it->second.data(),it->second.size());return it->second.size();}
    static bool remove(void *p,const char *key) {auto &d=*static_cast<FakeDisk*>(p);return !d.failRemove && d.files.erase(key)>0;}
    StorageBackend backend() {return {this,scan,write,read,remove};}
};
static void experienceCoreChecks() {
    offline::CommandGate speech;
    check(!speech.result(1,.99f,100,false,false),"offline speech requires wake window");
    speech.wake(100,false,false);const char *spoken=speech.result(1,.99f,200,false,false);
    check(spoken && AssistantCommand::parse(spoken).seconds==300,"offline speech ID maps to local timer grammar");
    speech.wake(1000,false,false);check(!speech.result(1,.5f,1100,false,false),"offline speech rejects low confidence");
    check(!speech.result(1,.99f,7000,false,false),"offline speech wake window expires");
    speech.wake(8000,false,false);check(!speech.result(1,.99f,8100,true,false),"offline speech suppresses Badge Mode");
    speech.wake(9000,false,false);check(!speech.result(1,.99f,9100,false,true),"offline speech suppresses speaker playback");
    Model m;m.now=1000;
    auto r=routeText(m,"set tea timer for five minutes",true);check(r.route==Route::LocalSkill && !r.handled && r.command.seconds==300,"local timer grammar wins even when Local AI is online");
    check(routeAction({ActionType::Navigate,int(Page::Home)})==Route::Reflex,"touch navigation is an immediate reflex");
    routeText(m,"calculate 12 * 8",false);check(!strcmp(m.interaction.answer,"96"),"offline calculation");
    routeText(m,"calculate 3 / 0",false);check(strstr(m.interaction.answer,"No division")!=nullptr,"division by zero stays local with useful error");
    routeText(m,"calculate 3 +",false);check(strstr(m.interaction.answer,"Use calculate")!=nullptr,"missing arithmetic operand rejected");
    routeText(m,"calculate 3 + 4 junk",false);check(strstr(m.interaction.answer,"Use calculate")!=nullptr,"calculation trailing input rejected");
    routeText(m,"who are you",false);check(strstr(m.interaction.answer,"Portable Display")!=nullptr,"identity available offline");
    routeText(m,"homelab topology",false);check(strstr(m.interaction.answer,"not been configured")!=nullptr,"local knowledge never invents Jim's host names");
    routeText(m,"project gladiator",false);check(strstr(m.interaction.answer,"building robots")!=nullptr,"project reference knowledge stays local");
    routeText(m,"shortcut 1 calculate 9 * 7",false);routeText(m,"run shortcut 1",false);check(!strcmp(m.interaction.answer,"63"),"configurable shortcut executes locally");
    routeText(m,"shortcut 2 run shortcut 1",false);check(strstr(m.interaction.answer,"Use shortcut")!=nullptr,"shortcut recursion rejected");
    m.unixTime=1789300000;routeText(m,"alarm 23:59 UTC",false);check(m.utilities.reminders[0].dueUnix>m.unixTime,"one-shot UTC alarm scheduled with valid clock");
    m.unixTime=m.utilities.reminders[0].dueUnix;tickUtilities(m);check(m.utilities.reminders[0].done,"UTC alarm fires on wall clock");
    for(unsigned i=0;i<taskSlots+1;++i) routeText(m,"note buy solder",false);
    check(strstr(m.interaction.answer,"full")!=nullptr && m.utilities.notes[taskSlots-1].used,"note capacity enforced");
    m.now=0xffffff00;routeText(m,"remind one second to stretch",false);m.now=0x300;tickUtilities(m);
    check(m.utilities.reminders[0].done && strstr(m.notice,"stretch"),"reminder fires across millis wrap");
    m={};m.now=1000;routeText(m,"tell me something personal",true);uint32_t request=m.interaction.generation;
    check(m.interaction.state==Interaction::AskingLocalAi && m.interaction.answer[0],"escalation acknowledges synchronously");
    m.timers.start("tea",1,m.now);m.now+=1100;m.timers.tick(m.now);check(m.timers.alerts!=0,"local timer completes while Local AI is pending");
    LocalAiReply reply;reply.requestId=request;strcpy(reply.text,"A personal fixture answer");
    m.settings.mode=Mode::Badge;check(!acceptLocalAiReply(m,reply),"late Local AI answer suppressed in Badge Mode");
    m.settings.mode=Mode::Desk;m.now=16001;tickUtilities(m);check(m.interaction.state==Interaction::Failed && !acceptLocalAiReply(m,reply),"Local AI deadline and late-result rejection");
    m.now=20000;routeText(m,"tell me something personal",true);reply.requestId=request;check(!acceptLocalAiReply(m,reply),"previous request cannot overwrite new interaction");
    const char *good="{\"version\":1,\"request_id\":2,\"kind\":\"answer\",\"text\":\"hello\",\"privacy\":\"private\"}";
    check(parseLocalAiReply(good,strlen(good),2,reply) && !parseLocalAiReply(good,strlen(good),3,reply),"Local AI contract validates request correlation");
    const char *injection="{\"version\":1,\"request_id\":2,\"kind\":\"answer\",\"text\":\"hello\",\"privacy\":\"private\",\"screen\":\"secret\"}";
    check(!parseLocalAiReply(injection,strlen(injection),2,reply),"Local AI cannot supply screen instructions");
    const char *ack=R"({"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":1000})";
    LocalAiPending pending;
    check(parseLocalAiPending(ack,strlen(ack),7,pending) && pending.retryAfterMs==1000,"deferred acknowledgement validates its bounded job ID");
    check(!parseLocalAiPending(ack,strlen(ack),8,pending) && !parseLocalAiPending(ack,strlen(ack),0,pending),"deferred acknowledgement rejects other generations");
    const char *badAcks[]={
        R"({"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"../../../../../../../../../../xx","retry_after_ms":1000})",
        R"({"version":1,"request_id":7,"kind":"pending","privacy":"public","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":1000})",
        R"({"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":499})",
        R"({"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":5001})",
        R"({"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":"1000"})",
        R"({"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":1000,"url":"http://elsewhere/"})",
        R"({"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"short","retry_after_ms":1000})",
        R"({"version":true,"request_id":7,"kind":"pending","privacy":"private","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":1000})"
    };
    for(auto *bad:badAcks) check(!parseLocalAiPending(bad,strlen(bad),7,pending),"unsafe or unbounded deferred metadata is rejected");
    Model deferred;deferred.now=0xfffff000;routeText(deferred,"a question for Local AI",true);
    auto deferredId=deferred.interaction.generation;const auto originalStart=deferred.interaction.started;
    check(!acceptLocalAiPending(deferred,deferredId+1) && acceptLocalAiPending(deferred,deferredId),"only the current acknowledgement extends the Local AI deadline");
    deferred.now+=16000;tickUtilities(deferred);
    check(deferred.interaction.state==Interaction::AskingLocalAi && acceptLocalAiPending(deferred,deferredId) && deferred.interaction.started==originalStart,"deferred polling survives the legacy timeout and does not reset its clock, including millis wrap");
    deferred.now=originalStart+119999;reply.requestId=deferredId;strcpy(reply.text,"Cold model answer");
    Model completed=deferred;check(acceptLocalAiReply(completed,reply),"deferred answer is accepted before its absolute deadline");
    deferred.now=originalStart+120000;check(!acceptLocalAiPending(deferred,deferredId) && !acceptLocalAiReply(deferred,reply),"neither pending nor answer can extend the absolute deadline");
    tickUtilities(deferred);check(deferred.interaction.state==Interaction::Failed,"deferred interaction eventually fails without freezing local tools");
    deferred={};routeText(deferred,"another question for Local AI",true);deferredId=deferred.interaction.generation;
    deferred.now=15000;check(!acceptLocalAiPending(deferred,deferredId),"late first acknowledgement cannot revive an expired synchronous request");
    deferred={};routeText(deferred,"a question for Local AI",true);deferredId=deferred.interaction.generation;acceptLocalAiPending(deferred,deferredId);
    routeInput(deferred,InteractionInput::words("calculate 12 * 8"),true);
    check(!deferred.interaction.deferred && !strcmp(deferred.interaction.answer,"96") && !acceptLocalAiPending(deferred,deferredId) && !acceptLocalAiReply(deferred,reply),"local calculator supersedes deferred work and cannot be overwritten");
    routeText(deferred,"a new question for Local AI",true);deferredId=deferred.interaction.generation;deferred.settings.mode=Mode::Badge;
    check(!acceptLocalAiPending(deferred,deferredId),"Badge Mode refuses pending private interactions");
    std::vector<uint8_t> recording(3244);wav::header(recording.data(),3200);recording[48]=99;
    AudioInput audio{recording.data(),recording.size()};routeText(m,"ask a complex question",true);
    check(audio.valid() && recording[48]==99,"routing preserves canonical original recording bytes");
    const char *lab="{\"version\":3,\"items\":[{\"id\":0,\"health\":\"warning\",\"detail\":\"1 / 2 nodes\",\"age_ms\":9000,\"observed_at\":1789300000,\"percent\":42}]}";
    LabState l;check(parseLab(lab,strlen(lab),l,12000) && l.items[0].at==3000,"rich telemetry preserves source age");
    check(parseLab(lab,strlen(lab),l,14000) && l.items[0].at==3000,"replayed observation cannot refresh its age");
    auto revision=l.revision;const char *bad="{\"version\":3,\"items\":[{\"id\":0,\"health\":\"green\"}]}";
    check(!parseLab(bad,strlen(bad),l,14000) && l.revision==revision,"malformed telemetry cannot destroy cache");
    check(l.items[0].freshness(14000,false)==Freshness::Stale && l.items[0].health==Health::Warning,"disconnect retains last known warning");
    l.items[0].cachedOnly=true;check(l.items[0].freshness(14000,true)==Freshness::Stale,"SD cached data cannot masquerade as live");
    Notification n;strcpy(n.id,"test");strcpy(n.source,"Local AI");strcpy(n.text,"PRIVATE TEST SECRET");n.timestamp=1000;n.expires=1060;n.receivedAt=10;n.ttlMs=60000;
    NotificationStore store;check(store.put(n),"notification accepts bounded metadata");
    check(!store.visible(store.items[0],true,20,1001) && store.visible(store.items[0],false,20,1001),"private notification is only visible at desk");
    store.items[0].read=true;store.put(n);check(store.items[0].read,"notification refresh preserves read status");
    check(!store.visible(store.items[0],false,60010,0),"notification expires offline without wall clock");
    const char *privateDefault="{\"notifications\":[{\"id\":\"x\",\"source\":\"Local AI\",\"text\":\"secret\",\"timestamp\":1000,\"expires\":1060,\"severity\":\"healthy\",\"read\":false}]}";
    check(!parseNotifications(privateDefault,strlen(privateDefault),store,0,1001),"notifications without explicit privacy rejected");
    m={};tickBehavior(m);m.now=1000;react(m,BehaviorEvent::Kid);check(m.behavior.expression==Expression::Playful,"kid interaction is local and silent");
    m.now=4000;tickBehavior(m);check(m.behavior.expression==Expression::Curious && m.behavior.nextBlink>m.now,"bounded behavior returns to idle with randomized blink");
    bool bounded=true;for(unsigned i=0;i<1000;++i) {m.now+=2000;tickBehavior(m);bounded=bounded && std::abs(m.behavior.lookX)<=5 && std::abs(m.behavior.lookY)<=2;}
    check(bounded,"1000 randomized looks stay bounded");
    FakeDisk disk;StorageManager cache;uint8_t data[60]={},out[60];
    check(cache.mount(disk.backend(),100),"storage mounts by inspection");
    check(cache.put("c-a.bin",data,40) && cache.put("c-b.bin",data,40),"bounded cache writes");cache.get("c-a.bin",out,sizeof(out));
    check(cache.put("c-c.bin",data,40) && disk.files.count("c-a.bin") && !disk.files.count("c-b.bin") && cache.state.used==80,"LRU eviction honors recent reads and hard quota");
    check(!cache.put("../private.bin",data,40) && !cache.put("c-../a.bin",data,40),"storage rejects traversal");
    disk.failWrite=true;check(!cache.put("c-d.bin",data,10) && cache.state.health==StorageHealth::Error,"SD write failure disables further writes");
    FakeDisk protectedDisk;protectedDisk.files["family-photo.jpg"]=std::vector<uint8_t>(90);cache.mount(protectedDisk.backend(),100);
    check(!cache.put("c-a.bin",data,20) && protectedDisk.files.count("family-photo.jpg"),"quota never evicts unrelated card files");
    cache.missing();check(!cache.put("c-a.bin",data,10) && cache.state.health==StorageHealth::Missing,"missing SD leaves storage disabled");
    AssetTile tile;uint8_t tileBytes[2056]={};memcpy(tileBytes,"PTY1\x20\x00\x20\x00",8);tileBytes[8]=0xff;tileBytes[9]=0xff;
    check(tile.load(tileBytes,sizeof(tileBytes)) && tile.pixels[0]==0xffff && !tile.load(tileBytes,2055),"artwork validates fixed dimensions and exact byte count");
    check(sizeof(Model)<16384,"model stays within bounded memory budget");
    FileCache real;StorageManager actual;
    check(real.directory("evidence/storage-fixture") && actual.mount(real.backend(),10000),"real filesystem cache mounts dedicated directory");
    check(actual.put("c-test.bin",data,30) && actual.put("c-test.bin",data,40) && actual.get("c-test.bin",out,60)==40,"filesystem staging supports atomic replacement and readback");
    for(unsigned y=0;y<32;++y) for(unsigned x=0;x<32;++x) {
        const uint16_t pixel=(x>3 && x<28 && y>3 && y<28 && (x<7 || x>24 || y<7 || y>24))?0x673b:0x10c4;
        tileBytes[8+2*(y*32+x)]=pixel&255;tileBytes[9+2*(y*32+x)]=pixel>>8;
    }
    check(actual.put("c-art.bin",tileBytes,sizeof(tileBytes)),"optional artwork written through bounded real cache");
    char body[6145];FILE *fixture=fopen("evidence/local-ai-fixtures/telemetry-warning.json","rb");size_t size=fixture?fread(body,1,6144,fixture):0;if(fixture) fclose(fixture);
    LabState fromSimulator;NotificationStore simulatorNotifications;
    check(size && parseLab(body,size,fromSimulator,10000) && fromSimulator.items[2].health==Health::Warning,"C++ firmware parser accepts actual simulator telemetry");
    check(parseNotifications(body,size,simulatorNotifications,10000,1789300000) && simulatorNotifications.items[0].privacy==Privacy::Private,"C++ firmware parser accepts simulator notifications");
    fixture=fopen("evidence/local-ai-fixtures/audio.json","rb");size=fixture?fread(body,1,6144,fixture):0;if(fixture) fclose(fixture);
    check(size && parseLocalAiReply(body,size,7,reply) && !strcmp(reply.audioPath,"/speech/fixture.wav"),"C++ firmware parser accepts simulator semantic audio reply");
    // Captured from real AI host HTTP responses on 2026-09-14, using a
    // nonpersonal test question. Host tests remain completely offline.
    fixture=fopen("tools/fixtures/ai-host/interaction.json","rb");size=fixture?fread(body,1,6144,fixture):0;if(fixture) fclose(fixture);
    check(size && parseLocalAiReply(body,size,41,reply) && reply.privacy==Privacy::Private && reply.text[0],"C++ firmware parser accepts real AI host semantic reply");
    fixture=fopen("tools/fixtures/ai-host/telemetry.json","rb");size=fixture?fread(body,1,6144,fixture):0;if(fixture) fclose(fixture);
    LabState fromCore;
    check(size && parseLab(body,size,fromCore,10000) && fromCore.items[7].received && !fromCore.items[0].received && !fromCore.fixture,"real AI host telemetry does not invent other homelab observations");
    fixture=fopen("tools/fixtures/ai-host/deferred-pending.json","rb");size=fixture?fread(body,1,6144,fixture):0;if(fixture) fclose(fixture);
    check(size && parseLocalAiPending(body,size,7,pending),"firmware accepts the local adapter acknowledgement captured during real compute");
    fixture=fopen("tools/fixtures/ai-host/deferred-answer.json","rb");size=fixture?fread(body,1,6144,fixture):0;if(fixture) fclose(fixture);
    check(size && parseLocalAiReply(body,size,7,reply),"firmware accepts the real compute answer after deferred polling");
}
static void experienceScreens(Ui &ui,Model &m) {
    m={};m.now=10000;m.unixTime=1789300000;strcpy(m.clock,"09:41");strcpy(m.date,"Sunday, September 13");tickBehavior(m);m.behavior.blinkUntil=0;
    // Resting states: an idle badge's attract burst has its own review frames.
    auto shot=[&](const char *name) {m.now+=100;tickBehavior(m);m.behavior.burstSeed=0;ui.rebuild();capture(name);};
    shot("experience-offline");m.network.connected=true;shot("experience-lan-only");
    m.page=Page::System;m.network.lab.fixture=true;
    const char *details[]={"3 / 3 nodes\nCPU 24%","12 / 12 running","Pool healthy\n62% used","WAN reachable","Gateway ready","8 / 8 responding","Last run OK\n2 hours ago","Ready to help"};
    for(unsigned i=0;i<8;++i) {auto &o=m.network.lab.items[i];o.received=true;o.health=Health::Healthy;o.at=m.now;o.observedUnix=m.unixTime;snprintf(o.detail,sizeof(o.detail),"%s",details[i]);}
    m.network.lab.items[0].percent=24;m.network.lab.items[2].percent=62;m.storage.health=StorageHealth::Ready;m.storage.used=24*1024*1024;strcpy(m.storage.message,"SD ready / cache bounded");
    shot("experience-local-ai-online");
    m.network.lab.items[2].health=Health::Warning;strcpy(m.network.lab.items[2].detail,"Pool degraded\nCheck mirror");shot("experience-homelab-warning");
    m.now+=45000;m.network.connected=false;shot("experience-stale-telemetry");
    m.storage.health=StorageHealth::Missing;strcpy(m.storage.message,"SD missing - built-in tools ready");m.page=Page::Utilities;shot("experience-sd-missing");
    m.storage.health=StorageHealth::Full;m.storage.used=m.storage.quota;strcpy(m.storage.message,"Cache full; protected files retained");shot("experience-sd-full");
    m.page=Page::Home;m.hardware.power={true,true,false,false,8,3500};shot("experience-battery-low");
    m.hardware.power={};m.now+=1000;react(m,BehaviorEvent::Kid);shot("experience-kid");
    m.page=Page::Voice;m.voice.state=VoiceState::Listening;strcpy(m.voice.message,"Listening");m.voice.rms=1800;shot("experience-listening");
    m.voice={};routeText(m,"calculate 12 * 8",false);shot("experience-local-success");
    m.network.connected=true;routeText(m,"tell me about my day",true);shot("experience-local-ai-slow");
    { const auto before=m;acceptLocalAiPending(m,m.interaction.generation);m.now+=24000;tickUtilities(m);ui.rebuild();capture("local-ai-deferred");m=before; }
    m.now+=16000;tickUtilities(m);shot("experience-local-ai-failed");
    m.interaction.state=Interaction::Reply;strcpy(m.interaction.answer,"Here is a longer fixture response from Local AI. Your local tools remain available while I explain. This simulator does not know Jim's personal history. A production Local AI can use its own reasoning and personal memory while Petey owns the display, gestures, personality, privacy boundaries and local tools. Scroll to read more; the dock stays available throughout the response.");shot("experience-long-response");
    m.page=Page::Utilities;routeText(m,"note buy solder",false);routeText(m,"remind five minutes to stretch",false);
    Notification n;strcpy(n.id,"private");strcpy(n.source,"Local AI fixture");strcpy(n.text,"PRIVATE TEST SECRET");n.timestamp=m.unixTime;n.expires=m.unixTime+3600;n.receivedAt=m.now-45000;n.ttlMs=3600000;m.notifications.put(n);shot("experience-notifications");
    if(auto *mark=findText(lv_scr_act(),"Mark notifications read")) {lv_obj_scroll_to_y(lv_obj_get_parent(lv_obj_get_parent(mark)),350,LV_ANIM_OFF);capture("experience-notifications");}
    m.settings.mode=Mode::Badge;strcpy(m.notice,"PRIVATE TEST SECRET");m.noticeAt=m.now;m.page=Page::Home;shot("experience-badge");
    m.page=Page::Utilities;shot("experience-private-suppressed");
    uint8_t assetBytes[2056];FILE *assetFile=fopen("evidence/storage-fixture/c-art.bin","rb");size_t assetSize=assetFile?fread(assetBytes,1,sizeof(assetBytes),assetFile):0;if(assetFile) fclose(assetFile);
    AssetTile diskArt;check(diskArt.load(assetBytes,assetSize),"host loads real cache artwork into firmware tile decoder");ui.asset(diskArt);m.page=Page::Projects;shot("experience-sd-artwork");m.page=Page::Utilities;ui.rebuild();
    std::string rendered;auto visit=[&](auto &&self,lv_obj_t *o)->void {if(lv_obj_check_type(o,&lv_label_class)) rendered+=lv_label_get_text(o);for(unsigned i=0;i<lv_obj_get_child_cnt(o);++i) self(self,lv_obj_get_child(o,i));};visit(visit,lv_scr_act());
    check(rendered.find("PRIVATE TEST SECRET")==std::string::npos && rendered.find("NOTIFICATIONS")==std::string::npos,"badge render suppresses private page, notification and notice text");
    strcpy(m.network.ip,"192.0.2.99");
    for(Page page:{Page::System,Page::Timers,Page::Voice,Page::Utilities}) {
        m.page=page;m.now+=100;ui.rebuild();ui.update();rendered.clear();visit(visit,lv_scr_act());
        check(rendered.find("192.0.2.99")==std::string::npos && rendered.find("PRIVATE TEST SECRET")==std::string::npos && rendered.find("Stopwatch")==std::string::npos,"all private-page refresh paths enforce Badge Mode");
    }
    m.settings.mode=Mode::Desk;m.page=Page::System;ui.rebuild();lv_mem_monitor_t start{},end{};lv_mem_monitor(&start);
    for(unsigned i=0;i<1000;++i) {m.now+=100;m.network.lab.items[0].at=m.now;ui.update();lv_tick_inc(100);lv_timer_handler();}
    lv_mem_monitor(&end);check(end.free_size>=start.free_size-1024,"1000 live dashboard updates retain stable LVGL memory");
}
