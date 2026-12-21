"""Send one bounded sample to Petey's LAN recognizer without printing credentials."""
from pathlib import Path
from urllib.request import Request, urlopen
from urllib.error import HTTPError
import json
import re
import sys

root=Path(__file__).resolve().parents[1]
secrets=(root/'include/Secrets.h').read_text(encoding='utf-8')
match=re.search(r'^\s*#define\s+PETEY_BRIDGE_TOKEN\s+"([^"]+)"',secrets,re.M)
if not match:
    raise SystemExit('PETEY_BRIDGE_TOKEN is missing')
recording=Path(sys.argv[1]) if len(sys.argv)>1 else root/'evidence/speech-candidates/piper-lessac-soit.wav'
url='http://192.168.1.23:8002/v1/transcribe'
request=Request(url,recording.read_bytes(),{
    'Authorization':'Bearer '+match.group(1),
    'Content-Type':'audio/wav',
    'X-Petey-Request-Id':'47',
},method='POST')
with urlopen(request,timeout=10) as response:
    result=json.load(response)
assert result['version']==1 and result['request_id']==47 and result['kind']=='transcript' and result['text']
print('PASS: LAN transcript contract:',result['text'])
for label,data,auth,expected in [
    ('invalid WAV',b'RIFF',match.group(1),413),
    ('wrong token',recording.read_bytes(),'incorrect',401),
]:
    candidate=Request(url,data,{
        'Authorization':'Bearer '+auth,
        'Content-Type':'audio/wav',
        'X-Petey-Request-Id':'48',
    },method='POST')
    try:
        urlopen(candidate,timeout=10)
    except HTTPError as error:
        assert error.code==expected,(label,error.code)
        print('PASS:',label,'rejected with HTTP',error.code)
    else:
        raise AssertionError(label+' was accepted')
