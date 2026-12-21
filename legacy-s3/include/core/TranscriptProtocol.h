#pragma once
#include "core/LabProtocol.h"
namespace petey {
inline bool parseTranscript(const char *body,size_t size,uint32_t expected,char (&text)[192]) {
    if(!body || !size || size>2048) return false;JsonDocument d;
    if(deserializeJson(d,body,size,DeserializationOption::NestingLimit(3)) || !d["version"].is<int>() || d["version"].as<int>()!=1 ||
       !d["request_id"].is<uint32_t>() || d["request_id"].as<uint32_t>()!=expected || !d["kind"].is<const char*>() || strcmp(d["kind"],"transcript") ||
       !d["actions"].isNull() || !d["answer"].isNull()) return false;
    char next[192];if(!safeText(d["text"],next,sizeof(next)) || !next[0]) return false;memcpy(text,next,sizeof(next));return true;
}
}
