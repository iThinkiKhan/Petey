"""Prime the local model and report a short WAV transcription with timing."""
import sys
import time
from faster_whisper import WhisperModel

started=time.monotonic()
model=WhisperModel(sys.argv[2] if len(sys.argv)>2 else "small.en",device="cpu",compute_type="int8",cpu_threads=4,
                   download_root="/opt/petey-asr/models")
loaded=time.monotonic()
segments,_=model.transcribe(sys.argv[1],language="en",beam_size=1,
                             condition_on_previous_text=False,vad_filter=False)
transcript=" ".join(segment.text.strip() for segment in segments)
print(f"load={loaded-started:.2f}s infer={time.monotonic()-loaded:.2f}s transcript={transcript!r}")
