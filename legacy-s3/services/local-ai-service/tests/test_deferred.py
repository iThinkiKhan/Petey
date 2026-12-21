"""Deferred protocol tests use gates and fake inference; no model or private data."""
import asyncio
import unittest
from unittest.mock import AsyncMock, patch

from test_petey import httpx, FastAPI, petey


class DeferredTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        app = FastAPI()
        app.include_router(petey.router)
        self.app = app
        self.client = httpx.AsyncClient(transport=httpx.ASGITransport(app=app), base_url="http://local_ai.test")
        self.headers = {"Authorization": "Bearer " + petey.PETEY_TOKEN, "Prefer": "respond-async"}
        self.message = {"version": 1, "request_id": 7, "text": "Test question", "capabilities": "text.reply"}
        self.entered = asyncio.Event()
        self.release = asyncio.Event()
        self.cancelled = asyncio.Event()

        async def model(text, budget):
            self.assertEqual(budget, petey.ASYNC_SECONDS)
            self.entered.set()
            try:
                await self.release.wait()
                return "Deferred test answer."
            except asyncio.CancelledError:
                self.cancelled.set()
                raise

        self.mock = patch.object(petey, "call_model", model)
        self.mock.start()

    async def asyncTearDown(self):
        tasks = [job.task for job in petey.jobs.values() if job.task]
        for key in list(petey.jobs):
            petey.forget_job(key)
        await asyncio.gather(*tasks, return_exceptions=True)
        await self.settle()
        self.mock.stop()
        await self.client.aclose()
        self.assertEqual(petey.active, 0)

    async def settle(self):
        for _ in range(8):
            await asyncio.sleep(0)

    async def post(self):
        return await asyncio.wait_for(self.client.post("/v1/interactions", json=self.message, headers=self.headers), .5)

    async def create(self):
        r = await self.post()
        self.assertEqual(r.status_code, 202)
        self.assertEqual(int(r.headers["content-length"]), len(r.content))
        self.assertEqual(r.headers["cache-control"], "no-store")
        body = r.json()
        self.assertEqual(set(body), {"version", "request_id", "kind", "privacy", "job_id", "retry_after_ms"})
        self.assertRegex(body["job_id"], r"^[0-9a-f]{32}$")
        self.assertEqual(body["request_id"], 7)
        self.assertEqual(body["privacy"], "private")
        self.assertEqual(body["retry_after_ms"], 1000)
        return "/v1/interactions/jobs/" + body["job_id"]

    async def test_immediate_ack_then_pending_then_real_answer(self):
        path = await self.create()
        await self.entered.wait()
        self.assertEqual((await self.client.get(path, headers=self.headers)).status_code, 202)
        self.release.set()
        await self.settle()
        reply = await self.client.get(path, headers=self.headers)
        self.assertEqual(reply.status_code, 200)
        self.assertEqual(reply.json(), {"version": 1, "request_id": 7, "kind": "answer", "privacy": "private", "text": "Deferred test answer."})
        self.assertEqual(reply.headers["cache-control"], "no-store")
        self.assertEqual(petey.active, 0)
        self.assertEqual((await self.client.get(path, headers=self.headers)).json(), reply.json())

    async def test_auth_required_for_creation_poll_and_cancel(self):
        r = await self.client.post("/v1/interactions", json=self.message, headers={"Prefer": "respond-async"})
        self.assertEqual(r.status_code, 401)
        path = await self.create()
        self.assertEqual((await self.client.get(path)).status_code, 401)
        self.assertEqual((await self.client.delete(path)).status_code, 401)
        self.assertEqual((await self.client.get(path, headers=self.headers)).status_code, 202)

    async def test_cancel_running_job_stops_backend_and_is_idempotent(self):
        path = await self.create()
        await self.entered.wait()
        self.assertEqual((await self.client.delete(path, headers=self.headers)).status_code, 204)
        await asyncio.wait_for(self.cancelled.wait(), .5)
        await self.settle()
        self.assertEqual(petey.active, 0)
        self.assertEqual((await self.client.get(path, headers=self.headers)).status_code, 404)
        self.assertEqual((await self.client.delete(path, headers=self.headers)).status_code, 204)

    async def test_cancel_before_task_starts_releases_capacity(self):
        message = petey.InteractionRequest.model_validate(self.message)
        petey.start_job(message)
        key = next(iter(petey.jobs))
        petey.forget_job(key)  # No intervening await: run_job has never started.
        await self.settle()
        self.assertFalse(self.entered.is_set())
        self.assertEqual(petey.active, 0)

    async def test_shared_capacity_and_request_ids_are_not_job_ids(self):
        first, second = await self.create(), await self.create()
        self.assertNotEqual(first, second)
        self.assertEqual((await self.post()).status_code, 503)
        legacy = await self.client.post("/v1/interactions", json=self.message,
                                        headers={"Authorization": self.headers["Authorization"]})
        self.assertEqual(legacy.status_code, 503)

    async def test_late_poll_cannot_revive_lease_before_watchdog_runs(self):
        petey.start_job(petey.InteractionRequest.model_validate(self.message))
        key = next(iter(petey.jobs))
        petey.jobs[key].touched -= petey.JOB_LEASE + 1
        with self.assertRaises(petey.HTTPException) as caught:
            await petey.poll_job(key, self.headers["Authorization"])
        self.assertEqual(caught.exception.status_code, 404)
        self.assertNotIn(key, petey.jobs)

    async def test_abandoned_job_cancels_without_another_request(self):
        with patch.object(petey, "JOB_LEASE", .03):
            await self.create()
            await asyncio.wait_for(self.cancelled.wait(), .5)
            await self.settle()
        self.assertEqual(petey.active, 0)

    async def test_poll_refreshes_lease_but_never_total_deadline(self):
        with patch.object(petey, "JOB_LEASE", .10), patch.object(petey, "ASYNC_SECONDS", .20):
            path = await self.create()
            for _ in range(6):
                await asyncio.sleep(.04)
                await self.client.get(path, headers=self.headers)
            await asyncio.wait_for(self.cancelled.wait(), .5)
            await self.settle()
        self.assertEqual(petey.active, 0)
        self.assertEqual((await self.client.get(path, headers=self.headers)).status_code, 503)

    async def test_ttl_removes_results_without_any_further_request(self):
        with patch.object(petey, "JOB_TTL", .25):
            path = await self.create()
            self.release.set()
            await self.settle()
            self.assertEqual((await self.client.get(path, headers=self.headers)).status_code, 200)
            await asyncio.sleep(.30)
        self.assertFalse(petey.jobs)
        self.assertEqual((await self.client.get(path, headers=self.headers)).status_code, 404)

    async def test_ttl_cancels_active_work_too(self):
        with patch.object(petey, "JOB_TTL", .03):
            await self.create()
            await asyncio.wait_for(self.cancelled.wait(), .5)
            await self.settle()
        self.assertFalse(petey.jobs)

    async def test_bounded_result_cache_retires_oldest_completed(self):
        self.release.set()
        paths = []
        for _ in range(petey.MAX_JOBS + 2):
            paths.append(await self.create())
            await self.settle()
        self.assertEqual(len(petey.jobs), petey.MAX_JOBS)
        self.assertEqual((await self.client.get(paths[0], headers=self.headers)).status_code, 404)
        self.assertEqual((await self.client.get(paths[-1], headers=self.headers)).status_code, 200)

    async def test_backend_failure_does_not_reflect_private_detail(self):
        with patch.object(petey, "call_model", AsyncMock(side_effect=RuntimeError("PRIVATE DETAIL"))):
            path = await self.create()
            await self.settle()
        r = await self.client.get(path, headers=self.headers)
        self.assertEqual(r.status_code, 503)
        self.assertNotIn("PRIVATE DETAIL", r.text)

    async def test_shutdown_cancels_jobs_and_clears_answers(self):
        async with self.app.router.lifespan_context(self.app):
            await self.create()
            await self.entered.wait()
        await self.settle()
        self.assertTrue(self.cancelled.is_set())
        self.assertFalse(petey.jobs)
