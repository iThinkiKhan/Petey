# Validation and first-board bring-up

## Event candidate, 2026-10-20

- Native harness: **491 checks passed**, including profile/privacy policy,
  secure event credential validation, rollover-safe Wi-Fi retry pauses and
  low-battery microphone/radio behavior.
- Locked event harness: **5 checks passed**. Rendered event identity, settings,
  QR and low-battery states are in `evidence/event-20261024/review.png`.
- Separate event configuration check verifies private credential/endpoint
  macros are empty and saved Desk settings restore to Badge/event mode with
  auto dim enabled and initial brightness capped at 50%.
- All **23** normal badge captures match the reviewed baseline after approving
  the settings-screen change. Both normal and locked-event rendered QRs decode
  to `https://example.com`.
- The `petey-event` ESP32-S3 firmware builds: 90,920 / 327,680 bytes RAM and
  2,288,934 / 6,291,456 bytes application flash. Its app SHA-256 is
  `67c9031e4ddc7c9a34378c2e8fb58a5010abd75d870faa9b49b06dc96c204632`.
  `tools/check_event_image.py` confirms all eight nonempty private settings in
  the normal configuration are absent from the event application binary. The
  event password is still blank: this hash identifies an **offline candidate**,
  not a network-configured release. Rebuild and recheck after setting it.
- These are host results. No board was connected during this pass. Actual AP
  join, power savings, endurance, LCD touch/readability and event load remain
  physical acceptance checks in the [October 24 plan](EVENT_2026-10-24.md).

### October 21 configured candidate and battery review

- Jim saved the event Wi-Fi password locally and confirmed the current cell is
  **3,000 mAh**. The rebuilt event image passes its binary credential check:
  eight configured private values are absent. Event app SHA-256:
  `760cfea55accbbdcae739295ae4771995fdaedef617435d313fd15caa008e175`.
- The normal `petey` regression build also passed after the shared changes.
- Analysis of `evidence/battery/battery-20261001-full.csv` found 1,241 continuous
  unplugged Badge samples over 20.668 hours, maximum interval 61 seconds,
  91% start / 1% end. The 4-hour checkpoint is 68%, the 5-hour checkpoint 63%.
  Most of the run is at 12% brightness; this is not a new event-load measurement.
- Full analysis: `evidence/event-20261024/battery-analysis.json`. At this initial
  review Windows reported no serial ports. The subsequent driver repair and
  physical installation are recorded below.

### October 21 physical installation

- Targeted Windows driver repair restored the MAC-verified badge as COM11.
  A complete 16 MiB digest-verified flash backup was preserved before upload.
- The configured event image was flashed; a follow-up fixes observed data loss
  in long serial battery exports with pacing, CRC-32 and collector row-count
  validation. SD files were retained. A complete **5,969-row** download passed
  its row-count and CRC checks. The original damaged transfer remains marked
  incomplete rather than being used as evidence.
- Final event app SHA-256:
  `a29f11a040bd5fe97248451de3aed7ea4c2bd001440cff5497601580bf5f0bb1`.
  esptool verified the write; the application privacy check passes for eight
  private configured values. Both normal and event firmware builds pass after
  the shared telemetry fix (event: 90,920 RAM / 2,289,126 app flash bytes).
- Live status: Badge/portrait, UI/touch ready, no display fault, battery and SD
  detected; Event-Field joined at 172.20.0.123, private HTTP off, OTA closed.
  USB reset and automatic dim to 12% were observed. The cell is charging from
  a deeply discharged state; it must be fully charged before a battery rehearsal.
- The fresh card log confirms the previous 20 h 40 min unplugged run and a
  newer **6 h 54 min** run from 19% to 3%. Historical endurance is not a
  measurement of the final firmware under a crowded-event workload.
- Jim confirmed the physical display, touch controls, pumpkin interaction,
  sound and contact QR scan with his phone all work on October 21.
- A true AP-loss test and a charged-cell wearable rehearsal remain acceptance
  items in the [event record](EVENT_2026-10-24.md).

## Battery power and synthesized speech, 2026-09-30

- Firmware built and uploaded on the identified 3.5B at COM34. Post-boot
  `power_diag key_off_ready=1` confirmed the AXP2101 long-press shutdown
  setting was written and read back, with a connected battery reported.
