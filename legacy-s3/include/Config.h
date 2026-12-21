#pragma once
#if __has_include("Secrets.h")
#include "Secrets.h"
#endif
// The public-event image contains only event Wi-Fi credentials. Removing
// these macros before Defaults.h also removes their string literals from the
// image, rather than trusting a UI switch to protect home service tokens.
#ifndef PETEY_EVENT_BUILD
#define PETEY_EVENT_BUILD 0
#endif
#if PETEY_EVENT_BUILD
#undef PETEY_DESK_SSID
#undef PETEY_DESK_PASSWORD
#undef PETEY_BRIDGE_TOKEN
#undef PETEY_VOICE_URL
#undef PETEY_TRANSCRIBE_URL
#undef PETEY_LOCAL_AI_URL
#undef PETEY_TTS_URL
#undef PETEY_TELEMETRY_URL
#undef PETEY_OTA_PASSWORD
#endif
#include "Defaults.h"
namespace petey::config {
inline constexpr bool eventOnly = PETEY_EVENT_BUILD != 0;
inline constexpr char owner[] = "Jim";
inline constexpr char business[] = "an IT company";
inline constexpr char website[] = "https://example.com";
// Seasonal Badge Mode styling. Set false for the regular event identity.
inline constexpr bool halloweenBadge = true;
inline constexpr unsigned sampleRate = 16000;
inline constexpr unsigned recordSeconds = 8;
inline constexpr unsigned maxSpeechBytes = 16000 * 2 * 24;
inline constexpr unsigned voiceThreshold = 450;
}
