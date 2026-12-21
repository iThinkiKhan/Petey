# Wi-Fi updates

Petey listens for a firmware update over Wi-Fi so the board does not have to
come back to a cable for every change. The partition table already carried two
6 MiB application slots and an `otadata` region, so nothing was repartitioned.

The device **listens**; it never fetches. There is no update URL, no server to
trust and no scheduled check. An update happens only when someone on the same
network pushes one and proves they hold the password.

```powershell
.\tools\build.ps1 -Ota                 # petey.local
.\tools\build.ps1 -Ota -Address 192.168.1.176
```

`build.ps1 -Ota` reads `PETEY_OTA_PASSWORD` out of the ignored
`include/Secrets.h` — the same header the running firmware was built from — and
passes it to one PlatformIO process through the environment. The password is
never written to `platformio.ini` and never echoed, so it stays out of shell
history. A blank password leaves the port shut, exactly like a blank bridge URL
leaves voice off.

## When the port is open

`otaGate` in [`include/core/OtaPolicy.h`](../include/core/OtaPolicy.h) decides,
in this order, and every closed state names something you can act on:

| Gate | Meaning |
|---|---|
| `NoPassword` | `PETEY_OTA_PASSWORD` is blank. Nothing listens. |
| `PublicBadge` | Badge Mode is active. Refused regardless of saved profile or USB. |
| `EventProfile` | The event Wi-Fi profile is selected. Refused regardless of password. |
| `Offline` | No Wi-Fi. |
| `BatteryLow` | Off USB and below 30%. |
| `Busy` | A voice or assistant request is in flight. |
| `Armed` | Listening on `petey.local:3232`. |

Two of those are deliberate rather than incidental. **The event profile never
accepts an update**: a badge at a public event is on a network full of
strangers, and the update port is the one thing that should not be reachable
there. **The battery floor is 30% off USB**: losing power mid-transfer is
survivable on its own, because the running slot is untouched until the new image
verifies, but it leaves a board that needs a cable — the one thing a battery run
is trying to avoid. An *unknown* gauge reading is not treated as a low one, or
the board would become un-updatable exactly when its PMIC is the thing to fix.

`status` reports the current gate, and `ota` on the serial console prints it
with the running slot:

```
ota_diag Armed / petey.local:3232 / slot app0 attempts=0
```

## What the screen does

`ArduinoOTA.handle()` blocks the loop task for the entire transfer — the UI
does not run again until it finishes. So the update screen is drawn from inside
the progress callback, which is the only code that runs during the write, and it
lives on LVGL's top layer so a page rebuild underneath cannot remove it.

![The update screen](../evidence/experience-updating.png)

Before the first byte is written, the sensor loop is stopped and voice is
cancelled and disallowed: nothing else should be touching the shared I²C bus or
waiting on a UI loop that has stopped. All of it is restored if the update
fails.

## When it fails

The running image is never touched until the new one has been received and
verified, so a failed update is a refusal, not a brick. The board keeps running
the slot it booted from and says why on screen and on serial.

Only the **first** error of an attempt is kept. ArduinoOTA reports a refused
connection and then immediately aborts the update, and the abort's "image failed
verification" describes the abort rather than the cause — keeping the last error
would replace the only useful sentence with a misleading one.

There is no automatic rollback after a successful but broken update. Arduino's
precompiled core does not enable the bootloader's rollback support, so an image
that flashes and verifies but then misbehaves is recovered over USB. The
`dist/` images are unconfigured offline-default artifacts and are not the image
on the board.

## Which interface the invitation leaves by

Petey does not learn this workstation's address from configuration. It reads it
from the source of the UDP invitation, and then dials that address to fetch the
image. So **the interface the invitation leaves by has to be an interface that
leads back here**, and on a machine with more than one it silently may not be.

This is not hypothetical. It cost most of an afternoon on 2026-09-14. This
workstation has Ethernet and Wi-Fi on **two different physical networks that
both use 192.168.1.0/24**, and Petey is only on the Wi-Fi one. Windows routed to
the board over Ethernet, through a router that translated the source address, so
the board learned `192.168.1.180` — an address that exists on no machine here —
and dialled it until the connection timed out.

Every symptom pointed somewhere else. The handshake succeeded, because Petey's
UDP replies were return traffic and came back fine. `petey.local` resolved and
pinged. Only the image transfer failed, and it failed by timeout, which is what
a dropped packet looks like. It was misdiagnosed twice: first as this machine's
endpoint security, then as a bug inside ArduinoOTA. **Both were wrong.** HP Wolf
Pro Security was uninstalled for nothing.

What settled it was making the board testify instead of reasoning about the
host. `probe` and `udpprobe` exist for that and are worth keeping:

```
probe 192.168.1.1 80            connected in 11 ms      outbound TCP works
probe 192.168.1.87 45000        connected in 7 ms       a listener is reachable
udpprobe 3240 45000             packet from 192.168.1.180   <- the whole story
```

That last line is the one that mattered: the board reported a sender address
that belongs to nothing on this network. Two pings then confirmed the shape of
it — TTL 64 from the Wi-Fi address, TTL 63 from the Ethernet one, so the
Ethernet path crossed a router and the Wi-Fi path did not.

The ARP table said the same thing earlier and was not read carefully enough:
the board and the default gateway shared one MAC address, which means the board
was never on the Ethernet segment at all.

## Uploading

`tools/push_ota.py` binds espota's UDP sockets as well as its TCP listener, so
the address Petey captures is the address that actually reaches this machine.
espota binds only the listener; its invitation follows the route table. The
protocol itself is espota's, loaded from the installed framework rather than
reimplemented, so a framework update is not something this has to track.

```powershell
.\tools\build.ps1 -Ota -Source 192.168.1.162
```

`build.ps1 -Ota` finds this machine's addresses on Petey's subnet. If there is
exactly one it uses it. **If there is more than one it refuses and names them**,
rather than picking the wrong one and producing a timeout that looks like a
firewall:

```
This machine has more than one address on Petey's network: 192.168.1.87,
192.168.1.162. Pick the one on Petey's own network with -Source, or the board
will learn a return address that does not reach here.
```

Verified end to end on 2026-09-14: two successive updates over Wi-Fi, the board
restarting into `app1` and then back into `app0`, each confirmed by `ota`
reporting the running slot and a `software` reset reason.
