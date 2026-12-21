#pragma once
#include "core/AssistantFlow.h"
#include <atomic>
namespace desktop {
class HttpTransport {
public:
    void configure(const char *token,const char *rootCa,bool authenticated=true){token_=token;rootCa_=rootCa;authenticated_=authenticated;}
    bool exchange(const char *method,const char *url,const char *type,const uint8_t *body,size_t size,
        uint8_t *out,size_t capacity,HttpResult &result,const std::atomic<uint32_t> &generation,
        uint32_t token,unsigned timeoutMs,bool deferred,bool cleanup);
private:
    const char *token_="",*rootCa_="";
    bool authenticated_=true;
};
}
