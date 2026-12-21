"""Look up a selected callsign's usual route through ADSBDB."""

from collections import OrderedDict
import json
import re
from threading import Lock
import time
import unicodedata
from urllib.error import HTTPError, URLError
from urllib.request import HTTPRedirectHandler, Request, build_opener

from petey_aircraft import IDENT


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def mapping(value):
    return value if isinstance(value, dict) else {}


def name(value, max_chars=48):
    if not isinstance(value, str):
        return ""
    value = unicodedata.normalize("NFKD", value).encode("ascii", "ignore").decode("ascii")
    return "".join(c for c in " ".join(value.split()) if 32 <= ord(c) <= 126)[:max_chars].strip()


def airport(value):
    data = mapping(value)
    for key in ("iata_code", "icao_code"):
        code = data.get(key)
        if isinstance(code, str) and re.fullmatch(r"[A-Z0-9]{3,4}", code):
            return {"code": code, "place": name(data.get("municipality")) or name(data.get("name"))}
    return None


def fetch_route(callsign):
    if not IDENT.fullmatch(callsign):
        return {"state": "missing"}
    request = Request("https://api.adsbdb.com/v0/callsign/" + callsign,
                      headers={"Accept": "application/json", "User-Agent": "Petey-aircraft/1"})
    try:
        with build_opener(NoRedirect()).open(request, timeout=3) as response:
            raw = response.read(16385)
            if len(raw) > 16384:
                return {"state": "unavailable"}
            data = mapping(json.loads(raw))
    except HTTPError as error:
        error.close()
        return {"state": "missing" if error.code == 404 else "unavailable"}
    except (URLError, OSError, ValueError, RecursionError):
        return {"state": "unavailable"}
    route = mapping(mapping(data.get("response")).get("flightroute"))
    if callsign not in (route.get("callsign"), route.get("callsign_icao"), route.get("callsign_iata")):
        return {"state": "unavailable"}
    origin, destination = airport(route.get("origin")), airport(route.get("destination"))
    if not origin or not destination:
        return {"state": "missing"}
    display = route.get("callsign_iata")
    flight = display if isinstance(display, str) and IDENT.fullmatch(display) else callsign
    return {"state": "ready", "flight": flight, "carrier": name(mapping(route.get("airline")).get("name")),
            "origin": origin, "destination": destination}


class RouteLookup:
    def __init__(self):
        self.cache = OrderedDict()
        self.lock = Lock()

    def get(self, callsign):
        # A slow internet request must not block the LAN's radar or radio lease.
        if not self.lock.acquire(blocking=False):
            return {"state": "unavailable"}
        try:
            cached = self.cache.get(callsign)
            if cached and cached[0] > time.monotonic():
                self.cache.move_to_end(callsign)
                return cached[1]
            route = fetch_route(callsign)
            ttl = {"ready": 600, "missing": 90, "unavailable": 10}[route["state"]]
            self.cache[callsign] = (time.monotonic() + ttl, route)
            self.cache.move_to_end(callsign)
            if len(self.cache) > 32:
                self.cache.popitem(last=False)
            return route
        finally:
            self.lock.release()
