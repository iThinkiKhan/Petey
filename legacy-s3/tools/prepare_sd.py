"""Prepare Petey's SD library folder. Does not format a card or copy credentials."""
from pathlib import Path
import argparse
import hashlib
import json
import struct

EXPECTED='e9bff7bdef6bfa66e6077508185fac21f246e2672a37ea469cd414c6e15448cd'

def prepare(output, core):
    source=core/'packages/framework-arduinoespressif32-libs/esp32s3/esp_sr/srmodels.bin'
    data=source.read_bytes()
    if hashlib.sha256(data).hexdigest()!=EXPECTED:
        raise ValueError('Model bundle does not match pinned pioarduino 55.03.311. Do not load it with this lab firmware.')
    library=output/'petey/library'
    library.mkdir(parents=True, exist_ok=True)
    payloads={'srmodels.bin':data,
        'facts.json':(json.dumps({'version':1,'facts':[
            {'question':'what is local mode','answer':'Timers, notes, reminders, Play and local facts run on Petey. A LAN connection adds deeper answers.'},
            {'question':'how do i play','answer':'Open Play. Choose Star counters, Little lights or A tiny garden. Say choose one, choose two, choose three, next, or replay.'},
            {'question':'where are my notes','answer':'Open Desk tools to see notes. With an SD card, notes and reminder state are saved in the Petey state folder.'},
            {'question':'what is soit','answer':'SOIT stands for an IT company.'}
        ]},indent=2)+'\n').encode()}
    for name, content in payloads.items():
        path=library/name
        if path.exists() and path.read_bytes()!=content:
            raise ValueError(f'{path} already contains different data; preserving it.')
        path.write_bytes(content)
    at=4;models=[]
    for _ in range(struct.unpack_from('<I',data)[0]):
        models.append(data[at:at+32].split(b'\0')[0].decode('ascii'))
        files=struct.unpack_from('<I',data,at+32)[0];at+=36+files*40
    manifest={'version':1,'framework':'pioarduino 55.03.311','models':models,'files':{k:hashlib.sha256(v).hexdigest() for k,v in payloads.items()}}
    (library/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(f'SD library ready: {library.resolve()}')
    print('Models: '+', '.join(models))
    print('Copy the petey folder to the SD root. The firmware creates state and cache separately.')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=Path(__file__).resolve().parents[1]/'evidence/sd-ready')
    parser.add_argument('--core',type=Path,default=Path('C:/pio/petey'))
    args=parser.parse_args();prepare(args.output,args.core)
