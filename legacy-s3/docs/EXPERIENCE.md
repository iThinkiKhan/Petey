# Petey experience milestone

The subsequent [local interaction implementation](INTERACTIONS.md) adds a shared
input/reply router, real Play activities, an on-screen keyboard, durable SD state
and an opt-in compiled ESP-SR lab target. It supersedes the first-milestone
limitations about session-only notes, text-only Local AI transport and the excluded
speech adapter described below. The historical milestone evidence is retained.

Petey must remain useful, responsive and recognizably Petey without a network.
A LAN connection makes it smarter. Petey owns reflexes, tools, personality, UI,
hardware awareness and a small local reference set. Local AI owns deeper reasoning,
personal memory, resource routing and remote tools. This work does not rebuild Local AI.

## Review the first milestone

![Desk Home, dashboard, and pending Local AI response](../evidence/experience/milestone.png)

These are the actual C++ LVGL pages, rendered by the PC harness. All homelab and
Local AI values are explicitly simulated. No private homelab discovery was run.
The configured production firmware builds; it was not uploaded during this work.

The [full gallery](../evidence/experience/gallery.png) covers offline, LAN-only,
Local AI online/slow/failed, listening, local success, long response, warning,
stale telemetry, SD missing/full, low battery, kid interaction, Badge Mode,
private-notification suppression, and optional SD artwork.

## Runtime ownership

| Part | Implemented behavior |
|---|---|
| `core/Experience.h` | Local grammar and knowledge before escalation; bounded silent expressions; notes, tasks, reminders, UTC alarms, arithmetic, mute, brightness and shortcuts |
| Existing `App` action queue | Touch navigation/timers/motion keep their direct local dispatch; no Local AI dependency |
| `core/LabProtocol.h` | Eight bounded health categories; explicit source timestamps, upstream age, replay protection and atomic validation |
| `services/Network.cpp` | Existing LAN worker accepts v3 health and optional notifications, retains cached observations on disconnect/profile/radio changes |
| `services/LocalAi.cpp` | Optional text-only semantic client; finite worker timeouts, request generations, cancellation and late-reply rejection |
| Existing voice worker | Sends the original 16 kHz PCM WAV; its codec, capture/playback and VAD implementation is unchanged |
| `services/StorageService.cpp` | Asynchronous card inspection, bounded cache, last-known telemetry persistence, optional artwork loading |
| `core/Storage.h` | Shared host/device cache policy, 64 entries, 100 MiB default, LRU eviction and failure states |
| `core/ExperienceTypes.h` | Fixed-capacity privacy/expiry/read state and model data |
| `experiments/offline-speech` | Separate Git branch/repository; command gate tested on host; ESP-SR integration prototype excluded from firmware |

Behavior consumes existing sensor snapshots. It never requests faster I2C
sampling or changes driver ownership. Reactions have a cooldown, finite lifetime
and bounded pseudorandom eye movements/blinks; they do not issue audio commands.
Sensor motion/pickup thresholds are provisional until physical evaluation.

## Desk tools

Home opens Homelab, Desk tools, Talk, and a silent Play interaction. The existing
timer/stopwatch page and radio/settings pages remain available through the dock.
Desk tools offers a reminder preset, mute, stopwatch, gateway/DNS check, two
configurable shortcuts, read acknowledgement, notes and notifications.

The serial console's existing `say` command supplies local text input today:

```text
say calculate 12 * 8
say remind five minutes to stretch
say alarm 23:30 UTC
say note buy solder
say done 1
say shortcut 1 calculate 12 * 8
say run shortcut 1
say brightness 50
say mute
say who are you
say project gladiator
say homelab topology
```

Calculations are one binary operation with finite operands. There are four
reminder/alarm slots and eight 64-character notes/tasks. Alarms are one-shot UTC
alarms and require a valid clock. Notes/reminders/alarms reset on reboot; a due
reminder remains visible in the tools list after its transient notice disappears.
Shortcuts and ordinary preferences use NVS. Arbitrary shortcut nesting is rejected.

There is not yet an on-screen text keyboard or offline transcription. Ordinary
microphone commands still use the existing bridge for transcription. The separate
offline-speech prototype deliberately does not change that production path.

## Homelab data

In landscape, fixed Previous and More buttons cycle through four defined card
pairs and one network/storage view. This avoids scrolling into an empty tail
below the last card. Portrait still uses a scrollable list. Categories without
a collector explicitly say so; only Local AI currently receives live telemetry.

Configure `PETEY_TELEMETRY_URL` to an authenticated collector or the simulator's
`/telemetry` endpoint. Schema v3 categories are Proxmox nodes, LXCs/VMs, NAS,
Internet, LAN, services, backups, Local AI. Each contains bounded summary text,
health, observation timestamp, upstream age and optional percentage. This is a
category dashboard, not a full per-guest inventory browser. Collector details can
name the important node, guest, service or warning in each category.

