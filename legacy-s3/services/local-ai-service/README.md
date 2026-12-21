# Local AI service / Petey adapter

The reviewed copy of the local AI host application that answers Petey's text
requests. Homelab and project-note readers are not part of this public copy.

This is the reviewed copy of the real AI host application, first inspected on
2026-09-14. It is independent of the simulator. `app/main.py` is the existing
Local AI entry point, including its database health route. The integration changes
are in `app/petey.py` and `app/inference.py`.

The local source now includes [deferred replies](../../docs/LOCAL_AI_DEFERRED.md).
That extension is tested and built, with rollout to AI host/Petey still pending.

Deployment, boundaries, measured results, rollback and remaining work:
[`docs/AI_HOST.md`](../../docs/AI_HOST.md).

Run from this directory using an environment containing FastAPI, Pydantic and
httpx (verified on AI host with 0.141.1, 2.13.5 and 0.28.1 respectively):

```sh
/opt/local_ai/venv/bin/python -m unittest discover -s tests -v
```

The tests provide fallback environment values and never call a live model or
database. Application startup additionally uses the existing psycopg package and
`/etc/local_ai/local_ai.env`. Do not copy that environment file into this directory.

The adapter assumes the existing single Uvicorn worker. Its two-inference limit
is per process; multiple workers would multiply it. No new dependencies were
installed on AI host for this integration.
