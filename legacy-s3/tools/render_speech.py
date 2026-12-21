"""Render Petey's spoken answers to the SD phrase library.

Petey speaks an answer by looking for a WAV named after the answer text. This
tool finds the answers the firmware can produce, renders each one, and writes
them under the name the firmware will look for. Nothing here runs on the board
and nothing here is a background service: it is provisioning, run once per
change to the answer set.

The default synthesizer is the one already installed on Windows (SAPI, through
System.Speech), so this needs nothing fetched. Piper is accepted instead for a
better voice.

    python tools/render_speech.py --list
    python tools/render_speech.py
    python tools/render_speech.py --voice "Microsoft Zira Desktop"
    python tools/render_speech.py --piper C:/piper/piper.exe --model en_US-amy-medium.onnx

Copy the resulting petey folder to the SD root, next to library/facts.json.
"""
from pathlib import Path
import argparse
import audioop
import io
import json
import re
import struct
import subprocess
import sys
import tempfile
import wave
import zlib

ROOT = Path(__file__).resolve().parents[1]
# Every answer the firmware can speak comes from one of these. Sources that
# build an answer from live values (a calculation, a timer count, a Play score)
# cannot be pre-rendered and are reported rather than skipped silently.
SOURCES = ['include/core/Experience.h', 'include/core/InteractionPipeline.h']
CALL = 'localAnswer(m,'
STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')
SAMPLE_RATE = 16000
READABLE_LIMIT = 40  # petey::speech::readableLimit


def slug_text(text):
    """Mirror of petey::speech::slugText in include/core/SpeechLibrary.h."""
    out = []
    separator = False
    for ch in text:
        c = chr(ord(ch) + 32) if 'A' <= ch <= 'Z' else ch
        if ('a' <= c <= 'z') or ('0' <= c <= '9'):
            if separator and out:
                out.append('-')
            separator = False
            out.append(c)
        else:
            separator = len(out) > 0
    return ''.join(out)


def file_name(text):
    """Mirror of petey::speech::fileName. Must agree byte for byte."""
    normalized = slug_text(text)
    if not normalized:
        return None
    keep = normalized[:READABLE_LIMIT].rstrip('-')
    if not keep:
        return None
    return f'{keep}-{zlib.crc32(normalized.encode("ascii")):08x}.wav'


def unescape(literal):
    """C string escapes the extractor may meet. Answers are printable ASCII."""
    return literal.encode('ascii').decode('unicode_escape')


def argument(text, start):
    """The argument text of the call beginning at `start`, parens balanced.

    A regex stopping at the first ')' truncates every answer chosen by a
    ternary over a function result, which is most of the interesting ones.
    """
    depth, at, quoted = 0, start, False
    while at < len(text):
        ch = text[at]
        if quoted:
            if ch == '\\':
                at += 1
            elif ch == '"':
                quoted = False
        elif ch == '"':
            quoted = True
        elif ch == '(':
            depth += 1
        elif ch == ')':
            depth -= 1
            if not depth:
                return text[start + 1:at]
        at += 1
    raise SystemExit(f'Unbalanced {CALL} near offset {start}.')


def collect(root):
    """Answers with a fixed text, and the call sites that have no fixed text."""
    phrases, dynamic = {}, []
    for name in SOURCES:
        text = (root / name).read_text(encoding='utf-8')
        at = text.find(CALL)
        while at >= 0:
            # Every literal an answer can select is renderable, whether it is
            # the whole argument or one arm of a choice made at runtime.
            # argument() starts at the '(' and returns "m,<answer>".
            body = argument(text, at + CALL.index('(')).split(',', 1)[1]
            for literal in STRING.finditer(body):
                phrases.setdefault(unescape(literal.group(1)), []).append(name)
            # A site is only unrenderable if some answer it can produce is not
            # one of those literals. Choosing between two literals at runtime
            # is fully covered; reading a value out of the model is not.
            reduced = STRING.sub('@', body).replace(' ', '')
            if not (reduced == '@' or re.fullmatch(r'[^?:]+\?@:@', reduced)):
                dynamic.append(f'{name}: localAnswer(m,{body.strip()})')
            at = text.find(CALL, at + len(CALL))
    # Fixed data the router reads out verbatim through those dynamic calls.
    projects = (root / 'include/core/Projects.h').read_text(encoding='utf-8')
    for row in re.finditer(r'\{"[^"]*","[^"]*","([^"]*)","[^"]*"\}', projects):
        phrases.setdefault(row.group(1), []).append('include/core/Projects.h')
    facts = root / 'evidence/sd-ready/petey/library/facts.json'
    if facts.exists():
        for fact in json.loads(facts.read_text(encoding='utf-8')).get('facts', []):
            if fact.get('answer'):
                phrases.setdefault(fact['answer'], []).append('library/facts.json')
    return phrases, dynamic


