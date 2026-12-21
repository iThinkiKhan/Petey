"""Authenticated LAN speech synthesis for Petey's 16 kHz PCM WAV contract."""
import hmac
import io
import math
import os
import re
import struct
import threading
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

MAX_TEXT_BYTES = 768
MAX_WAV_BYTES = 769024
SAMPLE_RATE = 16000


def pcm_wav(native: bytes) -> bytes:
    """Convert Piper's native mono WAV and trim silence before Petey plays it."""
    try:
        with wave.open(io.BytesIO(native), "rb") as source:
            if (source.getnchannels(), source.getsampwidth(), source.getcomptype()) != (1, 2, "NONE"):
                raise ValueError("Piper audio format")
            rate = source.getframerate()
            if not 8000 <= rate <= 48000:
                raise ValueError("Piper sample rate")
            samples = source.readframes(source.getnframes())
    except (EOFError, wave.Error) as error:
        raise ValueError("Piper WAV") from error
    if not samples or len(samples) % 2:
        raise ValueError("Empty speech")
    values = struct.unpack(f"<{len(samples) // 2}h", samples)
    if rate != SAMPLE_RATE:
        # Linear PCM resampling avoids audioop, which Python 3.13 removed.
        count = (len(values) * SAMPLE_RATE + rate - 1) // rate
        converted = []
        for i in range(count):
            at, fraction = divmod(i * rate, SAMPLE_RATE)
            if at + 1 == len(values):
                converted.append(values[at])
            else:
                converted.append((values[at] * (SAMPLE_RATE - fraction) +
                                  values[at + 1] * fraction) // SAMPLE_RATE)
        values = converted
    peak = max(abs(value) for value in values)
    floor = max(300, peak // 500)
    audible = [i for i, value in enumerate(values) if abs(value) > floor]
    if not audible:
        raise ValueError("Silent speech")
    start = max(0, audible[0] - SAMPLE_RATE * 15 // 1000)
    end = min(len(values), audible[-1] + 1 + SAMPLE_RATE * 120 // 1000)
    # Piper's consonant peaks can be near full scale while the words are
    # quiet. Lift the words, then use a fast peak detector with an 80 ms
    # release. This changes gain between syllables instead of flattening each
    # waveform peak, which made Petey's small speaker sound raspy.
    envelope = 0.0
    compressed = []
    for value in values[start:end]:
        boosted = value * 3.6
        envelope = max(abs(boosted), envelope * 0.99922)
        gain = min(1.0, 30000.0 / envelope) if envelope else 1.0
        compressed.append(int(boosted * gain))
    # Raise the body of quieter phonemes without moving the 30,000-sample
    # ceiling. A smooth curve avoids the flat-topped clipping that sounded
    # raspy through the board's small speaker.
    shape = 1.8
    ceiling = 30000.0 / math.tanh(shape)
    compressed = [int(ceiling * math.tanh(shape * value / 30000.0)) for value in compressed]
    samples = struct.pack(f"<{len(compressed)}h", *compressed)
    if len(samples) + 44 > MAX_WAV_BYTES:
        raise ValueError("Speech too long")
    output = io.BytesIO()
    with wave.open(output, "wb") as sink:
        sink.setnchannels(1)
        sink.setsampwidth(2)
        sink.setframerate(SAMPLE_RATE)
        sink.writeframes(samples)
    return output.getvalue()


def make_server(address, voice, token):
    class Server(ThreadingHTTPServer):
        daemon_threads = True
        request_queue_size = 8

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass  # Never log speech text, credentials, or request headers.

        def respond(self, status, body=b"", kind="text/plain"):
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            if body:
                self.wfile.write(body)

        def do_POST(self):
            self.connection.settimeout(6)
            if self.path != "/v1/speak":
                return self.respond(404)
            auth = self.headers.get("Authorization", "")
            if not token or not hmac.compare_digest(auth, "Bearer " + token):
                return self.respond(401)
            if self.headers.get("Content-Type", "").split(";", 1)[0].strip() != "text/plain":
                return self.respond(415)
            length = self.headers.get("Content-Length", "")
            if (self.headers.get("Transfer-Encoding") or not length.isascii() or
                    not length.isdigit() or not 1 <= int(length) <= MAX_TEXT_BYTES):
                return self.respond(413)
            body = self.rfile.read(int(length))
            if len(body) != int(length) or any(c != 10 and (c < 32 or c > 126) for c in body):
                return self.respond(400)
            if not self.server.slot.acquire(blocking=False):
                return self.respond(503)
            try:
                text = body.decode("ascii").replace("\n", " ")
                spoken = re.sub(r"\bSOIT\b", "S. O. I. T.", text)
                spoken = re.sub(r"\bIT\b", "I. T.", spoken)
                native = io.BytesIO()
                with wave.open(native, "wb") as output:
                    self.server.voice.synthesize_wav(spoken, output)
                result = pcm_wav(native.getvalue())
            except ValueError:
                return self.respond(422)
            except Exception:
                return self.respond(503)
            finally:
                self.server.slot.release()
            self.respond(200, result, "audio/wav")

    server = Server(address, Handler)
    server.voice = voice
    server.slot = threading.Lock()
    return server


if __name__ == "__main__":
    from piper import PiperVoice

    model = os.environ["PETEY_TTS_MODEL"]
    token = os.environ["PETEY_TOKEN"]
    voice = PiperVoice.load(model)
    with make_server((os.environ.get("PETEY_TTS_BIND", "0.0.0.0"), 8003), voice, token) as server:
        server.serve_forever()
