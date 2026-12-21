import { spawnSync } from 'node:child_process'
import { mkdirSync, readdirSync } from 'node:fs'
import { chdir } from 'node:process'
import { fileURLToPath } from 'node:url'
chdir(fileURLToPath(new URL('..', import.meta.url)))
mkdirSync('.engine', { recursive: true })
const compiler = process.env.CXX || 'g++'
function compile(...args) {
  const result = spawnSync(
    compiler,
    ['-std=c++17', '-O2', '-I../include', '-I../include/dupfinder', ...args],
    { stdio: 'inherit' },
  )
  if (result.error) throw result.error
  if (result.status !== 0) process.exit(1)
}
const objs = readdirSync('../src')
  .filter((f) => f.endsWith('.cpp'))
  .map((f) => {
    const out = '.engine/' + f + '.o'
    compile('-c', '../src/' + f, '-o', out)
    return out
  })
for (const [src, name] of [
  ['bridge/report', 'report'],
  ['../apps/make_dataset', 'make_dataset'],
  ['../tests/run_tests', 'checks'],
]) {
  compile(src + '.cpp', ...objs, '-o', '.engine/' + name)
}
