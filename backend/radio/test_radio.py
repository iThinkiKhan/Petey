"""Check receiver arbitration and demodulation using generated analog RF."""
from array import array
from concurrent.futures import ThreadPoolExecutor
import fcntl
import http.client
import math
from pathlib import Path
import subprocess
import tempfile
import time
from types import SimpleNamespace
import unittest
from unittest.mock import call, patch

from lease import BackgroundLease, UNITS, read_screen, restore
from server import FRAME_BYTES, IQ_RATE, Receiver, Server, tuning

DEMOD = Path(__file__).resolve().with_name("demod")


def iq(mode, milliseconds=100):
    data = bytearray()
    phase = 0.0
    for i in range(IQ_RATE * milliseconds // 1000):
        tone = math.sin(2 * math.pi * 1000 * i / IQ_RATE)
        gain = .65 + .22 * tone if mode == "am" else .65
        deviation = 20000 if mode == "wfm" else 2500
        phase += 2 * math.pi * (deviation * tone if mode != "am" else 0) / IQ_RATE
        real = round(127.5 + 100 * gain * math.cos(phase - (i % 4) * math.pi / 2))
        imag = round(127.5 + 100 * gain * math.sin(phase - (i % 4) * math.pi / 2))
        data.extend((real, imag))
    return data


class RadioTests(unittest.TestCase):
    def test_screen_takes_priority_and_holds_after_leaving(self):
        with tempfile.TemporaryDirectory() as tmp:
            runtime = Path(tmp)
            lease = BackgroundLease(runtime)
            active = dict.fromkeys(UNITS, "active")
            stopped = dict.fromkeys(UNITS, "inactive")
            with patch("lease.priority", return_value=False) as priority, patch("lease.systemctl") as control, \
                 patch("lease.collectors", return_value=active) as read, patch("lease.time.monotonic", return_value=1000) as clock:
                lease.mark("radio")
                lease.reserve_for_screen()
                control.assert_called_once_with("stop", "--no-block", *UNITS)
                self.assertTrue(lease.record.exists())
                read.return_value = {UNITS[0]: "inactive", UNITS[1]: "deactivating"}
                self.assertFalse(lease.reserve())
                read.return_value = stopped
                self.assertTrue(lease.reserve())
                clock.return_value = 1020
                lease.mark("aircraft")
                self.assertEqual(read_screen(runtime)["screen"], "aircraft")
                clock.return_value = 1040
                lease.mark("none")
                clock.return_value = 1500
                lease.mark("none")
                self.assertEqual(read_screen(runtime)["resume_at"], 1640)
                clock.return_value = 1639.9
                restore(runtime)  # Also called by systemd when Petey's server restarts.
                self.assertTrue(lease.record.exists())
                clock.return_value = 1640
                priority.return_value = True
                lease.service()
                self.assertTrue(lease.record.exists())
                priority.return_value = False
                lease.service()
                self.assertEqual(control.call_args_list[-2:], [call("start", unit, timeout=12) for unit in reversed(UNITS)])
                self.assertFalse(lease.record.exists())

    def test_reopening_resets_cooldown_and_missing_leave_expires(self):
        with tempfile.TemporaryDirectory() as tmp:
            runtime = Path(tmp)
            lease = BackgroundLease(runtime)
            with patch("lease.priority", return_value=False), patch("lease.systemctl") as control, \
                 patch("lease.collectors", return_value=dict.fromkeys(UNITS, "inactive")), \
                 patch("lease.time.monotonic", return_value=1000) as clock:
                lease.record.write_text('["sdr-decode.service"]')
                lease.mark("radio")
                clock.return_value = 1100
                lease.mark("none")
                clock.return_value = 1699
                lease.mark("radio")
                clock.return_value = 1700
                lease.service()
                self.assertTrue(lease.record.exists())
                clock.return_value = 2298.9
                lease.service()
                control.assert_not_called()
                clock.return_value = 2299
                lease.service()
                control.assert_called_once_with("start", UNITS[0], timeout=12)

    def test_legacy_retry_outlasts_four_second_disconnect(self):
        with tempfile.TemporaryDirectory() as tmp:
            lease = BackgroundLease(Path(tmp))
            with patch("lease.priority", return_value=False), patch("lease.systemctl") as control, \
                 patch("lease.time.monotonic", return_value=1004.5) as clock:
                lease.record.write_text('["sdr-decode.service"]')
                lease.last_use = 1000
                lease.service()
                control.assert_not_called()
                clock.return_value = 1012
                lease.service()
                control.assert_called_once_with("start", UNITS[0], timeout=12)

    def test_failed_collector_retries_after_the_other_starts(self):
        with tempfile.TemporaryDirectory() as tmp:
            lease = BackgroundLease(Path(tmp))
            with patch("lease.priority", return_value=False), patch("lease.systemctl") as control, \
                 patch("lease.time.monotonic", return_value=1000) as clock:
                lease.record.write_text('["sdr-decode.service", "sdr-baseline.service"]')
                control.side_effect = [OSError("baseline preflight failed"), None, None]
                lease.service()
                self.assertEqual(control.call_args_list, [call("start", unit, timeout=12) for unit in reversed(UNITS)])
                clock.return_value = 1001
                lease.service()
                self.assertEqual(control.call_count, 2)
                clock.return_value = 1150
                lease.service()
                control.assert_called_with("start", UNITS[1], timeout=12)
                self.assertFalse(lease.record.exists())

    def test_tuning(self):
        self.assertEqual(tuning("khz=98700&mode=wfm"), (98700, "wfm"))
        self.assertEqual(tuning("khz=162550&mode=nfm"), (162550, "nfm"))
        self.assertEqual(tuning("khz=118025&mode=am"), (118025, "am"))
        for invalid in ("khz=98700&mode=am", "khz=162550&mode=usb", "khz=98700&khz=98500&mode=wfm",
                        "khz=98700&mode=wfm&extra=1", "khz=98.7&mode=wfm", "khz=-98700&mode=wfm"):
            self.assertIsNone(tuning(invalid))

    def test_sound_and_spectrum(self):
        for mode in ("wfm", "nfm", "am"):
            with self.subTest(mode=mode):
                out = subprocess.run([DEMOD, mode], input=iq(mode), capture_output=True, check=True).stdout
                self.assertEqual(len(out), FRAME_BYTES * 5)
                last = out[-FRAME_BYTES:]
                self.assertGreater(last[32], 200)
                self.assertLess(last[0], last[32])
                pcm = array("h", last[64:])
                tone = abs(sum(point * complex(math.cos(i * math.pi / 8), math.sin(i * math.pi / 8))
                               for i, point in enumerate(pcm)))
                self.assertGreater(max(pcm) - min(pcm), 2000)
                self.assertGreater(tone / sum(map(abs, pcm)), .7)

    def test_authenticated_stream_and_priority_yield(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for key in ("lock", "device"):
                (root / key).touch()
            (root / "token").write_text("fixture")
            (root / "iq").write_bytes(iq("wfm", 200))
            rtl = root / "rtl"
            rtl.write_text(f"#!/usr/bin/env python3\nimport os\nimport time\n"
                           f"data=open({str(root / 'iq')!r},'rb').read()\n"
                           "while True:\n os.write(1,data); time.sleep(.1)\n")
            rtl.chmod(0o700)
            options = SimpleNamespace(runtime=root, lock=root / "lock", device=root / "device", live_claim=root / "live",
                                      aircraft_claim=root / "aircraft", rtl=str(rtl), demod=str(DEMOD), token_file=root / "token")
            with Server(("127.0.0.1", 0), Receiver(options)) as server:
                with ThreadPoolExecutor(1) as executor:
                    running = executor.submit(server.serve_forever)
                    try:
                        address, port = server.server_address

                        def start(authorized=True):
                            handle = http.client.HTTPConnection(address, port, timeout=4)
                            headers = {"Authorization": "Bearer fixture"} if authorized else {}
                            handle.request("GET", "/v1/listen?khz=98700&mode=wfm", headers=headers)
                            return handle, handle.getresponse()

                        handle, reply = start(False)
                        self.assertEqual(reply.status, 401);handle.close()
                        with (root / "lock").open("a") as background:
                            fcntl.flock(background, fcntl.LOCK_EX | fcntl.LOCK_NB)
                            handle, reply = start()
                            self.assertEqual(reply.status, 409);handle.close()
                        handle, reply = start()
                        self.assertEqual(reply.status, 200)
                        self.assertEqual(len(reply.read(FRAME_BYTES)), FRAME_BYTES)
                        (root / "priority-fixture").touch()
                        with (root / "capture.lock").open("a") as priority:
                            deadline = time.monotonic() + 4
                            while True:
                                try:
                                    fcntl.flock(priority, fcntl.LOCK_EX | fcntl.LOCK_NB)
                                    break
                                except BlockingIOError:
                                    self.assertLess(time.monotonic(), deadline)
                                    time.sleep(.025)
                        handle.close()
                        handle, reply = start()
                        self.assertEqual(reply.status, 409);handle.close()
                        (root / "priority-fixture").unlink()
                        (root / "device").unlink()
                        handle, reply = start()
                        self.assertEqual(reply.status, 503);handle.close()
                    finally:
                        server.shutdown()
                        running.result()


if __name__ == "__main__":
    unittest.main()
