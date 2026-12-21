"""Turn the tower's completed captures into recent, read-only sensor readings."""

from collections import Counter
from datetime import datetime, timedelta, timezone
import json
import logging
from pathlib import Path
import time


LOCAL_WEATHER = "LaCrosse-TX141THBv2"
SOIL = "Springfield-Soil"
BASELINE = Path("/mnt/radio_share/Radio/Scans/operating_20261018_v3/subghz")
DECODER = Path("/mnt/radio_share/Radio/Decoders/operating_20261021_v1")
MAX_BYTES = 512 * 1024
MAX_AGE = 14 * 86400
MAX_DISPLAY = 16
MODELS = {
    LOCAL_WEATHER: ("La Crosse TX141TH-Bv2", "Nearby temperature and humidity sensor"),
    SOIL: ("Springfield Soil", "Soil temperature and moisture probe"),
    "LaCrosse-TX141Bv3": ("La Crosse TX141-Bv3", "Wireless temperature sensor"),
    "Acurite-606TX": ("AcuRite 606TX", "Wireless temperature sensor"),
    "Acurite-515": ("AcuRite 515", "Refrigerator or freezer thermometer"),
    "Prologue-TH": ("Prologue TH", "Wireless temperature and humidity sensor"),
    "TFA-303221": ("TFA 30.3221", "Wireless temperature and humidity sensor"),
    "Oregon-SL109H": ("Oregon SL109H", "Wireless temperature and humidity sensor"),
    "DSC-Security": ("DSC Security", "Home alarm radio activity"),
    "Hyundai-VDO": ("Hyundai / VDO TPMS", "Wireless tire-pressure sensor"),
    "Abarth-124Spider": ("Abarth 124 Spider TPMS", "Wireless tire-pressure sensor"),
    "Citroen": ("Citroen TPMS", "Wireless tire-pressure sensor"),
}


def bounded(value, low, high):
    return value if type(value) in (int, float) and low <= value <= high else None


def packet_time(value):
    try:
        stamp = datetime.fromisoformat(value)
        return (stamp if stamp.tzinfo else stamp.replace(tzinfo=timezone.utc)).timestamp()
    except (TypeError, ValueError, OverflowError):
        return None


def temperature_f(packet):
    celsius = bounded(packet.get("temperature_C"), -60, 85)
    return round(celsius * 1.8 + 32) if celsius is not None else bounded(packet.get("temperature_F"), -76, 185)


def packet_key(packet):
    model = packet.get("model")
    if not isinstance(model, str) or not model or len(model) > 38 or not model.isascii() or not model.isprintable():
        return None
    if model == "DSC-Security" or packet.get("type") == "TPMS" or model.endswith("-TPMS"):
        return (model, "", ""), True
    device, channel = packet.get("id", ""), packet.get("channel", "")
    return (model, str(device)[:24], str(channel)[:12]), False


def reading(packet, grouped):
    model = packet["model"]
    if model == "DSC-Security":
        return "Packet received"
    if grouped:
        psi = bounded(packet.get("pressure_psi"), 0, 150)
        kpa = bounded(packet.get("pressure_kPa"), 0, 1035)
        if psi is None and kpa is not None:
            psi = kpa / 6.894757
        return f"{round(psi)} psi" if psi is not None else "Packet received"
    parts = []
    fahrenheit = temperature_f(packet)
    if fahrenheit is not None:
        parts.append(f"{round(fahrenheit)} F")
    if model == SOIL:
        moisture = bounded(packet.get("moisture"), 0, 100)
        parts.append(f"{round(moisture)}% soil moisture" if moisture is not None else "Moisture unavailable")
    else:
        humidity = bounded(packet.get("humidity"), 0, 100)
        if humidity is not None:
            parts.append(f"{round(humidity)}% humidity")
    return "  |  ".join(parts) or "Packet received"


