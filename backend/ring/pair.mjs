import { createInterface } from 'node:readline/promises'
import { Writable } from 'node:stream'
import { RingRestClient } from 'ring-client-api/rest-client'
import { readPrivate, storeToken } from './config.mjs'

readPrivate('bridge.json')
if (!process.stdin.isTTY) throw new Error('Pair Ring in an interactive terminal')
let hidden = false
const output = new Writable({
  write(chunk, _encoding, done) { if (!hidden) process.stdout.write(chunk); done() },
})
const prompts = createInterface({ input: process.stdin, output, terminal: true, historySize: 0 })
prompts.on('SIGINT', () => process.exit(130))

async function secret(prompt) {
  process.stdout.write(prompt)
  hidden = true
  try { return await prompts.question('') }
  finally { hidden = false; process.stdout.write('\n') }
}

let client
try {
  const email = await prompts.question('Ring email: ')
  const password = await secret('Ring password: ')
  client = new RingRestClient({ email, password })
  let auth
  try { auth = await client.getCurrentAuth() }
  catch (error) {
    if (!client.promptFor2fa) throw error
    console.log('Enter the verification code Ring sent to you.')
    auth = await client.getAuth(await secret('Ring verification code: '))
  }
  storeToken(auth.refresh_token)
  console.log('Ring account linked. Petey can now load your cameras through the bridge.')
} catch {
  console.error('Ring sign-in failed. Run pairing again and check the login and verification code.')
  process.exitCode = 1
} finally {
  prompts.close()
  client?.clearTimeouts()
}
