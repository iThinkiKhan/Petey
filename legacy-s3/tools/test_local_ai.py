"""Exercise the real simulator HTTP contract; no persistent services or audio files."""
import hashlib
import http.client
import json
import threading
import time
import unittest
from local_ai_simulator import make_server
from mock_bridge import tone

class LocalAiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.token = 'petey-fixture-token-only-123456789'
        cls.server = make_server(('127.0.0.1', 0), cls.token, delay=.1)
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()
    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.thread.join()
    def call(self, path, body=None, headers=None, token=True, method=None):
        c = http.client.HTTPConnection(*self.server.server_address, timeout=4)
        h = {'Authorization': 'Bearer '+self.token} if token else {}
        h.update(headers or {})
        if isinstance(body, dict):
            body = json.dumps(body).encode()
            h['Content-Type'] = 'application/json'
        c.request(method or ('POST' if body is not None else 'GET'), path, body, h)
        r = c.getresponse()
        result = r.status, r.read()
        c.close()
        return result
    def request(self):
        return {'version': 1, 'request_id': 7, 'text': 'fixture question', 'capabilities': 'text.reply'}
    def test_auth(self):
        self.assertEqual(self.call('/health', token=False)[0], 401)
    def test_deferred_wire_and_cancellation(self):
        headers = {'Prefer': 'respond-async'}
        status, data = self.call('/v1/interactions?scenario=slow', self.request(), headers)
        self.assertEqual(status, 202)
        pending = json.loads(data)
        self.assertRegex(pending['job_id'], r'^[0-9a-f]{32}$')
        self.assertEqual(pending['request_id'], 7)
        path = '/v1/interactions/jobs/' + pending['job_id']
        self.assertEqual(self.call(path)[0], 202)
        self.assertEqual(self.call(path, token=False)[0], 401)
        self.assertEqual(self.call(path, token=False, method='DELETE')[0], 401)
        time.sleep(.15)
        status, data = self.call(path)
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(data)['kind'], 'answer')
        self.assertEqual(self.call(path, method='DELETE')[0], 204)
        self.assertEqual(self.call(path)[0], 404)
    def test_cancel_pending_and_repeated_request_id(self):
        paths = []
        try:
            for _ in range(2):
                status, data = self.call('/v1/interactions?scenario=slow', self.request(), {'Prefer': 'respond-async'})
                self.assertEqual(status, 202)
                paths.append('/v1/interactions/jobs/' + json.loads(data)['job_id'])
            self.assertNotEqual(paths[0], paths[1])
            self.assertEqual(self.call(paths[0], method='DELETE')[0], 204)
            time.sleep(.15)
            self.assertEqual(self.call(paths[0])[0], 404)
            self.assertEqual(self.call(paths[1])[0], 200)
        finally:
            for path in paths:
                self.call(path, method='DELETE')
    def test_scenarios(self):
        for scenario in ('fast', 'personal', 'audio', 'long'):
            status, data = self.call('/v1/interactions?scenario='+scenario, self.request())
            self.assertEqual(status, 200)
            self.assertEqual(json.loads(data)['request_id'], 7)
            self.assertLessEqual(len(json.loads(data)['text']), 768)
        self.assertEqual(self.call('/v1/interactions?scenario=failed', self.request())[0], 503)
        self.assertEqual(self.call('/v1/interactions?scenario=malformed', self.request())[1], b'{invalid')
    def test_delay(self):
        at = time.monotonic()
        self.call('/v1/interactions?scenario=slow', self.request())
        self.assertGreaterEqual(time.monotonic()-at, .09)
    def test_audio_keeps_original(self):
        data = tone()
        status, result = self.call('/v1/interactions', data, {'Content-Type': 'audio/wav', 'X-LocalAI-Request-Id': '7', 'X-LocalAI-Capabilities': 'text.reply,audio.wav'})
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(result)['original_sha256'], hashlib.sha256(data).hexdigest())
    def test_bounds(self):
        self.assertEqual(self.call('/v1/interactions', b'x'*1025, {'Content-Type': 'application/json'})[0], 413)
        for value in ([], {}, {'version': True}, {'version': 1, 'request_id': True}, {'version': 1, 'request_id': 2}):
            self.assertEqual(self.call('/v1/interactions', json.dumps(value).encode(), {'Content-Type': 'application/json'})[0], 400)
        self.assertEqual(self.call('/v1/interactions', b'bad', {'Content-Type': 'audio/wav'})[0], 400)
    def test_transcription_before_reasoning(self):
        data=tone()
        headers={'Content-Type':'audio/wav','X-LocalAI-Request-Id':'41','X-LocalAI-Capabilities':'text.reply,audio.wav'}
        status,result=self.call('/v1/transcribe',data,headers)
        result=json.loads(result)
        self.assertEqual(status,200)
        self.assertEqual(result['request_id'],41)
        self.assertEqual(result['kind'],'transcript')
        self.assertEqual(result['text'],'set timer five minutes')
        self.assertNotIn('answer',result)
        self.assertEqual(result['original_sha256'],hashlib.sha256(data).hexdigest())
        self.assertEqual(self.call('/v1/transcribe',self.request())[0],415)
    def test_telemetry_and_privacy(self):
        data = json.loads(self.call('/telemetry?scenario=warning')[1])
        self.assertEqual(len(data['items']), 8)
        self.assertEqual(data['items'][2]['health'], 'warning')
        self.assertEqual({n['privacy'] for n in data['notifications']}, {'public', 'private'})
        stale = json.loads(self.call('/telemetry?scenario=stale')[1])
        self.assertEqual(stale['items'][0]['age_ms'], 90000)

if __name__ == '__main__':
    unittest.main()
