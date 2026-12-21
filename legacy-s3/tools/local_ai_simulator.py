"""Bounded, loopback-first Petey/Local AI simulator. No AI, ASR or personal memory.

PETEY_TEST_TOKEN must contain at least 24 characters for HTTP serving.
python tools/local_ai_simulator.py --export evidence/local-ai-fixtures
python tools/local_ai_simulator.py --port 8766
"""
import argparse
import hashlib
import hmac
import json
import os
import secrets
from pathlib import Path
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit, parse_qs
from mock_bridge import valid_wav, tone

SCENARIOS = ('fast', 'slow', 'failed', 'personal', 'audio', 'malformed', 'long', 'stale', 'warning')

def notifications(now):
    return {'notifications': [
        {'id': 'fixture-private', 'source': 'Local AI simulator', 'timestamp': now-45, 'expires': now+300,
         'severity': 'healthy', 'read': False, 'privacy': 'private', 'text': 'PRIVATE TEST SECRET: personal fixture only.'},
        {'id': 'fixture-public', 'source': 'SOIT simulator', 'timestamp': now-30, 'expires': now+300,
         'severity': 'healthy', 'read': False, 'privacy': 'public', 'text': 'Welcome! Explore the project stories.'}]}

def telemetry(scenario, now):
    detail = ['3 / 3 nodes; CPU 24%', '12 / 12 guests running', 'Pool healthy; 62% used', 'WAN reachable',
              'Gateway ready', '8 / 8 services respond', 'Last backup 2 hours ago', 'Ready to help']
    age = 90000 if scenario == 'stale' else 1000
    items = [{'id': i, 'health': 'healthy', 'detail': text, 'age_ms': age, 'observed_at': now-age//1000} for i, text in enumerate(detail)]
    items[0]['percent'] = 24
    items[2]['percent'] = 62
    if scenario == 'warning':
        items[2].update(health='warning', detail='Pool degraded; check mirror')
        items[6].update(health='failed', detail='Backup missed; check job')
    return {'version': 3, 'fixture': True, 'items': items, **notifications(now)}

def response(scenario, request_id):
    text = 'A fast fixture answer. Your desk tools are still ready.'
    if scenario == 'personal':
        text = 'This simulates a private answer for Jim. No real personal memory was accessed.'
    elif scenario == 'long':
        text = ('This is a long simulator answer. Petey owns its UI, local tools and personality. '
                'Local AI supplies semantic content. The dock stays usable while you scroll. ')*4
    result = {'version': 1, 'request_id': request_id, 'kind': 'answer', 'text': text, 'privacy': 'private'}
    if scenario == 'audio':
        result['audio_path'] = '/speech/fixture.wav'
    return result


def pending_response(job_id, request_id):
    return {'version': 1, 'request_id': request_id, 'kind': 'pending', 'privacy': 'private',
            'job_id': job_id, 'retry_after_ms': 1000}

def export_fixtures(directory):
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    for scenario in SCENARIOS:
        (directory/f'{scenario}.json').write_text(json.dumps(response(scenario, 7)), encoding='utf-8')
    for scenario in ('fast', 'stale', 'warning'):
        (directory/f'telemetry-{scenario}.json').write_text(json.dumps(telemetry(scenario, 1789300000)), encoding='utf-8')
    (directory/'malformed.json').write_text('{invalid', encoding='utf-8')
    (directory/'pending.json').write_text(json.dumps(pending_response('0123456789abcdef0123456789abcdef', 7)), encoding='utf-8')

def make_server(address, token, delay=2.0):
    if len(token) < 24:
        raise ValueError('Use PETEY_TEST_TOKEN with at least 24 characters')
    if not 0 <= delay <= 20:
        raise ValueError('Delay must be 0 through 20 seconds')
    slots = threading.BoundedSemaphore(4)
    sound = tone()
    jobs = {}  # Only scenario/ID/timestamps, never input text or recordings.
    job_lock = threading.Lock()

    def prune_jobs(now):
        for key, job in list(jobs.items()):
            if now-job['created'] >= 120 or (now < job['ready'] and now-job['touched'] >= 20):
                del jobs[key]

    class Handler(BaseHTTPRequestHandler):
        protocol_version = 'HTTP/1.0'
        def setup(self):
            super().setup()
            self.connection.settimeout(4)
        def log_message(self, *args):
            pass  # No transcripts, recordings or credentials in logs.
        def reply(self, status, body, kind='application/json'):
            if not isinstance(body, bytes):
                body = json.dumps(body).encode()
            self.send_response(status)
            self.send_header('Content-Type', kind)
            self.send_header('Content-Length', str(len(body)))
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            try:
                self.wfile.write(body)
            except (BrokenPipeError, ConnectionResetError):
                pass
        def authorized(self):
            if not hmac.compare_digest(self.headers.get('Authorization', '').encode(), ('Bearer '+token).encode()):
                self.reply(401, {'error': 'Unauthorized'})
                return False
            return True
        def route(self):
            parts = urlsplit(self.path)
            scenario = parse_qs(parts.query).get('scenario', ['fast'])[0]
            return parts.path, scenario
        def do_GET(self):
            if not self.authorized():
                return
            path, scenario = self.route()
            if path.startswith('/v1/interactions/jobs/'):
                key = path.removeprefix('/v1/interactions/jobs/')
                with job_lock:
                    now = time.monotonic()
                    prune_jobs(now)
                    job = jobs.get(key)
                    if job is not None:
                        job['touched'] = now
                        job = job.copy()
                if job is None:
                    self.reply(404, {'error': 'Interaction expired or unavailable'})
                elif now < job['ready']:
                    self.reply(202, pending_response(key, job['request_id']))
                elif job['scenario'] == 'failed':
                    self.reply(503, {'error': 'Simulated Local AI failure'})
                elif job['scenario'] == 'malformed':
                    self.reply(200, b'{invalid')
                else:
                    self.reply(200, response(job['scenario'], job['request_id']))
            elif path == '/health':
                self.reply(200, {'status': 'fixture', 'version': 1, 'capabilities': ['text.reply', 'audio.wav', 'telemetry.v3', 'notifications.v1']})
            elif path == '/telemetry':
                self.reply(200, telemetry(scenario, int(time.time())))
            elif path == '/notifications':
                self.reply(200, notifications(int(time.time())))
            elif path == '/speech/fixture.wav':
                self.reply(200, sound, 'audio/wav')
            else:
                self.reply(404, {'error': 'Not found'})
        def do_DELETE(self):
            if not self.authorized():
                return
            path, _ = self.route()
            if not path.startswith('/v1/interactions/jobs/'):
                self.reply(404, {'error': 'Not found'})
                return
            with job_lock:
                jobs.pop(path.removeprefix('/v1/interactions/jobs/'), None)
            self.reply(204, b'')
        def do_POST(self):
            if not self.authorized():
                return
            path, scenario = self.route()
            if path not in ('/v1/interactions','/v1/transcribe') or scenario not in SCENARIOS:
                self.reply(404, {'error': 'Unknown endpoint or scenario'})
                return
            if not slots.acquire(blocking=False):
                self.reply(503, {'error': 'Simulator busy'})
                return
            try:
                if self.headers.get('Transfer-Encoding'):
                    self.reply(400, {'error': 'Fixed length required'})
                    return
                try:
                    length = int(self.headers.get('Content-Length', '0'))
                except ValueError:
                    length = 0
                kind = self.headers.get('Content-Type', '')
                limit = 256044 if kind == 'audio/wav' else 1024
                if not 0 < length <= limit:
                    self.reply(413, {'error': 'Request size'})
                    return
                data = self.rfile.read(length)
                if len(data) != length:
                    self.reply(400, {'error': 'Truncated request'})
                    return
                audio_hash = None
                if kind == 'audio/wav':
                    if not valid_wav(data):
                        self.reply(400, {'error': 'Invalid original WAV'})
                        return
                    try:
                        request_id = int(self.headers.get('X-LocalAI-Request-Id', '0'))
                    except ValueError:
                        request_id = 0
                    if not 0 < request_id <= 0xffffffff or self.headers.get('X-LocalAI-Capabilities') != 'text.reply,audio.wav':
                        self.reply(400, {'error': 'Audio request metadata'})
                        return
                    audio_hash = hashlib.sha256(data).hexdigest()
                elif kind == 'application/json':
                    try:
                        request = json.loads(data)
                    except (ValueError, UnicodeError):
                        request = {}
                    if not isinstance(request, dict) or type(request.get('version')) is not int or request['version'] != 1 or type(request.get('request_id')) is not int or not 0 < request['request_id'] <= 0xffffffff or not isinstance(request.get('text'), str) or not 0 < len(request['text']) <= 191 or request.get('capabilities') != 'text.reply':
                        self.reply(400, {'error': 'Interaction schema'})
                        return
                    request_id = request['request_id']
                else:
                    self.reply(415, {'error': 'JSON or original WAV required'})
                    return
                if path == '/v1/transcribe':
                    if not audio_hash:
                        self.reply(415, {'error': 'Original WAV required'})
                    elif scenario == 'failed':
                        self.reply(503, {'error': 'Simulated ASR failure'})
                    elif scenario == 'malformed':
                        self.reply(200, b'{invalid')
                    else:
                        # Explicit fixture, not an acoustic recognizer. It lets
                        # firmware route a LAN transcript before deeper Local AI.
                        phrase='choose two' if scenario == 'personal' else 'set timer five minutes'
                        self.reply(200, {'version':1,'request_id':request_id,'kind':'transcript','text':phrase,'original_sha256':audio_hash})
                    return
                if not audio_hash and 'respond-async' in [p.strip().lower() for p in self.headers.get('Prefer', '').split(',')]:
                    with job_lock:
                        now = time.monotonic()
                        prune_jobs(now)
                        if len(jobs) >= 8:
                            for key, job in list(jobs.items()):
                                if now >= job['ready']:
                                    del jobs[key]
                                    break
                        busy = len(jobs) >= 8 or sum(now < job['ready'] for job in jobs.values()) >= 2
                        if not busy:
                            key = secrets.token_hex(16)
                            jobs[key] = {'request_id': request_id, 'scenario': scenario, 'created': now,
                                         'touched': now, 'ready': now + (delay if scenario == 'slow' else 0)}
                    if busy:
                        self.reply(503, {'error': 'Simulator busy'})
                    else:
                        self.reply(202, pending_response(key, request_id))
                    return
                if scenario == 'slow':
                    time.sleep(delay)
                if scenario == 'failed':
                    self.reply(503, {'error': 'Simulated Local AI failure'})
                elif scenario == 'malformed':
                    self.reply(200, b'{invalid')
                else:
                    result = response(scenario, request_id)
                    if audio_hash:
                        result['original_sha256'] = audio_hash
                    self.reply(200, result)
            finally:
                slots.release()

    server = ThreadingHTTPServer(address, Handler)
    server.daemon_threads = True
    return server

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bind', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=8766)
    parser.add_argument('--delay', type=float, default=2)
    parser.add_argument('--export', type=Path)
    args = parser.parse_args()
    if args.export:
        export_fixtures(args.export)
    else:
        server = make_server((args.bind, args.port), os.environ.get('PETEY_TEST_TOKEN', ''), args.delay)
        print('Local AI simulator ready. Fixture data only. Ctrl+C stops it.', flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            server.server_close()
