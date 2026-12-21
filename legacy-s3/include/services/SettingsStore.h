#pragma once
#include "core/Model.h"
namespace petey {
class SettingsStore {
public:
    bool available=false;
    Settings load();
    bool save(const Settings &s);
    // The event badge tally lives in its own namespace: it changes with every
    // tap, and rewriting the settings for each one would wear the flash faster.
    void loadTally(BadgeTally &out);
    bool saveTally(const BadgeTally &tally);
};
}
