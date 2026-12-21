"""Register Petey's environmental sampling window with the existing SDR scheduler."""

import json
import os
from pathlib import Path
import subprocess
import tempfile
import time


ROOT = Path("/opt/sdr-decoders/20261021")
UNIT = "sdr-decode.service"
JOB = {
    "id": "petey_sensors_433",
    "type": "sensor",
    "frequency_hz": 433920000,
    "seconds": 105,
    "interval_seconds": 1800,
    "gain_db": 0,
    "protocol_ids": [3, 40, 53, 54, 55, 73, 165],
}
OLD = """    def sensor(self, job, folder, seconds):
        command = [str(ROOT/'bin/rtl_433'), '-c', '0', '-d', ':'+self.config['device_serial'],
                   '-g', str(self.config['gain_db']),
"""
NEW = OLD.replace("str(self.config['gain_db'])", "str(job.get('gain_db', self.config['gain_db']))")


def systemctl(*args, check=True):
    return subprocess.run(["systemctl", *args], check=check, timeout=75, capture_output=True, text=True)


def replace(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        staging = Path(stream.name)
        try:
            stream.write(data)
            stream.flush()
            os.fchmod(stream.fileno(), path.stat().st_mode & 0o777)
            os.replace(staging, path)
        finally:
            staging.unlink(missing_ok=True)


def main():
    source, config = ROOT / "decoder_suite.py", ROOT / "decoder_config.json"
    original = {path: path.read_bytes() for path in (source, config)}
    code = original[source].decode()
    if code.count(OLD) == 1:
        code = code.replace(OLD, NEW, 1)
    elif code.count(NEW) != 1:
        raise ValueError("Unexpected decoder sensor implementation")
    settings = json.loads(original[config])
    old_jobs = settings["jobs"]
    if sum(j["id"] == JOB["id"] for j in old_jobs) > 1:
        raise ValueError("Duplicate Petey sensor jobs")
    if code.encode() == original[source] and any(j == JOB for j in old_jobs):
        print("Petey sensor window already configured.")
        return
    settings["jobs"] = [j for j in old_jobs if j["id"] != JOB["id"]] + [JOB]
    compile(code, str(source), "exec")

    # Give any in-flight scheduled capture its remaining window before reloading.
    deadline = time.monotonic() + 195
    while True:
        if Path("/run/sdr-live.claim").exists() or Path("/run/tower-monitor/exclusive").exists():
            raise RuntimeError("An interactive radio session is active")
        pid = systemctl("show", "-p", "MainPID", "--value", UNIT).stdout.strip()
        children = Path("/proc") / pid / "task" / pid / "children"
        try:
            busy = pid != "0" and bool(children.read_text().strip())
        except FileNotFoundError:
            busy = False
        if not busy:
            break
        if time.monotonic() >= deadline:
            raise RuntimeError("Scheduled capture didn't finish before the reload window")
        time.sleep(3)

    backup = Path(tempfile.mkdtemp(prefix="petey-sensor-schedule-", dir="/root"))
    for path, data in original.items():
        (backup / path.name).write_bytes(data)
    try:
        replace(source, code.encode())
        replace(config, (json.dumps(settings, indent=2) + "\n").encode())
        if systemctl("is-active", "--quiet", UNIT, check=False).returncode == 0:
            systemctl("restart", UNIT)
    except (OSError, subprocess.SubprocessError):
        for path, data in original.items():
            replace(path, data)
        systemctl("restart", UNIT, check=False)
        raise
    print(f"Environmental decoder: {JOB['seconds']}-second windows every {JOB['interval_seconds'] // 60} minutes when available.")
    print("Previous scheduler files saved in", backup)


if __name__ == "__main__":
    main()
