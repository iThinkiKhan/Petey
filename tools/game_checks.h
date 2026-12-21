#pragma once
#include "core/Games.h"
#include "core/ArcadePlus.h"
#include <cassert>
#include <cstdio>
#include <cstring>
namespace game_checks {
inline void check() {
    using namespace desktop::games;
    // Scrap Merge: one merge per pair per move, score adds merged values.
    MergeGame merge;merge.reset(1);
    std::memset(merge.cell,0,sizeof(merge.cell));
    const uint16_t row[4]={2,2,4,4};std::memcpy(merge.cell[0],row,sizeof(row));
    merge.cell[1][0]=2;merge.cell[1][1]=2;merge.cell[1][2]=2;merge.cell[1][3]=2;
    merge.score=0;assert(merge.move(Direction::Left));
    assert(merge.cell[0][0]==4 && merge.cell[0][1]==8 && merge.score==4+8+4+4);
    assert(merge.cell[1][0]==4 && merge.cell[1][1]==4 && merge.pop[0][0]==2);
    assert(merge.slideCount==8 && merge.slides[1].fromCol==1 && merge.slides[1].toCol==0 && merge.slides[1].value==2);
    std::memset(merge.cell,0,sizeof(merge.cell));merge.cell[3][0]=1024;merge.cell[3][1]=1024;
    merge.move(Direction::Right);assert(merge.won && merge.cell[3][3]==2048);
    // A full board with no neighbours ends the game.
    for(int r=0;r<4;++r) for(int c=0;c<4;++c) merge.cell[r][c]=uint16_t(2<<((r*4+c)%11));
    merge.cell[0][0]=4;merge.cell[0][1]=2;merge.over=false;
    assert(!merge.move(Direction::Left) || !merge.canMove());
    // Meteor Storm: misses cost shields; hits score with combos; gold heals.
    MeteorGame meteor;meteor.reset(7,1000);
    uint32_t t=1000;
    while(!meteor.over && t<200000) {t+=33;meteor.update(t);}
    assert(meteor.over && meteor.shields==0);
    meteor.reset(9,0);meteor.update(800);
    int live=-1;for(int i=0;i<MeteorGame::maxMeteors;++i) if(meteor.meteors[i].live) live=i;
    assert(live>=0);meteor.meteors[live].hp=1;meteor.meteors[live].gold=false;
    assert(meteor.hit(live,900) && meteor.score==10 && meteor.blasts[0].live);
    meteor.shields=1;meteor.spawn(950);
    for(auto &m:meteor.meteors) if(m.live) {m.gold=true;m.hp=1;}
    for(int i=0;i<MeteorGame::maxMeteors;++i) if(meteor.meteors[i].live) {assert(meteor.hit(i,1000));break;}
    assert(meteor.shields==2 && meteor.combo==2 && meteor.score==60);
    meteor.reset(9,0);assert(!meteor.overdrive(100));
    meteor.energy=100;assert(!meteor.overdrive(100) && meteor.energy==100);
    meteor.spawn(100);meteor.meteors[0].hp=2;
    assert(meteor.overdrive(120) && meteor.energy==0 && !meteor.meteors[0].live && meteor.hits==1);
    assert(!meteor.overdrive(130));
    // Mutant Match: pairs stay up, mismatches flip back, 8 pairs ends it.
    MatchGame match;match.reset(3,0);
    int a=-1,b=-1,other=-1;
    for(int i=0;i<16;++i) {if(match.face[i]==0) (a<0?a:b)=i;}
    for(int i=0;i<16;++i) if(match.face[i]!=0) {other=i;break;}
    assert(match.tap(a,10) && match.tap(other,20) && match.second==other);
    match.update(900);assert(match.state[a]==MatchGame::Hidden && match.moves==1);
    for(int f=0;f<8;++f) {
        int first=-1;
        for(int i=0;i<16;++i) if(match.face[i]==f) {if(first<0) first=i;else {match.tap(first,1000);match.tap(i,1000);}}
    }
    assert(match.over && match.pairs==8 && match.moves==9);
    (void)b;
    // Quick Draw: false starts lose the round; Petey never false-starts.
    DuelGame duel;duel.reset(5,false);duel.tap(0,0);assert(duel.phase==DuelGame::Phase::Waiting);
    duel.tap(1,10);assert(duel.winner==0 && duel.falseStart && duel.score[0]==1);
    duel.update(2000);assert(duel.phase==DuelGame::Phase::Waiting);
    duel.update(duel.goAt);assert(duel.phase==DuelGame::Phase::Draw);
    duel.tap(1,duel.goAt+250);assert(duel.winner==1 && duel.reaction==250);
    duel.reset(6,true);duel.tap(1,0);assert(duel.phase==DuelGame::Phase::Ready);
    duel.tap(0,0);duel.update(duel.goAt);assert(duel.phase==DuelGame::Phase::Draw);
    duel.update(duel.cpuAt);assert(duel.winner==1 && duel.reaction>=300 && duel.reaction<=620);
    // Crossing a traffic collision plane must hit once, including across wrap.
    DriftGame drift;drift.reset(9,0xFFFFFFF0u);drift.traffic[0]={0,.87f,true,false};
    drift.update(0x00000022u);assert(drift.hull==2 && drift.invincible>0);
    drift.update(0x00000054u);assert(drift.hull==2);
    drift.invincible=0;drift.traffic[1]={0,.87f,true,true};drift.charge=20;
    drift.update(0x00000086u);assert(drift.hull==3 && drift.charge>50);
    drift.boost=true;float distance=drift.distance,charge=drift.charge;drift.update(0xB8);
    assert(drift.distance-distance>10 && drift.charge<charge);
    drift.steer(-999);assert(drift.target==-1);drift.steer(999);assert(drift.target==1);
    drift.hull=1;drift.invincible=0;drift.target=drift.x;drift.traffic[2]={drift.x,.87f,true,false};drift.update(0xEA);assert(drift.over && drift.hull==0);
    ReactorGame reactor;reactor.reset(5,0);reactor.launch();
    reactor.balls[0]={200,179,0,140,true};reactor.update(50);
    assert(reactor.balls[0].vy<0 && reactor.lives==3); // paddle reflects downwards travel
    reactor.power(1);int balls=0;for(auto &b:reactor.balls)balls+=b.live;assert(balls==5);
    for(auto &b:reactor.balls)b={20,214,0,140,true};reactor.update(100);
    assert(reactor.lives==2 && reactor.ready); // one life for the entire volley
    reactor.launch();reactor.balls[0]={22,129,0,-120,true};reactor.update(150);
    assert(reactor.bricks[5][0]==0 && reactor.score>0 && reactor.balls[0].vy>0);
    reactor.power(0);assert(reactor.wide>0);reactor.power(2);assert(reactor.lives==3);
    reactor.left=0;reactor.update(200);assert(reactor.wave==2 && reactor.left==72 && reactor.ready);
    SwarmGame swarm;swarm.reset(6,0);swarm.enemies[0]={220,110,1,0};swarm.update(50);
    for(uint32_t t=100;t<=250;t+=50)swarm.update(t);
    assert(swarm.kills==1 && swarm.score==10); // actual auto-aim shot kills the target
    swarm.kills=swarm.nextLevel;swarm.update(300);assert(swarm.choosing && swarm.level==2);
    float elapsed=swarm.elapsed;swarm.update(10000);assert(swarm.elapsed==elapsed);
    swarm.choose(99);assert(swarm.choosing);swarm.choose(0);assert(!swarm.choosing && swarm.rate==1);
    swarm.enemies[1]={swarm.x,swarm.y,2,0};swarm.fireIn=100;swarm.update(10050);
    assert(swarm.hull==4 && swarm.immune>0);swarm.enemies[1]={swarm.x,swarm.y,2,0};swarm.update(10100);assert(swarm.hull==4);
    swarm.choosing=true;swarm.hull=1;swarm.choose(2);assert(swarm.hull==3 && swarm.magnet==1);
    // Seeded soak checks exercise all bounded pools and repeated waves/upgrades.
    for(int seed=1;seed<=12;++seed){
        reactor.reset(seed,0);swarm.reset(seed,0);drift.reset(seed,0);
        for(uint32_t t=16;t<90000;t+=16){
            drift.steer(float((t/500)%400));drift.boost=t%2000<500;drift.update(t);
            reactor.aim(float((t/7)%400));if(reactor.ready)reactor.launch();reactor.update(t);
            swarm.aim(200+140*std::sin(t*.001f),110+65*std::cos(t*.001f));if(swarm.choosing)swarm.choose(int(t%3));swarm.update(t);
            assert(std::isfinite(drift.x) && drift.hull>=0 && drift.charge>=0 && drift.charge<=100);
            assert(reactor.lives>=0 && reactor.left>=0 && reactor.left<=72);
            assert(std::isfinite(swarm.x) && swarm.hull>=0);
            for(auto &ball:reactor.balls)assert(std::isfinite(ball.x) && std::isfinite(ball.y));
        }
    }
    std::puts("PASS: seven arcade rules, traffic/boost/repair/wrap, paddle/brick collisions/multiball/lives/waves, auto-aim/damage/upgrades, seeded pool soak");
}
}
