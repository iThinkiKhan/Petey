#pragma once
#if __has_include("Secrets.h")
#include "Secrets.h"
#endif
#if __has_include("RingSecrets.h")
#include "RingSecrets.h"
#endif
#ifndef PETEY_RING_URL
#define PETEY_RING_URL ""
#define PETEY_RING_TOKEN ""
#define PETEY_RING_CA ""
#endif
#ifndef PETEY_DESK_SSID
#define PETEY_DESK_SSID ""
#endif
#ifndef PETEY_DESK_PASSWORD
#define PETEY_DESK_PASSWORD ""
#endif
#ifndef PETEY_FIELD_SSID
#define PETEY_FIELD_SSID "Gladiator-Gateway"
#endif
#ifndef PETEY_FIELD_PASSWORD
#define PETEY_FIELD_PASSWORD ""
#endif
#ifndef PETEY_FIELD_GATEWAY
#define PETEY_FIELD_GATEWAY "192.168.8.1"
#endif
#ifndef PETEY_BRIDGE_TOKEN
#define PETEY_BRIDGE_TOKEN ""
#endif
#ifndef PETEY_TRANSCRIBE_URL
#define PETEY_TRANSCRIBE_URL ""
#endif
#ifndef PETEY_LOCAL_AI_URL
#define PETEY_LOCAL_AI_URL ""
#endif
#ifndef PETEY_TTS_URL
#define PETEY_TTS_URL ""
#endif
#ifndef PETEY_ROOT_CA
#define PETEY_ROOT_CA ""
#endif
#ifndef PETEY_TIMEZONE
#define PETEY_TIMEZONE "CST6CDT,M3.2.0,M11.1.0"
#endif
#ifndef PETEY_NTP_SERVER
#define PETEY_NTP_SERVER "pool.ntp.org"
#endif
#ifndef PETEY_MIC_CHANNEL
#define PETEY_MIC_CHANNEL 0
#endif
#ifndef PETEY_MIC_GAIN_DB
#define PETEY_MIC_GAIN_DB 30
#endif
#ifndef PETEY_CAPTURE_THRESHOLD
#define PETEY_CAPTURE_THRESHOLD 450
#endif
#ifndef PETEY_KUMA_URL
#define PETEY_KUMA_URL ""
#endif
#ifndef PETEY_KUMA_PAGE
#define PETEY_KUMA_PAGE "default"
#endif
#ifndef PETEY_LABWATCH_URL
#define PETEY_LABWATCH_URL ""
#endif
#ifndef PETEY_LABWATCH_TOKEN
#define PETEY_LABWATCH_TOKEN ""
#endif
#ifndef PETEY_KUMA_CA
#define PETEY_KUMA_CA ""
#endif
#ifndef PETEY_AIRCRAFT_URL
#define PETEY_AIRCRAFT_URL ""
#endif
#ifndef PETEY_AIRCRAFT_TOKEN
#define PETEY_AIRCRAFT_TOKEN ""
#endif
#ifndef PETEY_RADIO_URL
#define PETEY_RADIO_URL ""
#endif
#ifndef PETEY_RADIO_TOKEN
#define PETEY_RADIO_TOKEN PETEY_AIRCRAFT_TOKEN
#endif
#ifndef PETEY_WEATHER_URL
#define PETEY_WEATHER_URL ""
#endif
#ifndef PETEY_WEATHER_TOKEN
#define PETEY_WEATHER_TOKEN ""
#endif
#ifndef PETEY_WEATHER_CA
#define PETEY_WEATHER_CA ""
#endif
namespace desktop::config {
inline constexpr unsigned sampleRate=16000,recordSeconds=8;
inline constexpr unsigned maxRecordingBytes=256044,maxSpeechBytes=769024;
inline constexpr unsigned microphoneChannel=PETEY_MIC_CHANNEL;
static_assert(microphoneChannel<2,"Select microphone channel 0 or 1 after listening to the board");
}
