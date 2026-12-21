#pragma once
#include <stdint.h>
namespace petey {
enum class ActionType : uint8_t {
    Navigate, ModeDesk, ModeBadge, TimerSelect, TimerStart, TimerToggle,
    TimerCancel, TimerAdd, Dismiss, StopwatchToggle, StopwatchReset,
    WifiScan, BleScan, NetworkCheck, NetworkProfile, Talk, CancelVoice,
    Brightness, Volume, Mute, AutoDim, Chime, ProjectNext, Pet, UtilityQuick, ReadNotifications,
    PlayStart, PlayChoice, PlayNext, PlayReplay, PlayLevel, TypeInput, DeskOrientation,
    BadgeSounds, PatchStart, PatchHit, BadgeVolume, CarvePart, CrystalAsk, BadgeListen,
    // A Desk home glance tile, by position; it opens whatever that tile shows.
    Glance,
    // The task list: tick one off or back on by slot, clear the finished
    // ones, or open the keyboard to add one.
    TaskToggle, TasksClear, TaskAdd
};
struct Action { ActionType type; int value=0; };
using ActionSink = void (*)(void*, Action);
}
