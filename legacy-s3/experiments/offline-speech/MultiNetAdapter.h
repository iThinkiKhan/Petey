#pragma once
#include "CommandGate.h"
#include <cstddef>
#include "esp_mn_iface.h"
namespace petey::offline {
// Single owner, called from the future AFE worker, never from the LVGL thread.
class MultiNetAdapter {
    const esp_mn_iface_t *engine=nullptr;
    model_iface_data_t *model=nullptr;
    CommandGate gate;
    bool commands=false,active=false,ready=false;
public:
    ~MultiNetAdapter();
    bool begin(const char *modelName);
    size_t frameSamples() const;
    const char *feed(int16_t *afeMono,size_t samples,bool woke,uint32_t now,bool badge,bool speaking);
};
}
