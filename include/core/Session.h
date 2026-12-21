#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace desktop {
enum class TurnState { Idle, Listening, Transcribing, Thinking, Speaking, Reply, Error };
// UI owner accepts worker results. Tokens invalidate every late stage after Stop,
// a new turn or microphone disable. Audio workers must check the same token.
class Session {
public:
    TurnState state=TurnState::Idle;
    bool microphoneEnabled=false, speakerMuted=false;
    char reply[769]="Tap me to talk, or type a request. Try \"set tea timer for five minutes.\"";
    uint32_t begin(TurnState next) { advance();state=next;reply[0]=0;return generation_; }
    bool accept(uint32_t token, TurnState next, const char *text) {
        if(token!=generation_ || state==TurnState::Idle || state==TurnState::Reply || state==TurnState::Error || !text || std::strlen(text)>=sizeof(reply)) return false;
        const bool allowed=(state==TurnState::Listening && next==TurnState::Transcribing) ||
            (state==TurnState::Transcribing && next==TurnState::Thinking) ||
            (state==TurnState::Thinking && (next==TurnState::Speaking || next==TurnState::Reply)) ||
            (state==TurnState::Speaking && next==TurnState::Reply) || next==TurnState::Error;
        if(!allowed || (next==TurnState::Speaking && speakerMuted)) return false;
        state=next;std::snprintf(reply,sizeof(reply),"%s",text);return true;
    }
    void stop() { advance();state=TurnState::Idle;std::snprintf(reply,sizeof(reply),"Stopped. I'm here when you need me."); }
    void disableMicrophone() {microphoneEnabled=false;stop();}
    bool current(uint32_t token) const { return token==generation_; }
    uint32_t generation() const {return generation_;}
    bool busy() const {return state!=TurnState::Idle && state!=TurnState::Reply && state!=TurnState::Error;}
private:
    uint32_t generation_=1;
    void advance(){if(++generation_==0) ++generation_;}
};
}