- Jim unplugged USB and held PWR about six seconds; screen and power LED went
  off and stayed off. A short PWR press restarted the board. This validates
  the actual battery power path, beyond the register readback.
- AI host's isolated Piper endpoint returned authenticated 16 kHz mono PCM.
  Petey fetched and played a phrase outside its 52-file SD library. The first
  playback at 45% was raspy; the sample's near-full-scale peaks would clip at
  the codec's digital gain. Firmware now leaves headroom before I2S playback,
  and the service raises average speech level with peak limiting. Jim heard
  the final repeat clearly and judged it loud enough at 45%.
- At this point the physical microphone-to-ASR-to-Local AI path still awaited its
  own spoken test; the follow-up below records that test.

## Live reply and Homelab follow-up, 2026-09-30

- A spoken question on the flashed 3.5B produced a 200 ASR result, a deferred
  Local AI request, and a 149-byte final answer. Petey began speaking the answer.
  Firmware no longer speaks the temporary Local AI acknowledgement, because that
  changed the interaction state and discarded the eventual final reply.
- The first Homelab button pass moved the list, but physical use exposed empty
  stretches after the last cards. Landscape now cycles through four defined
  card pairs and one network/storage view. The LVGL host harness confirmed
  every transition and wrap, with 474 checks passing. The live telemetry source
  still supplies only Local AI; other cards identify missing collectors.
- Jim found the first end-to-end answer too quiet. The current synthesizer's
  smooth limiter raised a nonpersonal sample's RMS from 9,674 to 13,677 while
  retaining a 30,000 peak at 16 kHz. Jim heard the replay and confirmed it is
  loud and clear. The three synthesizer contract checks pass, and the updated
  service returned HTTP 200. The updated firmware flashed and verified on COM34.

Status: **configured firmware builds and was flashed to the 3.5B; first-boot
services and desk Wi-Fi were observed, but full physical validation remains.**
The [real AI host text service is now integrated](AI_HOST.md). The current board
also uses the separate LAN recognizer and synthesizer. That report contains earlier counts and live evidence;
the historical measurements below describe earlier milestones.

The [September 15 deferred-reply report](LOCAL_AI_DEFERRED.md) records the latest
local tests, firmware build and real-compute probe. The firmware is installed; the newer server source still awaits
deployment to AI host.

## Verified on this workstation

- The pinned ESP32-S3 Arduino firmware compiles and links for 16 MB flash / octal
  8 MB PSRAM, with the authoritative Type B QSPI and codec drivers.
- The current configured build used **18.9% RAM** and **29.7%** of its 6 MiB
  application partition. The prior offline-default build's exact hashes are in
  `evidence/build-manifest.json`; that manifest does not describe the image on
  the board.
- **49 native C++ checks** pass. They exercise the actual timer/parser/WAV/touch/
  telemetry/UTC helpers and the same LVGL pages used by firmware.
- The test changes pages 150 times and checks LVGL free memory at the same final
  screen. This covers widget lifetime, not a multi-hour radio/audio hardware soak.
- **8 HTTP contract fixture tests** pass: compatible tap request, authentication,
  invalid WAV, size bounds, wake/chunked rejection, health and PCM speech fetch.
  The fixture listener is closed after the tests. No ASR/AI process was installed.
- The **actual rendered QR** decodes with ZXing to exactly
  `https://example.com`.
- Ten firmware page captures were inspected. Headings, primary timer controls,
  project navigation, QR quiet zone and long-page scrolling were checked. The
  images are PC renders; clock and radio samples are deliberately test fixtures.

The current sources compile all service paths even with blank credentials;
configuration chooses behavior at runtime rather than excluding network/audio
code with preprocessor guards.

## First physical observation, 2026-09-13

- The exact Waveshare ESP32-S3-Touch-LCD-3.5B was uploaded on **COM34** using
  `tools/build.ps1 -Upload -Port COM34`. The uploader verified bootloader,
  partitions, boot-app and application image hashes and hard-reset the board.
- The ignored `include/Secrets.h` reuses the existing local DeskDisplay desk
  Wi-Fi values. Two serial `status` reports approximately 11 seconds apart
  showed `wifi=1`, `ui=1`, `touch=1`, `display_fault=none`, `audio=1`,
  `pmic=1`, `imu=1`, and `rtc=1`. Free internal heap was about **157 KB**
  and free PSRAM about **7.93 MB** at that observation. `sd=0` is expected
  without a card. The status reports show service initialization, not touch,
  mic, speaker, battery, or RTC accuracy under use.
