# Petey LAN transcription

An isolated FastAPI service on AI host. It receives Petey's bounded 16 kHz WAV,
uses faster-whisper `small.en` on CPU, and returns the existing `version: 1`
transcript contract. It uses AI host's `PETEY_TOKEN` from
`/etc/local_ai/local_ai.env`. Recordings and transcripts are not saved or logged.

Its systemd unit and application are kept here; deployment lives at
`/opt/petey-asr`. Petey points `PETEY_TRANSCRIBE_URL` to
`http://192.168.1.23:8002/v1/transcribe`. Local AI's text and desktop services
remain separate processes on ports 8000 and 8001.
