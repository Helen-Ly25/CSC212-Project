import { spawnSync } from 'node:child_process'
import { readdirSync, mkdirSync } from 'node:fs'
const sources = readdirSync('../src')
  .filter((f) => f.endsWith('.cpp') && f !== 'baselines.cpp')
  .map((f) => '../src/' + f)
mkdirSync('engine-web', { recursive: true })
const result = spawnSync(
  'em++',
  [
    '-std=c++17',
    '-O2',
    '-fexceptions',
    '-I../include',
    '-I../include/dupfinder',
    ...sources,
    'bridge/report.cpp',
    '-sSINGLE_FILE=1',
    '-sMODULARIZE=1',
    '-sEXPORT_NAME=createDuplex',
    '-sENVIRONMENT=worker',
    '-sINVOKE_RUN=0',
    '-sSTACK_SIZE=2097152',
    '-sALLOW_MEMORY_GROWTH=1',
    '-sEXPORTED_RUNTIME_METHODS=FS,callMain',
    '-o',
    'engine-web/duplex.js',
  ],
  { stdio: 'inherit' },
)
if (result.error) throw result.error
if (result.status !== 0) process.exit(1)
