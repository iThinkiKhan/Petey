import http.client
import json
import threading
import unittest
from mock_bridge import make_server,tone

class BridgeContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.token='petey-local-contract-test-token'
        cls.server=make_server(('127.0.0.1',0),cls.token)
        cls.worker=threading.Thread(target=cls.server.serve_forever,daemon=True);cls.worker.start()
    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown();cls.server.server_close();cls.worker.join()
    def call(self,path='/voice',body=None,token=None,headers=None,method='POST'):
        conn=http.client.HTTPConnection(*self.server.server_address,timeout=3)
        h={'Authorization':'Bearer '+(token if token is not None else self.token),'Content-Type':'audio/wav','X-Desk-Activation':'tap'}
        h.update(headers or {})
        conn.request(method,path,body if body is not None else tone(),h)
        response=conn.getresponse();status=response.status;data=response.read();length=int(response.getheader('Content-Length'));conn.close()
        self.assertEqual(len(data),length);return status,data
    def test_legacy_request(self):
        status,data=self.call();self.assertEqual(status,200);reply=json.loads(data)
        self.assertEqual(reply['activation'],'reply');self.assertEqual(reply['transcript'],'');self.assertEqual(reply['audio_path'],'/speech/fixture.wav')
    def test_auth(self):self.assertEqual(self.call(token='wrong')[0],401)
    def test_wrong_audio(self):self.assertEqual(self.call(body=b'x'*100)[0],400)
    # Reject on headers before upload. Sending an unread oversize body races a
    # TCP reset on Windows and can hide the correct HTTP 413 response.
    def test_size(self):self.assertEqual(self.call(body=b'',headers={'Content-Length':'256045'})[0],413)
    def test_wake_not_enabled(self):self.assertEqual(self.call(headers={'X-Desk-Activation':'wake'})[0],400)
    def test_chunked_not_enabled(self):self.assertEqual(self.call(headers={'Transfer-Encoding':'chunked'})[0],400)
    def test_tts(self):
        code,data=self.call('/speech/fixture.wav',body=b'',method='GET');self.assertEqual(code,200);self.assertTrue(data.startswith(b'RIFF'))
    def test_health(self):
        code,data=self.call('/health',body=b'',method='GET');self.assertEqual(code,200);self.assertEqual(json.loads(data)['wake_protocol'],0)

if __name__=='__main__':unittest.main(verbosity=2)
