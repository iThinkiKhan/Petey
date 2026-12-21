"""Turn sound effects you picked into Petey's SD card format.

Put WAV files in a folder, each named after the effect it replaces: pop.wav,
cackle.wav, and for more variants cackle-2.wav up to cackle-8.wav. Any sample
rate, 8/16/24/32-bit PCM or 32-bit float, mono or stereo. docs/SOUNDS.md
lists the effects and when each plays.

Each file is mixed to mono, resampled to 16 kHz, trimmed of silence at both
ends, capped at 6 s, levelled to the same loudness as the built-in sounds with
a soft limiter, faded at the ends so it cannot click, and written as 16-bit
PCM to <out>/petey/sfx. Copy that petey folder to the card's root, or pass
--card E:\\ to write straight onto a mounted card. A card set replaces all of
that effect's built-in variants the next time Petey boots.

MP3s are not read: export them as WAV first (Audacity: File > Export > WAV).
"""
from pathlib import Path
import argparse
import math
import re
import struct
import sys
import wave

root = Path(__file__).resolve().parents[1]
RATE, LIMIT_SECONDS, MAX_VARIANTS = 16000, 6.0, 8

def effect_names():
    text = (root / 'include/core/SoundCues.h').read_text(encoding='utf-8')
    block = re.search(r'sfxNames\[\]=\{(.*?)\};', text, re.S).group(1)
    return re.findall(r'"([a-z]+)"', block)

def read_wav(path):
    """Mono float samples and the sample rate, from any common WAV layout."""
    data = path.read_bytes()
    if data[:4] != b'RIFF' or data[8:12] != b'WAVE':
        raise ValueError('not a WAV file')
    at, fmt, pcm = 12, None, None
    while at + 8 <= len(data):
        kind, size = data[at:at + 4], struct.unpack('<I', data[at + 4:at + 8])[0]
        body = data[at + 8:at + 8 + size]
        if kind == b'fmt ':
            tag, channels, rate, _, _, bits = struct.unpack('<HHIIHH', body[:16])
            if tag == 0xFFFE and len(body) >= 26:
                tag = struct.unpack('<H', body[24:26])[0]   # WAVE_FORMAT_EXTENSIBLE sub-format
            fmt = (tag, channels, rate, bits)
        elif kind == b'data':
            pcm = body
        at += 8 + size + (size & 1)
    if not fmt or pcm is None:
        raise ValueError('missing fmt or data chunk')
    tag, channels, rate, bits = fmt
    width = bits // 8
    frames = len(pcm) // (width * channels)
    if tag == 3 and bits == 32:
        values = struct.unpack(f'<{frames * channels}f', pcm[:frames * channels * 4])
    elif tag == 1 and bits in (8, 16, 24, 32):
        if bits == 8:
            values = [(b - 128) / 128 for b in pcm[:frames * channels]]
        elif bits == 16:
            values = [v / 32768 for v in struct.unpack(f'<{frames * channels}h', pcm[:frames * channels * 2])]
        elif bits == 24:
            values = [int.from_bytes(pcm[i:i + 3], 'little', signed=True) / 8388608 for i in range(0, frames * channels * 3, 3)]
        else:
            values = [v / 2147483648 for v in struct.unpack(f'<{frames * channels}i', pcm[:frames * channels * 4])]
    else:
        raise ValueError(f'unsupported WAV encoding (format {tag}, {bits}-bit)')
    mono = [sum(values[i * channels:(i + 1) * channels]) / channels for i in range(frames)]
    return mono, rate

def resample(samples, rate):
    if rate == RATE:
        return samples
    # Average over the step first when shrinking, so high sounds fold away
    # instead of aliasing, then interpolate onto the 16 kHz grid.
    step = rate / RATE
    span = max(1, int(step))
    if span > 1:
        acc, smooth = 0.0, []
        for i, v in enumerate(samples):
            acc += v
            if i >= span:
                acc -= samples[i - span]
            smooth.append(acc / min(i + 1, span))
        samples = smooth
    out, n = [], len(samples)
    for k in range(int(n / step)):
        x = k * step
        i = int(x)
        f = x - i
        out.append(samples[i] * (1 - f) + samples[min(i + 1, n - 1)] * f)
    return out

