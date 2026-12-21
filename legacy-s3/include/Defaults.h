#pragma once
// Opt-in lab build until microphone recognition has been measured on hardware.
#ifndef PETEY_ENABLE_OFFLINE_SPEECH
#define PETEY_ENABLE_OFFLINE_SPEECH 0
#endif
#ifndef PETEY_TRANSCRIBE_URL
#define PETEY_TRANSCRIBE_URL ""
#endif
#ifndef PETEY_LOCAL_AI_URL
#define PETEY_LOCAL_AI_URL ""
#endif
// Optional bridge synthesizer for answers the SD phrase library does not hold.
// Blank means Petey speaks only its pre-rendered phrases, which is the whole
// offline answer set; text it cannot speak still reaches the screen.
#ifndef PETEY_TTS_URL
#define PETEY_TTS_URL ""
#endif
#ifndef PETEY_DESK_SSID
#define PETEY_DESK_SSID ""
#endif
#ifndef PETEY_DESK_PASSWORD
#define PETEY_DESK_PASSWORD ""
#endif
#ifndef PETEY_EVENT_SSID
#define PETEY_EVENT_SSID ""
#endif
#ifndef PETEY_EVENT_PASSWORD
#define PETEY_EVENT_PASSWORD ""
#endif
#ifndef PETEY_VOICE_URL
#define PETEY_VOICE_URL ""
#endif
#ifndef PETEY_BRIDGE_TOKEN
#define PETEY_BRIDGE_TOKEN ""
#endif
#ifndef PETEY_ROOT_CA
#define PETEY_ROOT_CA ""
#endif
#ifndef PETEY_TELEMETRY_URL
#define PETEY_TELEMETRY_URL ""
#endif
#ifndef PETEY_TIMEZONE
#define PETEY_TIMEZONE "CST6CDT,M3.2.0,M11.1.0"
#endif
#ifndef PETEY_NTP_SERVER
#define PETEY_NTP_SERVER "pool.ntp.org"
#endif
// Wi-Fi updates. Blank password keeps the update port shut, in the same way a
// blank bridge URL keeps voice off: unconfigured means unavailable, not open.
#ifndef PETEY_OTA_PASSWORD
#define PETEY_OTA_PASSWORD ""
#endif
#ifndef PETEY_OTA_HOSTNAME
#define PETEY_OTA_HOSTNAME "petey"
#endif
