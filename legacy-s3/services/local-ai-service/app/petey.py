import asyncio
import hmac
import json
import os
import time
import unicodedata
import secrets
from contextlib import asynccontextmanager
from dataclasses import dataclass

from fastapi import APIRouter, Header, HTTPException, Request
from fastapi.responses import JSONResponse, Response
from pydantic import BaseModel, ConfigDict, Field, ValidationError, field_validator

from app.inference import call_model
from app.read_only_policy import safe_answer

PETEY_TOKEN = os.environ["PETEY_TOKEN"]
INFERENCE_SECONDS = 6.5  # Petey's HTTP read timeout is eight seconds.
MAX_REQUEST_BYTES = 1024
MAX_ACTIVE = 2
active = 0
ASYNC_SECONDS = 100.0
JOB_TTL = 120.0
JOB_LEASE = 20.0
MAX_JOBS = 8


@dataclass
class Job:
    request_id: int
    touched: float
    task: asyncio.Task | None = None
    expiry: asyncio.TimerHandle | None = None
    result: dict | None = None
    failed: bool = False


jobs: dict[str, Job] = {}


def forget_job(job_id: str):
    job = jobs.pop(job_id, None)
    if job:
        if job.expiry:
            job.expiry.cancel()
        if job.task:
            job.task.cancel()
        job.result = None


@asynccontextmanager
async def lifespan(_):
    yield
    tasks = [job.task for job in jobs.values() if job.task]
    for job_id in list(jobs):
        forget_job(job_id)
    await asyncio.gather(*tasks, return_exceptions=True)


router = APIRouter(lifespan=lifespan)


def answer_result(request_id: int, answer: str) -> dict:
    result = {"version": 1, "request_id": request_id, "kind": "answer",
              "text": display_answer(answer), "privacy": "private"}
    assert len(json.dumps(result).encode("ascii")) <= 2048
    return result


async def run_job(job: Job, text: str):
    # The poll lease cancels abandoned work even when no further HTTP arrives.
    work = asyncio.create_task(call_model(text, budget=ASYNC_SECONDS))
    del text
    deadline = asyncio.get_running_loop().time() + ASYNC_SECONDS
    try:
        while True:
            now = asyncio.get_running_loop().time()
            remaining = min(deadline - now, job.touched + JOB_LEASE - now)
            if remaining <= 0:
                raise asyncio.TimeoutError
            done, _ = await asyncio.wait({work}, timeout=min(1.0, remaining))
            if done:
                return answer_result(job.request_id, work.result())
    finally:
        if not work.done():
            work.cancel()
        await asyncio.gather(work, return_exceptions=True)


def start_job(message):
    global active
    if len(jobs) >= MAX_JOBS:
        # Completed replies are a bounded cache; active work is never evicted.
        for job_id, job in list(jobs.items()):
            if job.task is None:
                forget_job(job_id)
                break
    if len(jobs) >= MAX_JOBS:
        raise HTTPException(503, "Local AI is busy; try again shortly")
    job_id = secrets.token_hex(16)
    job = Job(message.request_id, asyncio.get_running_loop().time())
    jobs[job_id] = job
    active += 1
    job.task = asyncio.create_task(run_job(job, message.text))
    job.expiry = asyncio.get_running_loop().call_later(JOB_TTL, forget_job, job_id)

    def finished(task):
        global active
        # A callback also runs if cancellation preceded the coroutine's first turn.
        active -= 1
        job.task = None
        try:
            result = task.result()
            if jobs.get(job_id) is job:
                job.result = result
        except (Exception, asyncio.CancelledError):
            job.failed = True

    job.task.add_done_callback(finished)
    return pending_result(job_id, job)


def pending_result(job_id: str, job: Job):
    return JSONResponse(status_code=202, content={
        "version": 1, "request_id": job.request_id, "kind": "pending",
        "privacy": "private", "job_id": job_id, "retry_after_ms": 1000,
    }, headers={"Cache-Control": "no-store"})


def require_petey(authorization: str | None):
    expected = f"Bearer {PETEY_TOKEN}"

    if not PETEY_TOKEN or authorization is None or not hmac.compare_digest(
        authorization.encode(),
        expected.encode(),
    ):
        raise HTTPException(status_code=401, detail="Unauthorized")


class InteractionRequest(BaseModel):
    model_config = ConfigDict(strict=True, extra="forbid")
    version: int
    request_id: int = Field(gt=0, le=0xFFFFFFFF)
    text: str = Field(min_length=1, max_length=191)
    capabilities: str

    @field_validator("text")
    @classmethod
    def display_text(cls, value: str) -> str:
        if not value.strip() or any(ord(c) < 32 or ord(c) > 126 for c in value):
            raise ValueError("Printable ASCII text required")
        return value