Live means LAN connected and observation younger than 15 seconds. Losing the LAN
preserves values and marks them stale. Unknown categories remain unavailable;
Petey does not infer Internet or service health from a Wi-Fi connection. Repeated
copies of an identical observation cannot refresh its age. Failed payloads cannot
erase the last valid snapshot. Source timestamps are shown in Unix seconds in the
detail area. Offline cached values recovered from SD are explicitly cached and
cannot become live until a fresh collector response arrives.

Legacy telemetry v1/v2 still validates and is retained in the model, but cannot
populate the richer eight-category dashboard. Upgrade the collector to v3 to
populate those cards. Actual host names/topology are not supplied, and none were
invented for the local knowledge layer.

## SD storage and artwork

The existing `Peripherals` mount remains unchanged: one-bit SD_MMC, no formatting.
Only after that mount succeeds does the new worker create `/sdcard/petey/cache`.
It inspects a flat directory, counts all entries toward quota, and owns only
`c-*.bin` keys. Unrelated files are never evicted. A nested directory, more than
64 entries, or a failed inspection disables writes instead of doing a partial scan.

The cache grows only within its 100 MiB allowance. Replacement reserves space for
both the old object and the staged replacement. LRU eviction targets only managed
entries; read recency is kept for the session and file modification times seed it
after reboot. An already over-quota card is reported full; protected files are
preserved. Per-object writes are limited to 256,044 bytes. A file write or removal
failure disables writes until reinspection. An abandoned `petey-stage.tmp` is
retained and prevents another staged write. FAT power-loss behavior is not
physically validated; this is not a claim of a transactional filesystem.

`c-lab.bin` stores validated telemetry JSON at most once every 30 seconds when
the source revision changes. Notifications and recordings are not persisted to SD.
The system continues to boot using NVS and built-in assets if the card is absent.
Hot insertion/remount is not implemented; reboot to retry the existing mount.

`c-art.bin` optionally supplies a shared project icon. Format: eight-byte header
`PTY1`, little-endian width/height both 32, then exactly 2,048 bytes of little-endian
RGB565 pixels. Invalid dimensions, encoding or length fall back to built-in UI.
This intentionally bounded first asset path avoids arbitrary image decompression
in the UI. The host's `evidence/storage-fixture/c-art.bin` is a generated test tile,
not project artwork. Larger images, animations, audio packs and a resource catalog
remain extensions; they are not implemented by this milestone.

## Privacy and Local AI

See [the Local AI client contract](LOCAL_AI.md). Private data is checked when accepting
results and again at rendering. Badge Mode hides every private page, timer notice,
private notification and voice reply, including stale model/page combinations.
Public notifications may appear in the badge caption. Notifications require a
source, timestamp, expiry, severity, read state and explicit privacy classification.
Expiry continues on monotonic time if the wall clock is unavailable after receipt.
Remote notifications are accepted only with a valid clock. Read state survives
refreshes of the same notification ID. Expired entries are removed from the store.

The new client advertises only `text.reply` and rejects remote screen instructions
or actions. The existing voice client advertises its legacy audio capability. This
keeps Local AI compute-agnostic and avoids making Petey execute arbitrary model text.
Additional semantic actions require explicitly advertised capabilities and local
validation before being added.

## Validation and hardware boundary

Run from `legacy-s3` using Python 3.10+ (on this workstation the PlatformIO Python
is `C:/Users/<you>/.platformio/penv/Scripts/python.exe`):

```text
python tools/host_check.py
python tools/capture_experience.py
python tools/test_local_ai.py
python tools/test_bridge.py
```

The host build uses the actual LVGL pages and shared C++ policies. It checks input
bounds, storage failure/eviction/replacement, real cache readback, simulator payloads,
audio byte preservation, alarms, rollover, stale-data/replay behavior, privacy on
every private-page refresh path, 1,000 dashboard updates and 150 page changes.
Screenshot checks compare deterministic RGB hashes to a visually reviewed baseline;
changes require review, not blind regeneration. `--record-baseline` is an explicit
maintenance operation. It is not a perceptual diff or a physical LCD test.

The host fixture remains available under `evidence/`; tests do not leave a server
running. Hardware boundary hashes are in `evidence/experience/hardware-boundary.json`.
I2C, touch decoding, display/DMA/flush, ES8311/I2S, VAD and peripheral code were not
edited by this work. `Audio.cpp` changed concurrently during the hardware work;
that change was preserved. The other five boundary hashes match the initial
snapshot. No serial port was opened and no firmware was flashed by this milestone.
Host/compile checks do not establish physical timing, stack headroom, SD reliability,
power consumption or acoustic recognition. Those belong to the hardware validation
pass once the active audio/display work is stable.
