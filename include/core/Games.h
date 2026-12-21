#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

// Portable arcade rules. No LVGL, allocation or wall clock: every call takes the
// caller's millisecond time so the same code runs on the P4 and in host checks.
namespace desktop::games {
struct Rng {
    uint32_t state=0x9E3779B9u;
    void seed(uint32_t value){state=value?value:0x9E3779B9u;}
    uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
    int range(int low,int high){return low+int(next()%uint32_t(high-low+1));}
};

// ---------------------------------------------------------------- Scrap Merge
enum class Direction {Left,Right,Up,Down};
struct MergeGame {
    static constexpr int size=4;
    struct Slide {uint8_t fromRow=0,fromCol=0,toRow=0,toCol=0;uint16_t value=0;};
    uint16_t cell[size][size]{};
    Slide slides[size*size]{};unsigned slideCount=0;
    uint8_t pop[size][size]{}; // 1 = new tile, 2 = merged on the last move
    uint32_t score=0;
    bool over=false,won=false;
    Rng rng;
    void reset(uint32_t seed) {
        std::memset(cell,0,sizeof(cell));std::memset(pop,0,sizeof(pop));
        score=0;over=won=false;slideCount=0;rng.seed(seed);spawn();spawn();
    }
    uint16_t biggest() const {uint16_t b=0;for(auto &row:cell) for(auto v:row) b=std::max(b,v);return b;}
    bool spawn() {
        int empty=0;
        for(auto &row:cell) for(auto v:row) empty+=!v;
        if(!empty) return false;
        int pick=int(rng.next()%uint32_t(empty));
        for(int r=0;r<size;++r) for(int c=0;c<size;++c) if(!cell[r][c] && pick--==0) {
            cell[r][c]=rng.next()%10==0?4:2;pop[r][c]=1;return true;
        }
        return false;
    }
    bool canMove() const {
        for(int r=0;r<size;++r) for(int c=0;c<size;++c) {
            if(!cell[r][c]) return true;
            if(c+1<size && cell[r][c]==cell[r][c+1]) return true;
            if(r+1<size && cell[r][c]==cell[r+1][c]) return true;
        }
        return false;
    }
    bool move(Direction d) {
        if(over) return false;
        std::memset(pop,0,sizeof(pop));
        slideCount=0;
        bool moved=false;
        for(int line=0;line<size;++line) {
            auto at=[&](int k)->uint16_t& {
                switch(d) {
                case Direction::Left:return cell[line][k];
                case Direction::Right:return cell[line][size-1-k];
                case Direction::Up:return cell[k][line];
                default:return cell[size-1-k][line];
                }
            };
            auto popAt=[&](int k)->uint8_t& {
                switch(d) {
                case Direction::Left:return pop[line][k];
                case Direction::Right:return pop[line][size-1-k];
                case Direction::Up:return pop[k][line];
                default:return pop[size-1-k][line];
                }
            };
            uint16_t packed[size]{};int origin[size]{},count=0;
            for(int k=0;k<size;++k) if(at(k)) {origin[count]=k;packed[count++]=at(k);}
            uint16_t out[size]{};bool merged[size]{};int n=0;
            auto slide=[&](int source,int destination,uint16_t value) {
                auto &s=slides[slideCount++];s.value=value;
                switch(d) {
                case Direction::Left:s.fromRow=s.toRow=uint8_t(line);s.fromCol=uint8_t(source);s.toCol=uint8_t(destination);break;
                case Direction::Right:s.fromRow=s.toRow=uint8_t(line);s.fromCol=uint8_t(size-1-source);s.toCol=uint8_t(size-1-destination);break;
                case Direction::Up:s.fromCol=s.toCol=uint8_t(line);s.fromRow=uint8_t(source);s.toRow=uint8_t(destination);break;
                case Direction::Down:s.fromCol=s.toCol=uint8_t(line);s.fromRow=uint8_t(size-1-source);s.toRow=uint8_t(size-1-destination);break;
                }
            };
            for(int i=0;i<count;++i) {
                slide(origin[i],n,packed[i]);
                if(i+1<count && packed[i]==packed[i+1]) {
                    slide(origin[i+1],n,packed[i+1]);
                    out[n]=uint16_t(packed[i]*2);merged[n]=true;score+=out[n];
                    if(out[n]>=2048) won=true;
                    ++i;
                } else out[n]=packed[i];
                ++n;
            }
            for(int k=0;k<size;++k) {
                if(at(k)!=out[k]) moved=true;
                at(k)=out[k];
                if(merged[k]) popAt(k)=2;
            }
        }
        if(moved) spawn();
        over=!canMove();
        return moved;
    }
};

// -------------------------------------------------------------- Meteor Storm
struct Meteor {float x=0,y=0,vx=0,vy=0;int size=0;bool live=false,gold=false;uint8_t hp=1;};
struct Blast {float x=0,y=0;uint32_t at=0;int points=0;bool live=false,gold=false;};
struct MeteorGame {
    static constexpr int maxMeteors=10,maxBlasts=8,maxShields=3;
    static constexpr int width=800,height=420,ground=356; // stage coordinates
    Meteor meteors[maxMeteors];
    Blast blasts[maxBlasts];
    int shields=maxShields,combo=0,level=1,energy=0;
    uint32_t score=0,last=0,nextSpawn=0,lastHit=0,impactAt=0,hits=0;
    bool over=false,impact=false;
    Rng rng;
    void reset(uint32_t seed,uint32_t now) {
        *this=MeteorGame{};rng.seed(seed);last=now;nextSpawn=now+700;
    }
    uint32_t spawnGap() const {return uint32_t(std::max(420,1350-level*95));}
    void spawn(uint32_t now) {
        for(auto &m:meteors) if(!m.live) {
            m=Meteor{};m.live=true;
            m.gold=level>=2 && rng.next()%13==0;
            m.size=m.gold?44:rng.range(46,66);
            m.hp=(!m.gold && level>=4 && m.size>=60)?2:1;
            m.x=float(rng.range(m.size/2+10,width-m.size/2-10));m.y=-float(m.size);
            m.vy=float(48+level*13+rng.range(0,38))*(m.gold?1.35f:1.f);
            m.vx=float(rng.range(-22,22));
            break;
        }
        nextSpawn=now+spawnGap();
    }
    void blast(const Meteor &m,uint32_t now,int points) {
        Blast *slot=&blasts[0];
        for(auto &b:blasts) {if(!b.live) {slot=&b;break;} if(b.at<slot->at) slot=&b;}
        *slot=Blast{m.x,m.y,now,points,true,m.gold};
    }
    void update(uint32_t now) {
        if(over) {last=now;return;}
        const float dt=std::min(0.05f,uint32_t(now-last)/1000.f);last=now;
        impact=impact && uint32_t(now-impactAt)<320;
        for(auto &b:blasts) if(b.live && uint32_t(now-b.at)>650) b.live=false;
        if(int32_t(now-nextSpawn)>=0) spawn(now);
        for(auto &m:meteors) {
            if(!m.live) continue;
            m.y+=m.vy*dt;m.x+=m.vx*dt;
            if(m.x<m.size/2 || m.x>width-m.size/2) {m.vx=-m.vx;m.x=std::clamp(m.x,float(m.size/2),float(width-m.size/2));}
            if(m.y+m.size/2>=ground) {
                m.live=false;
                if(m.gold) continue; // A missed supply drop costs nothing.
                --shields;combo=0;impact=true;impactAt=now;
                if(shields<=0) {shields=0;over=true;}
            }
        }
    }
    // Returns true when the tap destroyed the meteor.
    bool hit(int index,uint32_t now) {
        if(over || index<0 || index>=maxMeteors || !meteors[index].live) return false;
        auto &m=meteors[index];
        if(m.hp>1) {--m.hp;m.vy*=0.85f;return false;}
        combo=uint32_t(now-lastHit)<1400?combo+1:1;lastHit=now;++hits;
        int points=m.gold?50:10+5*std::min(combo-1,8);
        if(m.gold) shields=std::min(maxShields,shields+1);
        score+=points;m.live=false;blast(m,now,points);
        energy=std::min(100,energy+(m.gold?25:10));
        level=1+int(score/160);
        return true;
    }
    bool overdrive(uint32_t now) {
        if(over || energy<100) return false;
        bool any=false;
        for(const auto &m:meteors) any|=m.live;
        if(!any) return false; // don't waste a charge on an empty sky
        for(int i=0;i<maxMeteors;++i) if(meteors[i].live) {meteors[i].hp=1;hit(i,now);}
        energy=0;return true;
    }
};

// -------------------------------------------------------------- Mutant Match
struct MatchGame {
    static constexpr int cards=16,pairsTotal=8;
    enum State:uint8_t {Hidden,Shown,Matched};
    uint8_t face[cards]{};
    State state[cards]{};
    int first=-1,second=-1,moves=0,pairs=0;
    uint32_t flipBack=0,started=0,finished=0;
    bool over=false;
    Rng rng;
    void reset(uint32_t seed,uint32_t now) {
        *this=MatchGame{};rng.seed(seed);started=now;
        for(int i=0;i<cards;++i) face[i]=uint8_t(i/2);
        for(int i=cards-1;i>0;--i) std::swap(face[i],face[rng.range(0,i)]);
    }
    void settle() {
        if(second<0) return;
        state[first]=state[second]=Hidden;first=second=-1;
    }
    void update(uint32_t now) {if(second>=0 && int32_t(now-flipBack)>=0) settle();}
    bool tap(int i,uint32_t now) {
        if(over || i<0 || i>=cards) return false;
        if(second>=0) settle(); // A fresh tap hurries the mismatch away.
        if(state[i]!=Hidden) return false;
        state[i]=Shown;
        if(first<0) {first=i;return true;}
        ++moves;
        if(face[first]==face[i]) {
            state[first]=state[i]=Matched;first=-1;
            if(++pairs==pairsTotal) {over=true;finished=now;}
        } else {second=i;flipBack=now+800;}
        return true;
    }
    uint32_t seconds(uint32_t now) const {return ((over?finished:now)-started)/1000;}
};

// ---------------------------------------------------------------- Quick Draw
struct DuelGame {
    enum class Phase {Ready,Waiting,Draw,Result,Over};
    static constexpr int target=5;
    Phase phase=Phase::Ready;
    int score[2]{},winner=-1;
    uint32_t goAt=0,resultAt=0,reaction=0,cpuAt=0;
    bool falseStart=false,cpu=false;
    Rng rng;
    void reset(uint32_t seed,bool versusPetey) {*this=DuelGame{};rng.seed(seed);cpu=versusPetey;}
    void start(uint32_t now) {phase=Phase::Waiting;winner=-1;falseStart=false;goAt=now+uint32_t(rng.range(1500,4200));}
    void finish(int side,uint32_t now,bool early) {
        winner=early?1-side:side;falseStart=early;reaction=early?0:now-goAt;
        ++score[winner];phase=Phase::Result;resultAt=now;
    }
    void tap(int side,uint32_t now) {
        if(side<0 || side>1) return;
        if(cpu && side==1 && phase!=Phase::Draw) return; // Petey never false-starts.
        switch(phase) {
        case Phase::Ready:start(now);break;
        case Phase::Waiting:finish(side,now,true);break;
        case Phase::Draw:finish(side,now,false);break;
        default:break;
        }
    }
    void update(uint32_t now) {
        if(phase==Phase::Waiting && int32_t(now-goAt)>=0) {
            phase=Phase::Draw;
            // Petey is quick but beatable: 300-620 ms after the light.
            if(cpu) cpuAt=goAt+uint32_t(rng.range(300,620));
        }
        if(phase==Phase::Draw && cpu && int32_t(now-cpuAt)>=0) finish(1,now,false);
        if(phase==Phase::Result && uint32_t(now-resultAt)>=1700) {
            if(score[0]>=target || score[1]>=target) phase=Phase::Over;else start(now);
        }
    }
};
}