def display_answer(answer: str) -> str:
    """Translate typography for the existing firmware font and byte contract."""
    if not isinstance(answer, str):
        raise ValueError("Missing model answer")
    answer = safe_answer(answer)
    answer = answer.translate(str.maketrans({
        "\u2018": "'", "\u2019": "'", "\u201c": '"', "\u201d": '"',
        "\u2013": "-", "\u2014": "-", "\u2026": "...", "\u2022": "-",
        "\r": "", "\t": " ",
    }))
    answer = unicodedata.normalize("NFKD", answer).encode("ascii", "ignore").decode()
    answer = "".join(c for c in answer if c == "\n" or 32 <= ord(c) <= 126).strip()
    answer = safe_answer(answer)
    if not answer:
        raise ValueError("Model supplied no displayable answer")
    if len(answer) > 768:
        answer = answer[:765].rstrip() + "..."
    return answer


async def read_interaction(request: Request) -> InteractionRequest:
    if request.headers.get("content-type", "").split(";")[0].strip() != "application/json":
        raise HTTPException(415, "Text JSON supported; audio recognition is not configured")
    length = request.headers.get("content-length", "")
    if request.headers.get("transfer-encoding") or not length.isascii() or not length.isdigit():
        raise HTTPException(400, "Fixed Content-Length required")
    if not 0 < int(length) <= MAX_REQUEST_BYTES:
        raise HTTPException(413, "Request size")
    body = bytearray()
    async for chunk in request.stream():
        body.extend(chunk)
        if len(body) > MAX_REQUEST_BYTES:
            raise HTTPException(413, "Request size")
    if len(body) != int(length):
        raise HTTPException(400, "Truncated request")
    try:
        return InteractionRequest.model_validate_json(body)
    except ValidationError:
        # Do not reflect private text through Pydantic's default error detail.
        raise HTTPException(400, "Interaction schema") from None


@router.get("/health")
async def petey_health(authorization: str | None = Header(default=None)):
    require_petey(authorization)

    return {
        "status": "ready",
        "service": "local-ai-service",
        "version": 1,
        "deferred_replies": True,
        "capabilities": [
            "text.reply",
        ],
    }


@router.post("/v1/interactions")
async def interaction(
    request: Request,
    authorization: str | None = Header(default=None),
):
    require_petey(authorization)
    started = asyncio.get_running_loop().time()
    try:
        message = await asyncio.wait_for(read_interaction(request), timeout=2.0)
    except asyncio.TimeoutError:
        raise HTTPException(408, "Request body timeout") from None

    if message.version != 1:
        raise HTTPException(status_code=400, detail="Unsupported version")

    if message.capabilities != "text.reply":
        raise HTTPException(status_code=400, detail="Unsupported capabilities")

    global active
    if active >= MAX_ACTIVE:
        raise HTTPException(503, "Local AI is busy; try again shortly")
    if "respond-async" in [p.strip().lower() for p in request.headers.get("prefer", "").split(",")]:
        return start_job(message)
    active += 1
    try:
        remaining = max(.001, INFERENCE_SECONDS - (asyncio.get_running_loop().time() - started))
        answer = display_answer(await asyncio.wait_for(call_model(message.text), timeout=remaining))
    except Exception:
        raise HTTPException(status_code=503, detail="Local AI inference unavailable; local tools remain ready") from None
    finally:
        active -= 1

    return JSONResponse(answer_result(message.request_id, answer), headers={"Cache-Control": "no-store"})


@router.get("/v1/interactions/jobs/{job_id}")
async def poll_job(job_id: str, authorization: str | None = Header(default=None)):
    require_petey(authorization)
    job = jobs.get(job_id)
    if job is None:
        raise HTTPException(404, "Interaction expired or unavailable")
    now = asyncio.get_running_loop().time()
    if job.task and now - job.touched >= JOB_LEASE:
        forget_job(job_id)
        raise HTTPException(404, "Interaction expired or unavailable")
    job.touched = now
    if job.failed:
        raise HTTPException(503, "Local AI inference unavailable; local tools remain ready")
    if job.result is not None:
        return JSONResponse(job.result, headers={"Cache-Control": "no-store"})
    return pending_result(job_id, job)


@router.delete("/v1/interactions/jobs/{job_id}", status_code=204)
async def cancel_job(job_id: str, authorization: str | None = Header(default=None)):
    require_petey(authorization)
    forget_job(job_id)
    return Response(status_code=204, headers={"Cache-Control": "no-store"})


@router.get("/telemetry")
async def telemetry(authorization: str | None = Header(default=None)):
    require_petey(authorization)
    # An observation of this API only, not an invented cluster/model check.
    return {"version": 3, "items": [{
        "id": 7, "health": "healthy", "detail": "Text API ready; compute not checked",
        "observed_at": int(time.time()), "age_ms": 0,
    }]}