def render_sapi(jobs, voice, rate):
    """One PowerShell process for the whole set; starting SAPI is the slow part."""
    manifest = [{'path': str(path), 'text': text} for text, path in jobs]
    with tempfile.NamedTemporaryFile('w', suffix='.json', delete=False,
                                     encoding='utf-8') as handle:
        json.dump(manifest, handle)
        listing = handle.name
    script = f'''
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Speech
$jobs = Get-Content -LiteralPath {json.dumps(listing)} -Raw | ConvertFrom-Json
$synth = New-Object System.Speech.Synthesis.SpeechSynthesizer
$voice = {json.dumps(voice or '')}
if ($voice) {{ $synth.SelectVoice($voice) }}
$synth.Rate = {int(rate)}
$format = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(
    {SAMPLE_RATE},
    [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen,
    [System.Speech.AudioFormat.AudioChannel]::Mono)
$name = $synth.Voice.Name
foreach ($job in $jobs) {{
    $synth.SetOutputToWaveFile($job.path, $format)
    $synth.Speak($job.text)
}}
$synth.SetOutputToNull()
$synth.Dispose()
Write-Output ("SAPI voice " + $name)
'''
    try:
        done = subprocess.run(['powershell', '-NoProfile', '-NonInteractive',
                               '-Command', script], capture_output=True, text=True)
        if done.returncode:
            raise SystemExit(f'SAPI rendering failed:\n{done.stderr.strip()}')
        return done.stdout.strip()
    finally:
        Path(listing).unlink(missing_ok=True)


def render_piper(jobs, piper, model):
    try:
        from piper import PiperVoice
    except ModuleNotFoundError:
        voice=None
    else:
        voice=PiperVoice.load(str(model))
    for text, path in jobs:
        # Piper writes the voice's native sample rate (usually 22,050 Hz).
        # Petey's WAV reader accepts only 16 kHz mono PCM, so convert after
        # synthesis rather than passing an unsupported CLI sample-rate flag.
        spoken=re.sub(r'\bSOIT\b','S. O. I. T.',text)
        spoken=re.sub(r'\bIT\b','I. T.',spoken)
        native=io.BytesIO()
        if voice:
            with wave.open(native,'wb') as output:
                voice.synthesize_wav(spoken,output)
        else:
            with tempfile.TemporaryDirectory() as scratch:
                temp=Path(scratch)/'native.wav'
                done = subprocess.run([str(piper), '--model', str(model),
                                       '--output_file', str(temp)],
                                      input=spoken, capture_output=True, text=True)
                if done.returncode:
                    raise SystemExit(f'Piper failed on {text!r}:\n{done.stderr.strip()}')
                native.write(temp.read_bytes())
        native.seek(0)
        with wave.open(native,'rb') as source:
            if source.getnchannels()!=1 or source.getsampwidth()!=2:
                raise SystemExit(f'Piper wrote unsupported audio for {text!r}')
            pcm=source.readframes(source.getnframes())
            rate=source.getframerate()
        if rate!=SAMPLE_RATE:
            pcm,_=audioop.ratecv(pcm,2,1,rate,SAMPLE_RATE,None)
        with wave.open(str(path),'wb') as sink:
            sink.setnchannels(1);sink.setsampwidth(2)
            sink.setframerate(SAMPLE_RATE);sink.writeframes(pcm)
    return f'piper {Path(model).name}'


