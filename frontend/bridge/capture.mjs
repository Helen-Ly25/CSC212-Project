import { execFileSync } from 'node:child_process'
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs'
import { resolve, join } from 'node:path'
const tmp = mkdtempSync(resolve('.engine', 'capture-'))
const run = (name, ...args) =>
  execFileSync(resolve('.engine', name + (process.platform === 'win32' ? '.exe' : '')), args)
try {
  run('make_dataset', tmp, '500')
  for (const [threshold, file] of [
    [2, 'demo2'],
    [8, 'demo8'],
    [5, 'demo'],
    [5, 'repeat'],
  ]) {
    const result = JSON.parse(
      run('report', join(tmp, 'files'), String(threshold), join(tmp, 'cache-' + threshold), '1'),
    )
    if (!result.baseline?.agrees || !result.trace) throw Error('No trace or exact baseline mismatch')
    writeFileSync('src/' + file + '.json', JSON.stringify(result) + '\n')
    console.log(
      file,
      result.hits,
      result.trace.query.id,
      result.trace.query.count,
      result.trace.query.steps.length,
    )
  }
} finally {
  rmSync(tmp, { recursive: true, force: true })
}
