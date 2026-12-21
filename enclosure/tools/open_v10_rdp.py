"""Open the approved native handoff on Jim's existing RDP X display."""
import os
from pathlib import Path
import subprocess

session_pid = subprocess.check_output(['pgrep', '-u', str(os.getuid()), '-x', 'xfce4-session'], text=True).split()
sessions = []
for pid in session_pid:
    environment = dict(item.split(b'=', 1) for item in Path(f'/proc/{pid}/environ').read_bytes().split(b'\0') if b'=' in item)
    if environment.get(b'DISPLAY', b'').decode().split('.')[0] == ':10':
        sessions.append(environment)
assert len(sessions) == 1, 'Expected exactly one existing RDP desktop on display :10'
environment = os.environ.copy()
for key in (b'DISPLAY', b'XAUTHORITY', b'DBUS_SESSION_BUS_ADDRESS', b'XDG_RUNTIME_DIR'):
    if key in sessions[0]:
        environment[key.decode()] = sessions[0][key].decode()
model = Path.home() / '3D-Printer/Incoming/Petey_P4_Button_Mount_20261125/Petey_P4_Rear_Load_Buttons.FCStd'
assert model.is_file()
log = Path.home() / 'projects/petey-p4-button-mount-20261125/open_v10_rdp.log'
with log.open('ab') as output:
    process = subprocess.Popen(['/usr/bin/freecad', str(model)], env=environment,
                               stdin=subprocess.DEVNULL, stdout=output, stderr=output,
                               start_new_session=True)
print(f'Opened FreeCAD PID {process.pid} on {environment["DISPLAY"]}: {model}')
