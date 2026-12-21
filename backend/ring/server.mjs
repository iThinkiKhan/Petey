import childProcess from 'node:child_process'
import { timingSafeEqual } from 'node:crypto'
import { syncBuiltinESMExports } from 'node:module'
import { createServer } from 'node:https'
import { pathToFileURL } from 'node:url'
import ffmpegPath from 'ffmpeg-static'
import { RingApi } from 'ring-client-api'
import { readPrivate, readToken, storeToken } from './config.mjs'

const ffmpeg = process.env.PETEY_FFMPEG || ffmpegPath
let api
let activeStream

function ring() {
  if (api) return api
  const pairedToken = readToken()
  if (!pairedToken) return null
  api = new RingApi({ refreshToken: pairedToken, ffmpegPath: ffmpeg, controlCenterDisplayName: 'Petey camera bridge' })
  api.onRefreshTokenUpdated.subscribe(({ newRefreshToken }) => {
    try { storeToken(newRefreshToken) }
    catch { console.error('Could not save the updated Ring token. Check the bridge data folder.') }
  })
  return api
}

// A failed camera lookup usually means Ring's session went stale. Drop it so the
// next request signs in again with the saved refresh token.
function resetRing() {
  try { api?.disconnect() } catch {}
  api = undefined
}

function respond(response, status, body) {
  response.writeHead(status, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' })
  response.end(JSON.stringify(body))
}

export function makeServer({ token, tls, getRing, onRingError = () => {} }) {
  const expected = Buffer.from(`Bearer ${token}`)
  return createServer(tls, async (request, response) => {
    const header = Buffer.from(request.headers.authorization ?? '')
    if (header.length !== expected.length || !timingSafeEqual(expected, header)) {
      respond(response, 401, { error: 'Bridge key required' })
      return
    }
    const live = /^\/live\/(\d{1,10})$/.exec(request.url)
    if (request.method !== 'GET' || (!live && request.url !== '/cameras')) {
      respond(response, 404, { error: 'Unknown camera route' })
      return
    }
    try {
      const account = getRing()
      if (!account) { respond(response, 503, { error: 'Pair Ring on the bridge' }); return }
      let cameras
      try { cameras = await account.getCameras() }
      catch (error) { onRingError(error); throw error }
      if (response.destroyed) return
      if (!live) {
        const list = cameras.slice(0, 32).map(({ id, name }) => ({ id, name: [...name].slice(0, 30).join('') }))
        while (Buffer.byteLength(JSON.stringify(list)) >= 3900) list.pop()
        respond(response, 200, list)
        return
      }
      const camera = cameras.find(({ id }) => id === Number(live[1]))
      if (!camera) { respond(response, 404, { error: 'Camera not found' }); return }
      await serveLive(camera, response)
    } catch {
      if (!response.headersSent) respond(response, 502, { error: 'Ring is unavailable' })
      else response.destroy()
    }
  })
}

async function serveLive(camera, response) {
  activeStream?.()
  let session
  let ended = false
  let firstBytes = false
  const stop = () => {
    if (ended) return
    ended = true
    clearInterval(keepalive)
    clearTimeout(limit)
    if (activeStream === stop) activeStream = undefined
    response.end()
    session?.stop()
  }
  activeStream = stop
  response.once('close', stop)
  response.once('error', stop)
  response.writeHead(200, {
    'Content-Type': 'multipart/x-mixed-replace; boundary=petey', 'Cache-Control': 'no-store',
  })
  response.flushHeaders()
  const keepalive = setInterval(() => { if (!firstBytes) response.write('\r\n') }, 1000)
  const limit = setTimeout(stop, 30_000)
  try {
    session = await camera.startLiveCall()
    if (ended) { session.stop(); return }
    session.onCallEnded.subscribe(stop)
    if (ended) return
    await session.startTranscoding({
      input: ['-analyzeduration', '1000000', '-probesize', '262144'], audio: ['-an'],
      video: ['-vf', 'scale=512:288:force_original_aspect_ratio=decrease:force_divisible_by=2,pad=512:288:(ow-iw)/2:(oh-ih)/2,setsar=1,fps=6',
        '-c:v', 'mjpeg', '-pix_fmt', 'yuvj420p', '-q:v', '7', '-threads', '1'],
      output: ['-t', '3600', '-f', 'mpjpeg', '-boundary_tag', 'petey', '-flush_packets', '1', 'pipe:1'],
      stdoutCallback(data) {
        if (ended) return
        if (!firstBytes) { firstBytes = true; clearInterval(keepalive); clearTimeout(limit) }
        if (response.writableLength + data.length > 512 * 1024) { stop(); return }
        response.write(data)
      },
    })
  } catch { stop() }
}

if (process.argv[1] && pathToFileURL(process.argv[1]).href === import.meta.url) {
  // ring-client-api spawns ffmpeg without windowsHide. Hide every child window too,
  // so a bridge started without a console never flashes one on the desktop.
  const spawn = childProcess.spawn
  childProcess.spawn = (command, args, options) => Array.isArray(args)
    ? spawn(command, args, { windowsHide: true, ...options })
    : spawn(command, { windowsHide: true, ...args })
  syncBuiltinESMExports()
  const config = JSON.parse(readPrivate('bridge.json'))
  const server = makeServer({ token: config.accessToken, tls: { key: readPrivate('key.pem'), cert: readPrivate('cert.pem') }, getRing: ring, onRingError: resetRing })
  server.listen(config.port, config.host, () => console.log(`Petey Ring bridge listening on ${config.host}:${config.port}`))
  for (const signal of ['SIGINT', 'SIGTERM']) process.once(signal, () => {
    activeStream?.()
    api?.disconnect()
    server.close(() => process.exit())
  })
}
