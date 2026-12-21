# Desk Mode visual pass

![Actual Desk firmware screens](../evidence/ui-review.png)

The private Desk view now follows Jim's dark grid and blue reference. Home puts
the clock first and shows focus, actual Wi-Fi signal and battery state. Timers
keep their countdown ring, main controls and four presets visible above the
dock. Additional timer slots and the stopwatch remain available by scrolling.

Petey now has its own Desk dock tab. Its face occupies most of the portrait
screen, and tapping the face starts a voice request. Talk, Type and Cancel stay
visible; the reply and recognized words are below the face. The eyes and mouth
respond to listening, processing and speaking state.

Signal shows measured RSSI and the connected SSID. Its chart is explicitly a
nearby-channel snapshot after a Wi-Fi scan; it does not claim a latency history
Petey has not measured. Setup shows mode, brightness, auto dim, sound and Wi-Fi
profile in the first view, with volume and diagnostics below. The face appears
after 20 seconds of Desk Home inactivity; active behavior, voice, timer alerts
and low battery keep the regular screen visible. Both the active Petey page and
the portrait idle face retain dark pupils with small highlights.

Setup has a manual Display: portrait / Landscape: on control. Landscape rotates
the entire private Desk UI to 480 × 320, including touch targets and the text
keyboard; the choice is saved across boots. Badge Mode always uses portrait and
returns to the saved Desk orientation on the next private-mode entry. Home,
Timers, Petey, Signal and Setup have landscape layouts. Longer tools retain
vertical scrolling. The Desk idle face remains a portrait-only presentation;
the Petey tab is the direct landscape face view. A serial `portrait` command is
available as a recovery path if touch calibration on the actual board needs
adjustment.

The host renders are 320 × 480 and 480 × 320 LVGL captures from the firmware
code. The portrait and landscape review images are
[`desk-orientation-review.png`](../evidence/desk-orientation-review.png). The
sample signal and homelab values in the review sheet are fixtures. Physical
appearance and touch comfort still need Jim's board review.
