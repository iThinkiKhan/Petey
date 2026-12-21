# Deferred Local AI text replies — 2026-09-15

**AI host deployed; firmware rebuilt and USB-flashed with hash verification.**
Jim completed the server rollout, all 26 server tests, real deferred inference,
polling and deletion checks. SSH now works. The current session independently
confirmed authenticated health with `deferred_replies: true` and matching live/local
hashes for `main.py`, `inference.py` and `petey.py`.

The configured firmware rebuilt without source changes, passed all 247 native
checks and 17 simulator/bridge tests, and was flashed successfully over COM34.
Its 2,267,792-byte image exactly matches the September 15 hash below. The board
rejoined Wi-Fi at `192.168.1.176` and received live telemetry. Current evidence is
in `evidence/deferred-device-20260915/`; earlier OTA evidence remains intact in
`evidence/async-local-ai/`. Intermittent I2C errors remain recorded and unresolved.

## Behaviour and protocol

Petey still runs known commands locally. Unknown text sends the existing V1 JSON
to the configured `/v1/interactions` endpoint with `Prefer: respond-async`. A service
that ignores this preference can return the existing HTTP 200 answer; its original
15-second acceptance deadline remains in effect.

The new adapter returns HTTP 202 immediately after validation/capacity checks:

```json
{"version":1,"request_id":7,"kind":"pending","privacy":"private","job_id":"0123456789abcdef0123456789abcdef","retry_after_ms":1000}
```

Acknowledgements have exactly these six fields, a fixed Content-Length and at most
512 bytes. The firmware requires a matching request ID, a 32-character lowercase
hex job ID, and an integer poll delay from 500–5,000 ms. IDs are random per submission;
reusing a request ID after a reboot cannot collide with another job.

Petey polls `GET /v1/interactions/jobs/{job_id}` with its existing bearer token.
It derives this URL from its configured interaction endpoint, removing any query
and trailing slash; it never accepts a remote URL or follows redirects. Polls return
202 while pending, the existing bounded 200 answer when finished, 503 on failure,
or 404 after retirement/expiry. Each pending response must retain the same job ID.

A timely acknowledgement extends acceptance to **120 seconds from the original
request**, without resetting the clock on subsequent polls. Petey displays
“Local AI is working. Your local tools are still ready.” Its worker stops polling
after 110 seconds and retains finite connection/read timeouts. UI work remains
outside the HTTP worker. Local text supersession, explicit cancellation, and Badge
Mode invalidate the generation; stale pending messages and answers are rejected.
Ordinary navigation, timer/stopwatch and display controls keep the pending request
alive. Completion leaves the selected page and running timers intact. Entering
Play starts its separate local conversation and cancels remote work. A local
validation error that supplies its own answer also supersedes the remote request.

`DELETE` on the same job URL returns 204 and retires the job. Petey attempts this
after cancellation, failure, timeout, and successful receipt. If the request is
lost, the server's lease and expiry provide cleanup. A lost initial acknowledgement
is not retried automatically, so it cannot duplicate inference work.

## Server bounds and limits

- At most **two active inference calls**, shared by synchronous and deferred clients.
- At most **eight resident jobs**. When full, the oldest completed job may be
  retired; active jobs are never evicted to admit another request.
- Inference has a **100-second total deadline**. A deep-model attempt gets at most
  half that budget, with the remainder available for the existing fast fallback.
  Synchronous callers keep their six-second model / 6.5-second adapter budget.
- A pending job without a poll for **20 seconds** loses its lease. Backend work is
  cancelled even if no further HTTP request arrives. A late poll cannot revive it.
- Jobs/results expire after **120 seconds**, including when no client returns.
  Cancellation also releases capacity if it happened before the task first ran.
- Shutdown cancels jobs through the router lifespan. Jobs and answers are in memory
  only; responses use `Cache-Control: no-store`. This requires the existing **single
  Uvicorn worker**; multiple processes would need shared job storage and admission.

Cancellation stops Local AI's awaiting task and closes its HTTP request. Whether a
model already loading/generating on the compute router stops immediately depends
on that router. This change does not add model unloading or resource controls.
No ASR, TTS, personal-memory retrieval, tool execution, or extra health collectors
are added. `/health` now includes `deferred_replies: true` alongside `text.reply`.

## Earlier implementation verification

Evidence is in `evidence/async-local-ai/`:

