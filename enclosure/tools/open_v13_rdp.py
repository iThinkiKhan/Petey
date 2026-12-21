"""Open V13 explicitly on Jim's existing RDP Xfce desktop, not the xpra display."""
from pathlib import Path
import os,subprocess

pids=subprocess.check_output(['pgrep','-u',str(os.getuid()),'-x','xfce4-session'],text=True).split()
sessions=[]
for pid in pids:
    values=dict(item.split(b'=',1) for item in Path(f'/proc/{pid}/environ').read_bytes().split(b'\0') if b'=' in item)
    display=values.get(b'DISPLAY',b'').decode()
    if display.startswith(':') and display[1:].split('.')[0].isdigit() and 10<=int(display[1:].split('.')[0])<100:
        sessions.append(values)
assert len(sessions)==1,'Expected exactly one existing RDP Xfce session'
environment=os.environ.copy()
for key in (b'DISPLAY',b'XAUTHORITY',b'DBUS_SESSION_BUS_ADDRESS',b'XDG_RUNTIME_DIR'):
    if key in sessions[0]:environment[key.decode()]=sessions[0][key].decode()
model=Path.home()/'3D-Printer/Incoming/Petey_P4_Wide_Groove_20261130/Petey_P4_Wide_Groove_V13.FCStd'
assert model.is_file()
log=Path.home()/'projects/petey-p4-wide-groove-20261130/rdp_open.log'
with log.open('ab') as output:
    child=subprocess.Popen(['/usr/bin/freecad','-u','/tmp/petey_rdp_v13_view.cfg',str(model)],
        env=environment,stdin=subprocess.DEVNULL,stdout=output,stderr=output,start_new_session=True)
print(f'Launched FreeCAD PID {child.pid} on RDP display {environment["DISPLAY"]}: {model.name}')
