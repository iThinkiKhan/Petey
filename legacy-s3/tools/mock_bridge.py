"""Petey bridge contract fixture, without ASR, AI, or external services.

Example: set PETEY_TEST_TOKEN, then python tools/mock_bridge.py --bind LAN_IP
Default bind is loopback. Nothing is installed as a service and audio is not saved.
"""
import argparse
import hmac
import io
import json
import math
import os
import struct
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

def valid_wav(data):
    if not 44 < len(data) <= 256044:
        return False
    try:
        with wave.open(io.BytesIO(data), 'rb') as wav:
            return (wav.getnchannels(), wav.getsampwidth(), wav.getframerate(), wav.getcomptype()) == (1,2,16000,'NONE') and 1600 <= wav.getnframes() <= 128000 and len(wav.readframes(wav.getnframes())) == wav.getnframes()*2
    except (ValueError, wave.Error, EOFError):
        return False

def tone():
    pcm = b''.join(struct.pack('<h', int(2200*math.sin(2*math.pi*660*i/16000)*min(i/100,(6400-i)/400,1))) for i in range(6400))
    target=io.BytesIO()
    with wave.open(target,'wb') as w:
        w.setnchannels(1);w.setsampwidth(2);w.setframerate(16000);w.writeframes(pcm)
    return target.getvalue()

def make_server(address, token, transcript='', audio=True):
    if len(token)<24:
        raise ValueError('Use a test token of at least 24 characters')
    sound=tone()
    class Handler(BaseHTTPRequestHandler):
        protocol_version='HTTP/1.0'
        def setup(self):
            super().setup();self.connection.settimeout(4)
        def log_message(self,*args):
            pass
        def reply(self,status,body,kind='application/json'):
            if not isinstance(body,bytes): body=json.dumps(body).encode()
            self.send_response(status);self.send_header('Content-Type',kind)
            self.send_header('Content-Length',str(len(body)));self.send_header('Cache-Control','no-store');self.end_headers();self.wfile.write(body)
        def authorized(self):
            if not hmac.compare_digest(self.headers.get('Authorization','').encode(),('Bearer '+token).encode()):
                self.reply(401,{'error':'Unauthorized'});return False
            return True
        def do_GET(self):
            if not self.authorized():return
            if self.path=='/health':self.reply(200,{'status':'fixture','petey_protocol':1,'wake_protocol':0})
            elif self.path=='/speech/fixture.wav':self.reply(200,sound,'audio/wav')
            else:self.reply(404,{'error':'Not found'})
        def do_POST(self):
            if not self.authorized():return
            if self.path!='/voice':self.reply(404,{'error':'Not found'});return
            if self.headers.get('Transfer-Encoding') or self.headers.get('Content-Type')!='audio/wav' or self.headers.get('X-Desk-Activation')!='tap':
                self.reply(400,{'error':'Fixed-length tap WAV required'});return
            try:length=int(self.headers.get('Content-Length','0'))
            except ValueError:length=0
            if not 44<length<=256044:self.reply(413,{'error':'Audio size'});return
            data=self.rfile.read(length)
            if len(data)!=length or not valid_wav(data):self.reply(400,{'error':'Invalid WAV'});return
            payload={'activation':'reply','transcript':transcript,'answer':'Petey bridge contract test passed. This is a fixture response, not speech recognition.'}
            if audio:payload['audio_path']='/speech/fixture.wav'
            self.reply(200,payload)
    server=ThreadingHTTPServer(address,Handler);server.daemon_threads=True
    return server

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind',default='127.0.0.1');parser.add_argument('--port',type=int,default=8765)
    parser.add_argument('--transcript',default='',help='Optional device command fixture; no ASR is performed')
    parser.add_argument('--no-audio',action='store_true')
    args=parser.parse_args();server=make_server((args.bind,args.port),os.environ.get('PETEY_TEST_TOKEN',''),args.transcript,not args.no_audio)
    print('Petey contract fixture ready (no ASR/AI). Ctrl+C stops it.',flush=True)
    try:server.serve_forever()
    except KeyboardInterrupt:pass
    finally:server.server_close()