def latest_packets(path, scheduled):
    with path.open("rb") as file:
        raw = file.read(MAX_BYTES + 1)
    if len(raw) > MAX_BYTES:
        raise ValueError("Sensor capture is too large")
    if scheduled:
        batch = json.loads(raw)
        if batch.get("status") != "decoded":
            return {}
        packets = [row.get("message") for row in batch.get("records", []) if isinstance(row, dict)]
    else:
        packets = [json.loads(line) for line in raw.splitlines() if line.strip()]
    found = {}
    for packet in packets:
        if not isinstance(packet, dict):
            continue
        key = packet_key(packet)
        stamp = packet_time(packet.get("time"))
        if key is None or stamp is None:
            continue
        station, grouped = key
        if station[0] == LOCAL_WEATHER and (packet.get("mic") != "CRC" or packet.get("test") == 1):
            continue
        if station not in found or found[station][0] <= stamp:
            found[station] = (stamp, packet, grouped)
    return found


class RadioSensors:
    def __init__(self, baseline=BASELINE, decoder=DECODER, weather_station=None):
        self.baseline = baseline
        self.decoder = decoder
        self.weather_station = weather_station
        self.records = {}
        self.cache = {}
        self.checked = False

    def refresh(self, now):
        if not self.baseline.is_dir() and not self.decoder.is_dir():
            self.checked = False
            return
        records, cache = {}, {}
        date = datetime.fromtimestamp(now, timezone.utc).date()
        for i in range(14):
            day = (date - timedelta(days=i)).isoformat()
            for directory, pattern, scheduled in (
                (self.baseline / day, "*_SubGHz_*_rtl433.json", False),
                (self.decoder / day, "*_petey_sensors_433.json", True),
            ):
                for path in directory.glob(pattern):
                    try:
                        modified = path.stat().st_mtime_ns
                        cached = self.cache.get(path)
                        latest = cached[1] if cached and cached[0] == modified else latest_packets(path, scheduled)
                        cache[path] = (modified, latest)
                        for station, value in latest.items():
                            if -120 <= now - value[0] < MAX_AGE and (station not in records or records[station][0] < value[0]):
                                records[station] = value
                    except (OSError, ValueError, TypeError, AttributeError, RecursionError):
                        continue
        self.cache, self.records, self.checked = cache, records, True

    def view(self, now):
        current = self.records
        by_model = Counter(key[0] for key in current)
        indexes = Counter()
        rows = []
        for key, (stamp, packet, grouped) in sorted(current.items()):
            model = key[0]
            name, description = MODELS.get(model, (model, "Decoded radio sensor"))
            indexes[model] += 1
            if by_model[model] > 1:
                name = f"{name[:32]} #{indexes[model]}"
            if now - stamp >= MAX_AGE:
                continue
            kind = "soil" if model == SOIL else "weather" if key == self.weather_station else "sensor"
            row = {"name": name, "description": description, "reading": reading(packet, grouped),
                   "heard": int(stamp), "age": max(0, int(now - stamp)), "kind": kind}
            if kind == "soil":
                temp = temperature_f(packet)
                moisture = bounded(packet.get("moisture"), 0, 100)
                row.update(temperature_f=round(temp) if temp is not None else None,
                           moisture_pct=round(moisture) if moisture is not None else None)
            rows.append(row)
        rows.sort(key=lambda row: ({"soil": 0, "weather": 1, "sensor": 2}[row["kind"]], row["age"]))
        return {"v": 1, "checked": self.checked, "total": len(rows), "sensors": rows[:MAX_DISPLAY]}

    def local_weather(self, now):
        match = self.records.get(self.weather_station)
        if not match or not -120 <= now - match[0] < 3600:
            return None
        stamp, packet, _ = match
        temp = temperature_f(packet)
        humidity = bounded(packet.get("humidity"), 0, 100)
        if temp is None or humidity is None:
            return None
        return stamp, round(temp), round(humidity)

    def run(self):
        while True:
            try:
                self.refresh(time.time())
            except OSError as error:
                logging.warning("Radio sensor archive unavailable (%s)", type(error).__name__)
            time.sleep(45)
