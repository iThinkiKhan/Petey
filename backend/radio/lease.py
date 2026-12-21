"""Give Petey the receiver and restore background jobs ten minutes after it leaves."""

import fcntl
import json
from pathlib import Path
import subprocess
import time


UNITS = ("sdr-decode.service", "sdr-baseline.service")
RESERVATION = "background.json"
SCREEN = "petey-screen.json"
PRIORITY_CLAIMS = ("/run/sdr-live.claim", "/run/tower-monitor/exclusive", "/run/radio-maintenance/recovery.claim")
COOLDOWN_SECONDS = 600
HEARTBEAT_SECONDS = 30
LEGACY_SECONDS = 12  # Also covers clients that connect without a screen heartbeat.


def priority(runtime):
    return any(Path(claim).exists() for claim in PRIORITY_CLAIMS) or any(runtime.glob("priority-*"))


def systemctl(*args, timeout=3):
    return subprocess.run(["systemctl", *args], check=True, capture_output=True, text=True, timeout=timeout)


def collectors():
    results = systemctl("show", "--property=Id,ActiveState", *UNITS).stdout.strip()
    units = {}
    for section in results.split("\n\n"):
        fields = dict(line.split("=", 1) for line in section.splitlines() if "=" in line)
        if fields.get("Id") in UNITS:
            units[fields["Id"]] = fields.get("ActiveState")
    if set(units) != set(UNITS):
        raise RuntimeError("Background receiver units are unavailable")
    return units


def write_json(path, value):
    staged = path.with_suffix(".tmp")
    staged.write_text(json.dumps(value) + "\n")
    staged.replace(path)


def read_screen(runtime):
    try:
        return json.loads((runtime / SCREEN).read_text())
    except FileNotFoundError:
        return {}


class BackgroundLease:
    def __init__(self, runtime):
        self.runtime = Path(runtime)
        self.record = self.runtime / RESERVATION
        self.last_use = 0.0
        self.stop_retry_at = 0.0
        self.restore_retry_at = 0.0

    def mark(self, screen):
        now = time.monotonic()
        # Screen updates and capture sessions have independent lifetimes.
        with (self.runtime / "screen.lock").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            state = read_screen(self.runtime)
            if screen != "none" or (state.get("screen") not in ("none", None) and state.get("resume_at", 0)>now):
                write_json(self.runtime / SCREEN, {"screen": screen, "seen": now, "resume_at": now+COOLDOWN_SECONDS})
            elif not state:
                write_json(self.runtime / SCREEN, {"screen": "none", "seen": now, "resume_at": 0})

    @staticmethod
    def has_open_screen(state, now):
        return state.get("screen") in ("radio", "aircraft") and now-state.get("seen", 0)<HEARTBEAT_SECONDS

    def reserve_for_screen(self):
        with (self.runtime / "capture.lock").open("a") as capture:
            try:
                fcntl.flock(capture, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                return
            if self.has_open_screen(read_screen(self.runtime), time.monotonic()):
                self.reserve()

    def reserve(self):
        """Called with the private capture lock, before acquiring the shared RF lock."""
        now = time.monotonic()
        if priority(self.runtime):
            return False
        units = collectors()
        active = [unit for unit, state in units.items() if state in ("active", "activating", "reloading")]
        if not active:
            return all(state in ("inactive", "failed") for state in units.values())
        if priority(self.runtime):
            return False
        if now >= self.stop_retry_at:
            self.stop_retry_at = now+3
            previous = json.loads(self.record.read_text()) if self.record.exists() else []
            pending = [unit for unit in UNITS if unit in previous or unit in active]
            if pending != previous:
                write_json(self.record, pending)
            # The existing mixed-mode services own shutdown and reap their SDR child.
            systemctl("stop", "--no-block", *active)
        return False

    def service(self):
        now = time.monotonic()
        if not self.record.exists() or now-self.last_use < LEGACY_SECONDS or now<self.restore_retry_at:
            return
        if read_screen(self.runtime).get("resume_at", 0)>now:
            return
        if restore(self.runtime) and self.record.exists():
            self.restore_retry_at = time.monotonic()+150

    def release(self):
        if priority(self.runtime) or not self.record.exists():
            return False
        # Serialize recovery against a heartbeat or a screen change.
        with (self.runtime / "screen.lock").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            if read_screen(self.runtime).get("resume_at", 0)>time.monotonic():
                return False
            self.restart_collectors()
            return True

    def restart_collectors(self):
        previous = json.loads(self.record.read_text())
        self.record.unlink()
        failed = []
        # Finish the baseline's startup hooks before the decoder can ask it to
        # yield. Concurrent starts let that stop kill the baseline's preflight.
        for unit in reversed(UNITS):
            if unit not in previous:
                continue
            try:
                systemctl("start", unit, timeout=12)
            except (OSError, subprocess.SubprocessError) as error:
                failed.append(unit)
                print(f"Could not restore {unit}: {error}", flush=True)
        if failed:
            write_json(self.record, failed)


def restore(runtime):
    if not (runtime / RESERVATION).exists():
        return False
    with (runtime / "capture.lock").open("a") as capture:
        try:
            fcntl.flock(capture, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return False
        return BackgroundLease(runtime).release()


if __name__ == "__main__":
    restore(Path("/run/petey-radio"))