def finish(samples):
    """Trim, cap, level and fade, the way the firmware treats its own sounds."""
    peak = max((abs(v) for v in samples), default=0)
    if peak < 1e-4:
        raise ValueError('silent')
    gate = max(0.004, peak * 0.02)
    start = next(i for i, v in enumerate(samples) if abs(v) > gate)
    end = len(samples) - next(i for i, v in enumerate(reversed(samples)) if abs(v) > gate)
    samples = samples[max(0, start - RATE // 200):min(len(samples), end + RATE // 20)]
    capped = len(samples) > RATE * LIMIT_SECONDS
    samples = samples[:int(RATE * LIMIT_SECONDS)]
    loud = [v * v for v in samples if abs(v) > peak * 0.02]
    rms = math.sqrt(sum(loud) / len(loud))
    drive = min(0.2 / rms, 1.6 / peak)
    out = []
    fade_in, fade_out = RATE // 333, RATE // (20 if capped else 50)
    for i, v in enumerate(samples):
        y = v * drive
        a = abs(y)
        if a > 0.7:
            u = (a - 0.7) / 0.28
            y = math.copysign(0.7 + 0.28 * u / (1 + u), y)
        if i < fade_in:
            y *= i / fade_in
        if len(samples) - 1 - i < fade_out:
            y *= (len(samples) - 1 - i) / fade_out
        out.append(int(round(y * 0.95 * 32767)))
    return out, capped

def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('source', type=Path, help='folder of WAVs named after effects')
    parser.add_argument('--out', type=Path, default=root / 'dist/sd', help='where to build the petey/sfx folder')
    parser.add_argument('--card', type=Path, help='a mounted SD card root to write to instead')
    args = parser.parse_args()
    names = effect_names()
    target = (args.card or args.out) / 'petey/sfx'
    target.mkdir(parents=True, exist_ok=True)
    pattern = re.compile(r'^(' + '|'.join(names) + r')(?:-([2-8]))?$')
    done, skipped = {}, []
    for path in sorted(args.source.iterdir()):
        if path.suffix.lower() not in ('.wav', '.mp3', '.ogg', '.m4a'):
            continue
        match = pattern.match(path.stem.lower())
        if not match:
            skipped.append(f'{path.name}: not named after an effect ({", ".join(names)}), optionally -2 to -8')
            continue
        if path.suffix.lower() != '.wav':
            skipped.append(f'{path.name}: export it as WAV first')
            continue
        try:
            samples, rate = read_wav(path)
            pcm, capped = finish(resample(samples, rate))
        except (ValueError, struct.error) as problem:
            skipped.append(f'{path.name}: {problem}')
            continue
        out_name = match.group(1) + (f'-{match.group(2)}' if match.group(2) else '') + '.wav'
        with wave.open(str(target / out_name), 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
            w.writeframes(struct.pack(f'<{len(pcm)}h', *pcm))
        done.setdefault(match.group(1), []).append(f'{out_name} {len(pcm) / RATE:.2f}s{" (cut to 6 s)" if capped else ""}')
    for effect in names:
        if effect in done:
            print(f'{effect:9s} ' + ', '.join(done[effect]))
    untouched = [n for n in names if n not in done]
    if untouched:
        print('Built-in sounds stay for: ' + ', '.join(untouched))
    for line in skipped:
        print('Skipped ' + line)
    print(f'Wrote {sum(len(v) for v in done.values())} sounds to {target}')
    if not args.card:
        print('Copy the petey folder inside it to the root of Petey\'s SD card, then restart Petey.')
    return 0 if done else 1

if __name__ == '__main__':
    sys.exit(main())
