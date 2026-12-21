import { test } from 'node:test'
import assert from 'node:assert/strict'
import { mkdtemp, writeFile, rm, readdir, readFile } from 'node:fs/promises'
import { resolve } from 'node:path'
import { execFileSync } from 'node:child_process'
import { scan } from '../bridge/service.mjs'
import { handler } from '../bridge/server.mjs'
import { Readable } from 'node:stream'

test('original C++ checks', () => {
  const path = resolve('.engine')
  const result = execFileSync(
    resolve(path, process.platform === 'win32' ? 'checks.exe' : 'checks'),
    [],
    { env: { ...process.env, TMPDIR: path, TEMP: path, TMP: path } },
  )
  assert.match(result.toString(), /All checks passed/)
})
test('native directory, filtered extensions, cache, and empty result', async (t) => {
  const root = await mkdtemp(resolve('.engine/check-'))
  t.after(() => rm(root, { recursive: true, force: true }))
  const opts = { source: 'root', threshold: 5, cache: true }
  await writeFile(root + '/empty.txt', '')
  await writeFile(root + '/not.md', 'Hello')
  const empty = await scan(opts, [], root)
  assert.equal(empty.files.length, 0)
  assert.equal(empty.ignored, 2)
  await writeFile(root + '/letters.TXT', 'abc def')
  const first = await scan(opts, [], root)
  assert.equal(first.read, 1)
  const second = await scan(opts, [], root)
  assert.equal(second.hits, 1)
  assert.deepEqual(second.files, first.files)
  assert.deepEqual(second.exact, [])
  await writeFile(root + '/letters.TXT', 'different text that changes size')
  assert.equal((await scan(opts, [], root)).read, 1)
})
test('generated dataset and real baseline agree with saved report', async () => {
  const reference = JSON.parse(await readFile('src/demo.json'))
  const report = await scan({ source: 'sample', count: 500, threshold: 5, cache: true, baseline: true })
  for (const key of ['exact', 'near', 'files', 'pairs', 'hashed'])
    assert.deepEqual(report[key], reference[key])
  assert.equal(report.baseline.agrees, true)
  assert.equal(report.baseline.comparisons, 124750)
})
test('multipart request → C++ → JSON. Names roundtrip as labels; staged files removed', async () => {
  const form = new FormData()
  const paths = ['../a.txt', 'a "copy".txt', 'Résumé/b.txt', 'emptyWords.txt']
  form.set('options', JSON.stringify({ source: 'files', paths, threshold: 0, baseline: true }))
  for (const text of ['apple pear', 'apple pear', 'Apple PEAR!', '---'])
    form.append('file', new Blob([text]), 'text.txt')
  const body = new Response(form)
  const request = Readable.from([Buffer.from(await body.arrayBuffer())])
  request.headers = {
    'content-type': body.headers.get('content-type'),
    host: '127.0.0.1:5173',
    origin: 'http://127.0.0.1:5173',
    'x-duplex': 'scan',
  }
  request.url = '/api/scans'
  request.method = 'POST'
  let status, result
  const response = { writeHead: (n) => (status = n), end: (chunk) => (result = JSON.parse(chunk)) }
  await handler(request, response)
  assert.equal(status, 200)
  assert.deepEqual(
    result.files.map((f) => f[0]),
    paths,
  )
  assert.deepEqual(result.exact, [[0, 1]])
  assert.deepEqual(result.near, [[0, 1, 2]])
  assert.equal(result.files[3][2], null)
  assert.equal(result.pairs, 1)
  assert.equal(result.files[1][2], result.files[0][2])
  assert.equal((await readdir('.engine')).filter((n) => n.startsWith('scan-')).length, 0)
})
test('reject invalid request options', async () => {
  await assert.rejects(scan({ source: 'root', threshold: 5 }))
  await assert.rejects(scan({ source: 'sample', threshold: 65, count: 500 }))
  await assert.rejects(scan({ source: 'sample', threshold: 5, count: 12 }))
})

test('recorded votes, Hamming distances, hash buckets, cache and union events match the report', async () => {
  const first = JSON.parse(await readFile('src/demo.json'))
  const warm = JSON.parse(await readFile('src/repeat.json'))
  assert.deepEqual(first.files, warm.files)
  assert.equal(warm.hits, first.read)
  assert.equal(warm.hits, 464)
  assert.equal(warm.read, 0)
  assert.equal(warm.trace.signatures.length, 0)
  for (const item of warm.trace.probes) {
    assert.ok(item.positive && item.reused)
    assert.ok(item.first.includes(item.tag) || item.second.includes(item.tag))
  }
  for (const { id, votes } of first.trace.signatures) {
    const signature = votes
      .map((v) => +(v > 0))
      .reverse()
      .join('')
    assert.equal(BigInt('0b' + signature), BigInt('0x' + first.files[id][2]))
  }
  for (const { sameSize, confirmed } of first.trace.candidates) {
    assert.ok(sameSize.every((id) => first.files[id][1] === first.files[sameSize[0]][1]))
    if (confirmed.length > 1)
      assert.ok(first.exact.some((group) => confirmed.every((id) => group.includes(id))))
  }
  const { id, count, steps } = first.trace.query
  assert.ok(steps.some((v) => v.distance <= first.threshold))
  for (const v of steps) {
    assert.ok(v.order <= count)
    const xor = BigInt('0x' + first.files[id][2]) ^ BigInt('0x' + first.files[v.file][2])
    assert.equal(v.distance, xor.toString(2).replaceAll('0', '').length)
  }
  for (const e of first.trace.merges) {
    assert.ok(e.root === e.left || e.root === e.right)
    assert.ok((e.exact ? first.exact : first.near).some((g) => g.includes(e.a) && g.includes(e.b)))
  }
})
