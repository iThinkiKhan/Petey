"""Serve a compact, read-only view of a local readsb or dump1090 receiver."""

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import math
from pathlib import Path
import re
import time


MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_POS_AGE = 20
DISPLAY_LIMIT = 8
RADIUS_NM = 3440.065
IDENT = re.compile(r"[A-Z0-9]{1,8}\Z")
ADDRESS = re.compile(r"~?[0-9A-F]{6}\Z")
FIXED_WING = {"A1", "A2", "A3", "A4", "A5", "A6", "B1"}


def scalar(value, low, high):
    return type(value) in (int, float) and low <= value <= high


def read_json(path):
    with path.open("rb") as source:
        raw = source.read(MAX_SOURCE_BYTES + 1)
    if len(raw) > MAX_SOURCE_BYTES:
        raise ValueError("Receiver data exceeds its limit")
    result = json.loads(raw)
    if not isinstance(result, dict):
        raise ValueError("Receiver data is not an object")
    return result


def position(row):
    lat, lon = row.get("lat"), row.get("lon")
    if not scalar(lat, -90, 90) or not scalar(lon, -180, 180):
        raise ValueError("Position is unavailable")
    return math.radians(lat), math.radians(lon)


def relative(origin, target):
    lat, lon = origin
    north, east = target
    dlon = east - lon
    a = math.sin((north - lat) / 2) ** 2 + math.cos(lat) * math.cos(north) * math.sin(dlon / 2) ** 2
    distance = RADIUS_NM * 2 * math.asin(math.sqrt(min(1, a)))
    y = math.sin(dlon) * math.cos(north)
    x = math.cos(lat) * math.sin(north) - math.sin(lat) * math.cos(north) * math.cos(dlon)
    return distance, round(math.degrees(math.atan2(y, x))) % 360


def identity(row):
    callsign = row.get("flight")
    callsign = callsign.strip().upper() if isinstance(callsign, str) else ""
    address = row.get("hex")
    address = address.upper() if isinstance(address, str) else ""
    return callsign if IDENT.fullmatch(callsign) else "", address if ADDRESS.fullmatch(address) else ""


def airborne_position(row, age):
    if not isinstance(row, dict) or row.get("ground") is True or row.get("alt_baro") == "ground":
        return None
    if not scalar(row.get("seen_pos"), 0, MAX_POS_AGE - max(0, age)):
        return None
    try:
        return position(row)
    except ValueError:
        return None


def direction(degrees):
    return round(degrees) % 360 if scalar(degrees, 0, 360) else None


def summarize(snapshot, receiver, range_nm, now):
    reply = {"v": 1, "state": "unavailable", "range_nm": range_nm, "total": 0, "aircraft": []}
    timestamp = snapshot.get("now")
    rows = snapshot.get("aircraft")
    if not scalar(timestamp, 0, now + 4) or not isinstance(rows, list):
        return reply
    if now - timestamp > 12:
        return dict(reply, state="stale")
    try:
        origin = position(receiver)
    except ValueError:
        return dict(reply, state="location")
    detections = []
    for row in rows:
        point = airborne_position(row, now - timestamp)
        if point is None:
            continue
        distance, bearing = relative(origin, point)
        if distance > range_nm:
            continue
        callsign, address = identity(row)
        name = callsign or address.removeprefix("~")
        if not name:
            continue
        altitude = row.get("alt_baro", row.get("alt_geom"))
        category = row.get("category")
        kind = "unknown"
        if category == "A7":
            kind = "helicopter"
        elif isinstance(category, str) and category in FIXED_WING:
            kind = "plane"
        speed = row.get("gs")
        heading = direction(row.get("true_heading"))
        magnetic = False
        if heading is None:
            heading = direction(row.get("mag_heading"))
            magnetic = heading is not None
        detections.append((distance, {"id": name, "hex": address, "callsign": callsign,
                                     "nm": round(distance, 1), "bearing": bearing,
                                     "alt_ft": round(altitude) if scalar(altitude, -2000, 65000) else None,
                                     "kind": kind, "course": direction(row.get("track")),
                                     "gs_kt": round(speed) if scalar(speed, 0, 2000) else None,
                                     "heading": heading, "heading_magnetic": magnetic}))
    detections.sort(key=lambda item: item[0])
    return dict(reply, state="live", total=len(detections), aircraft=[row for _, row in detections[:DISPLAY_LIMIT]])


def load_view(aircraft, receiver, range_nm, now, location=None):
    try:
        snapshot = read_json(aircraft)
    except (OSError, ValueError, RecursionError):
        snapshot = {}
    if location is None:
        try:
            location = read_json(receiver)
        except (OSError, ValueError, RecursionError):
            location = {}
    return summarize(snapshot, location, range_nm, now)


def serve(address, aircraft, receiver, range_nm):
    class Handler(BaseHTTPRequestHandler):
        def setup(self):
            self.request.settimeout(4)
            super().setup()

        def log_message(self, *_):
            pass

        def do_GET(self):
            if self.path != "/v1/aircraft":
                self.send_error(404)
                return
            response = json.dumps(load_view(aircraft, receiver, range_nm, time.time()), separators=(",", ":")).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(response)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(response)

    return ThreadingHTTPServer(address, Handler)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--listen", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8094)
    parser.add_argument("--directory", type=Path, default=Path("/run/readsb"))
    parser.add_argument("--receiver", type=Path)
    parser.add_argument("--range-nm", type=int, default=30, choices=range(5, 81), metavar="5..80")
    args = parser.parse_args()
    with serve((args.listen, args.port), args.directory / "aircraft.json",
               args.receiver or args.directory / "receiver.json", args.range_nm) as server:
        server.serve_forever()


if __name__ == "__main__":
    main()