- The first serial observation contained **18 `ESP_ERR_INVALID_STATE` I²C
  errors**. A later 35-second capture contained dozens more I²C write/read
  errors. Five status reports in that later capture kept `wifi=1`, `ui=1`,
  `touch=1`, `audio=1`, `imu=1`, and `rtc=1`, but the final report had
  `pmic=0` after four `pmic=1` reports. The failing bus operation and
  user-visible effect have not yet been isolated. Do not claim touch or
  peripheral reliability until a focused hardware test establishes them.
  A connected Wi-Fi status does not prove bridge operation.
- Event Wi-Fi, voice URL/token and telemetry remain unconfigured by design.

## Touch responsiveness investigation, 2026-09-13

The unexplained I²C errors above were chased down on the board. The
user-visible effect was a laggy touch screen that intermittently stopped
responding altogether while the display kept animating.

- **The board was crash-looping, roughly every 20 seconds.** `Guru Meditation
  Error: StoreProhibited`, `EXCVADDR 0x00000000`. Both captured backtraces
  decoded to the same frame: `i2c_ll_read_rxfifo` inside
  `i2c_isr_receive_handler` / `i2c_master_isr_handler_default`. A stale
  interrupt from an abandoned transfer stores through a cleared receive
  pointer. One dump caught core 0 in `I2cBus::probe` → IDF `i2c_master_probe`;
  the other caught the idle task, confirming the fault is in the ISR and
  asynchronous to whoever holds the bus. The periodic `probe()` was removed in
  favour of an ordinary chip-identity register read, and the I²C transaction
  timeout was raised from 12 ms to 50 ms so transfers stop being abandoned
  mid-flight. **0 panics and 0 reboots in a 3-minute soak afterwards.**
- **A single sensor register read held the shared bus for 1023 ms.** Two
  differently-cased settings govern one `Wire` call: `setTimeOut()` bounds the
  I²C transaction, while the inherited `Stream` `setTimeout()` bounds
  `readBytes()` and defaults to one second. XPowersLib and SensorLib both
  ignore what `endTransmission()` and `requestFrom()` returned and call
  `readBytes()` regardless, so one failed IMU read parked on the bus for a full
  second with the 8 ms touch sampler queued behind it. Instrumenting the lock to
  name its longest holder printed `during=imu-accel longest_hold_ms=1023`.
  Bounding the `Stream` timeout took touch sample loss from 25–50% to under 1%.
- **Partial LVGL refresh is not usable on this panel.** It renders about a
  thousand times cheaper and was measured doing so, but tears the top of the
  screen. Confirmed broken as arbitrary rectangles, as full-width row bands,
  and at both 80 MHz and 32 MHz. See ARCHITECTURE.md.
- **80 MHz QSPI tears the whole screen on this board.** It halves the flush
  (34 ms to 18 ms) and is both the Arduino_GFX default and what every Waveshare
  example uses, but the panel visibly speckles. 32 MHz is the fastest clock it
  renders cleanly at. *(2026-09-25: the driver can only divide 80 MHz by whole
  numbers, so "32 MHz" really ran at 26.7 MHz. 40 MHz is exact; Jim watched the
  panel at 40 and saw no speckle, and it is now the setting. See PERFORMANCE.md.)*
- Measured after the above, over a 3-minute soak: touch sampled 110 times per
  second losing 0.66% of reads to bus contention, longest bus hold 61–136 ms,
  whole-screen repaint about 65 ms of which about 34 ms is the QSPI transfer.

## Remaining I²C fault investigation, 2026-09-13

The residual `ESP_ERR_INVALID_STATE` faults were then chased with A/B windows
driven from the maintenance console. Each result below is a 30-second window
compared against the counters in a `status` report either side of it.

Two methodology notes, both learned the hard way. Run-to-run variance at
identical settings is large: six consecutive windows in one unchanged
configuration ranged from **2.45% to 5.45%**, so no single-window comparison is
trustworthy unless the effect is much bigger than that. And the first window
after a change is consistently the worst, so every ordered experiment was
repeated in reverse before its result was believed. Two conclusions were
withdrawn after doing that.

What it is **not**:

- **Not Wi-Fi.** An early correlation looked convincing, but toggling the radio
  in one session gave 49 faults with it on and 75 with it off.
