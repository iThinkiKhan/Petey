"""Petey's dedicated aircraft route for the Orange Pi's Tower Monitor."""

from pathlib import Path
from secrets import compare_digest
import time

from common import atomic, live_listener, load, systemctl
from flight_route import RouteLookup
from petey_aircraft import ADDRESS, IDENT, airborne_position, identity, load_view, position, read_json, scalar


PATH = "/api/petey/aircraft"
# The receiver exits if screen polling disappears. Background restart is
# controlled independently by Petey's ten-minute SDR screen reservation.
LEASE_SECONDS = 30
RANGE_NM = 30


def empty(state):
    return {"v": 1, "state": state, "range_nm": RANGE_NM, "total": 0, "aircraft": []}


class PeteyTower:
    def __init__(self, cfg):
        self.runtime = Path(cfg["runtime"])
        self.request = self.runtime / "request.json"
        self.heartbeat = self.runtime / "petey-heartbeat.json"
        self.state = Path(cfg["state_dir"]) / "session.json"
        self.token_file = Path(__file__).with_name("petey-token")
        self.center_file = Path(__file__).with_name("petey-center.json")
        self.snapshot = self.runtime / "aircraft/aircraft.json"
        self.routes = RouteLookup()

    def authorized(self, authorization):
        try:
            token = self.token_file.read_bytes().strip()
        except OSError:
            return False
        return bool(token) and compare_digest(authorization.encode(), b"Bearer " + token)

    def radio_state(self):
        return systemctl("show", "tower-aircraft.service", "-p", "ActiveState", "--value", check=False).stdout.strip()

    def update(self):
        center = load(self.center_file, {})
        try:
            position(center if isinstance(center, dict) else {})
        except ValueError:
            return empty("location")
        now = time.time()
        status = self.radio_state()
        if status in ("active", "activating"):
            request = load(self.request, {})
            if request.get("owner") == "petey":
                atomic(self.heartbeat, {"at": now})
            session = load(self.state, {})
            if session.get("phase") != "active" or session.get("requested") != request.get("requested"):
                return empty("starting")
            view = load_view(self.snapshot, None, RANGE_NM, now, center)
            return empty("starting") if view["state"] == "unavailable" else view
        if status == "deactivating" or live_listener():
            return empty("busy")
        if not Path("/dev/radio/rtl-sdr-00000001").exists():
            return empty("unavailable")
        previous = load(self.request, {})
        if previous.get("owner") == "petey" and now - previous.get("requested", 0) < 10:
            return empty("starting")
        atomic(self.heartbeat, {"at": now})
        atomic(self.request, {"owner": "petey", "requested": now, "minutes": 120})
        systemctl("start", "--no-block", "tower-aircraft.service")
        return empty("starting")

    def release(self):
        # Free the receiver immediately for a switch to Radio or another user.
        if load(self.request, {}).get("owner") == "petey" and self.radio_state() in ("active", "activating"):
            systemctl("stop", "--no-block", "tower-aircraft.service")
        return {"ok": True}

    def detail(self, selection):
        address, _, selected_id = selection.partition("/")
        if not ADDRESS.fullmatch(address) or not IDENT.fullmatch(selected_id):
            return {"v": 1, "state": "stale"}
        try:
            snapshot = read_json(self.snapshot)
        except (OSError, ValueError, RecursionError):
            return {"v": 1, "state": "stale"}
        now = time.time()
        stamp, rows = snapshot.get("now"), snapshot.get("aircraft")
        if not scalar(stamp, now - 12, now + 4) or not isinstance(rows, list):
            return {"v": 1, "state": "stale"}
        for row in rows:
            if airborne_position(row, now - stamp) is None:
                continue
            callsign, hex_id = identity(row)
            if address == hex_id and selected_id == (callsign or hex_id.removeprefix("~")):
                result = self.routes.get(callsign) if callsign else {"state": "missing"}
                return {"v": 1, **result}
        return {"v": 1, "state": "stale"}
