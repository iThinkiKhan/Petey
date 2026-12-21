# Radio

Tap **Radio** on Petey’s bottom bar. Tap a station in the Chicago directory or enter a frequency with **Tune**. The arrows step within the current band, and the band button cycles FM broadcast, NOAA weather and airband AM. Tap a peak in the live spectrum to tune nearby. The waterfall shows recent signal levels across the 512 kHz around the tuner.

**Save** toggles a favorite. **Schedule → Schedule this station** accepts a local 24-hour start time and offers a one-time or daily start for 15, 30 or 60 minutes. Petey stores up to 12 favorites and four schedules. A manual listening session runs for up to 30 minutes. **Stop** stops audio and leaves Radio open. Leaving Radio stops playback. Petey must be powered on with its clock synced at the scheduled time.

Tap **Talk** from the Radio screen for voice control. Playback pauses during the request and resumes afterward when applicable. Example commands include “tune to 98.7,” “play WBEZ,” “next station,” “save this station” or “save station,” “play favorite one,” “play WFMT at 7:30 AM every day,” “cancel radio schedule one,” and “stop radio.” Spoken schedules use 30-minute sessions. The wake word is available when Petey is idle. Use **Talk** while Radio is playing so the speaker audio does not trigger it.

The Orange Pi demodulates live RTL-SDR IQ and sends 16 kHz mono audio with signal measurements over the LAN. The seeded station labels are directory entries. Signal strength and sound depend on the tower antenna. [WBEZ frequency](https://www.wbez.org/pages/fcc) · [NOAA Chicago frequency](https://www.weather.gov/nwr/stations?State=IL)

## Tower integration

The source is in `backend/radio`. Build `demod.cpp` with a C++17 compiler, then run `python3 -m unittest -v test_radio`. The service runs on the tower at `192.168.1.110:8096` and reuses the existing Petey tower token. Set `PETEY_RADIO_URL` for the firmware. `PETEY_RADIO_TOKEN` defaults to `PETEY_AIRCRAFT_TOKEN`.

Radio and Aircraft report which screen is open. The tower gives Petey priority over the baseline scanner and scheduled decoders by asking their existing systemd services to shut down gracefully. Those jobs resume ten minutes after you leave either screen. Switching between Radio and Aircraft keeps the reservation. If Petey loses power or Wi-Fi, the countdown starts from the last screen update the tower received.

The server uses the existing receiver lock. SDR# and manual Tower Monitor Aircraft sessions can still take over the receiver. The priority drop-in goes under `sdr-live@.service.d` and `tower-aircraft.service.d`. The background drop-in goes under `sdr-decode.service.d` and `sdr-baseline.service.d` and keeps automated jobs paused during Petey's reservation. The service writes no reception audio or IQ to disk.
