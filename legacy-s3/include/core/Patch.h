#pragma once
#include <cstdint>
#include <cstring>
namespace petey {
// Pumpkin Patch: a 20-second whack-a-pumpkin round on a 3 x 3 patch. The whole
// round is planned from one seed when it starts, so the board and the host
// harness play exactly the same game.
enum class PatchKind : uint8_t { Pumpkin, Ghost, Bat, Golden };
enum class PatchPhase : uint8_t { Ready, Playing, Over };
inline constexpr uint32_t patchRoundMs=20000,patchLeadMs=900;
inline constexpr unsigned patchCells=9,patchSlots=80;
inline int patchValue(PatchKind kind) {return kind==PatchKind::Golden?5:kind==PatchKind::Ghost?3:kind==PatchKind::Bat?-2:1;}
struct PatchSpawn {
    uint16_t at=0;uint8_t life=0,cellKind=0;   // at in ms from the start, life in 10 ms steps
    unsigned cell() const {return cellKind&15;}
    PatchKind kind() const {return PatchKind(cellKind>>4);}
    uint32_t lifeMs() const {return uint32_t(life)*10;}
    bool showing(uint32_t t) const {return t>=at && t<at+lifeMs();}
};
struct PatchState {
    PatchPhase phase=PatchPhase::Ready;
    uint32_t seed=0,startedAt=0,revision=0;
    int score=0;uint16_t smashed=0;bool newBest=false;
    PatchSpawn spawns[patchSlots];uint8_t count=0;
    uint8_t hits[patchSlots/8]={};
    // The last tap that landed, drawn briefly where it happened.
    int8_t lastValue=0;uint8_t lastCell=0;uint32_t lastHitAt=0;
    bool hit(unsigned i) const {return hits[i/8]&(1u<<(i%8));}
    void mark(unsigned i) {hits[i/8]|=uint8_t(1u<<(i%8));}
    // Round time, negative during the "Ready... Go!" lead-in.
    int32_t elapsed(uint32_t now) const {return int32_t(now-startedAt);}
};
struct PatchRandom {
    uint32_t state;
    explicit PatchRandom(uint32_t seed):state(seed?seed:0x2545F491u) {}
    uint32_t next() {state^=state<<13;state^=state>>17;state^=state<<5;return state;}
    unsigned below(unsigned n) {return next()%n;}
};
// Things come faster and stay for less time as the round goes on. A cell is
// never reused until what was in it has gone and a moment has passed.
inline void planPatch(PatchState &p,uint32_t seed) {
    PatchRandom r(seed);p.count=0;uint32_t t=250;uint32_t freeAt[patchCells]={};
    while(p.count<patchSlots && t<patchRoundMs-500) {
        const float progress=float(t)/patchRoundMs;
        const unsigned roll=r.below(100);
        const PatchKind kind=t>4000 && roll<7?PatchKind::Golden:roll<22?PatchKind::Ghost:roll<37?PatchKind::Bat:PatchKind::Pumpkin;
        uint32_t life=kind==PatchKind::Pumpkin?uint32_t(1300-500*progress):kind==PatchKind::Ghost?uint32_t(760-220*progress):
                      kind==PatchKind::Golden?650u:1150u;
        unsigned open[patchCells],choices=0;
        for(unsigned c=0;c<patchCells;++c) if(freeAt[c]<=t) open[choices++]=c;
        if(choices) {
            const unsigned cell=open[r.below(choices)];
            auto &s=p.spawns[p.count++];s.at=uint16_t(t);s.life=uint8_t(life/10);s.cellKind=uint8_t(cell|(unsigned(kind)<<4));
            freeAt[cell]=t+life+180;
        }
        t+=uint32_t(640-340*progress)+r.below(160);
    }
}
}
