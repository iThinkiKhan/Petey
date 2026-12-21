"""Read simple local C secrets without evaluating code or printing their values."""
from pathlib import Path
import json
import re

def load_config(root=None):
    root=Path(root or Path(__file__).resolve().parents[1])
    macros={}
    visited=set()
    def read(path):
        path=path.resolve()
        if path in visited: return
        visited.add(path)
        for line in path.read_text(encoding='utf-8-sig').splitlines():
            include=re.match(r'\s*#include\s+"([^"]+)"',line)
            if include:
                child=path.parent/include[1]
                if child.exists(): read(child)
            define=re.match(r'\s*#define\s+(\w+)\s+(.+)',line)
            if define: macros[define[1]]=define[2].strip()
    read(root/'include/Secrets.h')
    def resolve(name,depth=0):
        if depth>8: raise ValueError('Configuration alias cycle')
        value=macros.get(name,'""')
        if value.startswith('"'):
            parsed,_=json.JSONDecoder().raw_decode(value)
            if not isinstance(parsed,str): raise ValueError('Configuration value must be text')
            return parsed
        if re.fullmatch(r'\w+',value): return resolve(value,depth+1)
        raise ValueError('Unsupported configuration expression')
    return {name:resolve(name) for name in ['PETEY_DESK_SSID','PETEY_DESK_PASSWORD','PETEY_BRIDGE_TOKEN','PETEY_TRANSCRIBE_URL','PETEY_LOCAL_AI_URL','PETEY_TTS_URL','PETEY_ROOT_CA']}