- **Not the touch poll rate.** Reversed ordering showed roughly 3 faults per
  second at 8 ms, 16 ms and 33 ms alike. The first ordering suggested 33 ms was
  four times worse; that was drift, not the interval.
- **Not the sensor libraries' unchecked return values.** They do issue a receive
  after a transmit they never checked, and every sensor register was rerouted
  through `I2cBus` to stop it. The fault rate did not change.
- **Not `I2cBus::recover`.** Suspected as a feedback loop, since faults rose
  after it was added. Disabling it instead collapsed the bus: **1122 faults in
  1242 attempts, a 90% failure rate**, with touch dropping to 41 samples per
  second. The controller latches a wedge that only a rebuild clears, so the
  rebuild is load-bearing. Left enabled.

What it **is**: a second device on the bus at all.

- With `sensors off`, the touch sampler ran two consecutive 30-second windows at
  **zero faults**, 133 samples per second, no recoveries. Restoring sensor
  traffic brought the faults straight back, twice.
- Fault rate scales with how often the bus changes target address. Measured in
  both orderings, sensor loop period against touch fault rate: **100 ms → 2.87%
  and 6.73%; 400 ms → 0.74% and 0.85%; 1000 ms → 0.13% and 1.42%.** Past 400 ms
  there is little further gain.
- Arduino's `esp32-hal-i2c-ng.c` has `i2c_master_bus_wait_all_done()` commented
  out after every transfer, with the note "is it needed with sync transactions?".
  The evidence here says something in that area is: back-to-back transfers to
  different addresses are what fault. An explicit settle delay on address change
  helps but does not eliminate, and 500 µs is no better than 100 µs, so it is
  available as `settleus` but left at zero.

Applied: the sensor loop runs at 400 ms, and 100 ms only on the Motion page,
which is the only screen showing live acceleration. Elsewhere the IMU drives a
slow eye drift nobody can see updating at 2.5 Hz. A single refused PMIC identity
read no longer blanks the power readout; it takes three.

Measured after that, over six 30-second windows: **0 panics**, touch sampled
**129 times per second**, fault rate **0.56% to 2.64%** and typically under 1%,
one or two controller rebuilds per window. That is roughly a threefold
improvement on the 2.8% this investigation started from.

### Layout-sensitive, 2026-09-25

The residual fault rate moves with code that never touches the bus. Bisected
on the board, idle, nobody touching: the commit `aeefce91` ran **0 faults** in
60 to 180 seconds, with or without that day's audio changes. The same build
with only two more 64-bit counters in `Display` (moving every `App` member after
it by 16 bytes) ran **12 to 27 faults in 36 seconds**, about 0.7% of touch
reads, inside the range above. Re-flashing the clean build returned to zero;
`sensors off` stopped the faults in the failing one. So this is the same fault
as above, and it is timing-sensitive rather than tied to any one change. Each
controller rebuild costs touch up to ~700 ms (`max_gap_ms`), which is a missed
tap.

### The IMU holds SDA, and the bus clear, 2026-09-25

`i2clog` now records the first failures of each run: when, which device and
register, which step, how long it took, and SDA/SCL just before and after.

- **Every run of faults starts with an IMU data read cut off mid-byte.** The
  QMI8658 (0x6B) acknowledged the register select, then its multi-byte read
  failed, and afterwards SDA read low with SCL high: the IMU was still driving
  a data bit, waiting for clocks that never came. Both lines were high before.
- **With SDA held, nothing could start a transfer.** Each following touch
  write failed at its 50 ms timeout until the IMU let go or 24 failures
  triggered a controller rebuild. That is where the 700 ms touch gaps came from.
- **Resetting the controller's state machine changed nothing** (IDF's
  `i2c_master_bus_reset`, A/B on one build). The stuck party is the sensor.
- **Fix: a bus clear at the first failure that leaves SDA low.**
  `I2cBus::clearBus()` takes the pins from the controller, pulses SCL until the
  IMU finishes its byte and releases SDA (at most 18 pulses), sends a STOP and
  rebuilds the controller. Every clear released the bus. Touch write errors
  went to 0, controller rebuilds to 0, and the worst touch gap to 32–42 ms.
  A fault now costs one tilt sample. `i2cclear off` switches it off for A/B.
