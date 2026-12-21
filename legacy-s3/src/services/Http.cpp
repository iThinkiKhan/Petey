#include "services/Http.h"
#include "Config.h"
#include "services/RadioPolicy.h"
#include <algorithm>
namespace petey {
bool Http::begin(const String &url,unsigned timeout) {
    if(!radio::privateNetworkAllowed.load()) return false;
    const bool secure=url.startsWith("https://");
    if((!secure && !url.startsWith("http://")) || (secure && !strlen(PETEY_ROOT_CA))) return false;
    if(secure) { tls.setCACert(PETEY_ROOT_CA);tls.setHandshakeTimeout(8); }
    request.useHTTP10(true);request.setConnectTimeout(2500);request.setTimeout(timeout);
    request.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if(!request.begin(secure?static_cast<WiFiClient&>(tls):plain,url)) return false;
    if(strlen(PETEY_BRIDGE_TOKEN)) request.addHeader("Authorization",String("Bearer ")+PETEY_BRIDGE_TOKEN);
    return true;
}
bool Http::read(uint8_t *out,size_t length,unsigned deadlineMs,const std::atomic<uint32_t> *gen,uint32_t expected) {
    auto *stream=request.getStreamPtr();size_t used=0;uint32_t start=millis();
    while(used<length && millis()-start<deadlineMs) {
        if(gen && gen->load()!=expected) return false;
        int available=stream->available();
        if(available>0) {
            int n=stream->read(out+used,std::min(size_t(available),length-used));
            if(n<=0) return false;used+=n;
        } else { if(!stream->connected()) return false;vTaskDelay(pdMS_TO_TICKS(5)); }
    }
    return used==length;
}
}
