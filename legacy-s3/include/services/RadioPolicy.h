#pragma once
#include <atomic>
namespace petey::radio {
// Scan windows are finite and shared by Wi-Fi/BLE. Voice takes priority.
inline std::atomic<bool> voiceBusy{false};
// Fail closed at boot and while a profile transition is in flight. Every HTTP
// client checks this before attaching the private bridge bearer token.
inline std::atomic<bool> privateNetworkAllowed{false};
inline std::atomic_flag scanBusy=ATOMIC_FLAG_INIT;
inline bool acquire() { return !voiceBusy.load() && !scanBusy.test_and_set(); }
inline void release() { scanBusy.clear(); }
}
