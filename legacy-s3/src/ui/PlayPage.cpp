#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Play.h"
namespace petey {
using namespace theme;
void Ui::play() {
    const auto &p=m->play;
    title(p.game==PlayGame::Menu?"Let's play.":p.game==PlayGame::Numbers?"Star counters.":p.game==PlayGame::Memory?"Little lights.":"A tiny garden.","A LITTLE WONDER. RIGHT HERE, OFFLINE.");
    if(p.game==PlayGame::Menu) {
        const char *names[]={"Star counters","Little lights","A tiny garden"};
        const char *captions[]={"Count together / 3 puzzles","Remember a pattern / 3 rounds","Choose our story / 3 chapters"};
        const char *icons[]={"1 + 2","o o o","HELLO"};
        for(unsigned i=0;i<3;++i) {
            auto *card=button(content,"",0,i*86,288,76,{ActionType::PlayStart,int(i+1)});
            auto *mark=box(card,12,14,54,48,i==0?cyan:i==1?amber:line,12);
            auto *text=label(mark,icons[i],0,15,54,&lv_font_montserrat_12,i==2?ink:background);lv_obj_set_style_text_align(text,LV_TEXT_ALIGN_CENTER,0);
            label(card,names[i],78,14,198,&lv_font_montserrat_20);
            label(card,captions[i],78,44,198,&lv_font_montserrat_12,muted);
        }
        char stats[96];snprintf(stats,sizeof(stats),"%lu adventures / %lu stars collected",(unsigned long)p.progress.rounds,(unsigned long)p.progress.stars);
        detail=label(content,stats,0,270,288,&lv_font_montserrat_12,muted);
        label(content,"NUMBER PUZZLES",0,321,288,&lv_font_montserrat_12,muted);
        const char *levels[]={"Little","Growing","Big"};for(unsigned i=0;i<3;++i) button(content,levels[i],i*99,346,90,44,{ActionType::PlayLevel,int(i+1)},p.progress.level==i+1);
        storageText=label(content,m->durableSaved?"Progress saved on SD.":m->durableReady?"Progress saves on SD.":"Insert an SD card to keep your stars.",0,407,288,&lv_font_montserrat_12,muted);
        return;
    }
    char progress[80];snprintf(progress,sizeof(progress),"%s %u OF 3",p.game==PlayGame::Story?"CHAPTER":"ROUND",p.round+1);
    label(content,p.phase==PlayPhase::Finished?"ADVENTURE COMPLETE":progress,0,0,288,&lv_font_montserrat_12,cyan);
    auto *card=box(content,0,25,288,115,surface,18);
    label(card,p.prompt,16,15,256,&lv_font_montserrat_20);
    if(p.phase==PlayPhase::Finished) {
        label(content,p.feedback,0,161,288,&lv_font_montserrat_16,muted);
        button(content,"Another adventure",0,251,288,48,{ActionType::PlayStart,0},true);return;
    }
    if(p.phase==PlayPhase::Feedback) {
        label(content,p.feedback,0,158,288,&lv_font_montserrat_16,cyan);
        button(content,p.round==2?"Celebrate!":"What's next?",0,251,288,48,{ActionType::PlayNext},true);
    } else {
        if(p.game==PlayGame::Story) {
            static const char *choices[3][3]={{"Sunny patch","Cozy pot","By a tree"},{"Sprinkle","Ask the cloud","Watering can"},{"A leaf seat","Share a flower","Watch quietly"}};
            for(unsigned i=0;i<3;++i) button(content,choices[p.story][i],i*99,148,90,48,{ActionType::PlayChoice,int(i)});
        } else for(unsigned i=0;i<3;++i) {
            char choice[20];if(p.game==PlayGame::Numbers) snprintf(choice,sizeof(choice),"%d",p.choices[i]);else snprintf(choice,sizeof(choice),"%u",i+1);
            playLights[i]=button(content,choice,i*99,148,90,48,{ActionType::PlayChoice,int(i)},false);
            lv_obj_set_style_text_font(lv_obj_get_child(playLights[i],0),&lv_font_montserrat_24,0);
            if(p.phase==PlayPhase::Showing) {lv_obj_add_state(playLights[i],LV_STATE_DISABLED);lv_obj_set_style_bg_opa(playLights[i],LV_OPA_COVER,LV_STATE_DISABLED);}
        }
        playStatus=label(content,"",0,208,288,&lv_font_montserrat_14,muted);
    }
    if(p.phase!=PlayPhase::Feedback) {
        button(content,"Activities",0,269,90,44,{ActionType::PlayStart,0});
        if(p.game==PlayGame::Memory) button(content,"Replay",99,269,90,44,{ActionType::PlayReplay});
        button(content,"Talk",198,269,90,44,{ActionType::Talk});
    }
    refreshPlay();
}
void Ui::refreshPlay() {
    if(m->page!=Page::Play) return;
    if(m->play.game==PlayGame::Menu) {
        char stats[96];snprintf(stats,sizeof(stats),"%lu adventures / %lu stars collected",(unsigned long)m->play.progress.rounds,(unsigned long)m->play.progress.stars);set(detail,stats);
        set(storageText,m->durableSaved?"Progress saved on SD.":m->durableReady?"Progress saves on SD.":"Insert an SD card to keep your stars.");return;
    }
    if(playStatus) set(playStatus,voiceBusy(m->voice.state)?m->voice.message:m->play.feedback[0]?m->play.feedback:m->play.phase==PlayPhase::Showing?"Watch closely...":m->play.game==PlayGame::Memory?"Tap the pattern. Replay whenever you like.":"Tap a choice, or say choose one, two or three.");
    if(m->play.game!=PlayGame::Memory) return;
    const auto &p=m->play;const auto elapsed=uint32_t(m->now-p.at);
    const int lit=p.phase==PlayPhase::Showing && elapsed/900<p.length && elapsed%900<650?p.sequence[elapsed/900]:-1;
    for(int i=0;i<3;++i) if(playLights[i]) {
        const auto tint=color(i==lit?cyan:raised);
        if(lv_obj_get_style_bg_color(playLights[i],LV_PART_MAIN).full!=tint.full) lv_obj_set_style_bg_color(playLights[i],tint,LV_PART_MAIN);
    }
}
}
