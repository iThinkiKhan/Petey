#include "core/InteractionPipeline.h"
#include "core/PersistentState.h"
#include "core/TranscriptProtocol.h"
#include "core/SpeechCommands.h"
#include "services/StateFiles.h"
#include <chrono>
static void interactionChecks() {
    Model waiting;routeInput(waiting,InteractionInput::words("a question for Local AI"),true);
    const auto waitingId=waiting.interaction.generation;acceptLocalAiPending(waiting,waitingId);
    auto timerPage=InteractionInput::touch({ActionType::Navigate,int(Page::Timers)});
    check(keepsLocalAiWaiting(waiting,timerPage),"opening Timers preserves a pending Local AI conversation");
    routeInput(waiting,timerPage,true);
    auto startTimer=InteractionInput::touch({ActionType::TimerStart,300});
    check(keepsLocalAiWaiting(waiting,startTimer),"touch timer controls do not cancel pending text inference");
    routeInput(waiting,startTimer,true);waiting.now=24000;waiting.timers.tick(waiting.now);tickUtilities(waiting);
    check(waiting.interaction.state==Interaction::AskingLocalAi && waiting.interaction.generation==waitingId && waiting.page==Page::Timers && waiting.timers.current().remaining==276000,"local timer advances while a deferred request passes 15 seconds");
    LocalAiReply duringTimer;duringTimer.requestId=waitingId;strcpy(duringTimer.text,"Answer while timer runs");
    check(acceptLocalAiReply(waiting,duringTimer) && waiting.page==Page::Timers && waiting.timers.current().remaining==276000,"remote completion leaves the running timer and selected page intact");
    routeInput(waiting,InteractionInput::words("another question for Local AI"),true);
    check(!keepsLocalAiWaiting(waiting,InteractionInput::words("calculate 12 * 8")) &&
          !keepsLocalAiWaiting(waiting,InteractionInput::touch({ActionType::Talk})) &&
          !keepsLocalAiWaiting(waiting,InteractionInput::touch({ActionType::CancelVoice})) &&
          !keepsLocalAiWaiting(waiting,InteractionInput::touch({ActionType::ModeBadge})) &&
          !keepsLocalAiWaiting(waiting,InteractionInput::touch({ActionType::Navigate,int(Page::Play)})),"new conversation, cancellation and privacy transitions supersede remote work");
    Model touch,typed,offline,network;
    routeInput(touch,InteractionInput::touch({ActionType::TimerStart,300}),true);
    routeInput(typed,InteractionInput::words("set timer five minutes"),true);
    routeInput(offline,InteractionInput::words("set timer five minutes",InputSource::LocalSpeech),true);
    const auto routed=routeInput(network,InteractionInput::words("set timer five minutes",InputSource::NetworkSpeech),true);
    check(routed.route==Route::LocalSkill && touch.timers.current().remaining==typed.timers.current().remaining && typed.timers.current().remaining==offline.timers.current().remaining && offline.timers.current().remaining==network.timers.current().remaining,"touch, text and both speech sources execute the same local timer");
    Model unknown;check(routeInput(unknown,InteractionInput::words("tell me about tomorrow"),false).route==Route::Unavailable,"unknown input stays responsive offline");
    check(routeInput(unknown,InteractionInput::words("tell me about tomorrow"),true).route==Route::Local AI,"unknown input escalates only with Local AI available");
    check(routeInput(unknown,InteractionInput::words("mute",InputSource::Local AI),true).route==Route::Suppressed && !unknown.settings.muted,"Local AI content cannot execute local commands");
    unknown.interaction.state=Interaction::AskingLocalAi;unknown.interaction.generation=19;
    check(routeInput(unknown,InteractionInput::reply(18,"mute"),false).route==Route::Suppressed,"old semantic replies are rejected at the shared pipeline");
    check(routeInput(unknown,InteractionInput::reply(19,"mute"),false).route==Route::Local AI && !unknown.settings.muted && !strcmp(unknown.interaction.answer,"mute"),"matching Local AI reply displays content without interpreting it");
    check(routeInput(unknown,InteractionInput::reply(19,"second answer"),false).route==Route::Suppressed,"a completed interaction rejects duplicate replies");
    Model badge;badge.settings.mode=Mode::Badge;
    check(routeInput(badge,InteractionInput::touch({ActionType::Navigate,int(Page::Utilities)}),true).route==Route::Suppressed,"shared router suppresses private badge navigation");
    check(routeInput(badge,InteractionInput::words("note secret",InputSource::NetworkSpeech),true).route==Route::Suppressed && !badge.utilities.notes[0].used,"network speech follows the same badge privacy boundary");
    check(routeInput(badge,InteractionInput::words("",InputSource::Recording),true).route==Route::Suppressed,"raw recordings cannot bypass badge privacy");
    Model play;routeInput(play,InteractionInput::touch({ActionType::UtilityQuick,3}),true);
    check(play.page==Page::Play && play.play.game==PlayGame::Menu,"Play opens the real activity menu");
    check(routeInput(play,InteractionInput::words("what are my personal notes"),true).route==Route::LocalSkill && routeInput(play,InteractionInput::words("",InputSource::Recording),true).route==Route::LocalSkill,"Play keeps unknown text and recordings away from Local AI");
    routeInput(play,InteractionInput::words("play numbers",InputSource::LocalSpeech),true);
    for(unsigned round=0;round<3;++round) {
        int choice=0;while(play.play.choices[choice]!=play.play.answer) ++choice;
        const int wrong=(choice+1)%3;routeInput(play,InteractionInput::touch({ActionType::PlayChoice,wrong}),true);
        check(play.play.phase==PlayPhase::Answering && play.play.score==round,"number puzzles invite another try after a wrong answer");
        routeInput(play,InteractionInput::touch({ActionType::PlayChoice,choice}),true);
        routeInput(play,InteractionInput::words("next",InputSource::NetworkSpeech),true);
    }
    check(play.play.phase==PlayPhase::Finished && play.play.progress.stars==3 && play.play.progress.rounds==1,"three puzzles finish and award progress exactly once");
    routeInput(play,InteractionInput::touch({ActionType::PlayNext}),true);
    check(play.play.progress.stars==3,"duplicate Next cannot award more stars");
    routeInput(play,InteractionInput::words("play memory"),false);
    const auto first=play.play.sequence[0];routeInput(play,InteractionInput::touch({ActionType::PlayChoice,first}),false);
    check(play.play.cursor==0,"memory choices are ignored while the pattern plays");
    play.now+=play.play.length*900;tickPlay(play);
    for(unsigned i=0;i<play.play.length;++i) routeInput(play,InteractionInput::touch({ActionType::PlayChoice,play.play.sequence[i]}),false);
    check(play.play.phase==PlayPhase::Feedback && play.play.score==1,"memory game checks the entire ordered sequence");
    routeInput(play,InteractionInput::touch({ActionType::PlayReplay}),false);
    check(play.play.phase==PlayPhase::Feedback && play.play.score==1,"replay after success cannot award the same memory round twice");
    routeInput(play,InteractionInput::words("play story"),false);
    for(unsigned i=0;i<3;++i) {routeInput(play,InteractionInput::words("choose two",InputSource::LocalSpeech),false);routeInput(play,InteractionInput::words("next"),false);}
    check(play.play.phase==PlayPhase::Finished && play.play.progress.rounds==2,"spoken choices complete a branching local story");
    routeInput(play,InteractionInput::words("home",InputSource::LocalSpeech),false);
    check(play.page==Page::Home,"spoken Home leaves Play just like the Home touch control");
    const char *facts="{\"version\":1,\"facts\":[{\"question\":\" My Lab \",\"answer\":\"A small local example.\"}]}";
    Model knowledge;check(decodeLibrary(reinterpret_cast<const uint8_t*>(facts),strlen(facts),knowledge.library),"SD fact library validates and normalizes keys");
    auto fact=routeInput(knowledge,InteractionInput::words("my lab"),true);
    check(fact.route==Route::LocalSkill && !strcmp(knowledge.interaction.answer,"A small local example."),"SD facts answer locally before Local AI");
    Model state;state.now=1000;state.unixTime=1800000000;state.durableReady=true;
    routeInput(state,InteractionInput::words("note keep this"),false);routeInput(state,InteractionInput::words("remind five minutes to stretch"),false);state.play.progress={7,21,2};
    uint8_t bytes[4096];auto saved=persistentSnapshot(state);size_t size=encodeState(saved,bytes,sizeof(bytes));PersistentState decoded;
    check(size && decodeState(bytes,size,decoded) && decoded.play.stars==21 && !strcmp(decoded.utilities.notes[0].text,"keep this"),"settings, notes, reminders and Play progress round trip without native struct layout");
    routeInput(state,InteractionInput::words("delete note 1"),false);routeInput(state,InteractionInput::words("cancel reminder 1"),false);
    check(!state.utilities.notes[0].used && !state.utilities.reminders[0].used,"persisted note and reminder slots can be explicitly freed");
    Model reboot;reboot.now=500;restorePersistent(reboot,decoded,true);tickUtilities(reboot);
    check(!reboot.utilities.reminders[0].done && !reboot.utilities.reminders[0].paused,"wall-clock reminder waits for clock synchronization after reboot");
    reboot.unixTime=1800000301;tickUtilities(reboot);check(reboot.utilities.reminders[0].done,"overdue persisted reminder fires after clock synchronization");
    state={};state.now=1000;routeInput(state,InteractionInput::words("remind five minutes to stretch"),false);state.now=11000;
    saved=persistentSnapshot(state);reboot={};restorePersistent(reboot,saved,false);reboot.now=600000;tickUtilities(reboot);
    check(reboot.utilities.reminders[0].paused && !reboot.utilities.reminders[0].done && reboot.utilities.reminders[0].delay==290000,"clockless reminder restores paused with its last remaining duration");
    routeInput(reboot,InteractionInput::words("resume reminders"),false);reboot.now+=290000;tickUtilities(reboot);
    check(reboot.utilities.reminders[0].done,"explicit resume starts a paused reminder from remaining time");
    StateFiles files;check(files.begin("evidence/state-fixture"),"durable state uses a directory separate from cache");
    // Test fixtures only. Never touch a mounted SD card or project state files.
    std::remove("evidence/state-fixture/state-0.bin");std::remove("evidence/state-fixture/state-1.bin");
    saved.play.stars=10;check(files.save(saved),"first SD save is flushed and verified");saved.play.stars=20;check(files.save(saved),"second SD save retains the previous slot");
    StateFiles restarted;restarted.begin("evidence/state-fixture");check(restarted.load(decoded) && decoded.play.stars==20,"reboot selects the newest valid SD record");
    if(FILE *f=fopen("evidence/state-fixture/state-1.bin","wb")) {fwrite("partial",1,7,f);fclose(f);}
    StateFiles interrupted;interrupted.begin("evidence/state-fixture");check(interrupted.load(decoded) && decoded.play.stars==10,"interrupted newest write recovers the previous SD record");
    saved.play.stars=30;check(interrupted.save(saved),"save repairs the damaged slot without deleting the last good record");
    if(FILE *f=fopen("evidence/state-fixture/state-1.bin","r+b")) {fseek(f,24,SEEK_SET);fputc(255,f);fclose(f);}
    StateFiles corrupt;corrupt.begin("evidence/state-fixture");check(corrupt.load(decoded) && decoded.play.stars==10,"checksum failure falls back without accepting corrupt preferences");
    if(FILE *f=fopen("evidence/state-fixture/state-0.bin","wb")) {fwrite("partial",1,7,f);fclose(f);}
    StateFiles both;both.begin("evidence/state-fixture");check(!both.load(decoded) && both.damaged(),"two unreadable records are reported instead of mistaken for a new card");
    char transcript[192];const char *valid="{\"version\":1,\"request_id\":42,\"kind\":\"transcript\",\"text\":\"set timer five minutes\"}";
    check(parseTranscript(valid,strlen(valid),42,transcript) && !parseTranscript(valid,strlen(valid),43,transcript),"LAN transcripts are correlated to their original recording");
    check(speechCommand(1,.81f) && !speechCommand(1,.79f) && !speechCommand(900,.99f),"offline speech accepts only known confident command IDs");
    uint8_t malformed[100]={};malformed[0]=255;check(!speechModelPack(malformed,sizeof(malformed)),"SD speech model validation rejects impossible table sizes");
    if(FILE *pack=fopen("evidence/sd-ready/petey/library/srmodels.bin","rb")) {
        std::vector<uint8_t> model(3340296);const bool read=fread(model.data(),1,model.size(),pack)==model.size();fclose(pack);
        check(read && supportedSpeechModelPack(model.data(),model.size()),"prepared SD models match the firmware's pinned speech pack");
        model.back()^=1;check(!supportedSpeechModelPack(model.data(),model.size()),"a corrupt model payload cannot reach the native speech loader");
    }
    const auto start=std::chrono::steady_clock::now();Model fast;
    for(unsigned i=0;i<10000;++i) routeInput(fast,InteractionInput::words("who are you"),true);
    const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
    check(elapsed<1000,"10000 local interactions finish in under one second on host");
    std::printf("LOCAL ROUTING: 10000 requests / %lld ms (host, not board latency)\n",static_cast<long long>(elapsed));
}
static char submittedText[192]="";
static void submitted(void*,const char *text) {snprintf(submittedText,sizeof(submittedText),"%s",text);}
static lv_obj_t *findInput(lv_obj_t *object) {
    if(lv_obj_check_type(object,&lv_textarea_class)) return object;
    for(unsigned i=0;i<lv_obj_get_child_cnt(object);++i) if(auto *found=findInput(lv_obj_get_child(object,i))) return found;
    return nullptr;
}
static void interactionScreens(Ui &ui,Model &model) {
    model={};model.now=1000;model.durableReady=true;model.durableSaved=true;playStart(model,PlayGame::Menu);ui.rebuild();capture("play-menu");
    click("Star counters");check(lastAction.type==ActionType::PlayStart && lastAction.value==1,"activity cards dispatch through the interaction sink");
    playStart(model,PlayGame::Numbers);ui.update();capture("play-numbers");
    playStart(model,PlayGame::Memory);ui.update();capture("play-memory-watch");model.now+=2700;tickPlay(model);ui.update();capture("play-memory-turn");
    playStart(model,PlayGame::Story);ui.update();capture("play-story");playChoice(model,1);ui.update();capture("play-story-choice");
    for(unsigned i=0;i<3 && model.play.phase!=PlayPhase::Finished;++i) {playNext(model);if(model.play.phase==PlayPhase::Answering) playChoice(model,0);}
    ui.update();capture("play-complete");
    model.settings.mode=Mode::Badge;ui.rebuild();capture("play-public");
    model.settings.mode=Mode::Desk;model.page=Page::Voice;ui.begin(model,nullptr,action,submitted);click("Type");capture("voice-keyboard");
    auto *input=findInput(lv_scr_act());check(input!=nullptr,"text composer provides an actual editable field");
    if(input) lv_textarea_set_text(input,"note keep this text");click("Send");ui.update();
    check(!strcmp(submittedText,"note keep this text") && !findInput(lv_scr_act()),"Send copies text to the controller and closes the composer safely");
    lv_mem_monitor_t before{},after{};lv_mem_monitor(&before);
    for(unsigned i=0;i<30;++i) {
        auto *type=findText(lv_scr_act(),"Type");if(type) lv_event_send(lv_obj_get_parent(type),LV_EVENT_CLICKED,nullptr);
        auto *send=findText(lv_scr_act(),"Send");if(send) lv_event_send(lv_obj_get_parent(send),LV_EVENT_CLICKED,nullptr);ui.update();
    }
    lv_mem_monitor(&after);check(after.free_size>=before.free_size-512,"30 text composer cycles release their LVGL objects");
    ui.begin(model,nullptr,action);
}
