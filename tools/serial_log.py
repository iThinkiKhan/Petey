"""Read Petey's serial log without resetting the board.

    .venv\\Scripts\\python.exe tools\\serial_log.py COM17 40 boot.log

DTR and RTS are held low before the port opens, so the CH343 bridge does not
pulse the P4's reset or boot pins. Prints the log and optionally saves it.
"""
import sys
import time

import serial

port = sys.argv[1] if len(sys.argv) > 1 else 'COM17'
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 30
out = sys.argv[3] if len(sys.argv) > 3 else None

link = serial.Serial()
link.port = port
link.baudrate = 115200
link.timeout = 0.25
link.dtr = False
link.rts = False
link.open()
chunks = []
deadline = time.time() + seconds
try:
    while time.time() < deadline:
        data = link.read(4096)
        if data:
            chunks.append(data)
finally:
    link.close()
text = b''.join(chunks).decode('utf-8', 'replace')
if out:
    with open(out, 'w', encoding='utf-8', newline='') as handle:
        handle.write(text)
sys.stdout.write(text)
sys.stdout.write(f'\n[bytes] {sum(len(c) for c in chunks)}\n')
