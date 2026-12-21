#pragma once
#include "core/Aircraft.h"
#include "core/LabMap.h"
#include "core/Weather.h"
#include "services/WifiService.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <atomic>
namespace desktop {
// Lab worker: polls the jumpbox labwatch feed (PETEY_LABWATCH_URL) or, if that
// is not configured, the Uptime Kuma status page. The UI copies the newest map
// under a short lock; both copies live in PSRAM.
class LabService {
public:
    explicit LabService(WifiService &wifi):wifi_(wifi){}
    bool begin();
    void poll(LabMap &state,WeatherSnapshot &weather,RadioSensors &sensors,AircraftFeed &aircraft,
              AircraftSelection &selection,bool sensorsOpen,bool aircraftOpen,bool radioOpen);
private:
    WifiService &wifi_;
    SemaphoreHandle_t lock_=nullptr;
    LabMap *latest_=nullptr,*staging_=nullptr;
    uint32_t published_=0,seen_=0;
    WeatherSnapshot latestWeather_;
    uint32_t weatherPublished_=0,weatherSeen_=0;
    RadioSensors *latestSensors_=nullptr;
    uint32_t sensorsPublished_=0,sensorsSeen_=0;
    std::atomic<bool> sensorsRequested_{false};
    AircraftFeed latestAircraft_;
    uint32_t aircraftPublished_=0,aircraftSeen_=0;
    uint32_t routeRequested_=0,routePublished_=0;
    AircraftTrack routeTrack_;
    AircraftRoute latestRoute_;
    std::atomic<bool> aircraftRequested_{false};
    std::atomic<bool> radioRequested_{false};
    TaskHandle_t aircraftTask_=nullptr;
    void run();
    void runAircraft();
    void publish(const LabMap &map);
};
}
