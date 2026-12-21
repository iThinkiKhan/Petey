"""Keep the Petey Ring bridge running.

Task Scheduler runs this with pythonw at logon and every 2 minutes. If nothing
answers on the bridge port, it starts `node server.mjs` hidden and detached,
appending to build-ring/bridge-out.log and bridge-error.log. Its own notes go
to build-ring/watchdog.log. Each log is trimmed to its newest half once it
passes 2 MB.
"""
import json
import shutil
import socket
import subprocess
import time
from pathlib import Path

here = Path(__file__).resolve().parent
data = here.parent.parent / 'build-ring'
limit = 2 * 1024 * 1024


def trim(path):
    if path.exists() and path.stat().st_size > limit:
        tail = path.read_bytes()[-limit // 2:]
        path.write_bytes(tail[tail.find(b'\n') + 1:])


def note(text):
    log = data / 'watchdog.log'
    trim(log)
    with log.open('a', encoding='utf-8') as out:
        out.write(f"{time.strftime('%Y-%m-%d %H:%M:%S')} {text}\n")


def listening(host, port):
    try:
        with socket.create_connection((host, port), timeout=3):
            return True
    except OSError:
        return False


def main():
    config = json.loads((data / 'bridge.json').read_text(encoding='utf-8'))
    host, port = config['host'], int(config['port'])
    if listening(host, port):
        return
    node = shutil.which('node') or r'C:\Program Files\nodejs\node.exe'
    for name in ('bridge-out.log', 'bridge-error.log'):
        trim(data / name)
    # A hidden console, not DETACHED_PROCESS: with no console at all, every ffmpeg the
    # bridge starts for a stream would open its own terminal window on the desktop.
    flags = subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_NO_WINDOW
    with (data / 'bridge-out.log').open('ab') as out, (data / 'bridge-error.log').open('ab') as err:
        out.write(f"--- started by watchdog {time.strftime('%Y-%m-%d %H:%M:%S')}\n".encode())
        out.flush()
        try:
            child = subprocess.Popen([node, 'server.mjs'], cwd=here, stdout=out, stderr=err, stdin=subprocess.DEVNULL,
                                     creationflags=flags | subprocess.CREATE_BREAKAWAY_FROM_JOB)
        except OSError:
            child = subprocess.Popen([node, 'server.mjs'], cwd=here, stdout=out, stderr=err, stdin=subprocess.DEVNULL,
                                     creationflags=flags)
    for _ in range(20):
        time.sleep(1)
        if listening(host, port):
            note(f'bridge was down; started pid {child.pid}, listening on {host}:{port}')
            return
        if child.poll() is not None:
            break
    note(f'bridge was down; start attempt pid {child.pid} not listening (exit {child.poll()}). '
         'Check bridge-error.log; the network may not be up yet, will retry.')


if __name__ == '__main__':
    main()
