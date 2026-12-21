#pragma once
// Copy to Secrets.h. All settings are optional; the appliance works offline.
#define PETEY_DESK_SSID ""
#define PETEY_DESK_PASSWORD ""
#define PETEY_EVENT_SSID ""
#define PETEY_EVENT_PASSWORD ""
// Exact existing DeskDisplay POST endpoint. No compute host is provisioned.
#define PETEY_VOICE_URL ""
#define PETEY_BRIDGE_TOKEN ""
// Optional split endpoints on your own bridge. Transcribe returns text for
// Petey's own router; local_ai answers what the router could not; tts speaks an
// answer the SD phrase library does not already hold. See docs/BRIDGE.md.
#define PETEY_TRANSCRIBE_URL ""
#define PETEY_LOCAL_AI_URL ""
#define PETEY_TTS_URL ""
// Optional PEM root CA, required for HTTPS. HTTP is for your trusted LAN.
#define PETEY_ROOT_CA ""
// Optional existing v1 / v2 DeskDisplay telemetry endpoint.
#define PETEY_TELEMETRY_URL ""
// Wi-Fi update password, required before the update port will open at all.
// Updates are refused on the event profile regardless of this value.
#define PETEY_OTA_PASSWORD ""
#define PETEY_OTA_HOSTNAME "petey"
#define PETEY_TIMEZONE "CST6CDT,M3.2.0,M11.1.0"
#define PETEY_NTP_SERVER "pool.ntp.org"
