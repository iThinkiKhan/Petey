#include "core/EventPolicy.h"
#include <cstdio>
#include <cstring>
using namespace petey;
static_assert(config::eventOnly,"Compile this check with PETEY_EVENT_BUILD=1");
static_assert(sizeof(PETEY_DESK_SSID)==1 && sizeof(PETEY_DESK_PASSWORD)==1,
              "Event firmware must omit home Wi-Fi credentials");
static_assert(sizeof(PETEY_BRIDGE_TOKEN)==1 && sizeof(PETEY_OTA_PASSWORD)==1,
              "Event firmware must omit service and update secrets");
static_assert(sizeof(PETEY_VOICE_URL)==1 && sizeof(PETEY_LOCAL_AI_URL)==1 &&
              sizeof(PETEY_TRANSCRIBE_URL)==1 && sizeof(PETEY_TTS_URL)==1 &&
              sizeof(PETEY_TELEMETRY_URL)==1,"Event firmware must omit private service endpoints");
int main() {
    Settings saved;saved.mode=Mode::Desk;saved.eventNetwork=false;saved.autoDim=false;saved.badgeBrightness=90;
    applyEventBuild(saved);
    if(saved.mode!=Mode::Badge || !usesEventNetwork(saved) || !saved.autoDim || saved.badgeBrightness!=50) return 1;
    saved.badgeBrightness=20;applyEventBuild(saved);if(saved.badgeBrightness!=20) return 1;
    // These are UI/privacy configuration checks, not a network join claim.
    std::puts("PASS: event build strips private credentials and restores Badge/event Wi-Fi over saved Desk settings");
    return 0;
}
