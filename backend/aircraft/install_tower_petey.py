"""Install Petey's routes into the existing Orange Pi Tower Monitor."""

from pathlib import Path
import os
import re
import subprocess
import tempfile

from petey_aircraft import position, read_json


SOURCE = Path(__file__).resolve().parent
TOWER = Path("/opt/tower-monitor")


def replace(text, before, after):
    if text.count(after) == 1:
        return text
    if text.count(before) != 1:
        raise ValueError("Tower Monitor source changed near " + before.splitlines()[0])
    return text.replace(before, after, 1)


def server(text):
    text = replace(text, "from common import ROOT, atomic, config, live_listener, load, systemctl\n",
        "from common import ROOT, atomic, config, live_listener, load, systemctl\n"
        "from petey_tower import PATH as PETEY_PATH, PeteyTower\n")
    text = replace(text, "    control_lock = threading.Lock()\n",
        "    control_lock = threading.Lock()\n    petey = PeteyTower(cfg)\n")
    if "        def petey_reply(self, action" not in text:
        text = replace(text, "        def do_GET(self):\n",
        "        def petey_reply(self, action):\n"
        "            if not petey.authorized(self.headers.get('Authorization', '')):\n"
        "                return self.reply(403, {'error': 'Aircraft token required'})\n"
        "            try:\n"
        "                with control_lock:\n"
        "                    body = action()\n"
        "                return self.reply(200, body)\n"
        "            except Exception:\n"
        "                self.log_error('Petey aircraft request failed')\n"
        "                return self.reply(503, {'error': 'Aircraft receiver temporarily unavailable'})\n\n"
        "        def do_GET(self):\n")
    text = replace(text, "        def petey_reply(self, action):\n",
        "        def petey_reply(self, action, controls=True):\n")
    text = replace(text, "                with control_lock:\n                    body = action()\n",
        "                if controls:\n"
        "                    with control_lock:\n"
        "                        body = action()\n"
        "                else:\n"
        "                    body = action()\n")
    text = replace(text, '            if path == "/api/state":\n',
        '            if path == PETEY_PATH:\n'
        '                return self.petey_reply(petey.update)\n'
        '            if path == "/api/state":\n')
    text = replace(text, '            if path == PETEY_PATH:\n',
        '            if path.startswith(PETEY_PATH + "/detail/"):\n'
        '                selection = path.removeprefix(PETEY_PATH + "/detail/")\n'
        '                return self.petey_reply(lambda: petey.detail(selection), controls=False)\n'
        '            if path == PETEY_PATH:\n')
    text = replace(text, '            host = self.headers.get("Host", "")\n',
        '            host = self.headers.get("Host", "")\n'
        '            if self.path == PETEY_PATH + "/release" and host in allowed_hosts:\n'
        '                return self.petey_reply(petey.release)\n')
    return replace(text, '                        if (runtime / "exclusive").exists():\n',
        '                        aircraft_state = systemctl("show", "tower-aircraft.service", "-p", "ActiveState",\n'
        '                                                   "--value", check=False).stdout.strip()\n'
        '                        if (runtime / "exclusive").exists() or aircraft_state in ("active", "activating", "deactivating"):\n')


def receiver(text):
    text = replace(text, "from common import atomic, config, live_listener, load, systemctl\n",
        "from common import atomic, config, live_listener, load, systemctl\n"
        "from petey_tower import LEASE_SECONDS\n")
    text = replace(text, '    minutes = request.get("minutes", 30)\n',
        '    petey = request.get("owner") == "petey"\n'
        '    heartbeat_path = runtime / ("petey-heartbeat.json" if petey else "heartbeat.json")\n'
        '    heartbeat_timeout = LEASE_SECONDS if petey else 180\n'
        '    if petey and time.time() - load(heartbeat_path, {}).get("at", 0) > heartbeat_timeout:\n'
        '        raise RuntimeError("Petey aircraft request expired")\n'
        '    minutes = request.get("minutes", 30)\n')
    text = replace(text, '                 minutes=minutes, reason=None)\n',
        '                 minutes=minutes, reason=None, requested=request.get("requested"))\n')
    return replace(text,
        '            heartbeat = load(runtime / "heartbeat.json", {})\n'
        '            if time.time() - heartbeat.get("at", state["started"]) > 180:\n'
        '                state["reason"] = "Browser disconnected for three minutes"\n',
        '            heartbeat = load(heartbeat_path, {})\n'
        '            if time.time() - heartbeat.get("at", state["started"]) > heartbeat_timeout:\n'
        '                state["reason"] = "Petey radio lease expired" if petey else "Browser disconnected for three minutes"\n')


def write(path, data, mode):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
        temp = Path(file.name)
        try:
            file.write(data)
            file.flush()
            os.fchmod(file.fileno(), mode)
            os.replace(temp, path)
        finally:
            temp.unlink(missing_ok=True)


def main():
    token_path = SOURCE / "petey-token"
    token = (token_path if token_path.exists() else TOWER / token_path.name).read_bytes().strip()
    if not re.fullmatch(rb"[a-f0-9]{48}", token):
        raise ValueError("Invalid Petey token")
    edits = {
        "server.py": server((TOWER / "server.py").read_text()).encode(),
        "receiver.py": receiver((TOWER / "receiver.py").read_text()).encode(),
        "petey_aircraft.py": (SOURCE / "petey_aircraft.py").read_bytes(),
        "petey_tower.py": (SOURCE / "petey_tower.py").read_bytes(),
        "flight_route.py": (SOURCE / "flight_route.py").read_bytes(),
    }
    if token_path.exists():
        edits[token_path.name] = token + b"\n"
    center_path = SOURCE / "petey-center.json"
    position(read_json(center_path if center_path.exists() else TOWER / center_path.name))
    if center_path.exists():
        edits[center_path.name] = center_path.read_bytes()
    for name, data in edits.items():
        if name.endswith(".py"):
            compile(data, name, "exec")
    backups = {name: ((TOWER / name).read_bytes(), (TOWER / name).stat().st_mode & 0o777)
               for name in edits if (TOWER / name).exists()}
    backup = Path(tempfile.mkdtemp(prefix="tower-petey-backup-", dir="/root"))
    for name, (data, mode) in backups.items():
        write(backup / name, data, mode)
    try:
        for name, data in edits.items():
            write(TOWER / name, data, 0o600 if name in (token_path.name, center_path.name) else 0o644)
        subprocess.run(["systemctl", "restart", "tower-monitor.service"], timeout=30, check=True)
    except (OSError, subprocess.SubprocessError):
        for name in edits:
            if name in backups:
                write(TOWER / name, *backups[name])
            else:
                (TOWER / name).unlink(missing_ok=True)
        subprocess.run(["systemctl", "restart", "tower-monitor.service"], timeout=30, check=True)
        raise
    print("Petey aircraft routes installed. Previous Tower Monitor files saved in", backup)


if __name__ == "__main__":
    main()