- The **local adapter against the real `192.168.1.87:8080` compute router** returned
  202 in **0.015 s**, then a real 200 answer after **24.297 s / 24 polls**. Cleanup
  returned 204. This demonstrates a reply beyond the old deadline; it does not
  establish cold-load timing or prove deployment to CT 108. The fixed probe prompt
  contained no personal data. `live-compute-local-adapter.json` records the result.
- 26 service tests cover legacy compatibility, shared admission, authentication,
  cancellation races, lease renewal/expiry, absolute timeouts, bounded retention,
  repeated request IDs, shutdown and private error handling.
- 247 native C++/LVGL checks cover the actual protocol parsers, wraparound-safe
  acceptance deadlines, local supersession and Badge privacy. Captured pending and
  answer bodies from the real-compute probe pass the firmware parser.
- 17 simulator/bridge HTTP tests pass. The loopback simulator also supports the
  deferred preference, poll/cancel routes and `scenario=slow`; it remains a fixture.
- Configured ESP32-S3 firmware builds. The earlier OTA installed the image;
  the follow-through above independently rebuilt and USB-flashed it.

The existing 42 screenshot baselines and an additional pending-state render are
checked separately: all 42 baseline images match, and the new pending screen was
visually reviewed. Serial `local_ai_diag` now includes deferred status and elapsed
time without logging prompts, answers, job IDs or credentials.

The final configured application is 2,267,792 bytes; SHA256
`a928528e3f097fa4b83c582cb05209400c757b5255f29cdeea35e77acfed550a`.
`local-ai-service-stage.tar.gz` contains only application source, service tests, README
and a source manifest. It includes expected previous hashes for comparison before
deployment; it contains no server environment or credentials.

## Physical verification follow-through

The initial deep-model request received a deferred acknowledgement and continued
polling for approximately 100 seconds before the server returned 503. Petey
reported `Local AI unavailable`, kept its main loop and telemetry running, and sent
DELETE. A read-only router observation near the deadline showed the fast fallback
model loading; after the timeout it was loaded. This is a captured inference
availability limitation, not a successful long answer. No model/router settings
were changed. See `device-tests.txt`, `device-results.json` and
`router-after-timeout.json` in the current evidence directory.

A subsequent short request completed on the physical firmware in 13.125 seconds
with 254 answer bytes. The device accepted the deferred acknowledgement, polled,
and accepted the correlated reply. These serial commands enter the actual
firmware's text router and HTTP worker; they do not establish touchscreen typing
or visually verified screen content.

The longer follow-up **completed in 70.797 seconds with 342 answer bytes**.
The last pending diagnostic was at 69,282 ms. AI host independently recorded
66 pending GETs, then GET 200 and DELETE 204 from Petey's IP. This establishes
successful physical-device deferred inference beyond the old 15-second deadline.
See `long-tests.txt`, `long-results.json` and `server-device-http.txt`.

The same physical run verified three pending-request transitions, each followed
by twelve diagnostic samples over approximately 17 seconds:

- `calculate 12 * 8` replaced the remote turn with a stable two-byte local reply.
- Explicit `cancel` returned to local-ready state with no answer.
- Badge Mode removed the private answer, stopped deferred work, and suppressed
  a new private text request. The board was then returned to Desk Mode.

No stale reply replaced these states. `fast-tests.txt` and `fast-results.json`
retain the state and generation observations. Exact calculator output and Badge
screen rendering are covered by host checks; serial diagnostics expose lengths
and states only.

AI host recorded DELETE 204 for all six device jobs: the timed-out request,
both successful replies, calculator supersession, cancellation and Badge entry.
Follow-up GETs returned 404 for all six. Job IDs are replaced with stable labels
in retained HTTP evidence. A workstation request without `Prefer` also returned
a real synchronous HTTP 200 answer in 3.235 seconds; this verifies live server
compatibility, while the unchanged firmware's direct-200 parser/path is covered
by code review and host tests. It is not a physical test against a legacy server.

Current firmware source and configuration were left unchanged. Existing service
settings, authentication, deployment backups and earlier evidence were retained.
The final board state is Desk Mode with the last successful reply and live
telemetry; no deferred test job remains active.

Physical touch/Type and timer controls during inference still require a person
at the device. Host tests cover timer/navigation preservation and leaving the
selected page and timers intact on completion. Keep that distinction when
reporting validation. The previous [deployment and recovery report](AI_HOST.md)
retains the September 14 baseline and backup details.
