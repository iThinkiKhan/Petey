#include "services/LabService.h"
#include "services/HttpTransport.h"
#include "ServiceConfig.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/task.h"
#include <ctime>
#include <new>

namespace desktop {
namespace {
uint32_t nowMs(){return static_cast<uint32_t>(esp_timer_get_time()/1000);}
constexpr bool weatherConfigured=PETEY_WEATHER_URL[0] && PETEY_WEATHER_TOKEN[0] && PETEY_WEATHER_CA[0];
constexpr bool sdrPresenceConfigured=PETEY_RADIO_URL[0] && PETEY_RADIO_TOKEN[0];
// ArduinoJson pool in PSRAM: keeps internal SRAM free for DMA and stacks.
struct SpiramAllocator:ArduinoJson::Allocator {
    void *allocate(size_t n) override {return heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
    void deallocate(void *p) override {heap_caps_free(p);}
    void *reallocate(void *p,size_t n) override {return heap_caps_realloc(p,n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
};
SpiramAllocator spiram;
template<class T> T *psram() {
    void *p=heap_caps_malloc(sizeof(T),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    return p?new(p) T{}:nullptr;
}
}
bool LabService::begin() {
    if(!PETEY_LABWATCH_URL[0] && !PETEY_KUMA_URL[0] && !PETEY_AIRCRAFT_URL[0] && !weatherConfigured && !sdrPresenceConfigured) return true;
    lock_=xSemaphoreCreateMutex();latest_=psram<LabMap>();staging_=psram<LabMap>();
    if(!lock_ || !latest_ || !staging_) return false;
    if(weatherConfigured) latestSensors_=psram<RadioSensors>();
    bool started=true;
    if(PETEY_LABWATCH_URL[0] || PETEY_KUMA_URL[0] || weatherConfigured)
        started=xTaskCreate([](void *self){static_cast<LabService*>(self)->run();},"petey-lab",12288,this,1,nullptr)==pdPASS;
    if(PETEY_AIRCRAFT_URL[0] || sdrPresenceConfigured)
        started=(xTaskCreate([](void *self){static_cast<LabService*>(self)->runAircraft();},"petey-aircraft",8192,this,1,&aircraftTask_)==pdPASS) && started;
    return started;
}
void LabService::poll(LabMap &state,WeatherSnapshot &weather,RadioSensors &sensors,AircraftFeed &aircraft,
                      AircraftSelection &selection,bool sensorsOpen,bool aircraftOpen,bool radioOpen) {
    weather.configured=weatherConfigured;
    sensors.configured=weatherConfigured && latestSensors_;
    sensorsRequested_.store(sensorsOpen && sensors.configured);
    aircraft.configured=PETEY_AIRCRAFT_URL[0]!=0;
    const bool requested=aircraftOpen && aircraft.configured;
    bool wake=aircraftRequested_.exchange(requested)!=requested;
    const bool radioScreen=radioOpen && sdrPresenceConfigured;
    if(radioRequested_.exchange(radioScreen)!=radioScreen) wake=true;
    if(lock_ && xSemaphoreTake(lock_,0)==pdTRUE) {
        if(published_!=seen_) {state=*latest_;seen_=published_;}
        if(weatherPublished_!=weatherSeen_) {weather=latestWeather_;weatherSeen_=weatherPublished_;}
        if(sensorsPublished_!=sensorsSeen_) {sensors=*latestSensors_;sensorsSeen_=sensorsPublished_;}
        if(aircraftPublished_!=aircraftSeen_) {aircraft=latestAircraft_;aircraftSeen_=aircraftPublished_;}
        if(routeRequested_!=selection.sequence) {
            routeRequested_=selection.sequence;
            routeTrack_=requested && selection.open && selection.route.state==RouteState::Loading?selection.track:AircraftTrack{};
            wake=true;
        }
        if(selection.open && routePublished_==selection.sequence && selection.route.state==RouteState::Loading)
            selection.route=latestRoute_;
        xSemaphoreGive(lock_);
    }
    if(wake && aircraftTask_) xTaskNotifyGive(aircraftTask_);
    if(!wifi_.deskOnline()) state.available=false;
}
void LabService::publish(const LabMap &map) {
    xSemaphoreTake(lock_,portMAX_DELAY);
    const auto ai=latest_->ai;*latest_=map;
    // Keep independently sampled, faster AI residency across slow lab sweeps.
    if(ai.received) latest_->ai=ai;
    ++published_;xSemaphoreGive(lock_);
}
void LabService::run() {
    // Labwatch (full map) first; Uptime Kuma whenever labwatch is unset or unreachable.
    HttpTransport labwatch,kumaHttp,weatherHttp;
    labwatch.configure(PETEY_LABWATCH_TOKEN,PETEY_KUMA_CA,PETEY_LABWATCH_TOKEN[0]!=0);
    kumaHttp.configure("",PETEY_KUMA_CA,false);
    weatherHttp.configure(PETEY_WEATHER_TOKEN,PETEY_WEATHER_CA);
    std::atomic<uint32_t> generation{1};
    auto *body=static_cast<uint8_t*>(heap_caps_malloc(98304,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    auto *page=static_cast<uint8_t*>(heap_caps_malloc(16384,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    auto *kuma=psram<LabSnapshot>();
    char pageUrl[384],beatUrl[384];
    const int a=std::snprintf(pageUrl,sizeof(pageUrl),"%s/api/status-page/%s",PETEY_KUMA_URL,PETEY_KUMA_PAGE);
    const int b=std::snprintf(beatUrl,sizeof(beatUrl),"%s/api/status-page/heartbeat/%s",PETEY_KUMA_URL,PETEY_KUMA_PAGE);
    const bool kumaReady=PETEY_KUMA_URL[0] && page && kuma && a>0 && a<int(sizeof(pageUrl)) && b>0 && b<int(sizeof(beatUrl));
    if(!body) {ESP_LOGE("petey","Lab buffer allocation failed");vTaskDelete(nullptr);return;}
    uint32_t lastSeq=UINT32_MAX;bool wasLabwatch=false,warned=false;
    uint32_t lastWeather=0,weatherInterval=8000;bool weatherOnline=false,weatherAttempted=false;
    uint32_t lastSensors=0;bool sensorsOnline=false,wasSensorsOpen=false;
    auto *sensorSample=latestSensors_?psram<RadioSensors>():nullptr;
    char sensorsUrl[384]{};
    const char *weatherPath=std::strrchr(PETEY_WEATHER_URL,'/');
    const int sensorsUrlSize=weatherPath?std::snprintf(sensorsUrl,sizeof(sensorsUrl),"%.*s/sensors",
        int(weatherPath-PETEY_WEATHER_URL),PETEY_WEATHER_URL):0;
    const bool sensorsReady=sensorSample && sensorsUrlSize>0 && sensorsUrlSize<int(sizeof(sensorsUrl));
    char aiUrl[384]{};
    const char *end=std::strrchr(PETEY_LABWATCH_URL,'/');
    if(end && !std::strcmp(end,"/lab")) std::snprintf(aiUrl,sizeof(aiUrl),"%.*s/ai",int(end-PETEY_LABWATCH_URL),PETEY_LABWATCH_URL);
    for(;;) {
        if(!wifi_.deskOnline()) {vTaskDelay(pdMS_TO_TICKS(1000));continue;}
        HttpResult response;bool ok=false;
        if(PETEY_LABWATCH_URL[0]) {
            ok=labwatch.exchange("GET",PETEY_LABWATCH_URL,"",nullptr,0,body,98304,response,generation,1,5000,false,false) &&
                response.status==200 && labmap::parse(body,response.bytes,*staging_,nowMs(),&spiram);
            if(ok) {
                if(staging_->seq!=lastSeq || !wasLabwatch) ESP_LOGI("petey","Lab feed current: %u/%u up, %u asleep, %u need attention",
                    staging_->up,staging_->total,staging_->asleep,staging_->attention());
                lastSeq=staging_->seq;wasLabwatch=true;warned=false;publish(*staging_);
            } else if(!warned) {ESP_LOGW("petey","Labwatch unreachable (HTTP %d); using Kuma",response.status);warned=true;wasLabwatch=false;}
        }
        if(!ok && kumaReady) {
            HttpResult metadata,beats;
            const bool fetched=kumaHttp.exchange("GET",pageUrl,"",nullptr,0,page,16384,metadata,generation,1,4000,false,false) &&
                metadata.status==200 && wifi_.deskOnline() &&
                kumaHttp.exchange("GET",beatUrl,"",nullptr,0,body,98304,beats,generation,1,4000,false,false) && beats.status==200;
            kuma->available=false;
            if(fetched) lab::parse(page,metadata.bytes,body,beats.bytes,*kuma,nowMs(),std::time(nullptr));
            labmap::fromKuma(*kuma,*staging_);publish(*staging_);ok=kuma->available;
            ESP_LOGI("petey","Kuma feed %s, %u monitors",kuma->available?"current":"unavailable",kuma->count);
        }
        if(!ok) {xSemaphoreTake(lock_,portMAX_DELAY);latest_->available=false;++published_;xSemaphoreGive(lock_);}
        // Current AI state every two seconds; the larger map stays at ten.
        for(unsigned i=0;i<5;++i) {
            if(weatherConfigured && wifi_.deskOnline() && std::time(nullptr)>=1704067200 &&
                    (!lastWeather || uint32_t(nowMs()-lastWeather)>=weatherInterval)) {
                WeatherSnapshot weather;HttpResult result;
                const bool ok=weatherHttp.exchange("GET",PETEY_WEATHER_URL,"",nullptr,0,body,1536,result,generation,1,2500,false,false) &&
                    result.status==200 && parseWeather(body,result.bytes,nowMs(),weather);
                lastWeather=nowMs();weatherInterval=ok?60000:8000;
                if(ok) {
                    if(!weatherOnline) ESP_LOGI("petey","Weather HTTPS feed ready (observation %s, forecast %s)",
                        weather.observation[0]?"available":"pending",weather.forecast[0]?"available":"pending");
                    xSemaphoreTake(lock_,portMAX_DELAY);latestWeather_=weather;++weatherPublished_;xSemaphoreGive(lock_);
                } else if(!weatherAttempted || weatherOnline) ESP_LOGW("petey","Weather HTTPS feed unavailable (HTTP %d)",result.status);
                weatherOnline=ok;weatherAttempted=true;
            }
            const bool sensorsOpen=sensorsRequested_.load();
            const bool sensorsJustOpened=sensorsOpen && !wasSensorsOpen;
            wasSensorsOpen=sensorsOpen;
            const uint32_t sensorsInterval=sensorsOpen?8000:60000;
            if(sensorsReady && wifi_.deskOnline() && std::time(nullptr)>=1704067200 &&
                    (!lastSensors || sensorsJustOpened || uint32_t(nowMs()-lastSensors)>=sensorsInterval)) {
                HttpResult result;
                const bool fetched=weatherHttp.exchange("GET",sensorsUrl,"",nullptr,0,body,RadioSensors::maxBytes,
                    result,generation,1,2500,false,false) && result.status==200 && parseRadioSensors(body,result.bytes,nowMs(),*sensorSample);
                lastSensors=nowMs();
                if(fetched) {
                    if(!sensorsOnline) ESP_LOGI("petey","Local sensor feed ready (%u sensor rows)",sensorSample->count);
                    xSemaphoreTake(lock_,portMAX_DELAY);*latestSensors_=*sensorSample;++sensorsPublished_;xSemaphoreGive(lock_);
                }
                sensorsOnline=fetched;
            }
            if(aiUrl[0] && wifi_.deskOnline()) {
                uint8_t aiBody[2048];HttpResult result;
                const bool fetched=labwatch.exchange("GET",aiUrl,"",nullptr,0,aiBody,sizeof(aiBody),result,generation,1,3000,false,false) && result.status==200;
                JsonDocument doc;LabAi ai;
                if(fetched && !deserializeJson(doc,aiBody,result.bytes,DeserializationOption::NestingLimit(4)) && doc["v"]==1 && doc["ai"].is<JsonObject>()) {
                    ai.received=true;ai.at=nowMs();ai.ok=(doc["ai"]["ok"]|0)!=0;
                    labmap::copy(doc["ai"]["model"],ai.model);labmap::copy(doc["ai"]["state"],ai.state);ai.models=doc["ai"]["n"]|0;
                    xSemaphoreTake(lock_,portMAX_DELAY);latest_->ai=ai;++published_;xSemaphoreGive(lock_);
                }
            }
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }
}
void LabService::runAircraft() {
    HttpTransport http,presence;
    http.configure(PETEY_AIRCRAFT_TOKEN,PETEY_KUMA_CA,PETEY_AIRCRAFT_TOKEN[0]!=0);
    presence.configure(PETEY_RADIO_TOKEN,PETEY_KUMA_CA,true);
    std::atomic<uint32_t> generation{1};
    constexpr size_t bodySize=4096;
    auto *body=static_cast<uint8_t*>(heap_caps_malloc(bodySize,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!body) {
        ESP_LOGE("petey","Aircraft buffer allocation failed");
        // The UI may still notify this task's handle. Keep it valid without polling.
        for(;;) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    }
    char releaseUrl[384];
    const int releaseSize=std::snprintf(releaseUrl,sizeof(releaseUrl),"%s/release",PETEY_AIRCRAFT_URL);
    const bool releaseReady=PETEY_AIRCRAFT_TOKEN[0] && releaseSize>0 && releaseSize<int(sizeof(releaseUrl));
    bool requestedLease=false;uint32_t routeHandled=0;
    enum class SdrScreen { Unknown, None, Radio, Aircraft };
    SdrScreen reported=SdrScreen::Unknown;
    constexpr uint8_t emptyJson[]={'{','}'};
    for(;;) {
        const bool aircraftOpen=aircraftRequested_.load();
        const auto screen=aircraftOpen?SdrScreen::Aircraft:radioRequested_.load()?SdrScreen::Radio:SdrScreen::None;
        const bool report=sdrPresenceConfigured && (screen!=SdrScreen::None || reported!=SdrScreen::None);
        if(report && wifi_.deskOnline()) {
            char url[384];
            const char *name=screen==SdrScreen::Radio?"radio":screen==SdrScreen::Aircraft?"aircraft":"none";
            const int n=std::snprintf(url,sizeof(url),"%s/v1/presence?screen=%s",PETEY_RADIO_URL,name);
            HttpResult result;
            if(n>0 && n<int(sizeof(url)) && presence.exchange("POST",url,"application/json",emptyJson,sizeof(emptyJson),
                body,128,result,generation,1,1200,false,false) && result.status==200) reported=screen;
        }
        if(!aircraftOpen) {
            if(requestedLease && releaseReady && wifi_.deskOnline()) {
                HttpResult result;
                if(http.exchange("POST",releaseUrl,"application/json",emptyJson,sizeof(emptyJson),body,bodySize,result,generation,1,1500,false,false))
                    requestedLease=false;
            }
            if(!releaseReady) requestedLease=false;
            const bool waitForAck=sdrPresenceConfigured && reported!=SdrScreen::None;
            ulTaskNotifyTake(pdTRUE,screen==SdrScreen::Radio || waitForAck || requestedLease?pdMS_TO_TICKS(4000):portMAX_DELAY);
            continue;
        }
        if(wifi_.deskOnline()) {
            requestedLease=true;
            HttpResult result;AircraftFeed aircraft;
            const bool fetched=http.exchange("GET",PETEY_AIRCRAFT_URL,"",nullptr,0,body,bodySize,result,generation,1,2000,false,false) &&
                result.status==200 && parseAircraft(body,result.bytes,nowMs(),aircraft);
            xSemaphoreTake(lock_,portMAX_DELAY);
            if(fetched) {
                if(!latestAircraft_.received || latestAircraft_.state!=aircraft.state)
                    ESP_LOGI("petey","Orange Pi aircraft feed state %u, %u aircraft in range",unsigned(aircraft.state),aircraft.total);
                latestAircraft_=aircraft;++aircraftPublished_;
            } else if(!latestAircraft_.attempted) {
                latestAircraft_.configured=true;latestAircraft_.attempted=true;++aircraftPublished_;
            }
            AircraftTrack selected;
            if(routeRequested_!=routeHandled) {routeHandled=routeRequested_;selected=routeTrack_;}
            xSemaphoreGive(lock_);
            if(selected.address[0] && aircraftRequested_.load()) {
                char detailUrl[384];
                const int n=std::snprintf(detailUrl,sizeof(detailUrl),"%s/detail/%s/%s",PETEY_AIRCRAFT_URL,selected.address,selected.id);
                AircraftRoute route;
                if(n<=0 || n>=int(sizeof(detailUrl)) ||
                   !http.exchange("GET",detailUrl,"",nullptr,0,body,2048,result,generation,1,5000,false,false) ||
                   result.status!=200 || !parseAircraftRoute(body,result.bytes,route)) route.state=RouteState::Unavailable;
                xSemaphoreTake(lock_,portMAX_DELAY);
                if(routeRequested_==routeHandled) {latestRoute_=route;routePublished_=routeHandled;}
                xSemaphoreGive(lock_);
            }
        }
        // The radio lease also expires if the device loses its connection.
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(4000));
    }
}
}
