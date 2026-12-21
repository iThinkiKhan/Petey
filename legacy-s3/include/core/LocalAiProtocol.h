#pragma once
#include "core/LabProtocol.h"
#include "core/Wav.h"
#include "core/BridgeProtocol.h"
#include "core/InteractionPipeline.h"
namespace petey {
inline constexpr const char *localAiCapabilities="text.reply,local.commands,telemetry.v3,notifications.v1,audio.wav.pcm16.16000.mono";
struct AudioInput {
    const uint8_t *original=nullptr;size_t size=0;
    // Borrowed until terminal completion/cancel. Transcript is a routing aid.
    bool valid() const {auto pcm=wav::parse(original,size);return size<=256044 && pcm.data && pcm.bytes>=3200;}
};
struct LocalAiReply {
    uint32_t requestId=0;Privacy privacy=Privacy::Private;
    char text[769]="",audioPath[101]="";
};
struct LocalAiPending {char jobId[33]="";uint32_t retryAfterMs=1000;};
inline bool parseLocalAiPending(const char *body,size_t size,uint32_t expected,LocalAiPending &out) {
    if(!expected || !body || !size || size>512) return false;JsonDocument d;
    if(deserializeJson(d,body,size,DeserializationOption::NestingLimit(2)) || d.as<JsonObject>().size()!=6 ||
       !d["version"].is<int>() || d["version"].as<int>()!=1 || !d["request_id"].is<uint32_t>() ||
       d["request_id"].as<uint32_t>()!=expected || !d["kind"].is<const char*>() || strcmp(d["kind"],"pending") ||
       !d["privacy"].is<const char*>() || strcmp(d["privacy"],"private") || !d["retry_after_ms"].is<uint32_t>()) return false;
    LocalAiPending next;next.retryAfterMs=d["retry_after_ms"];
    if(next.retryAfterMs<500 || next.retryAfterMs>5000 || !safeText(d["job_id"],next.jobId,sizeof(next.jobId)) || strlen(next.jobId)!=32) return false;
    for(const char *p=next.jobId;*p;++p) if(!(*p>='0' && *p<='9') && !(*p>='a' && *p<='f')) return false;
    out=next;return true;
}
inline bool acceptLocalAiPending(Model &m,uint32_t requestId) {
    if(m.settings.mode!=Mode::Desk || m.interaction.externalVoice || m.interaction.state!=Interaction::AskingLocalAi ||
       requestId!=m.interaction.generation || m.interaction.expired(m.now)) return false;
    m.interaction.deferred=true;
    snprintf(m.interaction.answer,sizeof(m.interaction.answer),"Local AI is working. Your local tools are still ready.");return true;
}
inline bool parseLocalAiReply(const char *body,size_t size,uint32_t expected,LocalAiReply &out) {
    if(!body || !size || size>2048) return false;JsonDocument d;
    if(deserializeJson(d,body,size,DeserializationOption::NestingLimit(4)) || !d["version"].is<int>() || d["version"].as<int>()!=1 ||
       !d["request_id"].is<uint32_t>() || d["request_id"].as<uint32_t>()!=expected || !d["kind"].is<const char*>() || strcmp(d["kind"],"answer")) return false;
    LocalAiReply next;next.requestId=expected;
    if(!safeText(d["text"],next.text,sizeof(next.text),true) || !next.text[0] || !d["privacy"].is<const char*>()) return false;
    const char *privacy=d["privacy"];if(!strcmp(privacy,"public")) next.privacy=Privacy::Public;else if(strcmp(privacy,"private")) return false;
    // This V1 consumer advertises answers only, never executes model text/actions.
    if(!d["actions"].isNull() || !d["screen"].isNull()) return false;
    if(!d["audio_path"].isNull() && (!safeText(d["audio_path"],next.audioPath,sizeof(next.audioPath)) || !speechPath(next.audioPath))) return false;
    out=next;return true;
}
inline bool acceptLocalAiReply(Model &m,const LocalAiReply &reply) {
    if(m.settings.mode==Mode::Badge || m.interaction.state!=Interaction::AskingLocalAi || reply.requestId!=m.interaction.generation ||
       m.interaction.expired(m.now)) return false;
    return routeInput(m,InteractionInput::reply(reply.requestId,reply.text),false).route==Route::Local AI;
}
}
