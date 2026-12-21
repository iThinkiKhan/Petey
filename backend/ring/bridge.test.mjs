import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import { request } from 'node:https'
import { once } from 'node:events'
import { test } from 'node:test'
import ffmpeg from 'ffmpeg-static'
import { readPrivate } from './config.mjs'
import { makeServer } from './server.mjs'

test('TLS, bridge key, camera catalog, MJPEG framing, and disconnect', async () => {
  let stops = 0
  let resets = 0
  let failNext = false
  let signedIn = false
  let stopConfirmed
  const stopped = new Promise(resolve => { stopConfirmed = resolve })
  const camera = {
    id: 42, name: 'Test camera',
    async startLiveCall() {
      let ff
      return {
        onCallEnded: { subscribe() {} },
        stop() { stops++; ff?.kill(); stopConfirmed() },
        async startTranscoding({ video, output, stdoutCallback }) {
          ff = spawn(ffmpeg, ['-hide_banner', '-loglevel', 'error', '-re', '-f', 'lavfi', '-i',
            'testsrc2=size=960x720:rate=10', ...video, ...output])
          ff.stdout.on('data', stdoutCallback)
        },
      }
    },
  }
  const token = 'one-use-test-key'
  const server = makeServer({ token, tls: { key: readPrivate('key.pem'), cert: readPrivate('cert.pem') },
    getRing: () => signedIn ? { getCameras: async () => { if (failNext) { failNext = false; throw new Error('stale') } return [camera] } } : null,
    onRingError: () => { resets++ } })
  server.listen(0, '127.0.0.1')
  await once(server, 'listening')
  function get(route, authorized = true) {
    return new Promise((resolve, reject) => {
      const req = request({ hostname: '127.0.0.1', servername: 'petey-ring.local', port: server.address().port,
        path: route, ca: readPrivate('ca.pem'), headers: authorized ? { Authorization: `Bearer ${token}` } : {} }, resolve)
      req.setTimeout(8000, () => req.destroy(new Error('Camera bridge timeout')))
      req.on('error', reject).end()
    })
  }
  try {
    for (const [route, authorized, code] of [['/cameras', false, 401], ['/cameras', true, 503]]) {
      const reply = await get(route, authorized)
      assert.equal(reply.statusCode, code)
      reply.resume()
    }
    signedIn = true
    failNext = true
    const stale = await get('/cameras')
    assert.equal(stale.statusCode, 502)
    stale.resume()
    assert.equal(resets, 1)
    const catalog = await get('/cameras')
    let body = ''
    for await (const chunk of catalog) body += chunk
    assert.deepEqual(JSON.parse(body), [{ id: 42, name: 'Test camera' }])
    const stream = await get('/live/42')
    assert.equal(stream.statusCode, 200)
    assert.match(stream.headers['content-type'], /boundary=petey$/)
    let frame = Buffer.alloc(0)
    for await (const chunk of stream) {
      frame = Buffer.concat([frame, chunk])
      const headerEnd = frame.indexOf('\r\n\r\n')
      if (headerEnd < 0) continue
      const headers = frame.subarray(0, headerEnd).toString()
      const length = Number(/Content-Length: (\d+)/i.exec(headers)?.[1])
      assert.ok(length > 0 && length < 128 * 1024)
      const offset = headerEnd + 4
      if (frame.length < offset + length) continue
      assert.equal(frame.readUInt16BE(offset), 0xffd8)
      assert.equal(frame.readUInt16BE(offset + length - 2), 0xffd9)
      break
    }
    await stopped
    assert.equal(stops, 1)
  } finally {
    server.closeAllConnections()
    server.close()
  }
})
