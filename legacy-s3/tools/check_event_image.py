"""Check the event app for private configuration strings without printing secrets.

Uses the installed firmware preprocessor to resolve aliases/includes in Secrets.h.
This checks the application image only; it does not erase older OTA slots or SD.
"""
from pathlib import Path
import argparse
import ast
import hashlib
import os
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ('PETEY_DESK_SSID', 'PETEY_DESK_PASSWORD', 'PETEY_BRIDGE_TOKEN',
           'PETEY_OTA_PASSWORD', 'PETEY_VOICE_URL', 'PETEY_TRANSCRIBE_URL',
           'PETEY_LOCAL_AI_URL', 'PETEY_TTS_URL', 'PETEY_TELEMETRY_URL')
EVENT = ('PETEY_EVENT_SSID', 'PETEY_EVENT_PASSWORD')


def config_values(compiler, event):
    keys = PRIVATE + EVENT
    source = '#include "Config.h"\n' + '\n'.join(
        f'PETEY_CHECK_{i} {name}' for i, name in enumerate(keys))
    result = subprocess.run([str(compiler), '-E', '-P', '-x', 'c++',
                             f'-DPETEY_EVENT_BUILD={int(event)}', '-I', str(ROOT / 'include'), '-'],
                            input=source, text=True, capture_output=True, cwd=ROOT)
    # Compiler diagnostics could contain a credential-bearing source line.
    if result.returncode:
        raise SystemExit('FAIL: configuration preprocessing failed; diagnostics withheld to protect secrets')
    values = {}
    for i, name in enumerate(keys):
        match = re.search(rf'^PETEY_CHECK_{i}\s+(.+)$', result.stdout, re.MULTILINE)
        try:
            value = ast.literal_eval(match[1]) if match else None
        except (ValueError, SyntaxError):
            value = None
        if not isinstance(value, str):
            raise SystemExit(f'FAIL: cannot safely resolve {name}; no value printed')
        values[name] = value
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image', type=Path, default=ROOT / '.pio/build/petey-event/firmware.bin')
    parser.add_argument('--compiler', type=Path)
    args = parser.parse_args()
    cores = [Path(os.environ.get('PLATFORMIO_CORE_DIR', ROOT / '.pio-core')),
             Path('C:/pio/petey'), Path.home() / '.platformio']
    compiler = args.compiler or next((p for c in cores for p in
        [c / 'packages/toolchain-xtensa-esp-elf/bin/xtensa-esp32s3-elf-g++.exe'] if p.is_file()), None)
    if not compiler or not compiler.is_file() or not args.image.is_file():
        raise SystemExit('Build the event image first, or supply --image and --compiler')
    regular = config_values(compiler, False)
    event = config_values(compiler, True)
    if any(event[name] for name in PRIVATE):
        raise SystemExit('FAIL: event configuration still contains private settings')
    event_password = event['PETEY_EVENT_PASSWORD'].encode('utf-8')
    event_ssid = event['PETEY_EVENT_SSID'].encode('utf-8')
    if event_password and not (1 <= len(event_ssid) <= 32 and
            (8 <= len(event_password) <= 63 or
             (len(event_password) == 64 and re.fullmatch(rb'[0-9a-fA-F]{64}', event_password)))):
        raise SystemExit('FAIL: invalid event Wi-Fi credential lengths/format; firmware would stay offline')
    data = args.image.read_bytes()
    shared = {event[name] for name in EVENT if event[name]}
    checked = 0
    for name in PRIVATE:
        value = regular[name]
        if not value:
            continue
        if value in shared:
            raise SystemExit(f'FAIL: {name} shares an event credential; use distinct event credentials')
        if len(value) < 4:
            raise SystemExit(f'FAIL: {name} is too short for a reliable binary check')
        if value.encode('utf-8') in data:
            raise SystemExit(f'FAIL: private setting found in event app: {name} (value withheld)')
        checked += 1
    print(f'PASS: {checked} configured private strings absent from event application image')
    print('Event app SHA-256: ' + hashlib.sha256(data).hexdigest())
    print('Event password: ' + ('set; physical network join still required' if event[EVENT[1]] else
                                'MISSING; image is offline until configured and rebuilt'))


if __name__ == '__main__':
    main()
