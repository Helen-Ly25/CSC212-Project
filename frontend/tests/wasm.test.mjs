import { test as nodeTest } from 'node:test'
import { existsSync } from 'node:fs'
import assert from 'node:assert/strict'
import { readFile, readdir } from 'node:fs/promises'
import { scan } from '../bridge/service.mjs'
import { runInNewContext } from 'node:vm'
const built = existsSync('engine-web/duplex.js')
const test = built ? nodeTest : nodeTest.skip
const code = built
  ? (await readFile('engine-web/duplex.js', 'utf8')) +
    '\n' +
    (await readFile('engine-web/run.js', 'utf8'))
  : ''
async function run(files, threshold = 5, baseline = false) {
  let output
  const self = { location: { href: 'blob:null/worker' }, postMessage: (data) => (output = data) }
  runInNewContext(code, {
    self,
    URL,
    console,
    TextDecoder,
    TextEncoder,
    performance,
    crypto,
    atob,
    setTimeout,
    clearTimeout,
  })
  await self.onmessage({ data: { files, threshold, baseline } })
  assert.ok(output.result, output.error)
  return JSON.parse(JSON.stringify(output.result))
}
test('WebAssembly can compare user files in memory, including punctuation and non-ASCII paths', async () => {
  const files = ['green lake', 'green lake', 'GREEN LAKE.', '%', 'one more'].map(
    (s, i) => new File([s], 'café ' + i + '.txt'),
  )
  const result = await run(files, 0, true)
  assert.deepEqual(
    result.files.map((f) => f[0]),
    files.map((f) => f.name),
  )
  assert.deepEqual(result.exact, [[0, 1]])
  assert.deepEqual(result.near, [[0, 1, 2]])
  assert.equal(result.baseline.agrees, true)
  assert.equal(result.trace.signatures[0].votes.length, 64)
})
test('WebAssembly and native scanner agree on all 500 files, including recorded operations', async (t) => {
  // Generate a separate fixture to avoid concurrent generator invocations in the native tests.
  const { mkdtemp, rm } = await import('node:fs/promises')
  const { execFileSync } = await import('node:child_process')
  const { resolve } = await import('node:path')
  const tmp = await mkdtemp(resolve('.engine/wasmtest-'))
  t.after(() => rm(tmp, { recursive: true, force: true }))
  execFileSync(resolve('.engine', process.platform === 'win32' ? 'make_dataset.exe' : 'make_dataset'), [
    tmp,
    '500',
  ])
  const dir = tmp + '/files/'
  const native = await scan({ source: 'root', threshold: 5 }, [], dir)
  const files = await Promise.all(
    (await readdir(dir)).sort().map(async (f) => new File([await readFile(dir + f)], f)),
  )
  const web = await run(files)
  for (const k of ['files', 'near', 'exact', 'pairs', 'hashed', 'trace'])
    assert.deepEqual(web[k], native[k], k)
})

test('the offline example joins a transitive chain only when both links are eligible', async () => {
  const files = await Promise.all(
    (await readdir('examples')).sort().map(async (f) => new File([await readFile('examples/' + f)], f)),
  )
  const at3 = await run(files, 3)
  const at5 = await run(files, 5)
  const at7 = await run(files, 7)
  assert.deepEqual(at3.near, [[0, 1]])
  assert.deepEqual(at5.near, [[0, 1, 2]])
  assert.deepEqual(at5.near, at7.near)
  assert.equal(at5.pairs, 2)
  assert.equal(at7.pairs, 3)
  assert.deepEqual(at5.exact, [
    [3, 4],
    [5, 6],
  ])
})

test('4,000 small .txt files fit the browser selection limit and are indexed', async () => {
  const files = Array.from(
    { length: 4000 },
    (_, i) => new File(['report ' + i + ' samples ' + i * 313], 'notes-' + i + '.txt'),
  )
  const r = await run(files)
  assert.equal(r.files.length, 4000)
  assert.equal(r.errors, 0)
  assert.equal(r.exact.length, 0)
})
