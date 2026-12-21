import { runInNewContext } from 'node:vm'
import { test } from 'node:test'
import assert from 'node:assert/strict'
import { JSDOM, VirtualConsole } from 'jsdom'
import { existsSync } from 'node:fs'
import { readFile } from 'node:fs/promises'
import { setTimeout as delay } from 'node:timers/promises'
test('standalone React interface, group comparison, guided tour, results and dataset change', async (t) => {
  const html = await readFile('dist/index.html', 'utf8')
  const errors = []
  const vc = new VirtualConsole()
  vc.on('jsdomError', (e) => {
    if (!e.message.includes('stylesheet')) errors.push(e.message)
  })
  vc.on('error', (e) => errors.push(String(e)))
  const dom = new JSDOM(html, {
    url: 'file:///demo.html',
    runScripts: 'outside-only',
    pretendToBeVisual: true,
    virtualConsole: vc,
  })
  const win = dom.window
  t.after(() => win.close())
  win.matchMedia = () => ({
    matches: false,
    addEventListener() {},
    removeEventListener() {},
    addListener() {},
    removeListener() {},
  })
  win.scrollTo = () => {}
  win.HTMLElement.prototype.scrollIntoView = () => {}
  // Emulate the worker API but execute the actual Emscripten code embedded in
  // the built HTML. This catches asset URLs and corrupted inline JS as well.
  win.Response = Response
  win.DecompressionStream = DecompressionStream
  win.Blob = Blob
  win.File = File
  let lastReport
  const blobs = new Map()
  win.URL.createObjectURL = (blob) => {
    blobs.set('blob:null/worker', blob)
    return 'blob:null/worker'
  }
  win.URL.revokeObjectURL = (url) => blobs.delete(url)
  win.Worker = class {
    constructor(url) {
      this.url = url
    }
    terminate() {}
    async postMessage(data) {
      try {
        const self = {
          location: { href: this.url },
          postMessage: (data) => {
            if (data.result) lastReport = JSON.parse(JSON.stringify(data.result))
            this.onmessage({ data })
          },
        }
        const raw = await blobs.get(this.url).text()
        runInNewContext(raw, {
          self,
          URL,
          console,
          TextEncoder,
          TextDecoder,
          performance,
          crypto,
          atob,
          setTimeout,
          clearTimeout,
        })
        await self.onmessage({ data })
      } catch (e) {
        errors.push(e.message)
        this.onerror()
      }
    }
  }
  win.eval(win.document.querySelector('script').textContent)
  const doc = win.document
  async function click(label) {
    const button = [
      ...(doc.querySelector('[role=dialog]') || doc).querySelectorAll('button,[role=button]'),
    ].find((b) => b.textContent.trim().startsWith(label) || b.getAttribute('aria-label') === label)
    assert.ok(button, label + ' — ' + doc.body.textContent.slice(0, 250) + errors.join(' '))
    button.dispatchEvent(new win.MouseEvent('click', { bubbles: true }))
    await delay(70)
  }
  await delay(120)
  assert.equal(doc.querySelectorAll('.cluster').length, 17, errors.join(' '))
  await click('Next group')
  assert.match(doc.querySelector('.inspector').textContent, /Group 02/)
  await click('Compare files')
  assert.equal(doc.querySelectorAll('.bitrow').length, 4)
  await click('Close')
  await click('BK-Tree')
  assert.match(doc.body.textContent, /Search by Hamming distance/)
  assert.equal(doc.querySelectorAll('.pruning circle').length, 11)
  await click('Show match')
  assert.match(doc.querySelector('.illustration').textContent, /Match/)
  await click('Next')
  assert.match(doc.body.textContent, /components/)
  await click('Results')
  await click('Similar')
  assert.equal(doc.querySelectorAll('details').length, 4)
  await click('Performance')
  assert.match(doc.body.textContent, /124,750/)
  await click('New scan')
  await click('8 bits')
  await click('Open run')
  assert.match(doc.querySelector('.meta').textContent, /t = 8 bits/)
  await click('Present')
  await click('04 · SimHash')
  assert.equal(doc.querySelectorAll('.votes button').length, 64)
  await click('Bit 12')
  assert.match(doc.querySelector('.illustration').textContent, /Bit 12/)
  await click('Close')
  if (existsSync('engine-web/duplex.js')) {
    await click('New scan')
    await click('My files')
    await click('Load 10 sample texts')
    await click('Start scan')
    for (let i = 0; i < 20 && doc.querySelector('[role=dialog]'); i++) await delay(60)
    assert.match(
      doc.querySelector('.meta').textContent,
      /observatory/,
      errors.join(' ') + doc.querySelector('[role=alert]')?.textContent,
    )
    assert.equal(doc.querySelectorAll('.cluster').length, 3)
    assert.match(doc.querySelector('.triangle').textContent, /3 bits.*4 bits.*7 bits/)
    assert.equal(blobs.size, 0)
  }
  await click('New scan')
  const checked = doc.querySelector('[role=dialog] input[type=checkbox]')
  checked.click()
  await delay(70)
  await click('Open run')
  await click('Cuckoo Filter')
  assert.match(doc.querySelector('.replay').textContent, /464 reused/)
  assert.ok(doc.querySelector('.buckets .found'))
  await click('View first run')
  assert.match(doc.querySelector('.replay').textContent, /0 reused/)
  if (existsSync('src/study.json')) {
    const studies = JSON.parse(await readFile('src/study.json', 'utf8'))
    await click('Simulation')
    assert.equal(doc.querySelectorAll('.studytable tbody tr').length, 4)
    await click('3 bits')
    assert.match(doc.querySelector('.outcomes').textContent, /151Correct pairs/)
    await click('8 bits')
    assert.match(doc.querySelector('.outcomes').textContent, /20Extra pairs/)
    await click('Repeat scan')
    await click('Compare the two reports')
    await delay(200)
    assert.match(doc.querySelector('.showtext').textContent, /Wolf Camp.*Poplar Creek/s)
    await click('Close')
    assert.match(doc.querySelector('.meta').textContent, /Set D.*warm cache/)
    if (existsSync('engine-web/duplex.js')) {
      for (const [index, entry] of studies.entries()) {
        await click('Simulation')
        await click('New scan')
        const select = doc.querySelector('[role=dialog] select')
        select.value = String(index)
        select.dispatchEvent(new win.Event('change', { bubbles: true }))
        await delay(75)
        lastReport = null
        await click('Start scan')
        for (let j = 0; j < 100 && doc.querySelector('[role=dialog]'); j++) await delay(70)
        assert.ok(lastReport, errors.join(' ') + doc.querySelector('[role=alert]')?.textContent)
        for (const field of ['files', 'exact', 'near', 'pairs', 'errors', 'threshold', 'read']) {
          assert.deepEqual(lastReport[field], entry.cold[field], entry.info.dataset + ' ' + field)
        }
        assert.match(doc.querySelector('.meta').textContent, /Live WebAssembly/)
      }
      assert.equal(blobs.size, 0)
    }
  }
  assert.deepEqual(errors, [])
})
