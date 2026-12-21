import { execFile } from 'node:child_process'
import { promisify } from 'node:util'
import { mkdtemp, rm, writeFile, mkdir, access } from 'node:fs/promises'
import { resolve, basename, join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { createHash } from 'node:crypto'
const engine = fileURLToPath(new URL('../.engine/', import.meta.url))
const run = (name, ...args) =>
  promisify(execFile)(join(engine, name + (process.platform === 'win32' ? '.exe' : '')), args, {
    maxBuffer: 48 * 1024 * 1024,
    timeout: 180000,
  })
export const datasets = [500, 1000, 2000, 4000, 8000, 16000, 25000]
export async function scan(options, files = [], root = null) {
  const { source, threshold, count, cache, baseline } = options
  if (!Number.isInteger(threshold) || threshold < 0 || threshold > 64) throw Error('threshold')
  let dir, temp, label
  const names = new Map()
  try {
    if (source === 'sample' && datasets.includes(count)) {
      const out = join(engine, 'sample-' + count)
      try {
        await access(join(out, 'complete'))
      } catch {
        await run('make_dataset', out, String(count))
        await writeFile(join(out, 'complete'), 'ok')
      }
      dir = join(out, 'files')
      label = 'Demo · ' + count + ' files'
    } else if (source === 'root' && root) {
      dir = resolve(root)
      label = basename(dir) || 'Local folder'
    } else if (source === 'files' && files.length > 0 && files.length <= 25000) {
      temp = dir = await mkdtemp(join(engine, 'scan-'))
      label = 'Local selection'
      const paths = options.paths
      if (paths?.length !== files.length) throw Error('list')
      // Browser names are labels only. Never use them as paths on the host.
      for (let i = 0; i < files.length; i++) {
        const path = paths[i]
        if (typeof path !== 'string' || !path.toLowerCase().endsWith('.txt') || path.length > 4096)
          throw Error('txt')
        const key = String(i).padStart(6, '0') + '.txt'
        names.set(key, path)
        await writeFile(join(dir, key), new Uint8Array(await files[i].arrayBuffer()))
      }
    } else throw Error('source')
    const cacheFile =
      cache && !temp ? join(engine, createHash('sha256').update(dir).digest('hex') + '.cache') : ''
    const { stdout } = await run('report', dir, String(threshold), cacheFile, baseline ? '1' : '0')
    const result = JSON.parse(stdout)
    if (temp) for (const f of result.files) f[0] = names.get(f[0])
    return { ...result, label }
  } finally {
    if (temp) await rm(temp, { recursive: true, force: true })
  }
}
