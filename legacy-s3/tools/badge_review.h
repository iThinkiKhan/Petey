#include "Config.h"
#include <filesystem>
#include <chrono>
static void badgeBurstReview(Ui &ui,Model &m);
static void patchReview(Ui &ui,Model &m);
static void treatsReview(Ui &ui,Model &m);
static void booReview(Ui &ui,Model &m);
#include "core/BooDetector.h"
#include "core/Sfx.h"
#include "ui/SoitLogo.h"
#include <vector>
#include <functional>
// Representative real firmware pages, plus navigation and layout assertions.
static void badgeReview(Ui &ui,Model &m) {
    m={};m.settings.mode=Mode::Badge;m.now=22000;m.unixTime=1789300000;
    ui.asset(AssetTile{});
    auto shot=[&](const char *name) {m.now+=100;ui.rebuild();capture(name);};
    shot("badge-polish-home");
    click("Scan to connect");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Website),"badge contact button opens QR");
    click("Explore");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Gladiator),"badge Explore opens the Gladiator display");
    click("Connect");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Website),"persistent badge navigation opens contact page");
    m.page=Page::Projects;
    for(unsigned i=0;i<projectCount;++i) {
        m.selectedProject=i;char name[48];snprintf(name,sizeof(name),"badge-polish-project-%u",i+1);shot(name);
        auto *heading=findText(lv_scr_act(),projects[i].name);
        auto *body=findText(lv_scr_act(),projects[i].description);
        lv_obj_update_layout(lv_scr_act());
        check(heading && lv_obj_get_height(heading)<=30,"project title fits a single line");
        check(body && lv_obj_get_y(body)+lv_obj_get_height(body)<(config::halloweenBadge?351:212),
              "entire project description fits above progress marker");
    }
    click("< Previous");check(lastAction.type==ActionType::ProjectNext && lastAction.value==-1,"previous story emits reverse navigation");
    click("Next story >");check(lastAction.type==ActionType::ProjectNext && lastAction.value==1,"next story emits forward navigation");
    m.page=Page::Website;shot("badge-polish-connect");
    m.page=Page::Moods;shot("badge-polish-moods");
    check(findText(lv_scr_act(),"Meet Petey")!=nullptr,"wearable interaction invites a tap");
    click("BOO!");check(lastAction.type==ActionType::Pet && lastAction.value==1,"Boo button emits a touch choice");
    routeInput(m,InteractionInput::touch(lastAction),false);m.now+=100;ui.update();
    check(m.page==Page::Moods && m.behavior.expression==Expression::Playful && findText(lv_scr_act(),"BOO! YOU FOUND ME."),"Boo reacts without moving the badge");
    click("TREAT!");routeInput(m,InteractionInput::touch(lastAction),false);m.now+=100;ui.update();
    check(m.behavior.expression==Expression::Happy && findText(lv_scr_act(),"SWEET! HAPPY HALLOWEEN."),"Treat changes Petey's face");
    click("HELLO!");routeInput(m,InteractionInput::touch(lastAction),false);m.now+=100;ui.update();
    check(m.behavior.expression==Expression::Curious && findText(lv_scr_act(),"HI, I'M PETEY."),"Hello changes Petey's face");
    shot("badge-polish-moods-hello");
    m.page=Page::Home;routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);
    check(m.page==Page::Home,"tapping the badge face stays on the identity screen");
    m.now+=3000; // Let that burst land; the captures below show resting pages.
    m.page=Page::Radio;
    m.network.scanValid=true;m.network.count=3;m.network.scanAt=m.now;
    const int rssi[]={-44,-63,-81};
    for(unsigned i=0;i<3;++i) {std::snprintf(m.network.aps[i].ssid,33,"fixture-%u",i);m.network.aps[i].rssi=rssi[i];m.network.aps[i].channel=1+5*int(i);}
    m.ble.valid=true;m.ble.count=4;m.ble.at=m.now;
    for(unsigned i=0;i<4;++i) {std::snprintf(m.ble.devices[i].name,33,"tag-%u",i);m.ble.devices[i].rssi=-50-9*int(i);}
    shot("badge-polish-signals");
    for(unsigned i=0;i<10;++i) {m.now+=40;ui.update();lv_refr_now(nullptr);}
    m.now+=100;ui.update();   // one last tick, so both pictures are of the same moment
    check(matchesFullRepaint("radar"),"the radar's sweep leaves no stale pixels");
    check(findText(lv_scr_act(),"3 Wi-Fi ghosts  /  4 Bluetooth bats") && !findText(lv_scr_act(),"fixture-0"),
          "the ghost detector counts what it finds and never shows a name");
    m.network={};m.ble={};
    m.page=Page::Treats;shot("badge-polish-treats");
    click("Ghost detector");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Radio),"nearby signals are a treat: the ghost detector");
    click("Meet Petey");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Moods),"Treats opens Meet Petey");
    click("Carve a pumpkin");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Carve),"Treats opens pumpkin carving");
    click("Crystal ball");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Crystal),"Treats opens the crystal ball");
    m.page=Page::Settings;shot("badge-polish-settings");
    check(findText(lv_scr_act(),"Test chime")==nullptr,"badge settings contain public controls only");
    const auto before=actionCount;click("Desk Mode");check(actionCount==before,"polished badge exit still requires confirmation");capture("badge-polish-exit");
    click("Stay in Badge");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Home),"exit dialog can return to the public badge");
    m.page=Page::Home;m.hardware.power={true,true,false,false,8,3500};shot("badge-polish-low-battery");
    Notification publicNote;snprintf(publicNote.id,sizeof(publicNote.id),"public-fixture");snprintf(publicNote.source,sizeof(publicNote.source),"SOIT");
    snprintf(publicNote.text,sizeof(publicNote.text),"Welcome! Explore the project stories.");publicNote.timestamp=m.unixTime-45;publicNote.expires=m.unixTime+300;
    publicNote.receivedAt=m.now-45000;publicNote.ttlMs=300000;publicNote.privacy=Privacy::Public;m.notifications.put(publicNote);m.hardware.power={};
    strcpy(m.notice,"PRIVATE BADGE TEST");m.noticeAt=m.now;shot("badge-polish-public-note");
    std::string text;auto collect=[&](auto &&self,lv_obj_t *o)->void {
        if(lv_obj_check_type(o,&lv_label_class)) text+=lv_label_get_text(o);
        for(unsigned i=0;i<lv_obj_get_child_cnt(o);++i) self(self,lv_obj_get_child(o,i));
    };collect(collect,lv_scr_act());
    check(text.find("PRIVATE BADGE TEST")==std::string::npos && text.find("SOIT / 45s:")!=std::string::npos,"public notice shows age while private notice stays hidden");
    badgeBurstReview(ui,m);
}
// Pumpkin bursts: what a tap, a combo, a shake and an idle peek each do, plus
// sampled frames for review. PETEY_BURST_FRAMES=1 also writes a 40 ms frame
// sequence of a five-tap party for tools/capture_burst.py to animate.
static void badgeBurstReview(Ui &ui,Model &m) {
    m={};m.settings.mode=Mode::Badge;m.page=Page::Home;m.now=40000;m.lastInput=m.now;ui.rebuild();
    auto *counter=findText(lv_scr_act(),"BE THE FIRST TO POP A PUMPKIN");
    check(counter!=nullptr,"the badge invites the first pumpkin pop");
    if(counter) lv_event_send(lv_obj_get_parent(counter),LV_EVENT_CLICKED,nullptr);
    check(lastAction.type==ActionType::Pet && lastAction.value==-1,"the whole night sky is Petey's touch target");
    // A known seed, so the first tap is a plain pumpkin burst for the frames.
    m.behavior.random=0x2A;m.behavior.finaleIn=40;
    uint32_t tapped=m.now;
    for(unsigned tries=0;tries<50;++tries) {
        m.cues.clear();m.tally={};m.behavior.burstSeed=0;m.behavior.combo=0;
        routeInput(m,InteractionInput::touch(lastAction),false);
        if(BurstKind(m.behavior.burstKind)==BurstKind::Pumpkins) break;
    }
    check(badgeBursting(m) && BurstKind(m.behavior.burstKind)==BurstKind::Pumpkins && m.tally.popped==burstPlan(BurstKind::Pumpkins).pumpkins,
          "a face tap throws pumpkins and counts exactly those thrown");
    check(m.cues.count>=1 && m.cues.items[0].sound==Sfx::Pop && m.cues.items[0].at==tapped,"the tap is answered with a sound at once");
    check(m.tally.revision>0 && m.tally.changedAt==tapped,"a pop marks the tally for saving");
    auto frame=[&](uint32_t at,const char *name) {m.now=tapped+at;m.lastInput=m.now;ui.update();capture(name);};
    frame(40,"badge-burst-0040");frame(160,"badge-burst-0160");
    check(findText(lv_scr_act(),burstCaption(m.behavior))!=nullptr,"Petey's bubble reacts to the tap");
    check(findText(lv_scr_act(),"20 PUMPKINS POPPED")!=nullptr,"the popped counter updates at once");
    frame(360,"badge-burst-0360");frame(620,"badge-burst-0620");frame(1000,"badge-burst-1000");frame(1500,"badge-burst-1500");
    check(matchesFullRepaint("burst"),"partial redraws during a burst match a full repaint");
    m.now=tapped+burstPlan(BurstKind::Pumpkins).duration;check(!badgeBursting(m),"a single burst finishes");
    bool cleared=true;
    for(uint8_t k=0;k<=uint8_t(BurstKind::Finale);++k) for(uint32_t seed=1;seed<400;seed+=3)
        for(unsigned i=0;i<burstParticles(BurstKind(k));++i) {
            const auto q=burstParticle(BurstKind(k),seed*2654435761u,i,burstPlan(BurstKind(k)).duration,160,194,97,66);
            if(q.visible && cleared) std::printf("  burst %u seed %u particle %u still at %.0f,%.0f\n",unsigned(k),seed,i,q.x,q.y);
            cleared=cleared && !q.visible;
        }
    check(cleared,"every burst, bats and finale included, leaves the screen before it ends");
    // Random effects: over many separate taps every variant turns up, and the
    // hidden countdown always ends in the finale within twenty taps.
    {
        Model r;r.settings.mode=Mode::Badge;r.page=Page::Home;r.now=5000;
        bool seen[unsigned(BurstKind::Finale)+1]={};unsigned sinceFinale=0,longest=0,finales=0;
        for(unsigned i=0;i<600;++i) {
            r.now+=6000;badgeTap(r);seen[r.behavior.burstKind]=true;
            if(BurstKind(r.behavior.burstKind)==BurstKind::Finale) {++finales;longest=std::max(longest,sinceFinale+1);sinceFinale=0;}
            else ++sinceFinale;
        }
        check(seen[unsigned(BurstKind::Pumpkins)] && seen[unsigned(BurstKind::Bats)] && seen[unsigned(BurstKind::Ghosts)] &&
              seen[unsigned(BurstKind::Candy)] && seen[unsigned(BurstKind::Sparkle)],"face taps draw every effect at random");
        check(finales>=20 && longest<=29,"the jack-in-the-box always comes, but never on a predictable tap");
        unsigned echoes=0;
        for(uint32_t seed=1;seed<200;++seed) if((seed*2654435761u>>16)&1) ++echoes;
        check(echoes>60 && echoes<140,"about half of ordinary bursts get a surprise second wave");
    }
    // Five quick taps build a combo and end in a party.
    m.now+=2000;tapped=m.now;m.behavior.finaleIn=60;m.tally={};
    for(unsigned i=0;i<5;++i) {m.now=tapped+i*350;routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);}
    check(m.behavior.combo==5 && BurstKind(m.behavior.burstKind)==BurstKind::Party,"the fifth quick tap is a pumpkin party");
    tapped=m.now;frame(200,"badge-party-0200");
    check(findText(lv_scr_act(),"PUMPKIN PARTY!")!=nullptr,"the party has its own caption");
    frame(700,"badge-party-0700");frame(1200,"badge-party-1200");
    check(matchesFullRepaint("party"),"partial redraws during a party match a full repaint");
    {
        // Host timing only: a ratio, not the board's frame time.
        auto cost=[&](uint32_t at) {
            m.now=tapped+at;ui.update();
            const auto start=std::chrono::steady_clock::now();
            for(unsigned i=0;i<20;++i) {lv_obj_invalidate(lv_scr_act());lv_refr_now(nullptr);}
            return std::chrono::duration<double,std::local_ai>(std::chrono::steady_clock::now()-start).count()/20;
        };
        const double busy=cost(420),rest=cost(4000);
        std::printf("  host render: resting face %.0f us, party peak %.0f us (%.1fx)\n",rest,busy,busy/rest);
    }
    // A slow tap starts over rather than extending the combo.
    m.now+=3000;routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);
    check(m.behavior.combo==1 && BurstKind(m.behavior.burstKind)!=BurstKind::Party,"a combo lapses after a pause");
    // The jack-in-the-box finale.
    m.now+=4000;m.behavior.finaleIn=1;m.cues.clear();tapped=m.now;
    routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);
    check(badgeFinale(m) && m.behavior.finaleIn>=14 && m.behavior.finaleIn<=29,"the countdown's last tap springs the finale and draws the next");
    bool timed=m.cues.count==5;
    const Sfx order[]={Sfx::Crank,Sfx::Pop,Sfx::Cackle,Sfx::Takeover,Sfx::Candy};
    const uint32_t when[]={0,finalePopMs,finalePopMs+90,finaleTakeoverMs,finaleReturnMs};
    for(unsigned i=0;i<5 && timed;++i) timed=m.cues.items[i].sound==order[i] && m.cues.items[i].at==tapped+when[i];
    check(timed,"the finale's sounds are scheduled with the show");
    const uint32_t countdown=m.behavior.finaleIn,popped=m.tally.popped;
    m.now+=100;routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);
    check(badgeFinale(m) && m.behavior.finaleIn==countdown && m.tally.popped==popped,"taps during the finale do not interrupt it");
    frame(150,"badge-finale-0150");check(findText(lv_scr_act(),"Uh oh...")!=nullptr,"Petey trembles before the lid pops");
    frame(450,"badge-finale-0450");frame(1000,"badge-finale-1000");frame(1700,"badge-finale-1700");
    check(findText(lv_scr_act(),"Hee hee hee!")!=nullptr,"the witch cackles in Petey's bubble");
    // At a real 30 ms pace, through the flight and across the moon scene,
    // which after its first paint repaints only the witch and the bats.
    auto pace=[&](uint32_t from,uint32_t to,auto &&at) {
        for(uint32_t t=from;t<to;t+=30) {m.now=tapped+t;m.lastInput=m.now;ui.update();lv_refr_now(nullptr);at(t);}
    };
    pace(1760,2700,[&](uint32_t at) {
        if(at==2030) check(matchesFullRepaint("witch flight"),"the flying witch leaves no stale pixels");
        if(at==2450) check(matchesFullRepaint("takeover"),"the moon scene keeps moving and never freezes on the lightning flash");
    });
    frame(2700,"badge-finale-2700");
    check(matchesFullRepaint("takeover capture"),"the captured moon scene is exactly what a full repaint draws");
    auto *cheer=findText(lv_scr_act(),"HAPPY HALLOWEEN!");
    check(cheer && !lv_obj_has_flag(lv_obj_get_parent(cheer),LV_OBJ_FLAG_HIDDEN),"the whole screen is taken over for a moment");
    lv_obj_update_layout(lv_scr_act());
    check(cheer && lv_obj_get_width(lv_obj_get_parent(cheer))==320 && lv_obj_get_height(lv_obj_get_parent(cheer))==480 &&
          lv_obj_get_index(lv_obj_get_parent(cheer))==lv_obj_get_child_cnt(lv_obj_get_parent(lv_obj_get_parent(cheer)))-1,
          "the takeover covers the dock too and sits above everything");
    pace(2730,3540,[&](uint32_t at) {
        if(at==3000) check(matchesFullRepaint("witch over the moon"),"the witch crossing the moon leaves no trail");
        if(at==3480) check(matchesFullRepaint("bats over the moon"),"the moon's bats and the witch's exit leave no trail");
    });
    frame(3700,"badge-finale-3700");
    check(cheer && lv_obj_has_flag(lv_obj_get_parent(cheer),LV_OBJ_FLAG_HIDDEN),"the takeover lasts about a second");
    frame(4400,"badge-finale-4400");
    check(matchesFullRepaint("finale"),"after the takeover, nothing of it is left behind");
    // The idle peek, the shake and Meet Petey's choices.
    const uint32_t before=m.tally.popped;
    m.now+=30000;m.lastInput=m.now-25000;m.cues.clear();tickBehavior(m);
    check(badgeBursting(m) && BurstKind(m.behavior.burstKind)==BurstKind::Peek && m.tally.popped==before && !m.cues.count,
          "an idle badge peeks silently and does not count it");
    tapped=m.now;frame(350,"badge-burst-peek");
    m.now+=30000;m.lastInput=m.now;tickBehavior(m);check(!badgeBursting(m),"a badge in use does not peek");
    m.hardware.motion.valid=true;m.hardware.motion.x=2.5f;m.hardware.motion.z=1.2f;tickBehavior(m);
    check(badgeBursting(m),"shaking the badge sets off a burst");
    m.hardware.motion={};
    m.page=Page::Moods;m.now+=6000;ui.rebuild();
    click("BOO!");routeInput(m,InteractionInput::touch(lastAction),false);
    check(BurstKind(m.behavior.burstKind)==BurstKind::Ghosts,"Boo sends ghosts");tapped=m.now;frame(600,"badge-moods-boo");
    m.now+=4000;click("TREAT!");routeInput(m,InteractionInput::touch(lastAction),false);
    check(BurstKind(m.behavior.burstKind)==BurstKind::Candy,"Treat rains candy corn");tapped=m.now;frame(900,"badge-moods-treat");
    // Bats get their own frame.
    m.page=Page::Home;m.now+=5000;ui.rebuild();m.lastInput=m.now;badgeBurst(m,BurstKind::Bats,true);tapped=m.now;frame(420,"badge-burst-bats");
    {
        // Every kind of burst with each of its three endings, then a resting
        // face that blinks and follows the badge's tilt, at the real 30 ms
        // pace. Petey repaints only the part of the carving that changed, so
        // any change it misses shows against a full repaint.
        bool clean=true;uint32_t at=m.now+5000;
        auto sweep=[&](uint32_t to,const char *what) {
            for(unsigned n=0;at<to && clean;at+=30,++n) {
                m.now=at;m.lastInput=m.now;ui.update();lv_refr_now(nullptr);
                if(n%5==4) clean=matchesFullRepaint(what);
            }
        };
        const BurstKind kinds[]={BurstKind::Pumpkins,BurstKind::Combo,BurstKind::Party,BurstKind::Candy,BurstKind::Ghosts,
                                 BurstKind::Sparkle,BurstKind::Peek,BurstKind::Bats,BurstKind::Scared};
        for(auto kind:kinds) for(uint32_t ending=0;ending<3;++ending) {
            // Consecutive values of seed>>8 give all three endings.
            auto &b=m.behavior;b.burstKind=uint8_t(kind);b.burstSeed=0x5EED0000u+(ending<<8);b.burstAt=at;b.combo=4;
            sweep(at+burstPlan(kind).duration+300,"pose sweep");
        }
        m.behavior.burstSeed=0;
        for(unsigned k=0;k<40 && clean;++k) {
            m.hardware.motion.valid=true;m.hardware.motion.x=std::sin(k*0.7f)*0.9f;m.hardware.motion.y=std::cos(k*0.5f)*0.8f;
            if(k%9==0) m.behavior.blinkUntil=at+120;
            sweep(at+90,"resting pose sweep");
        }
        m.hardware.motion={};m.now=at;
        check(clean,"Petey's poses repaint only what changed and leave nothing stale");
    }
    if(std::getenv("PETEY_BURST_FRAMES")) {
        std::filesystem::create_directories("evidence/burst");
        m={};m.settings.mode=Mode::Badge;m.page=Page::Home;m.now=60000;m.lastInput=m.now;ui.rebuild();
        m.behavior.random=0x5EED;m.behavior.finaleIn=7;
        const uint32_t start=m.now;unsigned taps=0;
        // Single taps, a combo, then the tap that springs the jack-in-the-box.
        const uint32_t tapAt[]={400,2000,3600,3950,4300,4650,5000,7800};
        for(uint32_t t=0;t<=13200;t+=40) {
            m.now=start+t;m.lastInput=m.now;
            if(taps<8 && t>=tapAt[taps]) {routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);++taps;}
            tickBehavior(m);m.behavior.blinkUntil=0;ui.update();
            char name[48];std::snprintf(name,sizeof(name),"burst/frame-%04u",unsigned(t/40));capture(name);
        }
    }
    patchReview(ui,m);
}
// Pumpkin Patch, its tally and "tonight's" best, plus the sounds and settings
// the badge now saves.
static void patchReview(Ui &ui,Model &m) {
    m={};m.settings.mode=Mode::Badge;m.page=Page::Home;m.now=90000;m.lastInput=m.now;m.unixTime=1789300000;ui.rebuild();
    click("Game");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Patch),"the Game tab opens Pumpkin Patch");
    m.page=Page::Patch;ui.update();capture("badge-patch-ready");
    check(findText(lv_scr_act(),"Smash the pumpkins!") && findText(lv_scr_act(),"START"),"the game explains itself before it starts");
    click("START");check(lastAction.type==ActionType::PatchStart,"Start begins a round");
    routeInput(m,InteractionInput::touch(lastAction),false);ui.update();
    check(m.patch.phase==PatchPhase::Playing && m.patch.count>=30 && m.cues.count && m.cues.items[m.cues.count-1].sound==Sfx::Start,
          "a round is planned from its seed and starts with a sound");
    bool overlap=false;
    for(unsigned i=0;i<m.patch.count;++i) for(unsigned j=i+1;j<m.patch.count;++j) {
        const auto &a=m.patch.spawns[i],&b=m.patch.spawns[j];
        overlap=overlap || (a.cell()==b.cell() && b.at<a.at+a.lifeMs());
    }
    check(!overlap,"two things never share a hole at once");
    capture("badge-patch-go");
    // Hit what is showing at a moment; a tap on an empty hole changes nothing.
    auto showing=[&](PatchKind kind,uint32_t &at)->int {
        for(unsigned i=0;i<m.patch.count;++i) if(m.patch.spawns[i].kind()==kind && !m.patch.hit(i)) {at=m.patch.spawns[i].at+120;return int(i);}
        return -1;
    };
    uint32_t at=0;const int pumpkin=showing(PatchKind::Pumpkin,at);
    m.now=m.patch.startedAt+at;const uint32_t tallyBefore=m.tally.popped;
    int empty=-1;for(int c=0;c<9 && empty<0;++c) {bool busy=false;for(unsigned i=0;i<m.patch.count;++i) busy=busy || (int(m.patch.spawns[i].cell())==c && m.patch.spawns[i].showing(at));if(!busy) empty=c;}
    if(empty>=0) {routeInput(m,InteractionInput::touch({ActionType::PatchHit,empty}),false);}
    check(m.patch.score==0,"a tap on an empty hole scores nothing");
    ui.update();capture("badge-patch-playing");
    routeInput(m,InteractionInput::touch({ActionType::PatchHit,int(m.patch.spawns[pumpkin].cell())}),false);
    check(m.patch.score==1 && m.patch.hit(unsigned(pumpkin)) && m.tally.popped==tallyBefore+1,"smashing a pumpkin scores one and adds to the tally");
    routeInput(m,InteractionInput::touch({ActionType::PatchHit,int(m.patch.spawns[pumpkin].cell())}),false);
    check(m.patch.score==1,"a smashed pumpkin cannot be scored twice");
    m.now+=120;ui.update();capture("badge-patch-hit");
    for(unsigned i=0;i<12;++i) {m.now+=40;ui.update();lv_refr_now(nullptr);}
    m.now+=100;ui.update();   // one last tick, so both pictures are of the same moment
    check(matchesFullRepaint("game"),"partial redraws during a game round match a full repaint");
    const int bat=showing(PatchKind::Bat,at);
    if(bat>=0) {m.now=m.patch.startedAt+at;routeInput(m,InteractionInput::touch({ActionType::PatchHit,int(m.patch.spawns[bat].cell())}),false);}
    check(bat>=0 && m.patch.score==0 && m.cues.items[m.cues.count-1].sound==Sfx::Buzz,"a bat costs points but never takes the score below zero");
    const int ghost=showing(PatchKind::Ghost,at);
    if(ghost>=0) {m.now=m.patch.startedAt+at;routeInput(m,InteractionInput::touch({ActionType::PatchHit,int(m.patch.spawns[ghost].cell())}),false);}
    check(ghost>=0 && m.patch.score==3,"a ghost is worth three");
    m.now=m.patch.startedAt+patchRoundMs;tickBehavior(m);ui.update();capture("badge-patch-over");
    check(m.patch.phase==PatchPhase::Over && m.patch.newBest && m.tally.best==3 && m.tally.bestAt==m.unixTime,"the round ends on time and sets tonight's best");
    check(findText(lv_scr_act(),"NEW BEST TONIGHT!") && findText(lv_scr_act(),"Play again"),"the end card celebrates and offers another go");
    patchStart(m);m.now=m.patch.startedAt+patchRoundMs;tickBehavior(m);
    check(!m.patch.newBest && m.tally.best==3,"a lower score leaves the best alone");
    m.unixTime+=13*3600;check(tonightBest(m)==0,"tonight's best lapses by the next evening");
    // More holds the project stories now, and the sound switch.
    m.unixTime-=13*3600;m.page=Page::Settings;ui.update();
    check(findText(lv_scr_act(),"Sounds: on")!=nullptr,"badge sounds start on and can be switched off");
    // Sounds: each built-in effect is present, loud enough, unclipped and clickless.
    bool sounds=true;unsigned clips=0;
    for(unsigned k=0;k<unsigned(Sfx::Count);++k) for(unsigned variant=0;variant<sfxVariantCount(Sfx(k));++variant,++clips) {
        const size_t n=sfxSamples(Sfx(k));std::vector<int16_t> pcm(n);std::vector<float> scratch(n);
        synthesize(Sfx(k),variant,pcm.data(),scratch.data());int peak=0;double energy=0;size_t active=0;
        for(auto v:pcm) peak=std::max(peak,std::abs(int(v)));
        for(auto v:pcm) if(std::abs(int(v))>peak/50) {energy+=double(v)*v;++active;}
        const int rms=active?int(std::sqrt(energy/active)):0;
        // Matched to the curated card WAVs' active loudness (0.085 of full
        // scale), with peaks held to 0.36 so the codec's gain and overlapping
        // sounds have room (docs/SOUNDS.md).
        const bool ok=n>1000 && rms>2300 && rms<3000 && peak<=11900 && std::abs(pcm.front())<300 && std::abs(pcm.back())<300;
        if(!ok) std::printf("  sound %s-%u: %u samples, peak %d, rms %d, ends %d/%d\n",sfxNames[k],variant+1,unsigned(n),peak,rms,pcm.front(),pcm.back());
        sounds=sounds && ok;
        if(std::getenv("PETEY_SFX_PREVIEW")) {
            std::filesystem::create_directories("evidence/sfx");
            std::vector<uint8_t> wave(44+n*2);wav::header(wave.data(),uint32_t(n*2));memcpy(wave.data()+44,pcm.data(),n*2);
            char path[64];std::snprintf(path,sizeof(path),"evidence/sfx/%s-%u.wav",sfxNames[k],variant+1);
            if(FILE *f=std::fopen(path,"wb")) {std::fwrite(wave.data(),1,wave.size(),f);std::fclose(f);}
        }
    }
    check(sounds && clips>=35,"every built-in sound variant is present, evenly loud, and starts and ends without a click");
    SoundCues cues;for(unsigned i=0;i<10;++i) cues.push(Sfx::Pop,100+i);
    SoundCue cue;cues.push(Sfx::Boo,50);
    check(cues.count==8 && cues.due(99,cue)==false && cues.due(100,cue) && cue.at==100,"cues are bounded and play in order when due");
    PersistentState saved;saved.settings.badgeSounds=false;uint8_t bytes[4096];const size_t size=encodeState(saved,bytes,sizeof(bytes));
    PersistentState restored;
    saved.settings.badgeVolume=17;const size_t sized=encodeState(saved,bytes,sizeof(bytes));
    check(size && sized && decodeState(bytes,sized,restored) && !restored.settings.badgeSounds && restored.settings.badgeVolume==17,
          "the badge sound switch and its volume survive the SD round trip");
    std::string text(reinterpret_cast<char*>(bytes),sized);auto field=text.find(",\"sfx\":false");
    if(field!=std::string::npos) text.erase(field,12);
    const auto level=text.find(",\"sfx_volume\":17");if(level!=std::string::npos) text.erase(level,16);
    PersistentState older;
    check(field!=std::string::npos && level!=std::string::npos && decodeState(reinterpret_cast<const uint8_t*>(text.data()),text.size(),older) &&
          older.settings.badgeSounds && older.settings.badgeVolume==45,"cards saved before sounds existed keep them on at the default level");
    treatsReview(ui,m);
}

