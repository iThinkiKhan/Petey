# Captured protocol fixtures

`interaction.json` and `telemetry.json` came from the September 14 deployed AI host
service. `deferred-pending.json` and `deferred-answer.json` came from the September
15 local ASGI adapter talking to the real inference router. The latter do not
demonstrate deployment to CT 108. All prompts used for these captures were synthetic
test questions; no personal database or credentials are included.

The native firmware checks consume these files to validate the same parser used on
the ESP32. Original timings and scope are recorded in `evidence/async-local-ai/`.
