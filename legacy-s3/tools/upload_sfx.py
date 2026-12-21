"""Send curated WAV effects to Petey's mounted SD card over USB serial.

Example: python tools/upload_sfx.py --port COM34
Requires pyserial, which is included in the PlatformIO Python environment.
"""
from __future__ import annotations

import argparse
import base64
from pathlib import Path
import sys
import time
import wave
import zlib

import serial


ROOT = Path(__file__).resolve().parents[1]
DEFAULT = ROOT / "assets/sfx"
CHUNK = 120  # 160 base64 characters plus command fit the firmware's 192-char line.


def answer(port: serial.Serial, prefix: str, timeout: float = 12) -> str:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        line = port.readline().decode("utf-8", "replace").strip()
        if line.startswith("FX ERROR"):
            raise RuntimeError(line)
        if line.startswith(prefix):
            return line
    raise TimeoutError(f"No {prefix!r} reply from Petey")


def send(port: serial.Serial, line: str) -> None:
    port.write(line.encode("ascii") + b"\n")
    port.flush()


def validate(path: Path) -> bytes:
    with wave.open(str(path), "rb") as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate(), wav.getcomptype()) != (1, 2, 16000, "NONE"):
            raise ValueError(f"{path.name}: expected 16 kHz mono PCM16 WAV")
    data = path.read_bytes()
    if len(data) < 44 or len(data) > 44 + 16000 * 2 * 6:
        raise ValueError(f"{path.name}: exceeds Petey's six-second file limit")
    return data


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Petey's USB serial port, e.g. COM34")
    parser.add_argument("--source", type=Path, default=DEFAULT)
    args = parser.parse_args()
    files = sorted(args.source.glob("*.wav"))
    if not files:
        parser.error(f"No WAVs in {args.source}")
    payloads = [(path, validate(path)) for path in files]
    with serial.Serial(args.port, 115200, timeout=0.25, write_timeout=10) as port:
        time.sleep(0.5)
        port.reset_input_buffer()
        for path, data in payloads:
            checksum = zlib.crc32(data)
            send(port, f"fxbegin {path.stem} {len(data)} {checksum:08x}")
            answer(port, "FX READY")
            for at in range(0, len(data), CHUNK):
                encoded = base64.b64encode(data[at:at+CHUNK]).decode("ascii")
                send(port, f"fxchunk {encoded}")
                reported = answer(port, "FX NEXT")
                expected = min(at + CHUNK, len(data))
                if reported != f"FX NEXT {expected}":
                    raise RuntimeError(f"{path.name}: unexpected progress reply: {reported}")
            send(port, "fxend")
            answer(port, "FX OK")
            print(f"Installed {path.name} ({len(data)} bytes, CRC32 {checksum:08x})", flush=True)
        send(port, "fxreload")
        answer(port, "FX reload requested")
        deadline = time.monotonic() + 20
        while time.monotonic() < deadline:
            line = port.readline().decode("utf-8", "replace").strip()
            if line.startswith("SFX:") and "sounds loaded from the card" in line:
                print(line)
                break
        else:
            raise TimeoutError("Transfer passed, but Petey did not report loading the new clips")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, TimeoutError, ValueError) as problem:
        print(f"SFX upload stopped: {problem}", file=sys.stderr)
        sys.exit(1)
