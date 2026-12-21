# Petey LAN voice synthesizer

This isolated Piper service implements Petey's `POST /v1/speak` contract. It
shares AI host's existing `PETEY_TOKEN`, takes at most 768 printable ASCII
bytes (plus line feeds, which become spaces), and returns a fixed-length
16 kHz mono PCM WAV. Requests and answers are not logged. The model stays
loaded between requests. Only one synthesis
runs at a time, keeping CPU use bounded alongside speech recognition and Local AI.
The 16 kHz output trims leading silence and limits brief peaks so the words
remain audible without driving Petey's codec into digital clipping.

On AI host, use Python 3.13 and an approved Piper voice model. The
`en_US-lessac-medium.onnx` model and its `.onnx.json` sidecar belong together.
For example, after copying this directory to `/opt/petey-tts`:

```sh
python3 -m venv /opt/petey-tts/venv
/opt/petey-tts/venv/bin/pip install -r /opt/petey-tts/requirements.txt
mkdir -p /opt/petey-tts/models
cd /opt/petey-tts/models
../venv/bin/python -m piper.download_voices en_US-lessac-medium
chown -R localai:localai /opt/petey-tts
cp /opt/petey-tts/petey-tts.service /etc/systemd/system/
systemctl daemon-reload
systemctl enable --now petey-tts
```

Allow AI host TCP 8003 only from the trusted LAN. Before configuring Petey,
exercise the endpoint with the shared token and check that the returned WAV
is audible. Set `PETEY_TTS_URL` in Petey's ignored `include/Secrets.h` to
`http://192.168.1.23:8003/v1/speak`, rebuild, and upload. Petey tries its SD
phrase library first, so these requests are for dynamic answers and replies.

The service resamples to 16 kHz without optional audio libraries.
`python -m unittest -v test_app.py` checks the HTTP and WAV
contract with a synthetic voice without downloading a model.
