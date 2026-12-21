"""Give an existing priority service a clear handoff from Petey's receiver."""
import fcntl
import hashlib
from pathlib import Path
import sys
import time
from lease import restore


def main():
    action, unit = sys.argv[1:]
    runtime = Path("/run/petey-radio")
    key = hashlib.sha256(unit.encode()).hexdigest()
    marker = runtime / f"priority-{key}"
    if action == "end":
        marker.unlink(missing_ok=True)
        restore(runtime)
        return
    if action != "begin":
        raise ValueError(action)
    runtime.mkdir(parents=True, exist_ok=True)
    marker.touch()
    with (runtime / "capture.lock").open("a") as lock:
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                return
            except BlockingIOError:
                time.sleep(.05)
    raise TimeoutError("Petey radio did not release the SDR in time")


if __name__ == "__main__":
    main()
