import { createServer } from 'node:http'
import { pathToFileURL } from 'node:url'
import { readFile, access } from 'node:fs/promises'
import { basename, resolve } from 'node:path'
import { scan } from './service.mjs'
const args = process.argv.slice(2)
const dev = args.includes('--dev')
const standalone = pathToFileURL(process.argv[1]).href === import.meta.url
const root = dev || !standalone ? null : args[0] && resolve(args[0])
const port = Number(process.env.PORT || 5173)
const host = '127.0.0.1'
const origin = 'http://' + host + ':' + port
const vite = dev
  ? await (
      await import('vite')
    ).createServer({ server: { middlewareMode: true, hmr: false }, appType: 'spa' })
  : null
const index = dev ? null : await readFile('dist/index.html')
let busy = false
export async function handler(req, res) {
  const json = (data, status = 200) => {
    res.writeHead(status, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' })
    res.end(JSON.stringify(data))
  }
  if (!dev && req.headers.host !== new URL(origin).host) return json({}, 403)
  if (req.url === '/api/status') {
    try {
      await access('.engine/report' + (process.platform === 'win32' ? '.exe' : ''))
      return json({ online: true, root: root ? basename(root) || 'Local folder' : null })
    } catch {
      return json({ online: false })
    }
  }
  if (req.url === '/api/scans') {
    if (req.method !== 'POST' || req.headers['x-duplex'] !== 'scan' || req.headers.origin !== origin)
      return json({ error: 'Open DUPLEX at ' + origin }, 403)
    if (busy) return json({ error: 'A scan is already running.' }, 409)
    busy = true
    try {
      const body = [],
        limit = 70 * 1024 * 1024
      let bytes = 0
      for await (const b of req) {
        bytes += b.length
        if (bytes > limit) return json({ error: 'The selected files exceed the upload limit.' }, 413)
        body.push(b)
      }
      const form = await new Response(Buffer.concat(body), {
        headers: { 'Content-Type': req.headers['content-type'] },
      }).formData()
      return json(await scan(JSON.parse(form.get('options')), form.getAll('file'), root))
    } catch (e) {
      console.error(e.message)
      return json(
        {
          error: 'Could not scan the selection. Check the engine, permissions, and .txt files.',
        },
        400,
      )
    } finally {
      busy = false
    }
  }
  if (vite) return vite.middlewares(req, res)
  if (req.url !== '/' && req.url !== '/index.html') return json({}, 404)
  res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8', 'X-Frame-Options': 'DENY' })
  res.end(index)
}
if (standalone) createServer(handler).listen(port, host, () => console.log('DUPLEX · ' + origin))
