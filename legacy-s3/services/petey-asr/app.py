"""Small, private LAN speech-to-text bridge for Petey's existing WAV contract."""
import asyncio
import hmac
import io
import os
import wave
from contextlib import asynccontextmanager

from fastapi import FastAPI, Header, HTTPException, Request

MAX_WAV_BYTES = 256044  # Eight seconds, mono PCM16 at 16 kHz, plus RIFF header.


def create_app(model_factory=None):
    @asynccontextmanager
    async def lifespan(app):
        if model_factory is None:
            from faster_whisper import WhisperModel
            app.state.model = WhisperModel(
                os.environ.get("PETEY_ASR_MODEL", "small.en"),
                device="cpu", compute_type="int8", cpu_threads=4,
                download_root=os.environ.get("PETEY_ASR_MODEL_DIR", "/opt/petey-asr/models"),
            )
        else:
            app.state.model = model_factory()
        yield

    app = FastAPI(title="Petey LAN transcription", lifespan=lifespan)
    app.state.slot = asyncio.Semaphore(1)

    @app.post("/v1/transcribe")
    async def transcribe(request: Request, authorization: str | None = Header(default=None)):
        token = os.environ.get("PETEY_TOKEN", "")
        if not token or not authorization or not hmac.compare_digest(authorization, "Bearer " + token):
            raise HTTPException(401, "Unauthorized")
        if request.headers.get("content-type", "").split(";", 1)[0].strip() != "audio/wav":
            raise HTTPException(415, "PCM WAV required")
        size = request.headers.get("content-length", "")
        if request.headers.get("transfer-encoding") or not size.isascii() or not size.isdigit():
            raise HTTPException(400, "Fixed Content-Length required")
        if not 44 <= int(size) <= MAX_WAV_BYTES:
            raise HTTPException(413, "Recording size")
        identifier = request.headers.get("x-petey-request-id", "")
        if not identifier.isascii() or not identifier.isdigit() or not 0 < int(identifier) <= 0xFFFFFFFF:
            raise HTTPException(400, "Request ID")
        body = await request.body()
        if len(body) != int(size):
            raise HTTPException(400, "Truncated recording")
        try:
            with wave.open(io.BytesIO(body), "rb") as source:
                if (source.getnchannels(), source.getsampwidth(), source.getframerate(), source.getcomptype()) != (1, 2, 16000, "NONE"):
                    raise ValueError("Audio format")
                if not 1600 <= source.getnframes() <= 128000:
                    raise ValueError("Audio duration")
        except (EOFError, wave.Error, ValueError):
            raise HTTPException(422, "Invalid recording") from None

        if app.state.slot.locked():
            raise HTTPException(503, "Recognizer busy")
        async with app.state.slot:
            def recognize():
                segments, _ = app.state.model.transcribe(
                    io.BytesIO(body), language="en", beam_size=1,
                    condition_on_previous_text=False, vad_filter=False,
                )
                return " ".join(segment.text.strip() for segment in segments).strip()

            text = await asyncio.to_thread(recognize)
        # Petey accepts only short printable text and applies its own private
        # command router. Never echo the recording or transcript in logs.
        if not text or len(text) >= 192 or any(ord(c) < 32 or ord(c) > 126 for c in text):
            raise HTTPException(422, "No short English transcript")
        return {"version": 1, "request_id": int(identifier),
                "kind": "transcript", "text": text}

    return app


app = create_app()
