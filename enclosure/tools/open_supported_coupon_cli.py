"""Launch a view copy of V14 on the existing RDP display, preserving recovery files."""
from pathlib import Path
import os,subprocess,tempfile,shutil,sys
base=Path.home()/'projects/petey-case-current'
if '--status' in sys.argv:
    runtime=Path((base/'latest_rdp_runtime.txt').read_text()).resolve()
    assert runtime.parent==base.resolve()
    for name in ('ready.json','error.txt'):
        if (runtime/name).is_file():print((runtime/name).read_text())
    if not (runtime/'ready.json').is_file():print('VIEWER_STARTING',runtime)
    raise SystemExit(0)
model=base/'Petey_P4_Supported_Groove_V14.FCStd'
assert model.is_file()
pids=subprocess.check_output(['pgrep','-u',str(os.getuid()),'-x','xfce4-session'],text=True).split()
sessions=[]
for pid in pids:
    values=dict(item.split(b'=',1) for item in Path(f'/proc/{pid}/environ').read_bytes().split(b'\0') if b'=' in item)
    display=values.get(b'DISPLAY',b'').decode()
    if display.startswith(':') and display[1:].split('.')[0].isdigit() and 10<=int(display[1:].split('.')[0])<100:
        sessions.append(values)
assert len(sessions)==1,'Expected one RDP Xfce session'
environment=os.environ.copy()
for key in (b'DISPLAY',b'XAUTHORITY',b'DBUS_SESSION_BUS_ADDRESS',b'XDG_RUNTIME_DIR'):
    if key in sessions[0]:environment[key.decode()]=sessions[0][key].decode()
runtime=Path(tempfile.mkdtemp(prefix='rdp_view_',dir=base))
temporary=runtime/'tmp';temporary.mkdir()
for key in ('TMPDIR','TEMP','TMP'):environment[key]=str(temporary)
# FreeCAD's recovery finder uses UserCachePath, which FREECAD_USER_TEMP
# isolates as well as AppTempPath. TMPDIR alone leaves the shared cache in use.
environment['FREECAD_USER_TEMP']=str(temporary)
copy=runtime/'Petey_V14_Motion_Review.FCStd';shutil.copy2(model,copy)
environment['PETEY_REVIEW_MODEL']=str(copy)
environment['PETEY_REVIEW_RUNTIME']=str(runtime)
with (runtime/'viewer.log').open('ab') as output:
    process=subprocess.Popen(['/usr/bin/freecad','-u',str(runtime/'viewer.cfg'),str(base/'source/tools/review_supported_coupon_cli.py')],
        env=environment,stdin=subprocess.DEVNULL,stdout=output,stderr=output,start_new_session=True)
(base/'latest_rdp_runtime.txt').write_text(str(runtime))
print(f'Opened V14 review PID {process.pid} on {environment["DISPLAY"]}; runtime={runtime}')