// Treats, the hidden settings, the settling speech bubble and the idle return.
static lv_obj_t *gearButton() {
    auto *cog=findText(lv_scr_act(),LV_SYMBOL_SETTINGS);return cog?lv_obj_get_parent(cog):nullptr;
}
static void treatsReview(Ui &ui,Model &m) {
    m={};m.settings.mode=Mode::Badge;m.page=Page::Home;m.now=200000;m.lastInput=m.now;ui.rebuild();
    // Settings answer only to a long hold on the gear.
    auto *gear=gearButton();const unsigned before=actionCount;
    auto step=[&](unsigned ms) {lv_tick_inc(ms);m.now+=ms;ui.update();};
    if(gear) {lv_event_send(gear,LV_EVENT_PRESSED,nullptr);step(300);lv_event_send(gear,LV_EVENT_RELEASED,nullptr);step(400);step(400);}
    check(gear && actionCount==before,"a tap on the gear does nothing");
    // A hold with a dropped touch sample in the middle still counts as one hold.
    if(gear) {lv_event_send(gear,LV_EVENT_PRESSED,nullptr);step(600);lv_event_send(gear,LV_EVENT_RELEASED,nullptr);step(120);
              lv_event_send(gear,LV_EVENT_PRESSED,nullptr);step(300);}
    check(actionCount==before,"the gear waits for the whole hold");
    if(gear) {step(300);step(100);}
    check(actionCount==before+1 && lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Settings),
          "holding the gear 1.2 s opens Settings once, even across a dropped touch sample");
    if(gear) lv_event_send(gear,LV_EVENT_RELEASED,nullptr);
    uint32_t presses=0,longest=0;ui.gearStats(presses,longest);
    check(presses==3 && longest>=1200,"the serial status can report how the gear was held");
    check(findText(lv_scr_act(),"Treats") && !findText(lv_scr_act(),"More"),"the dock's last tab is Treats, not settings");
    // Swipe-proof settings: nothing scrolls, and no slider can be brushed.
    m.page=Page::Settings;ui.update();
    bool sliders=false;auto scan=[&](auto &&self,lv_obj_t *o)->void {
        sliders=sliders || lv_obj_check_type(o,&lv_slider_class);
        for(unsigned i=0;i<lv_obj_get_child_cnt(o);++i) self(self,lv_obj_get_child(o,i));
    };scan(scan,lv_scr_act());
    auto *done=findText(lv_scr_act(),"Done");auto *page=done?lv_obj_get_parent(lv_obj_get_parent(done)):nullptr;
    check(!sliders && page && !lv_obj_has_flag(page,LV_OBJ_FLAG_SCROLLABLE),"settings have no sliders and cannot scroll");
    auto *plus=findText(lv_scr_act(),LV_SYMBOL_PLUS);
    if(plus) lv_event_send(lv_obj_get_parent(plus),LV_EVENT_CLICKED,nullptr);
    check(lastAction.type==ActionType::Brightness && lastAction.value==m.settings.badgeBrightness+10,"a stepper asks for one step up");
    m.settings.badgeBrightness=uint8_t(lastAction.value);m.now+=200;ui.update();
    check(findText(lv_scr_act(),"60%")!=nullptr,"the page shows the new level at once");
    capture("badge-settings-steppers");
    click("Done");check(lastAction.type==ActionType::Navigate && lastAction.value==int(Page::Home),"Done goes back to Petey");
    // Idle pages go home; a round in play does not.
    m.lastInput=m.now;m.now+=46000;tickBehavior(m);check(m.page==Page::Home,"Settings left open go back to Petey after 45 s");
    m.page=Page::Patch;patchStart(m);m.lastInput=m.now;m.now+=10000;m.lastInput-=40000;tickBehavior(m);
    check(m.page==Page::Patch,"a game in play is never cut short");
    m.patch=PatchState{};m.patch.revision=99;
    // The logo is navy on white pages and white on navy ones.
    auto logo=[&]() {
        lv_obj_t *found=nullptr;auto look=[&](auto &&self,lv_obj_t *o)->void {
            if(!found && lv_obj_check_type(o,&lv_img_class)) found=o;
            for(unsigned i=0;i<lv_obj_get_child_cnt(o) && !found;++i) self(self,lv_obj_get_child(o,i));
        };look(look,lv_scr_act());return found?lv_img_get_src(found):nullptr;
    };
    m.page=Page::Home;ui.update();const void *onNavy=logo();
    m.page=Page::Settings;ui.update();const void *onWhite=logo();
    check(onNavy==&soitLogoLight28 && onWhite==&soitLogo28,"the logo turns white on navy pages and stays navy on white");
    // The speech bubble settles instead of churning through lines.
    m.page=Page::Home;m.now+=5000;m.lastInput=m.now;m.behavior.finaleIn=90;ui.update();
    routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);m.now+=40;ui.update();
    auto *bubbleLabel=findText(lv_scr_act(),burstCaption(m.behavior));
    check(bubbleLabel!=nullptr,"the first tap's reaction shows at once");
    const std::string first=bubbleLabel?lv_label_get_text(bubbleLabel):"";unsigned changes=0;std::string shown=first;
    for(unsigned i=0;i<8;++i) {
        m.now+=180;routeInput(m,InteractionInput::touch({ActionType::Pet,-1}),false);m.now+=40;ui.update();
        if(bubbleLabel && shown!=lv_label_get_text(bubbleLabel)) {shown=lv_label_get_text(bubbleLabel);++changes;}
    }
    check(changes<=3,"rapid taps do not churn the bubble through a new line on every tap");
    // Carving.
    m.page=Page::Carve;m.now+=4000;m.lastInput=m.now;m.treats={};ui.update();capture("badge-carve");
    check(findText(lv_scr_act(),"CARVE A PUMPKIN") && findText(lv_scr_act(),"Eyes") && findText(lv_scr_act(),"Mouth"),
          "the carving page shows the parts to choose from");
    // Touching a part only opens its choices; nothing is cut until one is picked.
    routeInput(m,InteractionInput::touch({ActionType::CarvePart,CarveNose}),false);
    check(m.treats.tab==CarveNose && m.treats.nose==0,"touching a part opens its choices without cutting");
    m.cues.clear();routeInput(m,InteractionInput::touch({ActionType::CarvePart,carvePick(CarveNose,6)}),false);
    check(m.treats.nose==6 && m.cues.count && m.cues.items[0].sound==Sfx::Smash,"picking a swatch carves exactly that shape with a squelch");
    routeInput(m,InteractionInput::touch({ActionType::CarvePart,carvePick(CarveNose,6)}),false);
    const uint32_t revision=m.treats.revision;
    routeInput(m,InteractionInput::touch({ActionType::CarvePart,carvePick(CarveNose,6)}),false);
    check(m.treats.revision==revision,"a bounce of the same touch is ignored");
    m.now+=400;routeInput(m,InteractionInput::touch({ActionType::CarvePart,carvePick(CarveEyes,7)}),false);
    m.now+=400;routeInput(m,InteractionInput::touch({ActionType::CarvePart,carvePick(CarveMouth,4)}),false);
    check(m.treats.eyes==7 && m.treats.mouth==4 && m.treats.tab==CarveMouth,"each part keeps its own choice");
    m.now+=150;ui.update();capture("badge-carve-cut");
    for(unsigned i=0;i<12;++i) {m.now+=40;ui.update();lv_refr_now(nullptr);}
    m.now+=100;ui.update();   // one last tick, so both pictures are of the same moment
    check(matchesFullRepaint("carving"),"carving's pulp and candle leave no stale pixels");
    routeInput(m,InteractionInput::touch({ActionType::CarvePart,CarveEyes}),false);m.now+=50;ui.update();capture("badge-carve-eyes");
    m.now+=400;routeInput(m,InteractionInput::touch({ActionType::CarvePart,CarveNose}),false);m.now+=50;ui.update();capture("badge-carve-noses");
    m.now+=400;routeInput(m,InteractionInput::touch({ActionType::CarvePart,CarveMouth}),false);m.now+=50;ui.update();capture("badge-carve-mouths");
    m.now+=400;const auto face=m.treats;routeInput(m,InteractionInput::touch({ActionType::CarvePart,CarveSurprise}),false);
    check(m.treats.eyes!=face.eyes || m.treats.nose!=face.nose || m.treats.mouth!=face.mouth,"Surprise me always carves a different face");
    m.now+=400;routeInput(m,InteractionInput::touch({ActionType::CarvePart,CarveLights}),false);m.now+=600;ui.update();
    check(m.treats.dark && findText(lv_scr_act(),LV_SYMBOL_EYE_OPEN),"the lights go out and the switch shows how to bring them back");
    capture("badge-carve-dark");
    // The crystal ball.
    m.page=Page::Crystal;m.now+=2000;m.lastInput=m.now;ui.update();
    check(findText(lv_scr_act(),"What does the future hold?")!=nullptr,"the crystal ball invites a question");
    routeInput(m,InteractionInput::touch({ActionType::CrystalAsk}),false);const uint8_t fortune=m.treats.fortune;const uint32_t asked=m.now;
    m.now+=300;ui.update();capture("badge-crystal-gazing");
    for(unsigned i=0;i<8;++i) {m.now+=40;ui.update();lv_refr_now(nullptr);}
    m.now+=100;ui.update();   // one last tick, so both pictures are of the same moment
    check(matchesFullRepaint("crystal ball"),"the crystal ball's swirling mist leaves no stale pixels");
    check(findText(lv_scr_act(),"The mists are swirling...")!=nullptr,"the ball gazes before it answers");
    routeInput(m,InteractionInput::touch({ActionType::CrystalAsk}),false);
    check(m.treats.askedAt==asked,"a tap while it gazes does not restart it");
    m.now=asked+crystalGazeMs+100;ui.update();capture("badge-crystal-fortune");
    auto *fortuneLabel=findText(lv_scr_act(),"The mists are swirling...");
    check(fortuneLabel==nullptr,"a fortune follows the gazing");
    bool repeats=false;uint8_t last=fortune;
    for(unsigned i=0;i<40;++i) {m.now+=crystalGazeMs+10;askCrystal(m);repeats=repeats || m.treats.fortune==last;last=m.treats.fortune;}
    check(!repeats,"the crystal ball never gives the same fortune twice running");
    booReview(ui,m);
}
// The BOO scare: the detector against made-up sounds, then Petey's reaction.
static void booReview(Ui &ui,Model &m) {
    uint32_t seed=12345;
    auto noise=[&]() {seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return float(int32_t(seed))/2147483648.0f;};
    // Sounds as functions of the sample index, levels as RMS on the raw scale.
    auto room=[&](float rms) {return [&noise,rms](unsigned) {return noise()*rms*1.73f;};};
    auto voice=[](float rms,float hz,float seconds) {
        return [rms,hz,seconds](unsigned i) {
            const float t=i/16000.0f,envelope=std::min({1.0f,t/0.03f,std::max(0.0f,(seconds-t)/0.08f)});
            float x=0;for(int h=1;h<=5;++h) x+=std::sin(6.2831853f*hz*h*t)/float(h);
            return t<seconds?x*rms/0.855f*envelope:0.0f;
        };
    };
    struct Part {std::function<float(unsigned)> sound;float seconds;std::function<float(unsigned)> under;};
    auto listen=[&](BooDetector &d,std::initializer_list<Part> parts) {
        unsigned heard=0;std::vector<int16_t> block(BooDetector::block);
        for(const auto &part:parts) {
            const unsigned samples=unsigned(part.seconds*16000);
            for(unsigned at=0;at<samples;at+=BooDetector::block) {
                for(unsigned i=0;i<BooDetector::block;++i) {
                    const float x=part.sound(at+i)+(part.under?part.under(at+i):0.0f);
                    block[i]=int16_t(std::clamp(x,-32767.0f,32767.0f));
                }
                heard+=d.feed(block.data(),block.size());
            }
        }
        return heard;
    };
    const auto quiet=room(40);
    {BooDetector d;check(listen(d,{{quiet,3,nullptr}})==0,"a quiet room scares nobody");}
    {BooDetector d;check(listen(d,{{quiet,1.5f,nullptr},{voice(3000,220,0.45f),0.6f,quiet},{quiet,0.5f,nullptr}})==1,"a shouted BOO is heard");}
    {BooDetector d;const auto clap=[&noise](unsigned i) {return i<480?noise()*6000*1.73f:0.0f;};
     check(listen(d,{{quiet,1.5f,nullptr},{clap,0.3f,quiet},{quiet,0.5f,nullptr}})==0 && d.stats.tooShort==1,"a clap is too short to be a BOO");}
    {BooDetector d;const auto hiss=[&noise](unsigned i) {return i<8000?noise()*2500*1.73f:0.0f;};
     check(listen(d,{{quiet,1.5f,nullptr},{hiss,0.7f,quiet},{quiet,0.5f,nullptr}})==0 && d.stats.notVoiced==1,"a hiss is not a voice");}
    {BooDetector d;check(listen(d,{{quiet,1.5f,nullptr},{voice(2000,196,3.0f),3.2f,quiet},{quiet,0.5f,nullptr}})==0 && d.stats.tooLong>=1,
                         "music goes on too long to be a BOO");}
    {BooDetector d;const auto crowd=room(400);
     check(listen(d,{{crowd,3,nullptr},{voice(4000,260,0.5f),0.7f,crowd},{crowd,0.6f,nullptr}})==1,"a BOO carries over a crowd");}
    {BooDetector d;check(listen(d,{{quiet,1.5f,nullptr},{voice(450,220,0.45f),0.6f,quiet},{quiet,0.5f,nullptr}})==0,"a whisper is not a scare");}
    // In the badge: the invitation, the scare, and where it is not allowed.
    m={};m.settings.mode=Mode::Badge;m.page=Page::Home;m.now=400000;m.lastInput=m.now;m.settings.badgeListen=true;ui.rebuild();
    check(findText(lv_scr_act(),"SAY BOO!")!=nullptr,"the badge says openly when it is listening");
    m.cues.clear();badgeScared(m);const uint32_t scared=m.now;
    check(badgeBursting(m) && BurstKind(m.behavior.burstKind)==BurstKind::Scared && m.cues.count && m.cues.items[0].sound==Sfx::Eek,
          "a BOO makes Petey jump with a yelp");
    m.now=scared+400;m.lastInput=m.now;ui.update();capture("badge-scared");
    for(unsigned i=0;i<10;++i) {m.now+=40;ui.update();lv_refr_now(nullptr);}
    m.now+=100;ui.update();   // one last tick, so both pictures are of the same moment
    check(matchesFullRepaint("scare"),"a scare's shaking leaves no stale pixels");
    check(findText(lv_scr_act(),burstCaption(m.behavior))!=nullptr,"Petey says he was scared");
    m.now+=5000;m.page=Page::Settings;const uint32_t before=m.behavior.burstAt;badgeScared(m);
    check(m.behavior.burstAt==before,"a BOO does nothing on Jim's settings page");
    ui.update();check(findText(lv_scr_act(),"Say BOO: on")!=nullptr,"the BOO scare has a switch behind the gear");
    PersistentState saved;saved.settings.badgeListen=true;uint8_t bytes[4096];const size_t size=encodeState(saved,bytes,sizeof(bytes));
    PersistentState restored;check(size && decodeState(bytes,size,restored) && restored.settings.badgeListen,"the BOO switch survives the SD round trip");
    check(!Settings{}.badgeListen,"the microphone stays off unless Jim turns BOO on");
    m={};
}
