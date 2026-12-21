#pragma once
#include "Session.h"
#include "VoiceProtocol.h"
#include "LocalCommands.h"
#include "Wav.h"
#include "AudioSamples.h"
#include <cstring>

namespace desktop {
enum class FlowEventKind {State, Transcript, LocalCommand};
struct FlowEvent {
    uint32_t token=0;FlowEventKind kind=FlowEventKind::State;TurnState state=TurnState::Idle;
    char text[769]{};char notice[96]{};
};
struct FlowEndpoints {const char *asr="",*local_ai="",*tts="";};
struct HttpResult {int status=0;size_t bytes=0;};
struct FlowIo {
    virtual ~FlowIo()=default;
    virtual bool current(uint32_t token) const=0;
    virtual bool muted() const=0;
    virtual uint32_t nowMs() const=0;
    virtual bool wait(uint32_t ms,uint32_t token)=0;
    virtual void publish(const FlowEvent &event)=0;
    virtual bool exchange(const char *method,const char *url,const char *type,const uint8_t *body,size_t size,
        uint8_t *out,size_t capacity,HttpResult &result,uint32_t token,unsigned timeoutMs,bool deferred=false,bool cleanup=false)=0;
    virtual size_t capture(uint8_t *wav,size_t capacity,uint32_t token,bool diagnostic=false)=0;
    virtual bool play(const uint8_t *pcm,size_t bytes,uint32_t token)=0;
};
// Same portable flow is used by firmware and deterministic native checks.
// Transport, clocks, audio and event delivery are injected; no LVGL calls here.
class AssistantFlow {
public:
    AssistantFlow(FlowIo &io,FlowEndpoints endpoints,uint8_t *audio,size_t capacity):io_(io),endpoints_(endpoints),audio_(audio),capacity_(capacity){}
    void voice(uint32_t token) {
        if(!io_.current(token)) return;
        const size_t bytes=io_.capture(audio_,capacity_,token);
        if(!io_.current(token)) {wipe();return;}
        if(!bytes) {error(token,"I didn't catch any clear speech. Please try again.");wipe();return;}
        emit(token,TurnState::Transcribing,"Turning your speech into words...");
        uint8_t body[2049]{};HttpResult reply;
        const bool ok=io_.exchange("POST",endpoints_.asr,"audio/wav",audio_,bytes,body,2048,reply,token,12000);
        wipe();char words[192]{};
        if(!io_.current(token)) return;
        if(!ok || reply.status!=200 || !protocol::transcript(body,reply.bytes,token,words)) {error(token,"Speech recognition is unavailable. You can still type or use Desk tools.");return;}
        publish(token,FlowEventKind::Transcript,TurnState::Transcribing,words);
        if(isLocal(AssistantCommand::parse(words).kind)) {publish(token,FlowEventKind::LocalCommand,TurnState::Reply,words);return;}
        emit(token,TurnState::Thinking,"Let me think about that...");text(words,token,true);
    }
    void text(const char *words,uint32_t token,bool speak=false) {
        if(!io_.current(token)) return;
        char request[1024]{};const size_t bytes=protocol::request(words,token,request);
        if(!bytes || !endpoints_.local_ai[0]) {error(token,"My assistant service isn't configured for that request.");return;}
        uint8_t body[2049]{};HttpResult reply;protocol::Pending pending{};
        char url[384]{};char answer[769]{};bool ok=false;const uint32_t start=io_.nowMs();
        bool received=io_.exchange("POST",endpoints_.local_ai,"application/json",reinterpret_cast<uint8_t*>(request),bytes,body,2048,reply,token,8000,true);
        std::memset(request,0,sizeof(request));
        while(received && io_.current(token) && uint32_t(io_.nowMs()-start)<110000) {
            if(reply.status==200) {ok=protocol::answer(body,reply.bytes,token,answer);break;}
            protocol::Pending next;
            if(reply.status!=202 || !protocol::pending(body,reply.bytes,token,next) ||
               (pending.job[0] && std::strcmp(next.job,pending.job))) break;
            pending=next;
            if(!url[0] && !protocol::jobUrl(endpoints_.local_ai,pending.job,url)) break;
            emit(token,TurnState::Thinking,"I'm working on it. Your local tools are still ready.");
            if(!io_.wait(pending.retryMs,token) || uint32_t(io_.nowMs()-start)>=110000) break;
            received=io_.exchange("GET",url,"",nullptr,0,body,2048,reply,token,3000);
        }
        if(url[0]) {HttpResult retired;uint8_t ignored[1];io_.exchange("DELETE",url,"",nullptr,0,ignored,sizeof(ignored),retired,token,1000,false,true);}
        std::memset(body,0,sizeof(body));
        if(!io_.current(token)) return;
        if(!ok) {error(token,"My assistant service couldn't finish that request. Local tools are still ready.");return;}
        if(speak) speech(answer,token);else emit(token,TurnState::Reply,answer);
        std::memset(answer,0,sizeof(answer));
    }
    void speech(const char *answer,uint32_t token) {
        if(!io_.current(token)) return;
        if(io_.muted() || !endpoints_.tts[0]) {emit(token,TurnState::Reply,answer);return;}
        emit(token,TurnState::Thinking,answer);
        HttpResult response;
        const bool ok=io_.exchange("POST",endpoints_.tts,"text/plain",reinterpret_cast<const uint8_t*>(answer),std::strlen(answer),audio_,capacity_,response,token,12000);
        if(!io_.current(token)) {wipe();return;}
        const auto pcm=ok && response.status==200?petey::wav::parse(audio_,response.bytes):petey::wav::Pcm{};
        if(!pcm.data) {emit(token,TurnState::Reply,answer,"Speech is unavailable; your reply is shown.");wipe();return;}
        if(io_.muted()) {emit(token,TurnState::Reply,answer);wipe();return;}
        samples::trimSpeech(audio_+(pcm.data-audio_),pcm.bytes);
        emit(token,TurnState::Speaking,answer);
        const bool played=io_.play(pcm.data,pcm.bytes,token);wipe();
        if(io_.current(token)) emit(token,TurnState::Reply,answer,played?"":"Playback stopped; your reply is shown.");
    }
    void microphoneCheck(uint32_t token) {
        const size_t bytes=io_.capture(audio_,capacity_,token,true);
        if(!io_.current(token)) {wipe();return;}
        const auto pcm=petey::wav::parse(audio_,bytes);
        if(!pcm.data) {error(token,"Microphone check failed. Check the audio hardware.");wipe();return;}
        emit(token,TurnState::Transcribing,"Local microphone check. Nothing is sent to a service.");
        emit(token,TurnState::Thinking,"Playing your microphone check...");
        if(io_.muted()) {emit(token,TurnState::Reply,"Microphone capture finished. The speaker is muted.");wipe();return;}
        emit(token,TurnState::Speaking,"Playing your microphone check...");
        const bool played=io_.play(pcm.data,pcm.bytes,token);wipe();
        if(io_.current(token)) emit(token,played?TurnState::Reply:TurnState::Error,played?"Microphone check finished. Did the recording sound clear?":"Microphone playback failed.");
    }
private:
    FlowIo &io_;FlowEndpoints endpoints_;uint8_t *audio_;size_t capacity_;
    void wipe(){if(audio_) std::memset(audio_,0,capacity_);}
    void publish(uint32_t token,FlowEventKind kind,TurnState state,const char *text,const char *notice="") {
        if(!io_.current(token)) return;
        FlowEvent event;event.token=token;event.kind=kind;event.state=state;
        std::snprintf(event.text,sizeof(event.text),"%s",text);std::snprintf(event.notice,sizeof(event.notice),"%s",notice);io_.publish(event);
    }
    void emit(uint32_t token,TurnState state,const char *text,const char *notice=""){publish(token,FlowEventKind::State,state,text,notice);}
    void error(uint32_t token,const char *text){emit(token,TurnState::Error,text);}
};
}
