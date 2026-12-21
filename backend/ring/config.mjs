import { existsSync, readFileSync, renameSync, writeFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'

const data = new URL('../../build-ring/', import.meta.url)
const tokenFile = fileURLToPath(new URL('ring.token', data))

export function readPrivate(name) {
  return readFileSync(new URL(name, data))
}

export function readToken() {
  return existsSync(tokenFile) ? readFileSync(tokenFile, 'utf8').trim() : ''
}

export function storeToken(token) {
  if (!token) throw new Error('Ring returned no refresh token')
  const temporary = `${tokenFile}.new`
  writeFileSync(temporary, token, { mode: 0o600 })
  renameSync(temporary, tokenFile)
}
