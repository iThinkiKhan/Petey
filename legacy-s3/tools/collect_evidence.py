"""Capture final build/test metadata and produce unconfigured firmware artifacts."""
from pathlib import Path
import hashlib
import json
import re
import shutil
from datetime import datetime, timezone

root=Path(__file__).resolve().parents[1]
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
build=(root/'build.log').read_text(encoding='utf-8',errors='replace')
host=(root/'host-check.log').read_text(encoding='utf-8',errors='replace')
bridge=(root/'bridge-check.log').read_text(encoding='utf-8',errors='replace')
if '[SUCCESS]' not in build or re.search(r'RESULT \d+ passed / 0 failed',host) is None or '\nOK' not in bridge:
    raise SystemExit('Require successful final firmware, host, and bridge checks before collecting evidence.')
# Keep distributable artifacts unconfigured. Never copy a build with a real Secrets.h.
if (root/'include/Secrets.h').exists():
    raise SystemExit('Configured firmware may contain credentials; omit distribution copies.')
dist=root/'dist';dist.mkdir(exist_ok=True)
artifacts={}
for source,target in [('firmware.bin','petey.bin'),('firmware.factory.bin','petey.factory.bin')]:
    src=root/'.pio/build/petey'/source
    shutil.copyfile(src,dist/target)
    artifacts[target]={'bytes':src.stat().st_size,'sha256':digest(src)}
owned=[p for folder in ['src','include'] for p in (root/folder).rglob('*') if p.is_file()]
owned += [root/'platformio.ini',root/'partitions.csv']
source_hash=hashlib.sha256()
for p in sorted(owned):
    source_hash.update(p.relative_to(root).as_posix().encode()+b'\0'+p.read_bytes())
manifest={
    'recorded_utc':datetime.now(timezone.utc).isoformat(),
    'board':'Waveshare ESP32-S3-Touch-LCD-3.5B',
    'waveshare_commit':'840daf2df7cb6b1f023fafc435371016e66f2ae0',
    'platform':'pioarduino 55.03.311 / Arduino 3.3.11',
    'application_source_sha256':source_hash.hexdigest(),
    'linked_ram_bytes':int(re.search(r'RAM:.*used (\d+) bytes',build).group(1)),
    'application_flash_bytes':int(re.search(r'Flash:.*used (\d+) bytes',build).group(1)),
    'host_checks':int(re.search(r'RESULT (\d+) passed',host).group(1)),
    'bridge_checks':int(re.search(r'Ran (\d+) tests',bridge).group(1)),
    'qr_url':'https://example.com',
    'physical_board_tested':False,
    'configured_credentials':False,
    'artifacts':artifacts,
}
evidence=root/'evidence'
(evidence/'build-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
for source,target in [('build.log','firmware-build.txt'),('host-check.log','host-checks.txt'),('bridge-check.log','bridge-checks.txt')]:
    shutil.copyfile(root/source,evidence/target)
print(json.dumps(manifest,indent=2))
