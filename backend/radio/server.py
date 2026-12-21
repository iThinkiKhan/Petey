"""LAN receiver for Petey. Samples are relayed live and are never recorded."""

import argparse
import fcntl
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import select
import subprocess
from secrets import compare_digest
from threading import BoundedSemaphore
import time
from urllib.parse import parse_qs, urlsplit
from lease import BackgroundLease


ROOT = Path(__file__).resolve().parent
SERIAL = "00000001"
IQ_RATE = 1024000
FRAME_BYTES = 704
BANDS = {"wfm": (87900, 107900), "nfm": (162400, 162550), "am": (118000, 136975)}


def tuning(query):
    try:
        values = parse_qs(query, strict_parsing=True, max_num_fields=2)
        [khz], [mode] = values["khz"], values["mode"]
        low, high = BANDS[mode]
        if len(khz) != 5 and len(khz) != 6:
            return None
        if not khz.isascii() or not khz.isdecimal() or not low <= int(khz) <= high:
            return None
        return int(khz), mode
    except (KeyError, ValueError):
        return None


class Receiver:
    def __init__(self, args):
        self.runtime = Path(args.runtime)
        self.runtime.mkdir(parents=True, exist_ok=True)
        self.capture_lock = self.runtime / "capture.lock"
        self.rf_lock = Path(args.lock)
        self.device = Path(args.device)
        self.background = BackgroundLease(self.runtime) if getattr(args, "coordinate_background", False) else None
        self.claims = [Path(args.live_claim), Path(args.aircraft_claim)]
        if self.background:
            self.claims.append(Path("/run/radio-maintenance/recovery.claim"))
        self.rtl = args.rtl
        self.demod = args.demod
        self.token = Path(args.token_file).read_bytes().strip()
        if not self.token or len(self.token) > 128:
            raise ValueError("A tower token of 1–128 bytes is required")

    def priority(self):
        return any(claim.exists() for claim in self.claims) or any(self.runtime.glob("priority-*"))

    @staticmethod
    def reap(process):
        if process.poll() is None:
            process.terminate()
        try:
            process.wait(timeout=1.25)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()

    def stream(self, output, khz, mode):
        """Return an error status before streaming, or None once headers were sent."""
        if not self.device.exists():
            return 503
        if self.priority():
            return 409
        try:
            with self.capture_lock.open("a") as capture, self.rf_lock.open("rb") as radio:
                fcntl.flock(capture, fcntl.LOCK_EX | fcntl.LOCK_NB)
                if self.background:
                    self.background.last_use = time.monotonic()
                    if not self.background.reserve():
                        return 202
                fcntl.flock(radio, fcntl.LOCK_EX | fcntl.LOCK_NB)
                if self.priority():
                    return 409
                try:
                    return self.relay(output, khz, mode)
                finally:
                    if self.background:
                        self.background.last_use = time.monotonic()
        except BlockingIOError:
            return 409
        except (OSError, RuntimeError, subprocess.SubprocessError):
            return 503

    def relay(self, output, khz, mode):
        center = khz * 1000 + IQ_RATE // 4
        started = False
        try:
            tuner = subprocess.Popen([self.rtl, "-d", SERIAL, "-f", str(center),
                                      "-s", str(IQ_RATE), "-g", "33.8", "-b", "16384", "-"],
                                     stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)
        except OSError:
            return 503
        try:
            try:
                dsp = subprocess.Popen([self.demod, mode], stdin=tuner.stdout, stdout=subprocess.PIPE)
            finally:
                tuner.stdout.close()
            try:
                deadline = time.monotonic() + 60 * 60 + 10
                last_frame = time.monotonic()
                buffer = bytearray()
                while time.monotonic() < deadline:
                    if self.priority():
                        return None if started else 409
                    if time.monotonic() - last_frame > 2:
                        break
                    if not select.select([dsp.stdout], [], [], .04)[0]:
                        continue
                    received = os.read(dsp.stdout.fileno(), FRAME_BYTES - len(buffer))
                    if not received:
                        break
                    buffer.extend(received)
                    if len(buffer) == FRAME_BYTES:
                        last_frame = time.monotonic()
                        if not started:
                            started = True
                            output.send_response(200)
                            output.send_header("Content-Type", "application/octet-stream")
                            output.send_header("Cache-Control", "no-store")
                            output.end_headers()
                        output.wfile.write(buffer)
                        buffer.clear()
            finally:
                self.reap(dsp)
                dsp.stdout.close()
        except (ConnectionError, TimeoutError, OSError):
            return None if started else 503
        finally:
            self.reap(tuner)
        return None if started else 503


