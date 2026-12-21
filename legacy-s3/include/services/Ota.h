#pragma once
#include "core/OtaPolicy.h"
namespace petey {
// ArduinoOTA's handle() blocks for the whole transfer, so this observer is how
// the rest of the appliance hears about an update that is already underway. It
// runs on the caller's task, between flash writes, with the normal UI loop
// stopped - which is also the only chance the screen gets to explain itself.
using OtaObserver = void(*)(void *context,const OtaState &state);

// Push updates over Wi-Fi, from this workstation to the board. The device
// listens; it never fetches. There is no update URL and no server to trust.
class Ota {
public:
    void begin(const char *hostname,const char *password,void *context,OtaObserver observer);
    // Opens or shuts the port to match the conditions, then services it.
    // Cheap enough for every loop; the transfer itself happens inside here.
    void tick(const OtaConditions &conditions,uint32_t now);
    const OtaState &state() const { return current; }
    bool configured() const { return hasPassword; }
    bool busy() const { return current.phase==OtaPhase::Receiving || current.phase==OtaPhase::Applying; }
private:
    OtaState current;
    void *context=nullptr;
    OtaObserver observer=nullptr;
    bool hasPassword=false,installed=false,armed=false;
    void phase(OtaPhase next,const char *message,uint32_t now);
    void notify() { if(observer) observer(context,current); }
};
}
