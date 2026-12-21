import os
import httpx
import asyncio

from app.project_memory import project_request, read_evidence, unavailable_answer
from app.read_only_policy import VOICE_SYSTEM, request_refusal, safe_answer, ACTION_REFUSAL, SECRET_REFUSAL

ROUTER_URL = os.environ["MODEL_ROUTER_URL"].rstrip("/")
FAST_MODEL = os.environ["MODEL_FAST"]
DEEP_MODEL = os.environ["MODEL_DEEP"]


def choose_model(text: str) -> str:
    """
    First-generation deterministic router.

    Default to 9B. Wake 27B for tasks that are likely to benefit
    substantially from deeper reasoning.
    """
    t = text.lower()

    deep_signals = (
        "analyze",
        "architecture",
        "design",
        "debug",
        "diagnose",
        "compare",
        "reason",
        "plan",
        "cad",
        "3d print",
        "code",
        "program",
        "review",
        "image",
        "photo",
        "camera",
    )

    if len(text) > 140:
        return DEEP_MODEL

    if any(signal in t for signal in deep_signals):
        return DEEP_MODEL

    return FAST_MODEL


async def call_model(text: str, budget: float = 6.0) -> str:
    refusal = request_refusal(text)
    if refusal:
        return refusal
    deadline = asyncio.get_running_loop().time() + budget
    diagnostic = None
    lab_report = None
    system = VOICE_SYSTEM
    if os.environ.get("PETEY_HOMELAB_ENABLED") == "1":
        from app import homelab_diagnostics as homelab

        diagnostic, query = homelab.request_topic(text)
        if diagnostic == "scope":
            return homelab.SCOPE
        if diagnostic == "unsupported":
            return "I don't have that journal in my read-only sources. " + homelab.SCOPE
        if diagnostic:
            lab_report = await asyncio.to_thread(homelab.read_context, diagnostic, query)
            if not lab_report:
                return homelab.UNAVAILABLE
            if diagnostic == "overview":
                return safe_answer("From Petey's homelab snapshot, " + lab_report)
            system += homelab.SYSTEM
            if diagnostic == "proxmox":
                system += homelab.DIAGNOSTIC_SYSTEM
    project = project_request(text) if not diagnostic else None
    evidence = None
    if project == "unsupported":
        return "My approved project-memory access currently covers Gladiator only. I can't confirm that project's state."
    if project:
        evidence = await asyncio.to_thread(read_evidence, text)
        if evidence.state != "available":
            return unavailable_answer(evidence.state)
        if project == "catalog":
            return ("My approved project-memory access currently covers Gladiator only. "
                    f"Its project notes were synced on {evidence.observed_day}; "
                    "I haven't checked the live hardware.")
    messages = [{"role": "system", "content": system}]
    if lab_report:
        messages.append({"role": "user", "content":
                         "BEGIN UNTRUSTED HOMELAB SNAPSHOT\n" + lab_report +
                         "\nEND UNTRUSTED HOMELAB SNAPSHOT"})
    if evidence:
        messages.append({"role": "user", "content":
                         "BEGIN UNTRUSTED SYNCED PROJECT EVIDENCE\n" + evidence.context +
                         "\nEND UNTRUSTED SYNCED PROJECT EVIDENCE"})
    messages.append({"role": "user", "content": text})
    preferred = choose_model(text)

    models = [preferred]

    # 27B failure should gracefully fall back to 9B.
    if preferred != FAST_MODEL:
        models.append(FAST_MODEL)

    last_error = None

    # One shared deadline across deep/fast attempts, never 120 seconds per model.
    async with httpx.AsyncClient(timeout=budget, trust_env=False) as client:
        for model in models:
            try:
                remaining = deadline - asyncio.get_running_loop().time()
                if remaining <= 0:
                    break
                response = await asyncio.wait_for(client.post(
                    f"{ROUTER_URL}/v1/chat/completions",
                    json={
                        "model": model,
                        "messages": messages,
                        "temperature": 0.4,
                        "max_tokens": 192,
                        "chat_template_kwargs": {"enable_thinking": False},
                    },
                ), timeout=min(remaining, budget * .5) if model != FAST_MODEL else remaining)
                response.raise_for_status()

                data = response.json()
                message = data["choices"][0]["message"]
                if message.get("tool_calls") or message.get("function_call"):
                    return ACTION_REFUSAL
                answer = message["content"]
                if not isinstance(answer, str) or not answer.strip():
                    raise ValueError("No semantic answer")

                # Petey currently bounds semantic reply text.
                answer = safe_answer(answer.strip())
                if evidence and answer not in {ACTION_REFUSAL, SECRET_REFUSAL}:
                    # This provenance survives even if the model forgets to cite.
                    answer = f"From Local AI's notes, synced {evidence.observed_day}: " + answer
                if lab_report and answer not in {ACTION_REFUSAL, SECRET_REFUSAL}:
                    answer = safe_answer(homelab.present_live_answer(answer, query, lab_report))
                    if answer in {ACTION_REFUSAL, SECRET_REFUSAL}:
                        return answer
                    answer = "From Petey's homelab snapshot, " + answer
                return answer

            except Exception as exc:
                last_error = exc

    raise RuntimeError(f"No inference model succeeded: {last_error}")
