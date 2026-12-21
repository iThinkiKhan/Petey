"""Authenticated, read-only weather reports for Petey."""

import argparse
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import logging
import math
import os
from pathlib import Path
from secrets import compare_digest
import ssl
from threading import Thread
import time
from urllib.error import URLError
from urllib.request import HTTPRedirectHandler, Request, build_opener

from radio_sensors import LOCAL_WEATHER, RadioSensors


OBSERVATION_URL = "https://api.weather.gov/stations/KORD/observations?limit=8"
FORECAST_URL = "https://api.weather.gov/gridpoints/LOT/63,76/forecast"
OBSERVATION_TTL = 3 * 3600
FORECAST_TTL = 12 * 3600
COMPASS = ("north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest")


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def fetch(url):
    request = Request(url, headers={"User-Agent": "Petey-Desk-Weather/1.0", "Accept": "application/geo+json"})
    with build_opener(NoRedirect()).open(request, timeout=8) as response:
        if response.headers.get_content_type() not in ("application/geo+json", "application/json"):
            raise ValueError("Unexpected NWS content type")
        data = response.read(256001)
    if len(data) > 256000:
        raise ValueError("NWS response too large")
    return json.loads(data)


def timestamp(value):
    try:
        when = datetime.fromisoformat(value)
        return when.timestamp() if when.tzinfo else None
    except (TypeError, ValueError, OverflowError):
        return None


def bounded(value, lower, upper):
    return value if type(value) in (int, float) and lower <= value <= upper else None


def quantity(row, name, units, lower, upper):
    reading = row.get(name)
    if isinstance(reading, dict) and reading.get("unitCode") == units:
        return bounded(reading.get("value"), lower, upper)
    return None


def phrase(text, limit):
    if not isinstance(text, str):
        return ""
    return " ".join("".join(c if 32 <= ord(c) <= 126 else " " for c in text).split())[:limit].strip()


def observation(row, now):
    stamp = timestamp(row.get("timestamp"))
    temperature = quantity(row, "temperature", "wmoUnit:degC", -90, 60)
    if stamp is None or not -120 <= now - stamp < OBSERVATION_TTL or temperature is None:
        return None
    temp_f = round(temperature * 1.8 + 32)
    report = [f"The O'Hare airport weather station reported {temp_f} degrees Fahrenheit."]
    conditions = phrase(row.get("textDescription"), 60).rstrip(".")
    extra = [conditions + "."] if conditions else []
    humidity = quantity(row, "relativeHumidity", "wmoUnit:percent", 0, 100)
    humidity_pct = round(humidity) if humidity is not None else None
    if humidity_pct is not None:
        report.append(f"Humidity {humidity_pct} percent.")
    speed = quantity(row, "windSpeed", "wmoUnit:km_h-1", 0, 320)
    bearing = quantity(row, "windDirection", "wmoUnit:degree_(angle)", 0, 360)
    gust = quantity(row, "windGust", "wmoUnit:km_h-1", 0, 400)
    if speed is not None:
        mph = round(speed / 1.609344)
        if mph == 0:
            extra.append("Winds calm.")
        else:
            direction = f" from the {COMPASS[math.floor((bearing + 22.5) / 45) % 8]}" if bearing is not None else ""
            wind = f"Wind{direction} at {mph} miles per hour"
            if gust is not None and gust > speed:
                wind += f", gusting to {round(gust / 1.609344)}"
            extra.append(wind + ".")
    return stamp, " ".join(report + extra), " ".join(extra), temp_f, humidity_pct


def recent_observation(document, now):
    readings = (observation(feature.get("properties", {}), now) for feature in document.get("features", []))
    return max((reading for reading in readings if reading), key=lambda reading: reading[0], default=None)