class Handler(BaseHTTPRequestHandler):
    def authorized(self):
        try:
            authorization = self.headers.get("Authorization", "").encode("ascii")
        except UnicodeEncodeError:
            authorization = b""
        return compare_digest(authorization, b"Bearer " + self.server.receiver.token)

    def do_POST(self):
        if not self.authorized():
            self.send_error(401)
            return
        route = urlsplit(self.path)
        background = self.server.receiver.background
        if route.path != "/v1/presence" or not background:
            self.send_error(404)
            return
        try:
            [screen] = parse_qs(route.query, strict_parsing=True, max_num_fields=1)["screen"]
        except (KeyError, ValueError):
            screen = ""
        if screen not in ("none", "radio", "aircraft"):
            self.send_error(400)
            return
        try:
            background.mark(screen)
            if screen != "none":
                background.reserve_for_screen()
        except (OSError, RuntimeError, subprocess.SubprocessError, ValueError):
            self.send_error(503)
            return
        body = b'{"ok":true}\n'
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        receiver = self.server.receiver
        if not self.authorized():
            self.send_error(401)
            return
        route = urlsplit(self.path)
        if route.path == "/health" and not route.query:
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.end_headers()
            self.wfile.write(b"ready\n")
            return
        if route.path != "/v1/listen":
            self.send_error(404)
            return
        target = tuning(route.query)
        if not target:
            self.send_error(400)
            return
        result = receiver.stream(self, *target)
        if result == 202:
            self.send_response(result)
            self.send_header("Content-Length", "0")
            self.end_headers()
        elif result:
            self.send_error(result)

    def log_message(self, fmt, *args):
        # A busy shared receiver can generate frequent retries. Keep the service quiet.
        pass


class Server(ThreadingHTTPServer):
    def __init__(self, address, receiver):
        self.receiver = receiver
        self.slots = BoundedSemaphore(8)
        super().__init__(address, Handler)

    def get_request(self):
        connection, address = super().get_request()
        connection.settimeout(.6)
        return connection, address

    def process_request(self, request, address):
        if not self.slots.acquire(blocking=False):
            self.shutdown_request(request)
            return
        try:
            super().process_request(request, address)
        except BaseException:
            self.slots.release()
            raise

    def process_request_thread(self, request, address):
        try:
            super().process_request_thread(request, address)
        finally:
            self.slots.release()

    def service_actions(self):
        if self.receiver.background:
            try:
                self.receiver.background.service()
            except (OSError, RuntimeError, subprocess.SubprocessError, ValueError) as error:
                print(f"Background receiver restore will retry: {error}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", required=True)
    parser.add_argument("--port", type=int, default=8096)
    parser.add_argument("--token-file", default="/opt/tower-monitor/petey-token")
    parser.add_argument("--rtl", default="/usr/local/bin/rtl_sdr")
    parser.add_argument("--demod", default=str(ROOT / "demod"))
    parser.add_argument("--runtime", default="/run/petey-radio")
    parser.add_argument("--lock", default=f"/run/lock/rtl-sdr-{SERIAL}.lock")
    parser.add_argument("--device", default=f"/dev/radio/rtl-sdr-{SERIAL}")
    parser.add_argument("--live-claim", default="/run/sdr-live.claim")
    parser.add_argument("--aircraft-claim", default="/run/tower-monitor/exclusive")
    parser.add_argument("--coordinate-background", action="store_true")
    args = parser.parse_args()
    with Server((args.bind, args.port), Receiver(args)) as server:
        server.serve_forever()


if __name__ == "__main__":
    main()