def trim(path, lead_ms=15, tail_ms=120):
    """Cut the synthesizer's own silence off both ends.

    Measured on SAPI: about 130 ms of silence before the first syllable and
    800 ms after the last. The leading silence is latency on every spoken
    answer, and the trailing silence is dead air Petey appears to be thinking
    in. The board queues its own silence after playback, so the recording does
    not need a tail to keep from being clipped.

    Returns the seconds removed, or None if the file held no audible audio.
    """
    with wave.open(str(path), 'rb') as source:
        rate, frames = source.getframerate(), source.getnframes()
        samples = list(struct.unpack(f'<{frames}h', source.readframes(frames)))
    if not frames:
        return None
    peak = max(abs(v) for v in samples)
    if not peak:
        return None
    # Relative, so a quiet voice is not trimmed to nothing and a loud one is
    # not left with a run of low-level noise in front of it.
    floor = max(300, peak // 500)
    first = next((i for i, v in enumerate(samples) if abs(v) > floor), None)
    if first is None:
        return None
    last = frames - next(i for i, v in enumerate(reversed(samples)) if abs(v) > floor)
    start = max(0, first - rate * lead_ms // 1000)
    end = min(frames, last + rate * tail_ms // 1000)
    kept = samples[start:end]
    # A cut mid-waveform clicks. Two milliseconds is inaudible and enough.
    fade = max(1, rate * 2 // 1000)
    for i in range(min(fade, len(kept))):
        kept[i] = int(kept[i] * i / fade)
        kept[-1 - i] = int(kept[-1 - i] * i / fade)
    with wave.open(str(path), 'wb') as sink:
        sink.setnchannels(1)
        sink.setsampwidth(2)
        sink.setframerate(rate)
        sink.writeframes(struct.pack(f'<{len(kept)}h', *kept))
    return (frames - len(kept)) / rate


def verify(path):
    """The firmware's own RIFF rules, from petey::wav::parse.

    A file that fails these is silent on the board with no way to tell it from
    a missing one, so it never reaches the card.
    """
    data = path.read_bytes()
    n = len(data)
    if n < 44 or data[:4] != b'RIFF' or data[8:12] != b'WAVE':
        return 'not a RIFF WAVE file'
    if struct.unpack_from('<I', data, 4)[0] != n - 8:
        return 'RIFF size does not match the file length'
    at, seen_format, pcm = 12, False, None
    while at + 8 <= n:
        chunk = data[at:at + 4]
        size = struct.unpack_from('<I', data, at + 4)[0]
        body = at + 8
        if size > n - body:
            return 'a chunk runs past the end of the file'
        if chunk == b'fmt ':
            if seen_format or size < 16:
                return 'duplicate or short fmt chunk'
            tag, channels, rate, byte_rate, align, bits = struct.unpack_from(
                '<HHIIHH', data, body)
            if (tag, channels, rate, byte_rate, align, bits) != (
                    1, 1, SAMPLE_RATE, SAMPLE_RATE * 2, 2, 16):
                return (f'{rate} Hz / {channels} channel / {bits} bit, '
                        f'not {SAMPLE_RATE} Hz mono 16-bit PCM')
            seen_format = True
        elif chunk == b'data':
            if pcm is not None or not size or size & 1:
                return 'missing, duplicate or odd-length data chunk'
            pcm = size
        if (size & 1) and body + size >= n:
            return 'a padding byte is missing at the end of the file'
        at = body + size + (size & 1)
        if at == n:
            break
    if at != n:
        return 'trailing bytes after the last chunk'
    if not seen_format or pcm is None:
        return 'no fmt or no data chunk'
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--output', type=Path,
                        default=ROOT / 'evidence/sd-ready/petey/library/speech')
    parser.add_argument('--voice', help='installed SAPI voice name')
    parser.add_argument('--rate', type=int, default=0,
                        help='SAPI speaking rate, -10 to 10')
    parser.add_argument('--piper', type=Path, help='use piper instead of SAPI')
    parser.add_argument('--model', type=Path, help='piper .onnx voice')
    parser.add_argument('--list', action='store_true',
                        help='print the answer set and its file names, render nothing')
    parser.add_argument('--force', action='store_true',
                        help='re-render phrases that already have a recording')
    parser.add_argument('--keep-silence', action='store_true',
                        help='leave the synthesizer leading/trailing silence in place')
    args = parser.parse_args()
    if args.piper and not args.model:
        raise SystemExit('--piper needs --model pointing at a .onnx voice.')
    if not args.piper and sys.platform != 'win32':
        raise SystemExit('SAPI is Windows only; pass --piper and --model here.')

    phrases, dynamic = collect(ROOT)
    names = {}
    for phrase in sorted(phrases):
        name = file_name(phrase)
        if not name:
            raise SystemExit(f'No usable file name for {phrase!r}.')
        if name in names:
            raise SystemExit(f'Name collision: {phrase!r} and {names[name]!r} '
                             f'both want {name}. Reword one answer.')
        names[name] = phrase

    if args.list:
        for name in sorted(names):
            print(f'{name}  <-  {names[name]}')
        print(f'\n{len(names)} fixed answers.')
        if dynamic:
            print(f'{len(dynamic)} call sites answer with a value rather than a '
                  f'literal. The project descriptions and facts.json answers in '
                  f'this tree are rendered above; anything else these produce is '
                  f'spoken only by a configured PETEY_TTS_URL:')
            for site in sorted(set(dynamic)):
                print(f'  {site}')
        return

    args.output.mkdir(parents=True, exist_ok=True)
    jobs = [(names[name], args.output / name) for name in sorted(names)
            if args.force or not (args.output / name).exists()]
    skipped = len(names) - len(jobs)
    if jobs:
        detail = (render_piper(jobs, args.piper, args.model) if args.piper
                  else render_sapi(jobs, args.voice, args.rate))
        print(f'Rendered {len(jobs)} phrases with {detail}.')
        if not args.keep_silence:
            removed = 0.0
            for text, path in jobs:
                cut = trim(path) if path.exists() else None
                if cut is None:
                    print(f'SILENT {text!r}: no audible audio was produced.',
                          file=sys.stderr)
                else:
                    removed += cut
            print(f'Trimmed {removed:.1f}s of synthesizer silence off the ends.')
        print('Re-run with --voice / --rate (or --piper) and --force to change how '
              'Petey sounds; the file names do not depend on the voice.')
    if skipped:
        print(f'Kept {skipped} existing recordings. Use --force to replace them.')

    bad = 0
    for name in sorted(names):
        path = args.output / name
        reason = 'was not written' if not path.exists() else verify(path)
        if reason:
            bad += 1
            print(f'REJECTED {name}: {reason}', file=sys.stderr)
            path.unlink(missing_ok=True)

    index = [f'# Petey spoken answers. {SAMPLE_RATE} Hz mono 16-bit PCM WAV.',
             '# <file>\t<the answer text the firmware derives it from>']
    total = 0
    for name in sorted(names):
        if (args.output / name).exists():
            index.append(f'{name}\t{names[name]}')
            total += (args.output / name).stat().st_size
    (args.output / 'index.txt').write_text('\n'.join(index) + '\n', encoding='utf-8')

    print(f'Phrase library ready: {args.output.resolve()}')
    print(f'{len(names) - bad} recordings, {total / 1024:.0f} KiB.')
    if dynamic:
        print(f'{len(set(dynamic))} call sites answer with a value rather than a '
              f'literal; text not rendered here needs PETEY_TTS_URL to be '
              f'spoken, and reaches the screen either way. Run --list to see them.')
    if bad:
        raise SystemExit(f'{bad} recordings were rejected and removed.')


if __name__ == '__main__':
    main()
