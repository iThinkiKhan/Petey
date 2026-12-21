#include "services/LocalAi.h"
#include "services/Http.h"
#include "Config.h"
namespace petey {
bool Local AI::configured() const {return requests && strlen(PETEY_LOCAL_AI_URL)>0;}
bool Local AI::begin() {
    if(!strlen(PETEY_LOCAL_AI_URL)) return true;
    requests=xQueueCreate(1,sizeof(Request));results=xQueueCreate(1,sizeof(LocalAiResult));
    // Stack in PSRAM, to leave internal RAM for Bluetooth (see Voice::begin).
    // This task only makes HTTP requests; it never writes flash.
    if(!requests || !results || xTaskCreateWithCaps(task,"petey-local-ai",8192,this,1,nullptr,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)!=pdPASS) {
        if(requests) vQueueDelete(requests);if(results) vQueueDelete(results);requests=results=nullptr;return false;
    }
    return true;
}
uint32_t Local AI::request(const char *text) {
    if(!configured() || !text || strlen(text)>191) return 0;
    Request r{};r.generation=++generation;snprintf(r.text,sizeof(r.text),"%s",text);xQueueOverwrite(requests,&r);return r.generation;
}
void Local AI::task(void *p) {static_cast<Local AI*>(p)->run();}
void Local AI::run() {
    Request r;
    for(;;) {
        if(xQueueReceive(requests,&r,portMAX_DELAY)!=pdTRUE || r.generation!=generation.load()) continue;
        LocalAiResult result;result.generation=r.generation;
        JsonDocument request;request["version"]=1;request["request_id"]=r.generation;request["text"]=r.text;request["capabilities"]="text.reply";
        char body[512];size_t bytes=serializeJson(request,body,sizeof(body));
        LocalAiPending pending;String jobUrl;uint32_t started=millis();
        while(bytes<sizeof(body) && generation.load()==r.generation && uint32_t(millis()-started)<110000) {
            bool wait=false;
            {
                Http http;
                if(!http.begin(jobUrl.length()?jobUrl:String(PETEY_LOCAL_AI_URL),jobUrl.length()?3000:8000)) break;
                int status;
                if(!jobUrl.length()) {
                    http.request.addHeader("Content-Type","application/json");
                    http.request.addHeader("Prefer","respond-async");
                    status=http.request.POST(reinterpret_cast<uint8_t*>(body),bytes);
                    memset(body,0,sizeof(body));memset(r.text,0,sizeof(r.text));request.clear();
                } else status=http.request.GET();
                int size=http.request.getSize();char reply[2049];
                if((status!=200 && status!=202) || size<=0 || size>(status==202?512:2048) ||
                   !http.read(reinterpret_cast<uint8_t*>(reply),size,3000,&generation,r.generation)) break;
                if(status==200) result.ok=parseLocalAiReply(reply,size,r.generation,result.reply);
                else {
                    LocalAiPending next;
                    if(parseLocalAiPending(reply,size,r.generation,next) && (!pending.jobId[0] || !strcmp(next.jobId,pending.jobId))) {
                        pending=next;
                        if(!jobUrl.length()) {
                            // Only a validated opaque ID is accepted; never a server-supplied URL.
                            jobUrl=PETEY_LOCAL_AI_URL;int query=jobUrl.indexOf('?');if(query>=0) jobUrl.remove(query);
                            while(jobUrl.endsWith("/")) jobUrl.remove(jobUrl.length()-1);
                            jobUrl+="/jobs/";jobUrl+=pending.jobId;
                        }
                        result.pending=true;if(generation.load()==r.generation) xQueueOverwrite(results,&result);
                        result.pending=false;wait=true;
                    }
                }
                memset(reply,0,sizeof(reply));
            } // Close each HTTP connection before waiting or polling again.
            if(!wait) break;
            const uint32_t pause=millis();
            while(generation.load()==r.generation && uint32_t(millis()-pause)<pending.retryAfterMs) vTaskDelay(pdMS_TO_TICKS(25));
        }
        memset(body,0,sizeof(body));memset(r.text,0,sizeof(r.text));
        if(result.generation==generation.load()) xQueueOverwrite(results,&result);
        if(jobUrl.length()) {
            // Also retire successful replies. Lost cancellation is covered by the server lease/TTL.
            Http cleanup;
            if(cleanup.begin(jobUrl,1000)) {cleanup.request.setConnectTimeout(1000);cleanup.request.sendRequest("DELETE");}
        }
    }
}
}
