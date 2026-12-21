#pragma once
#include "core/Model.h"
#include "services/RadioPolicy.h"
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
namespace petey {
class Network {
public:
    bool begin(bool event);
    void profile(bool event) { radio::privateNetworkAllowed=false;eventProfile=event;reconnect=true; }
    void publicMode(bool badge) { publicBadge=badge;if(badge) radio::privateNetworkAllowed=false; }
    void scan() { scanRequested=true; }
    // Powers the station down or brings it back. The maintenance console uses
    // this to attribute I2C bus faults: the radio is the loudest neighbour the
    // shared bus has, and turning it off is the only way to prove that.
    void radioEnabled(bool on) { radioWanted=on; radioChange=true; }
    void check() { checkRequested=true; }
    bool gladiatorHost(const char *ip);
    void gladiatorView(bool active) {gladiatorWanted=active;}
    void snapshot(NetworkState &out) { if(queue) xQueuePeek(queue,&out,0); }
private:
    std::atomic<bool> eventProfile{false},reconnect{false},scanRequested{false},checkRequested{false};
    std::atomic<bool> radioWanted{true},radioChange{false};
    std::atomic<bool> publicBadge{false};
    std::atomic<bool> gladiatorWanted{false};
    char requestedGladiatorIp[16]="";
    portMUX_TYPE gladiatorMux=portMUX_INITIALIZER_UNLOCKED;
    QueueHandle_t queue=nullptr;
    void gladiatorPoll(NetworkState &s);
    static void task(void *p);
    void run();
    void telemetry(NetworkState &s);
};
}
