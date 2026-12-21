const code = import.meta.glob<string>('../engine-web/duplex.js', {
  eager: true,
  query: '?raw',
  import: 'default',
})['../engine-web/duplex.js']
export const hasWasm = Boolean(code)
import workerCode from '../engine-web/run.js?raw'
import type { Report } from './model'

export function scanInBrowser(
  files: File[],
  threshold: number,
  baseline: boolean,
  progress: (n: number) => void,
  signal: AbortSignal,
) {
  return new Promise<Report>((resolve, reject) => {
    if (!code) return reject(new Error('Start the local server or rebuild with WebAssembly.'))
    const url = URL.createObjectURL(new Blob([code, '\n', workerCode], { type: 'text/javascript' }))
    let worker: Worker
    try {
      worker = new Worker(url)
    } catch {
      URL.revokeObjectURL(url)
      reject(
        new Error(
          'Your browser blocked the local engine. Open the downloaded HTML file in Chrome or Firefox.',
        ),
      )
      return
    }
    const stop = () => {
      worker.terminate()
      URL.revokeObjectURL(url)
      signal.removeEventListener('abort', cancel)
    }
    function cancel() {
      stop()
      reject(new Error('Scan canceled.'))
    }
    signal.addEventListener('abort', cancel)
    worker.onmessage = ({ data }) => {
      if (data.loaded) {
        progress(data.loaded)
        return
      }
      stop()
      if (data.error) reject(new Error(data.error))
      else resolve(data.result)
    }
    worker.onerror = () => {
      stop()
      reject(
        new Error(
          'WebAssembly could not start. Open the downloaded HTML file in an up-to-date browser.',
        ),
      )
    }
    try {
      worker.postMessage({
        files,
        threshold,
        baseline,
        labels: files.map((f) => f.webkitRelativePath || f.name),
      })
    } catch (err) {
      stop()
      reject(err)
    }
  })
}
