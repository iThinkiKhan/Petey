#pragma once
#include "core/Model.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
namespace petey {
inline uint32_t playRandom(PlayState &p) {p.random^=p.random<<13;p.random^=p.random>>17;p.random^=p.random<<5;return p.random;}
inline void playQuestion(Model &m) {
    auto &p=m.play;p.phase=PlayPhase::Answering;p.cursor=0;p.feedback[0]=0;++p.revision;
    if(p.game==PlayGame::Numbers) {
        const unsigned range=p.progress.level==1?5:p.progress.level==2?10:20;
        int a=1+playRandom(p)%range,b=1+playRandom(p)%range;p.answer=a+b;
        snprintf(p.prompt,sizeof(p.prompt),"I found %d stars. You found %d. How many altogether?",a,b);
        const unsigned slot=playRandom(p)%3;
        for(unsigned i=0;i<3;++i) p.choices[i]=p.answer+int((i+3-slot)%3);
    } else if(p.game==PlayGame::Memory) {
        p.length=uint8_t(2+(p.round>2?2:p.round>0?1:0));
        for(unsigned i=0;i<p.length;++i) p.sequence[i]=uint8_t(playRandom(p)%3);
        p.phase=PlayPhase::Showing;p.at=m.now;
        snprintf(p.prompt,sizeof(p.prompt),"Watch the lights. Then repeat the pattern.");
    } else if(p.game==PlayGame::Story) {
        static const char *stories[]={
            "A tiny robot finds a lost seed. Where should we plant it?",
            "The seed is thirsty. A cloud drifts by. What shall we try?",
            "A flower opens! A bee needs a rest. How can we help?"};
        snprintf(p.prompt,sizeof(p.prompt),"%s",stories[p.story]);
    }
}
inline void playStart(Model &m,PlayGame game) {
    auto &p=m.play;const auto progress=p.progress;const auto seed=p.random,revision=p.revision;
    p={};p.progress=progress;p.random=seed;p.revision=revision+1;p.game=game;m.page=Page::Play;
    if(game!=PlayGame::Menu) playQuestion(m);
}
inline void playFinish(Model &m) {
    auto &p=m.play;p.phase=PlayPhase::Finished;++p.progress.rounds;p.progress.stars+=p.score;++p.revision;
    snprintf(p.prompt,sizeof(p.prompt),"We did it together!");
    snprintf(p.feedback,sizeof(p.feedback),"%u stars this time. Try another adventure whenever you like.",p.score);
}
inline bool playChoice(Model &m,int choice) {
    auto &p=m.play;
    if(p.phase!=PlayPhase::Answering || choice<0 || choice>2) return false;
    if(p.game==PlayGame::Story) {
        static const char *reactions[3][3]={
            {"A sunny patch! Let's make a little home for our seed.","A cozy pot! We can move it into the sunshine.","Beside a tree! We'll find a bright spot near its roots."},
            {"A gentle sprinkle. The little roots say thank you.","We ask the cloud for rain. Plip, plop, perfect!","We fill a watering can and share a small drink."},
            {"A leaf makes a lovely landing pad. Welcome, bee!","We leave the flower for the bee. There is room for everyone.","We watch quietly. Our garden has a new friend."}};
        snprintf(p.feedback,sizeof(p.feedback),"%s",reactions[p.story][choice]);++p.score;
    } else if(p.game==PlayGame::Numbers) {
        if(p.choices[choice]!=p.answer) {snprintf(p.feedback,sizeof(p.feedback),"Let's count them together. Try another number.");++p.revision;return true;}
        ++p.score;snprintf(p.feedback,sizeof(p.feedback),"That's it! You put the stars together.");
    } else {
        if(choice!=p.sequence[p.cursor]) {p.cursor=0;snprintf(p.feedback,sizeof(p.feedback),"Let's try from the start. Replay is always here.");++p.revision;return true;}
        if(++p.cursor<p.length) {snprintf(p.feedback,sizeof(p.feedback),"Yes! What comes next?");++p.revision;return true;}
        ++p.score;snprintf(p.feedback,sizeof(p.feedback),"You remembered the whole pattern!");
    }
    p.phase=PlayPhase::Feedback;++p.revision;return true;
}
inline void playNext(Model &m) {
    auto &p=m.play;if(p.phase!=PlayPhase::Feedback) return;
    if(++p.round>=3) {playFinish(m);return;}
    if(p.game==PlayGame::Story) ++p.story;playQuestion(m);
}
inline void playReplay(Model &m) {
    auto &p=m.play;if(p.game!=PlayGame::Memory || (p.phase!=PlayPhase::Showing && p.phase!=PlayPhase::Answering)) return;
    p.phase=PlayPhase::Showing;p.cursor=0;p.at=m.now;p.feedback[0]=0;++p.revision;
}
inline void tickPlay(Model &m) {
    auto &p=m.play;if(m.page!=Page::Play || p.phase!=PlayPhase::Showing) return;
    if(uint32_t(m.now-p.at)>=uint32_t(p.length)*900) {
        p.phase=PlayPhase::Answering;p.cursor=0;snprintf(p.prompt,sizeof(p.prompt),"Your turn. Repeat the lights in order.");++p.revision;
    }
}
inline bool playText(Model &m,const char *text) {
    if(!strcmp(text,"play") || !strcmp(text,"play menu")) {playStart(m,PlayGame::Menu);return true;}
    if(!strcmp(text,"play numbers")) {playStart(m,PlayGame::Numbers);return true;}
    if(!strcmp(text,"play memory")) {playStart(m,PlayGame::Memory);return true;}
    if(!strcmp(text,"play story")) {playStart(m,PlayGame::Story);return true;}
    if(m.page!=Page::Play) return false;
    if(!strcmp(text,"stop play")) {playStart(m,PlayGame::Menu);m.page=Page::Home;return true;}
    if(!strcmp(text,"next")) {playNext(m);return true;}
    if(!strcmp(text,"replay")) {playReplay(m);return true;}
    static const char *names[]={"one","two","three"};
    for(unsigned i=0;i<3;++i) {
        char choice[16];snprintf(choice,sizeof(choice),"choose %s",names[i]);
        if(!strcmp(text,choice)) {playChoice(m,i);return true;}
    }
    if(m.play.game==PlayGame::Numbers && m.play.phase==PlayPhase::Answering) {
        char *end=nullptr;long value=strtol(text,&end,10);
        if(end!=text && !*end) {for(int i=0;i<3;++i) if(m.play.choices[i]==value) {playChoice(m,i);return true;}}
    }
    return false;
}
}
