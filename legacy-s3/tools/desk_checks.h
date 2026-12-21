// The Desk companion and task list: Petey's moods and lines, the glance
// tiles, task grammar and persistence, landscape rotation, and the rendered
// pages in both orientations.
#include "core/Companion.h"
#include "core/PanelRotation.h"
static char deskLine[800];
static const char *said(const Model &m) {companionLine(m,deskLine,sizeof(deskLine));return deskLine;}
static void deskCoreChecks() {
    Model m;m.now=100000;m.lastInput=m.now;
    check(deskMood(m)==DeskMood::Content,"a quiet desk leaves Petey content");
    m.voice.state=VoiceState::Listening;check(deskMood(m)==DeskMood::Listening && !strcmp(said(m),"I'm listening..."),"Petey listens while the microphone is open");
    m.voice.state=VoiceState::Speaking;check(deskMood(m)==DeskMood::Speaking,"Petey's mouth moves while he speaks");
    m.voice.state=VoiceState::Idle;m.interaction.state=Interaction::AskingLocalAi;
    check(deskMood(m)==DeskMood::Thinking && strstr(said(m),"think"),"asking Local AI makes Petey think out loud");
    m.interaction={};m.timers.start("tea",1,m.now);m.now+=1500;m.timers.tick(m.now);
    check(deskMood(m)==DeskMood::Delighted && !strcmp(said(m),"Tea timer is done! Tap me to dismiss."),"a finished timer delights Petey and names itself");
    {Model ringing=m;const auto out=routeInput(ringing,InteractionInput::touch({ActionType::Talk}),false);
     check(!ringing.timers.alerts && !out.effect,"tapping Petey's face while a timer rings stops it instead of listening");}
    m.timers.alerts=0;
    // Night: sleepy only once nobody has touched him for a minute.
    m.hour=23;check(deskMood(m)==DeskMood::Content,"a late-night touch keeps Petey awake");
    m.now+=61000;check(deskMood(m)==DeskMood::Sleepy && strstr(said(m),"late"),"left alone late at night, Petey gets sleepy");
    m.hour=9;m.lastInput=m.now;
    // What he says when nothing is pressing: a greeting by the hour, the list,
    // the homelab and a hint, one at a time.
    bool greeted=false,listed=false,hinted=false;
    routeText(m,"task buy solder",false);routeText(m,"task call Bob",false);m.interaction={};
    for(unsigned i=0;i<8;++i) {m.now+=15000;m.lastInput=m.now;said(m);
        greeted|=!strcmp(deskLine,"Good morning, Jim.");listed|=!strcmp(deskLine,"2 things on your list.");hinted|=strstr(deskLine,"type to me")!=nullptr;}
    check(greeted && listed && hinted,"idle lines rotate through a greeting, the list and a hint");
    // Homelab: a new warning is news; the next observation of it is not.
    auto &lab=m.network.lab.items[2];lab.received=true;lab.health=Health::Healthy;strcpy(lab.detail,"Pool healthy");m.network.connected=true;lab.at=m.now;
    tickCompanion(m);check(int32_t(m.now-m.companion.until)>=0,"the first homelab observation is not a surprise");
    lab.health=Health::Warning;strcpy(lab.detail,"Pool degraded");tickCompanion(m);
    check(deskMood(m)==DeskMood::Concerned && !strcmp(said(m),"Storage / NAS: Pool degraded"),"a new homelab warning worries Petey and says where");
    m.now+=10000;tickCompanion(m);check(deskMood(m)==DeskMood::Content,"a standing warning does not keep Petey worried");
    lab.health=Health::Failed;tickCompanion(m);m.now+=10000;
    check(deskMood(m)==DeskMood::Concerned,"a failure keeps Petey concerned until it clears");
    lab.health=Health::Healthy;tickCompanion(m);check(deskMood(m)==DeskMood::Happy && strstr(said(m),"all clear"),"recovery cheers Petey up");
    // Glance tiles.
    GlanceTile tiles[3];m.now+=10000;lab.at=m.now;glance(m,tiles);
    check(!strcmp(tiles[0].value,"2 to do") && tiles[0].page==Page::Tasks,"the tasks tile counts open tasks and opens the list");
    check(!strcmp(tiles[1].value,"Healthy") && !strcmp(tiles[1].caption,"HOMELAB / 1 OF 8") && tiles[1].tone==Tone::Good && tiles[1].page==Page::System,
          "a partly reporting homelab says how much of it reports");
    {Model full=m;const Observation one=lab;for(auto &o:full.network.lab.items) o=one;GlanceTile all[3];glance(full,all);
     check(!strcmp(all[1].value,"All healthy") && !strcmp(all[1].caption,"HOMELAB"),"only all eight areas healthy is all healthy");}
    lab.health=Health::Warning;glance(m,tiles);check(!strcmp(tiles[1].value,"1 warning") && tiles[1].tone==Tone::Warn,"a warning turns the homelab tile amber");
    m.network.connected=false;glance(m,tiles);check(!strcmp(tiles[1].caption,"HOMELAB / STALE"),"old homelab data says it is stale");
    check(!strcmp(tiles[2].value,"None running"),"the next tile is quiet with nothing running");
    m.timers.start("tea",90,m.now);glance(m,tiles);check(!strcmp(tiles[2].value,"Tea  1:30") && tiles[2].page==Page::Timers,"the next tile shows the soonest timer");
    m.timers.cancel(m.now);routeText(m,"remind me in ten minutes to stretch",false);glance(m,tiles);
    check(!strcmp(tiles[2].caption,"REMINDER / 10:00") && !strcmp(tiles[2].value,"stretch") && tiles[2].page==Page::Tasks,"with no timer, the next tile shows the next reminder");
    Model tap=m;routeInput(tap,InteractionInput::touch({ActionType::Glance,0}),false);check(tap.page==Page::Tasks,"tapping a glance tile opens what it shows");
    tap.settings.mode=Mode::Badge;tap.page=Page::Home;
    check(routeInput(tap,InteractionInput::touch({ActionType::Glance,1}),false).route==Route::Suppressed && tap.page==Page::Home,"glance tiles are private");
    // Easing settles exactly, so a face at rest stops repainting.
    FacePose shown,goal=moodPose(DeskMood::Delighted,m);goal.bob=0;unsigned steps=0;
    while((shown.eyesDiffer(goal) || shown.mouthDiffers(goal)) && steps<40) {stepPose(shown,goal);++steps;}
    check(steps<12,"a mood change eases in within a dozen frames and then stops");
    // Tasks by voice and keyboard.
    Model t;t.now=5000;
    routeText(t,"Add Buy Solder to my list",false);check(t.utilities.notes[0].used && !strcmp(t.utilities.notes[0].text,"Buy Solder"),"a task keeps the capitals it was typed with");
    routeText(t,"todo order filament",false);routeText(t,"note call the bank",false);
    routeText(t,"what's on my list",false);
    check(!strcmp(t.interaction.answer,"3 things: Buy Solder; order filament; call the bank."),"Petey reads the open list back");
    routeText(t,"done solder",false);check(t.utilities.notes[0].done && t.companion.mood==DeskMood::Happy,"a task can be finished by a word from it");
    routeText(t,"done solder",false);check(strstr(t.interaction.answer,"already done")!=nullptr,"finishing a finished task says so");
    routeText(t,"task call the vet",false);routeText(t,"done call",false);check(strstr(t.interaction.answer,"More than one")!=nullptr,"an ambiguous word asks for the number");
    routeText(t,"mark 2 as done",false);check(t.utilities.notes[1].done,"mark N as done works by number");
    routeText(t,"delete task call the vet",false);check(!t.utilities.notes[3].used,"a task can be removed by name");
    routeText(t,"done 3",false);check(t.companion.mood==DeskMood::Delighted && strstr(said(t),"All done"),"finishing the last task delights Petey");
    routeText(t,"clear done",false);check(!t.utilities.notes[0].used && !t.utilities.notes[2].used,"clear done removes finished tasks");
    for(unsigned i=0;i<taskSlots+1;++i) routeText(t,"task something",false);
    check(t.utilities.notes[taskSlots-1].used && strstr(t.interaction.answer,"full")!=nullptr,"the list holds sixteen tasks and says when it is full");
    Model toggle;toggle.now=1000;routeText(toggle,"task water plants",false);
    auto out=routeInput(toggle,InteractionInput::touch({ActionType::TaskToggle,0}),false);
    check(toggle.utilities.notes[0].done && out.changed,"tapping a task ticks it off and saves");
    routeInput(toggle,InteractionInput::touch({ActionType::TaskToggle,0}),false);check(!toggle.utilities.notes[0].done,"tapping it again brings it back");
    check(routeInput(toggle,InteractionInput::touch({ActionType::TaskToggle,9}),false).route==Route::Suppressed,"an empty task slot cannot be toggled");
    toggle.settings.mode=Mode::Badge;
    check(routeInput(toggle,InteractionInput::touch({ActionType::TaskToggle,0}),false).route==Route::Suppressed && !toggle.utilities.notes[0].done,"tasks stay private in Badge Mode");
    // Reminders keep their words as typed, whichever way round they are said.
    Model r;r.now=1000;routeText(r,"remind me to Call Mum in 5 minutes",false);
    check(r.utilities.reminders[0].used && r.utilities.reminders[0].delay==300000 && !strcmp(r.utilities.reminders[0].text,"Call Mum"),"remind me to X in N minutes");
    routeText(r,"remind five minutes to stretch",false);check(r.utilities.reminders[1].delay==300000,"the original remind grammar still works");
    // Persistence: sixteen tasks round trip, and an eight-slot card still loads.
    PersistentState s;for(unsigned i=0;i<taskSlots;++i) {s.utilities.notes[i].used=true;snprintf(s.utilities.notes[i].text,65,"task %u with a longer description to fill the slot out",i);}
    uint8_t bytes[4096];const size_t size=encodeState(s,bytes,sizeof(bytes));PersistentState back;
    check(size && decodeState(bytes,size,back) && !strcmp(back.utilities.notes[15].text,s.utilities.notes[15].text),"sixteen full tasks fit the saved state and come back");
    PersistentState legacy;legacy.utilities.notes[0].used=true;strcpy(legacy.utilities.notes[0].text,"from an older card");
    char json[4096];size_t used=encodeState(legacy,reinterpret_cast<uint8_t*>(json),sizeof(json));json[used]=0;
    std::string eight(json);const size_t notesAt=eight.find("\"notes\":[");size_t cut=notesAt;
    for(unsigned i=0;i<8 && cut!=std::string::npos;++i) cut=eight.find('}',cut+1);
    if(cut!=std::string::npos) {const size_t end=eight.find(']',cut);eight.erase(cut+1,end-cut-1);}
    PersistentState old;check(decodeState(reinterpret_cast<const uint8_t*>(eight.data()),eight.size(),old) && !strcmp(old.utilities.notes[0].text,"from an older card") && !old.utilities.notes[8].used,
          "a card saved with eight task slots still loads");
    // Landscape rotation: any split into areas makes the same panel frame as
    // rotating the whole screen, and each pixel lands where touch expects it.
    static lv_color_t logical[480*320],whole[320*480],parts[320*480];
    for(int i=0;i<480*320;++i) logical[i].full=uint16_t(i*2654435761u>>16);
    rotateArea(logical,whole,{0,0,479,319});
    bool mapped=true;for(int y=0;y<320;y+=37) for(int x=0;x<480;x+=41) mapped&=whole[(479-x)*320+y].full==logical[y*480+x].full;
    check(mapped,"landscape pixel (x,y) lands at panel (y,479-x)");
    std::memset(parts,0,sizeof(parts));
    const lv_area_t areas[]={{0,0,479,99},{0,100,200,319},{201,100,479,250},{201,251,479,319}};
    for(const auto &a:areas) rotateArea(logical,parts,a);
    check(!std::memcmp(parts,whole,sizeof(parts)),"rotating changed areas matches rotating the whole frame");
    std::memcpy(parts,whole,sizeof(parts));logical[123*480+7].full^=0xffff;rotateArea(logical,parts,{3,120,17,130});
    check(parts[(479-7)*320+123].full==logical[123*480+7].full && !std::memcmp(parts,whole,((479-17)*320)*sizeof(lv_color_t)),"a small area touches only its own panel pixels");
}
// Advances the model clock and lets the face ease to where it is going.
static void settle(Ui &ui,Model &m,unsigned frames=14) {for(unsigned i=0;i<frames;++i) {m.now+=50;ui.update();lv_tick_inc(50);lv_timer_handler();}}
static void deskFixture(Model &m) {
    m={};m.now=500000;m.lastInput=m.now;m.hour=9;m.minute=41;strcpy(m.clock,"09:41");strcpy(m.date,"Sat, September 26");
    m.displayReady=m.touchReady=true;m.voice.configured=true;m.voice.audio=true;m.network.connected=true;m.durableReady=true;
    for(const char *t:{"task Order PLA filament","task Reply to Dana about the NAS","task Replace UPS battery"}) routeText(m,t,false);
    m.interaction={};m.companion={};
    for(unsigned i=0;i<8;++i) if(i!=3 && i!=4 && i!=5 && i!=6) {
        auto &o=m.network.lab.items[i];o.received=true;o.health=Health::Healthy;o.at=m.now;o.observedUnix=1790000000;strcpy(o.detail,"Fixture");
    }
    m.timers.start("tea",192,m.now);
}
static void deskScreens(Ui &ui,Model &m,bool wide,const char *prefix) {
    char name[64];auto shot=[&](const char *what) {snprintf(name,sizeof(name),"%s-%s",prefix,what);capture(name);};
    deskFixture(m);m.settings.deskLandscape=wide;m.page=Page::Home;ui.rebuild();settle(ui,m);shot("content");
    check(matchesFullRepaint("companion at rest"),"the resting companion repaints exactly what changed");
    // A resting face stops repainting: nothing moved, nothing invalidated.
    m.now+=100;ui.update();lv_refr_now(nullptr);m.now+=100;ui.update();
    check(!lv_disp_get_default()->inv_p,"a resting face invalidates nothing");
    m.behavior.blinkUntil=m.now+300;settle(ui,m,2);check(matchesFullRepaint("blink"),"a blink repaints the eyes it closes");
    m.behavior.blinkUntil=0;m.behavior.lookX=4;m.behavior.lookY=-2;settle(ui,m,3);check(matchesFullRepaint("glance"),"a glance mid-ease repaints the pupils it moves");
    m.behavior.lookX=m.behavior.lookY=0;
    m.voice.state=VoiceState::Listening;m.voice.rms=1200;settle(ui,m);shot("listening");
    check(matchesFullRepaint("listening"),"listening waves repaint as they pulse");
    m.voice.state=VoiceState::Idle;m.interaction.state=Interaction::AskingLocalAi;settle(ui,m);shot("thinking");
    check(matchesFullRepaint("thinking"),"thinking dots repaint as they climb");
    m.interaction.state=Interaction::Reply;strcpy(m.interaction.answer,"Your NAS pool is healthy. The last backup finished at 2:14 this morning.");
    m.companion.replyAt=m.now;m.voice.state=VoiceState::Speaking;settle(ui,m);shot("speaking");
    check(matchesFullRepaint("speaking"),"a speaking mouth repaints each frame");
    m.voice.state=VoiceState::Idle;m.interaction={};
    m.timers.timers[0].remaining=0;m.timers.alerts=1;strcpy(m.timers.names[0],"tea");settle(ui,m);shot("delighted");
    check(matchesFullRepaint("delighted"),"a delighted bounce and its sparkles repaint");
    m.timers.alerts=0;routeInput(m,InteractionInput::touch({ActionType::Dismiss}),false);
    auto &nas=m.network.lab.items[2];nas.health=Health::Failed;strcpy(nas.detail,"Pool degraded: mirror offline");
    companionReact(m,DeskMood::Concerned,"Storage / NAS: Pool degraded: mirror offline",9000);settle(ui,m);shot("concerned");
    check(matchesFullRepaint("concerned"),"a worried face repaints with its tilted lids");
    nas.health=Health::Healthy;m.companion={};m.hour=23;m.lastInput=m.now-70000;settle(ui,m);shot("sleepy");
    check(matchesFullRepaint("sleepy"),"drifting Zzz repaint as they rise");
    m.hour=9;m.lastInput=m.now;companionReact(m,DeskMood::Surprised,"Reminder: Stand up and stretch",12000);settle(ui,m);shot("surprised");check(matchesFullRepaint("surprised"),"a surprised face repaints exactly");
    companionReact(m,DeskMood::Happy,"Nice! One down.",3000);settle(ui,m);shot("happy");check(matchesFullRepaint("happy"),"a happy squint repaints exactly");
    m.companion={};settle(ui,m);
    // Touch: the face talks, the words open the conversation, the tiles open what they show.
    lastAction={ActionType::Pet};lv_event_send(ui.faceObject(),LV_EVENT_CLICKED,nullptr);check(lastAction.type==ActionType::Talk,"tapping Petey's face starts a voice request");
    click("TASKS");check(lastAction.type==ActionType::Glance && lastAction.value==0,"the tasks tile sends its glance");
    // The task list.
    routeText(m,"done filament",false);routeText(m,"task Book the eye exam",false);m.interaction={};
    m.page=Page::Tasks;ui.update();settle(ui,m,2);shot("tasks");
    check(findText(lv_scr_act(),"Reply to Dana about the NAS")!=nullptr && findText(lv_scr_act(),"Clear done")!=nullptr,"the list shows open tasks and offers to clear done ones");
    lv_event_send(lv_obj_get_parent(findText(lv_scr_act(),"Replace UPS battery")),LV_EVENT_CLICKED,nullptr);
    check(lastAction.type==ActionType::TaskToggle && lastAction.value==2,"tapping a task row toggles that slot");
    routeInput(m,InteractionInput::touch({ActionType::TaskToggle,2}),false);ui.update();settle(ui,m,1);
    check(findText(lv_scr_act(),"Replace UPS battery")!=nullptr && ui.tasksCurrent(),"ticking a task off rebuilds the list");
    for(auto &n:m.utilities.notes) n={};ui.update();settle(ui,m,2);shot("tasks-empty");
    check(findText(lv_scr_act(),"Nothing on your list.")!=nullptr,"an empty list says how to add to it");
    click(LV_SYMBOL_PLUS "  Add task");check(findText(lv_scr_act(),"Add a task")!=nullptr,"Add task opens the keyboard for a task");
    m.page=Page::Home;ui.rebuild();settle(ui,m,2);
}
static void deskCompanionScreens(Ui &ui,Model &m,void (*wide)(bool)) {
    deskScreens(ui,m,false,"desk-companion");
    wide(true);deskScreens(ui,m,true,"desk-wide");
    m.settings.deskLandscape=false;wide(false);m.page=Page::Home;ui.rebuild();
}
