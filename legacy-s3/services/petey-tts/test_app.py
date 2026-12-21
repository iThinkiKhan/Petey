"""Contract checks without loading a real voice or using the network."""
import http.client
import io
import struct
import threading
import unittest
import wave

from app import make_server


class FakeVoice:
    def synthesize_wav(self, text, output):
        self.spoken = text
        output.setnchannels(1)
        output.setsampwidth(2)
        output.setframerate(22050)
        output.writeframes(b"\0\0" * 2205 + b"\x10\x27" * 4410)


class SynthesizerContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.voice = FakeVoice()
        cls.server = make_server(("127.0.0.1", 0), cls.voice, "test-token")
        cls.worker = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.worker.start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.worker.join()

    def call(self, text=b"Hello SOIT IT", token="test-token", content_type="text/plain"):
        connection = http.client.HTTPConnection(*self.server.server_address, timeout=3)
        connection.request("POST", "/v1/speak", body=text, headers={
            "Authorization": "Bearer " + token, "Content-Type": content_type})
        response = connection.getresponse()
        status, body, length = response.status, response.read(), response.getheader("Content-Length")
        connection.close()
        self.assertEqual(len(body), int(length))
        return status, body

    def test_piper_audio_is_trimmed_and_resampled(self):
        status, body = self.call()
        self.assertEqual(status, 200)
        with wave.open(io.BytesIO(body), "rb") as source:
            self.assertEqual((source.getframerate(), source.getnchannels(), source.getsampwidth()), (16000, 1, 2))
            self.assertLess(source.getnframes(), 16000 * 2)
            pcm = struct.unpack(f"<{source.getnframes()}h", source.readframes(source.getnframes()))
            self.assertLessEqual(max(map(abs, pcm)), 30000)
            self.assertGreater(max(map(abs, pcm)), 20000)
        self.assertEqual(self.voice.spoken, "Hello S. O. I. T. I. T.")

    def test_auth_and_input_bounds(self):
        self.assertEqual(self.call(token="wrong")[0], 401)
        self.assertEqual(self.call(content_type="application/json")[0], 415)
        self.assertEqual(self.call(text=b"x" * 769)[0], 413)
        self.assertEqual(self.call(text=b"bad\rtext")[0], 400)
        self.assertEqual(self.call(text=b"first\nsecond")[0], 200)
        self.assertEqual(self.voice.spoken, "first second")

    def test_busy_is_bounded(self):
        self.server.slot.acquire()
        try:
            self.assertEqual(self.call()[0], 503)
        finally:
            self.server.slot.release()


if __name__ == "__main__":
    unittest.main()
