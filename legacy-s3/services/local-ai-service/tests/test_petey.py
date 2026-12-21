"""Run in AI host's existing venv: python -m unittest discover -s tests -v.

These tests never call inference, use the personal database, or retain input.
"""
import asyncio
import json
import os
import unittest
from unittest.mock import AsyncMock, patch

os.environ.setdefault("PETEY_TOKEN", "local-ai-contract-test-token-only-1234")
os.environ.setdefault("MODEL_ROUTER_URL", "http://127.0.0.1:1")
os.environ.setdefault("MODEL_FAST", "test-fast")
os.environ.setdefault("MODEL_DEEP", "test-deep")

import httpx
from fastapi import FastAPI
from app import petey, inference


class ContractTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        app = FastAPI()
        app.include_router(petey.router)
        self.client = httpx.AsyncClient(transport=httpx.ASGITransport(app=app), base_url="http://local_ai.test")
        self.headers = {"Authorization": "Bearer " + petey.PETEY_TOKEN}
        self.message = {"version": 1, "request_id": 41, "capabilities": "text.reply", "text": "What is Local AI?"}

    async def asyncTearDown(self):
        await self.client.aclose()

    async def post(self, body=None, headers=None):
        return await self.client.post("/v1/interactions", json=self.message if body is None else body,
                                      headers=self.headers if headers is None else headers)

    async def test_auth_before_schema_and_model(self):
        with patch.object(petey, "call_model", AsyncMock()) as model:
            self.assertEqual((await self.post(headers={})).status_code, 401)
            self.assertEqual((await self.post(body={}, headers={})).status_code, 401)
            model.assert_not_called()
        with patch.object(petey, "PETEY_TOKEN", ""):
            self.assertEqual((await self.post(headers={"Authorization": "Bearer "})).status_code, 401)

    async def test_actual_wire_reply(self):
        with patch.object(petey, "call_model", AsyncMock(return_value="Local AI is ready.")):
            r = await self.post()
        self.assertEqual(r.status_code, 200)
        self.assertEqual(r.json(), {"version": 1, "request_id": 41, "kind": "answer", "text": "Local AI is ready.", "privacy": "private"})
        self.assertEqual(int(r.headers["content-length"]), len(r.content))
        self.assertNotIn("transfer-encoding", r.headers)
        self.assertLessEqual(len(r.content), 2048)

    async def test_strict_request_types_and_capabilities(self):
        for key, value in [("version", True), ("version", 2), ("request_id", True), ("request_id", "41"),
                           ("request_id", 0), ("request_id", 2**32), ("text", ""), ("text", "  "),
                           ("text", "x"*192), ("text", "caf\u00e9"), ("text", "a\nb"), ("text", "a\x00b"),
                           ("capabilities", "screen.write"), ("actions", ["delete"])]:
            with self.subTest(key=key, value=value):
                self.assertEqual((await self.post({**self.message, key: value})).status_code, 400)

    async def test_body_limit_and_bad_json(self):
        for data, expected in [(b"{" + b" "*1024, 413), (b"{bad", 400), (b"[]", 400)]:
            r = await self.client.post("/v1/interactions", content=data, headers={**self.headers, "Content-Type": "application/json"})
            self.assertEqual(r.status_code, expected)
        r = await self.client.post("/v1/interactions", json=self.message,
                                  headers={**self.headers, "Transfer-Encoding": "chunked"})
        self.assertEqual(r.status_code, 400)

    async def test_audio_is_not_claimed_as_available(self):
        health = await self.client.get("/health", headers=self.headers)
        self.assertEqual(health.json()["capabilities"], ["text.reply"])
        r = await self.client.post("/v1/interactions", content=b"RIFF", headers={**self.headers, "Content-Type": "audio/wav"})
        self.assertEqual(r.status_code, 415)

    async def test_telemetry_only_claims_observed_local_ai_api(self):
        self.assertEqual((await self.client.get("/telemetry")).status_code, 401)
        r = await self.client.get("/telemetry", headers=self.headers)
        self.assertEqual(r.status_code, 200)
        self.assertEqual(r.json()["version"], 3)
        self.assertEqual([item["id"] for item in r.json()["items"]], [7])
        self.assertIn("compute not checked", r.json()["items"][0]["detail"])
        self.assertGreater(r.json()["items"][0]["observed_at"], 0)
        self.assertLessEqual(len(r.content), 6144)

    async def test_ascii_typography_and_reply_bounds(self):
        for answer in ["I\u2019m Local AI\u2014your AI. Caf\u00e9\u2026\r\n\tReady. \U0001f916", "\\\""*768]:
            with patch.object(petey, "call_model", AsyncMock(return_value=answer)):
                r = await self.post()
            self.assertEqual(r.status_code, 200)
            text = r.json()["text"]
            self.assertTrue(all(c == "\n" or 32 <= ord(c) <= 126 for c in text))
            self.assertLessEqual(len(text.encode("ascii")), 768)
            self.assertLessEqual(len(r.content), 2048)
        self.assertEqual(petey.display_answer("I\u2019m Local AI\u2014ready."), "I'm Local AI-ready.")

    async def test_empty_or_failed_model_is_not_success(self):
        for answer in ["", "\x00", "\U0001f916", None]:
            with patch.object(petey, "call_model", AsyncMock(return_value=answer)):
                self.assertEqual((await self.post()).status_code, 503)
        with patch.object(petey, "call_model", AsyncMock(side_effect=RuntimeError("PRIVATE PROVIDER DETAIL"))):
            r = await self.post()
        self.assertEqual(r.status_code, 503)
        self.assertNotIn("PRIVATE", r.text)

    async def test_total_deadline_cancels_backend_and_releases_slot(self):
        cancelled = asyncio.Event()
        async def slow(_):
            try:
                await asyncio.sleep(10)
            finally:
                cancelled.set()
        with patch.object(petey, "INFERENCE_SECONDS", .03), patch.object(petey, "call_model", slow):
            r = await self.post()
        self.assertEqual(r.status_code, 503)
        self.assertTrue(cancelled.is_set())
        self.assertEqual(petey.active, 0)

    async def test_busy_is_immediate_and_does_not_start_more_work(self):
        with patch.object(petey, "active", petey.MAX_ACTIVE), patch.object(petey, "call_model", AsyncMock()) as model:
            self.assertEqual((await self.post()).status_code, 503)
            model.assert_not_called()

    async def test_private_invalid_input_is_not_reflected(self):
        r = await self.post({**self.message, "text": "PRIVATE INPUT\x00"})
        self.assertEqual(r.status_code, 400)
        self.assertNotIn("PRIVATE INPUT", r.text)