def forecast(row, now):
    stamp = timestamp(row.get("updateTime"))
    if stamp is None or not -120 <= now - stamp < FORECAST_TTL:
        return None
    periods = []
    for period in row.get("periods", []):
        start, end = timestamp(period.get("startTime")), timestamp(period.get("endTime"))
        if start is None or end is None or end <= now or start > now + 86400:
            continue
        label = phrase(period.get("name"), 25)
        summary = phrase(period.get("shortForecast"), 50).rstrip(".")
        temperature = bounded(period.get("temperature"), -140, 160)
        if not label or not summary or temperature is None or period.get("temperatureUnit") != "F":
            continue
        periods.append((end, f"{label}, {summary.lower()}, {round(temperature)} degrees Fahrenheit."))
        if len(periods) == 2:
            break
    return (stamp, periods) if periods else None


class Weather:
    def __init__(self, radio):
        self.radio = radio
        self.observation = None
        self.forecast = None

    def refresh(self):
        while True:
            try:
                report = recent_observation(fetch(OBSERVATION_URL), time.time())
                if report:
                    self.observation = report
            except (URLError, OSError, ValueError, KeyError, TypeError, AttributeError, RecursionError) as error:
                logging.warning("NWS observation request failed (%s)", type(error).__name__)
            try:
                report = forecast(fetch(FORECAST_URL)["properties"], time.time())
                if report:
                    self.forecast = report
            except (URLError, OSError, ValueError, KeyError, TypeError, AttributeError, RecursionError) as error:
                logging.warning("NWS forecast request failed (%s)", type(error).__name__)
            time.sleep(300 if self.observation and self.forecast else 45)

    def view(self, now):
        out = {"v": 1, "observation": "", "observation_age": 0, "radio": False, "forecast": "", "forecast_age": 0}
        current, projected = self.observation, self.forecast
        airport_fresh = current and -120 <= now - current[0] < OBSERVATION_TTL
        local = self.radio.local_weather(now)
        if local:
            stamp, temp_f, humidity_pct = local
            out.update(
                observation=f"The local La Crosse sensor reported {temp_f} degrees Fahrenheit and {humidity_pct} percent humidity.",
                observation_age=max(0, int(now-stamp)), radio=True, temperature_f=temp_f, humidity_pct=humidity_pct,
            )
            if airport_fresh and current[2]:
                out["observation"] += " At O'Hare. " + current[2]
        elif airport_fresh:
            stamp, report, _, temp_f, humidity_pct = current
            out.update(observation=report, observation_age=max(0, int(now-stamp)),
                       temperature_f=temp_f, humidity_pct=humidity_pct)
        if projected and -120 <= now - projected[0] < FORECAST_TTL:
            periods = [line for end, line in projected[1] if end > now]
            if periods:
                out["forecast"] = "The National Weather Service forecast for Wood Dale. " + " ".join(periods)
                out["forecast_age"] = max(0, int(now - projected[0]))
        return out


def serve(host, port, credentials):
    token = (credentials / "token").read_bytes().strip()
    if len(token) != 64 or any(c not in b"0123456789abcdef" for c in token):
        raise ValueError("Invalid weather token")
    expected = b"Bearer " + token
    source = json.loads((credentials / "radio-source").read_bytes())
    station = tuple(source) if isinstance(source, list) and len(source) == 3 and source[0] == LOCAL_WEATHER else None
    radio = RadioSensors(weather_station=station)
    weather = Weather(radio)

    class Handler(BaseHTTPRequestHandler):
        def setup(self):
            self.request.settimeout(4)
            super().setup()

        def log_message(self, *_):
            pass

        def do_GET(self):
            if self.path not in ("/v1/weather", "/v1/sensors"):
                self.send_error(404)
                return
            if not compare_digest(self.headers.get("Authorization", "").encode(), expected):
                self.send_error(403)
                return
            view = radio.view if self.path == "/v1/sensors" else weather.view
            content = json.dumps(view(time.time()), separators=(",", ":")).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(content)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(content)

    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(credentials / "server.crt", credentials / "server.key")
    with ThreadingHTTPServer((host, port), Handler) as server:
        server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
        Thread(target=weather.refresh, daemon=True).start()
        Thread(target=radio.run, daemon=True).start()
        server.serve_forever()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--listen", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8449)
    args = parser.parse_args()
    serve(args.listen, args.port, Path(os.environ["CREDENTIALS_DIRECTORY"]))
