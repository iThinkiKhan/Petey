#pragma once
#include <stdint.h>
namespace petey {
enum class PlayGame : uint8_t { Menu, Numbers, Memory, Story };
enum class PlayPhase : uint8_t { Choosing, Showing, Answering, Feedback, Finished };
struct PlayProgress {uint32_t rounds=0,stars=0;uint8_t level=1;};
struct PlayState {
    PlayGame game=PlayGame::Menu;PlayPhase phase=PlayPhase::Choosing;
    PlayProgress progress;
    uint32_t revision=0,random=0x9e3779b9,at=0;
    uint8_t round=0,score=0,sequence[5]={},length=0,cursor=0,story=0;
    int answer=0,choices[3]={};
    char prompt[256]="Choose a little adventure.",feedback[128]="Everything here works offline.";
};
struct LocalFact {char question[65]="",answer[257]="";};
struct LocalLibrary {LocalFact facts[8];unsigned count=0;};
}
