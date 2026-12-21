#!/bin/sh
set -eu
umask 077

source_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
config=/etc/petey-weather
app=/opt/petey-weather
address=192.168.1.110
install -d -m 0750 "$config"
install -d -m 0755 "$app"

if [ ! -e "$config/ca.crt" ]; then
    work=$(mktemp -d)
    trap 'rm -f "$work/ca.key" "$work/ca.crt" "$work/server.key" "$work/server.csr" "$work/server.crt" "$work/server.ext"; rmdir "$work"' EXIT
    openssl req -x509 -newkey rsa:2048 -nodes -days 3650 -sha256 \
        -subj '/CN=Petey Weather CA' -keyout "$work/ca.key" -out "$work/ca.crt" \
        -addext 'basicConstraints=critical,CA:TRUE,pathlen:0' \
        -addext 'keyUsage=critical,keyCertSign,cRLSign' >/dev/null 2>&1
    openssl req -new -newkey rsa:2048 -nodes -subj "/CN=$address" \
        -keyout "$work/server.key" -out "$work/server.csr" >/dev/null 2>&1
    cat > "$work/server.ext" <<EOF
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature,keyEncipherment
extendedKeyUsage=serverAuth
subjectAltName=IP:$address
EOF
    openssl x509 -req -sha256 -days 825 -in "$work/server.csr" -CA "$work/ca.crt" \
        -CAkey "$work/ca.key" -set_serial "0x$(openssl rand -hex 16)" \
        -extfile "$work/server.ext" -out "$work/server.crt" >/dev/null 2>&1
    openssl verify -CAfile "$work/ca.crt" -verify_ip "$address" "$work/server.crt" >/dev/null
    install -m 0600 "$work/ca.key" "$work/server.key" "$config/"
    install -m 0644 "$work/server.crt" "$work/ca.crt" "$config/"
fi
openssl verify -CAfile "$config/ca.crt" -verify_ip "$address" "$config/server.crt" >/dev/null
if [ ! -e "$config/token" ]; then openssl rand -hex 32 > "$config/token"; fi

install -m 0644 "$source_dir/petey_weather.py" "$app/petey_weather.py"
install -m 0644 "$source_dir/radio_sensors.py" "$app/radio_sensors.py"
if [ ! -e "$config/radio-source.json" ]; then
    python3 -B - "$app" "$config/radio-source.json" <<'PY'
import json
from pathlib import Path
import sys
import time

sys.path.insert(0, sys.argv[1])
from radio_sensors import LOCAL_WEATHER, RadioSensors, bounded, temperature_f

radio = RadioSensors()
radio.refresh(time.time())
matches = [(record[0], key) for key, record in radio.records.items() if key[0] == LOCAL_WEATHER
           and temperature_f(record[1]) is not None and bounded(record[1].get("humidity"), 0, 100) is not None]
selected = max(matches)[1] if len(matches) == 1 else None
Path(sys.argv[2]).write_text(json.dumps(selected) + '\n', encoding='ascii')
print('Neighborhood La Crosse source:', 'configured' if selected else 'no unique verified device')
PY
fi
install -m 0644 "$source_dir/petey-weather.service" /etc/systemd/system/petey-weather.service
systemd-analyze verify /etc/systemd/system/petey-weather.service
systemctl daemon-reload
systemctl enable petey-weather.service
systemctl restart petey-weather.service
systemctl is-active petey-weather.service