- **The IMU is set to a known state at boot.** Turning on its SyncSample lock
  raised the fault rate, and the effect outlived soft resets and reflashes:
  34, 45, 73, then 83 faults per two minutes over the following builds, with
  the lock no longer requested. It is set by command, not a register, and the
  IMU keeps power across the ESP32's resets. Explicitly turning it off at boot
  (SensorLib's `disableLockingMechanism`) brought it to 10 per two minutes in
  two windows, the lowest seen.
- **The ~22 ms a failed read seemed to take was mostly logging.** Arduino
  prints two error lines per failure over USB; their timestamps are ~9 ms
  apart. The failure itself is fast.
- **Why the IMU's reads get cut off is not established.** Ruled out on the
  board: the panel transfer (as many faults on the static Settings page, with
  a fifth of the frames), the sensor task's priority, the data-ready status
  read, and which registers are read (merged into one 12-byte read, the fault
  followed). A 100 kHz bus made it roughly three times worse. The touch
  controller reads 14 bytes 125 times a second on the same bus and has never
  started a fault, so the cause is in the IMU. A logic analyser on SDA/SCL is
  the next step.

## The ghost detector's Bluetooth crashes, 2026-09-25

- **Heap objects lived in the Bluetooth controller's RAM.** Arduino-ESP32
  gives the BLE controller's reserved RAM to the heap at boot unless a library
  declares BLE in use, and NimBLE-Arduino does not. When the ghost scan started
  the controller, it wrote over them: `assert failed: xQueueSemaphoreTake ...
  (pxQueue->uxItemSize == 0)` in the touch task's I2C write, twice, each right
  after the controller's `btdm:` start-up lines. `Ble.cpp` now includes
  `esp32-hal-alloc-ble-mem.h`, the header Arduino's own BLE library uses.
- **Then the controller could not get its block.** It asserted in ROM
  (`BLE assert emi.c 164`, param 0x7800 or 0x7C00: up to 31,744 bytes of
  internal RAM) and the interrupt watchdog reset the badge, three boots out of
  three. The largest free internal block was 27.6 KB. The voice (16 KB),
  storage (24 KB) and local_ai (8 KB) task stacks moved to PSRAM; none of those
  tasks writes flash, which switches PSRAM off. Internal RAM free went from
  40 to 91 KB, and the largest block from 27.6 to 47 KB.
- **Bluetooth stays up once started.** It holds ~63 KB of internal RAM (28 KB
  free while it is up, 9.7 KB at the lowest). Shutting it down after each scan
  gave the memory back, but a small allocation left inside the block made every
  later start 12 bytes short, so each scan after the first was refused.
- **A guard refuses to start it, with a message on the radar, rather than
  crash** if the block is not there.
- New console lines: `boot_diag` (why the badge last reset), `heap_diag`
  (internal free, largest block, lowest ever), `panel_diag`, `tasks` (each
  task's unused stack and where it lives), `i2clog`, `i2cclear on|off`.

## Chime investigation, 2026-09-13

The chime had never been heard on this board. It turned out to be three
independent faults stacked, each of which hid the next.

1. **The device was muted.** `Voice::run` gates the chime on
   `level > 0` and said nothing when it failed, so "Test chime" on a muted
   device was indistinguishable from a dead speaker. The mute button sits
   directly beside "Test chime" on the Settings page. Chime requests now report
   which gate stopped them, on screen and on serial.
2. **`Audio::volume` discarded its result.** The codec is initialised to volume
   zero on purpose and the real level is set immediately before each sound, so a
   single dropped I²C write there was not a missing volume change but permanent
   silence. It now retries, reads the volume register back, and reports.
3. **The tone itself was inaudible**, at −22 dBFS peak (2500 of 32767). Raised
   to −6 dBFS.
4. **The volume control was mapped onto the wrong curve, and this was the real
   fault.** The codec's DAC volume register 0x32 is logarithmic, half a decibel
   per step, with 0xBF as unity; `es8311_voice_volume_set` maps a percentage
   onto it linearly. Setting 85 therefore gave 0xD8, about +12 dB, while the
   default of 55 gave 0x8B, about −26.5 dB. **A 38 dB difference across a third
   of the slider**, with everything below roughly 75 inaudible.

   Established by listening tests with beep-counted indices, holding every other
   variable fixed: 0x98 (−20 dB) inaudible, 0xAD (−9.5 dB) inaudible, 0xBF
   (0 dB) barely audible, 0xD0 (+8 dB) audible, 0xD8 (+12 dB) clear. Amplitude
   was ruled out separately: 16000 at volume 85 was audible while 26000 at
   volume 55 was not.

   `Audio::volume` now writes register 0x32 itself, mapping 1..100 across
   0xC0..0xFF, and the stored setting is a true percentage with the UI slider
   and both clamps widened from 0..85 to 0..100. The chime is audible at the
   default 55, which now resolves to 0xE2 rather than 0x8B.

   Note that the gain above unity is digital, so high settings clip a full-scale
   tone. That is the only way this speaker gets loud and it is an acceptable
   trade for a chime; if bridge speech sounds harsh at the top of the slider,
   the alternative is to scale samples in software and hold the codec near
   unity, at the cost of a quieter maximum.

Also corrected on the way: both I²S directions are now enabled and stay enabled.
Waveshare's factory board support does the same with the note "For tx master
using duplex mode"; Petey enabled only the transmitter and disabled the receiver
on every `captureStop`.

What proved the hardware was sound, before any of this was fixed: `mic` captured
16640 frames in one second at rms 52, peak 188. Capture and playback share the
codec, the I²C configuration and the I²S clock domain, so a working microphone
placed the fault firmly on the output side and ruled out everything else. The
maintenance console keeps `codec` (register dump), `mic`, `tone`, `volume <n>`
and `mute` for repeating this.

Still open: the I²C faults are reduced and bounded, not eliminated. A refused touch
read is retried at the next poll and `I2cBus::observe` rebuilds the controller
when a run of them accumulates, so nothing stalls or crashes, but the underlying
Arduino 3.x `i2c-ng` behaviour is not fixed. The maintenance console keeps the
knobs used here — `sensors`, `recover`, `radio`, `sensorms`, `touchms`,
`settleus` — so the experiment can be repeated on another board.

## Wi-Fi updates and the start of a battery run, 2026-09-14

The badge/experience build was flashed over USB on **COM34** and hash-verified.
`status` reported `wifi=1 ui=1 touch=1 audio=1 pmic=1 imu=1 rtc=1 sd=1` with
`display_fault=none`. Over 72,919 touch samples the bus counters stayed at
**0 failures and 0 recoveries**, so the I2C work above is holding on this image.

**Wi-Fi updates work.** Two successive images were pushed over Wi-Fi, the board
restarting into `app1` and then back into `app0`, each confirmed by `ota`
reporting the running slot with a `software` reset reason.

Getting there took two wrong diagnoses, both recorded here because the symptom
will recur. The transfer failed for hours while the handshake succeeded every
time. It was blamed first on this workstation's endpoint security - HP Wolf Pro
Security was uninstalled for nothing - and then on a bug inside ArduinoOTA.

The actual cause: Petey takes this workstation's address from the source of the
UDP invitation. The workstation is dual-homed onto **two different physical
networks that both use 192.168.1.0/24**, Petey is only on the Wi-Fi one, and
Windows routed to it over Ethernet through a translating router. The board
learned `192.168.1.180`, which exists on no machine here, and dialled it until
`NetworkClient`'s 3 s timeout expired.

Two console commands were added so the board could testify rather than be
reasoned about, and they are what actually solved it: `probe <address> <port>`
opens one TCP connection and times it, and `udpprobe <udp port> <tcp port>`
reports the sender address of a UDP packet and then dials it, which is exactly
what ArduinoOTA does. `udpprobe` naming an address that belongs to nothing on
the network ended the investigation in one line. `status` now also reports
`net_diag` with the SSID, address, gateway, mask and DNS, because `wifi=1` is
true of a board that has no route back to you.

`tools/push_ota.py` binds espota's UDP sockets as well as its listener, and
`build.ps1 -Ota` refuses to guess when this machine has more than one address on
Petey's subnet. See [OTA.md](OTA.md).

**Battery logging had to move off serial.** A battery run is measured with the
USB cable out, and on this board that cable *is* the serial console, so a
console-only log measures exactly the condition it cannot observe. Samples now
also append to `/sdcard/petey/battery.csv` from the storage worker - one row a
minute, bounded at 512 KB, never written from the UI task. `status` reports
`battery_diag rows=N drops=N card=1` so a card that stops accepting writes is
visible rather than silent. Verified on the board: two rows, zero drops.

The run itself has not been performed. Nothing here measures battery life; it
measures that the instrument works.

## Reproduce

```powershell
.\tools\build.ps1
python -m pip install --target .host ziglang==0.14.1 pillow==11.3.0 zxing-cpp==2.3.0
python tools/host_check.py
python tools/capture_gallery.py
python tools/verify_qr.py
python tools/test_bridge.py
```

On this workstation, Python/PlatformIO also exist under
`C:/Users/<you>/.platformio/penv/Scripts/` if absent from PATH.
The PowerShell build helper restores the caller's PlatformIO core environment
variable after building.

## Physical bring-up, in order

1. **Identify the board.** Verify the label is Waveshare ESP32-S3-Touch-LCD-3.5B,
   connect USB and identify its COM port. Upload with the documented helper.
2. **Cold boot and display.** Boot both with and without a serial monitor. Confirm
   portrait orientation, all colors, no flicker/tearing, no reset loop, and a
   usable first page before any Wi-Fi connection. Record `status` output.
3. **Touch.** Test all four edges, corners, hold/drag/release, scrolling and rapid
   dock navigation. Verify a released contact is never retained. Let Desk blank
   and confirm the first gesture only wakes the backlight.
4. **Timers.** Use `say set timer 5 seconds`, switch pages, pause/resume and add
   time. Observe exactly one completion, a dismissible alert, and the chime.
   Enter Badge during an active timer: it continues but never shows the private
   alert or sounds. Return to Desk and verify state.
5. **Mode and preference persistence.** Change brightness/mode, wait one second,
   reboot, and verify them. Confirm the Badge return-to-Desk choice is explicit.
   Timers intentionally reset on reboot; they are not RTC alarms.
6. **Audio.** Start with a low volume. Test the chime. Connect the optional fixture
   and inspect microphone RMS / capture length. Record an intelligible phrase
   with the real bridge before claiming mic fidelity. Tune channel/gain/VAD from
   evidence. Verify speaker tail, no feedback, cancel while speaking, and muted
   behavior. There is no echo cancellation or always-on wake detection.
7. **Bridge failures.** Unplug Wi-Fi, delay the server, return malformed JSON/WAV,
   omit TTS, fail authentication, and use an invalid TLS CA. Touch/timers must
   keep working. Switch to Badge while processing and confirm late transcript
   commands and speech are suppressed. Repeat after returning to Desk.
8. **Network / radios.** Join each DHCP profile, inspect IP/gateway/DNS, run the
   gateway TCP :80 and DNS check. A closed router HTTP port is not an outage.
   Verify finite scan completion, repeat scans, empty scans and no accumulating
   heap. Compare channel/RSSI/BLE observations with another device. No distance
   or identity inference should be presented. Test voice while scans finish.
9. **Power / RTC / SD.** With the chosen LiPo, verify battery detection, charging
   telemetry, USB removal, low-battery brightness and retained time. Confirm RTC
   backup and charge configuration match the actual cell. Test boot with no SD,
   a valid card, and an unreadable card. Mounting must not format or create files.
10. **Soak.** Run an actual desk day, then a battery event simulation. Record resets,
    minimum internal heap/largest free block, task stack low-watermarks, charging
    behavior, temperature, scan duration, touch latency and battery runtime.
    Optimize measured bottlenecks before enclosure decisions or automatic modes.

## Known limits of version one

- Apart from the first-boot status above, no battery-runtime, codec-gain,
  clock-retention, RF or touch-latency measurements have been made for Petey.
- The bridge is intentionally unconfigured. The fixture proves a wire contract,
  not speech recognition, AI quality or TTS integration.
- Wake words, sleep of the MCU/panel, camera, SD asset loading, game logic, remote
  notification subscriptions, peers/ESP-NOW and OTA are not implemented.
- An optional peripheral that fails initialization reports unavailable; no
  automatic repeated reinitialization is attempted. PMIC polling recovers from
  transient probe failures after successful initialization.
- Badge dimming leaves CPU/radio services active. Battery optimization is a later,
  measured step; the device is not yet claimed to last a whole event.
- Project descriptions are editable stories. There is no implemented live
  Gladiator or Nightrider control integration.
- The inherited voice command allowlist accepts whole numbers, not arbitrary
  natural-language timer requests. Unsupported transcripts stay conversation text.
