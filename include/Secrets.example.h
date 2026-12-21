#pragma once
// Optional Orange Pi radio gateway. By default it uses the existing tower token.
// #define PETEY_RADIO_URL "http://192.168.1.110:8096"
// #define PETEY_RADIO_TOKEN ""
// Copy to ignored Secrets.h and fill locally. Configured binaries contain secrets.
#define PETEY_DESK_SSID ""
#define PETEY_DESK_PASSWORD ""
// The field profile is used while the Gladiator controller is open.
#define PETEY_FIELD_SSID "Gladiator-Gateway"
#define PETEY_FIELD_PASSWORD ""
#define PETEY_FIELD_GATEWAY "192.168.8.1"
#define PETEY_BRIDGE_TOKEN ""
#define PETEY_TRANSCRIBE_URL "http://192.168.1.23:8002/v1/transcribe"
#define PETEY_LOCAL_AI_URL "http://192.168.1.23:8000/v1/interactions"
#define PETEY_TTS_URL "http://192.168.1.23:8003/v1/speak"
// Supply a PEM root CA when configuring HTTPS. Redirects are never followed.
#define PETEY_ROOT_CA ""
#define PETEY_AIRCRAFT_URL "" // Optional Orange Pi aircraft feed
#define PETEY_AIRCRAFT_TOKEN "" // Aircraft feed only
#define PETEY_WEATHER_URL ""   // HTTPS weather feed
#define PETEY_WEATHER_TOKEN "" // Weather feed only
#define PETEY_WEATHER_CA ""    // CA for the weather feed