class InferenceTests(unittest.IsolatedAsyncioTestCase):
    async def test_deep_failure_uses_fast_resource(self):
        seen = []
        async def provider(request):
            body = json.loads(request.content)
            seen.append(body)
            if body["model"] == inference.DEEP_MODEL:
                return httpx.Response(503)
            return httpx.Response(200, json={"choices": [{"message": {"content": "Answer"}}]})
        client = httpx.AsyncClient(transport=httpx.MockTransport(provider))
        with patch.object(inference.httpx, "AsyncClient", return_value=client):
            self.assertEqual(await inference.call_model("analyze this problem"), "Answer")
        self.assertEqual([r["model"] for r in seen], [inference.DEEP_MODEL, inference.FAST_MODEL])
        self.assertFalse(seen[1]["chat_template_kwargs"]["enable_thinking"])
        self.assertNotIn("tools", seen[1])

    async def test_empty_answer_rejected(self):
        client = httpx.AsyncClient(transport=httpx.MockTransport(lambda _: httpx.Response(200, json={"choices": [{"message": {"content": ""}}]})))
        with patch.object(inference.httpx, "AsyncClient", return_value=client):
            with self.assertRaises(RuntimeError):
                await inference.call_model("hello")


if __name__ == "__main__":
    unittest.main()
