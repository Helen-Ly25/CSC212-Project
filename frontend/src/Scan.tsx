import { useState, useRef } from 'react'
import { useMutation } from '@tanstack/react-query'
import { LoaderCircle, FolderOpen, FilePlus2, ScanLine } from 'lucide-react'
import { samples, warm, study, indexOfRun, getTexts, Report, useLab, nf, size } from './model'
import { hasWasm, scanInBrowser } from './browserEngine'
import { Button, Modal } from './ui'
const example = import.meta.glob<string>('../examples/*.txt', {
  eager: true,
  query: '?raw',
  import: 'default',
})
export type Status = { online: boolean; root?: string }
export async function status(): Promise<Status> {
  if (location.protocol === 'file:') return { online: false }
  const res = await fetch('/api/status', { signal: AbortSignal.timeout(2500) })
  if (!res.ok) throw Error()
  return res.json()
}
export function Scanner({ engine, close }: { engine: Status; close: () => void }) {
  const { r, load, view } = useLab()
  const [chosen, choose] = useState(Math.max(0, indexOfRun(r)))
  const [exampleSelected, didExample] = useState(false)
  const [source, setSource] = useState(
    view === 'Simulation' && hasWasm ? 'study' : engine.root ? 'root' : 'sample',
  )
  const [reuse, setReuse] = useState(false)
  const [loaded, progress] = useState(0)
  const controller = useRef<AbortController | null>(null)
  const [count, setCount] = useState(500),
    [threshold, t] = useState(engine.online ? r.threshold : 5)
  const [cache, c] = useState(true),
    [base, b] = useState(false)
  const [files, setFiles] = useState<File[]>([]),
    [warning, warn] = useState('')
  const file = useRef<HTMLInputElement>(null),
    folder = useRef<HTMLInputElement>(null)
  const bytes = files.reduce((n, f) => n + f.size, 0)
  const pick = (list: FileList | null) => {
    if (!list) return
    const keep = Array.from(list).filter((f) => /\.txt$/i.test(f.name) && f.size > 0)
    didExample(false)
    setFiles(keep)
    warn(
      list.length > keep.length ? list.length - keep.length + ' skipped due to file type or size.' : '',
    )
  }
  const inMemory = (!engine.online && source === 'files') || source === 'study'
  const pendingCount = source === 'study' ? study[chosen].info.files : files.length
  const canCompare = source === 'sample' ? count <= 500 : source === 'root' || pendingCount <= 500
  const tooBig = bytes > (inMemory ? 16 : 64) * 1024 * 1024 || files.length > (inMemory ? 4000 : 25000)
  const scan = useMutation({
    mutationFn: async (): Promise<Report> => {
      if (source === 'study') {
        progress(0)
        controller.current = new AbortController()
        const signal = controller.current.signal
        const chosenSet = study[chosen]
        const data = await getTexts(chosen)
        if (signal.aborted) throw new Error('Scan canceled.')
        const docs = data.map((text, i) => new File([text], chosenSet.cold.files[i][0]))
        const result = await scanInBrowser(docs, threshold, base && canCompare, progress, signal)
        return { ...result, label: 'Set ' + chosenSet.info.dataset + ' · Live WebAssembly' }
      }
      if (!engine.online) {
        if (source === 'sample')
          return reuse && threshold === 5 ? warm : (samples[threshold] ?? samples[5])
        progress(0)
        controller.current = new AbortController()
        return scanInBrowser(files, threshold, base && canCompare, progress, controller.current.signal)
      }
      const form = new FormData()
      form.set(
        'options',
        JSON.stringify({
          source,
          count,
          threshold,
          cache,
          baseline: base && canCompare,
          paths: source === 'files' ? files.map((f) => f.webkitRelativePath || f.name) : [],
        }),
      )
      if (source === 'files') files.forEach((f) => form.append('file', f, 'text.txt'))
      const response = await fetch('/api/scans', {
        method: 'POST',
        headers: { 'X-Duplex': 'scan' },
        body: form,
      })
      const result = await response.json()
      if (!response.ok) throw Error(result.error)
      return result
    },
    onSuccess: (report) => {
      if (source === 'files' && exampleSelected) {
        load({ ...report, label: 'The observatory · 10 texts' })
        if (report.near.length) useLab.getState().select(report.exact.length)
      } else load(report)
      close()
    },
  })
  return (
    <Modal
      title="New scan"
      close={() => {
        if (!scan.isPending) close()
        else if (inMemory) controller.current?.abort()
      }}
    >
      <fieldset disabled={scan.isPending} className="space-y-5">
        <div className="switch">
          {[
            ['sample', 'Demo'],
            ...(hasWasm && study.length ? [['study', 'Study']] : []),
            ...(hasWasm || engine.online ? [['files', 'My files']] : []),
            ...(engine.root ? [['root', 'Local folder']] : []),
          ].map(([k, label]) => (
            <button
              key={k}
              onClick={() => {
                if (k === 'sample' && !engine.online && ![2, 5, 8].includes(threshold)) t(5)
                setSource(k)
              }}
              className={source === k ? 'active' : ''}
            >
              {label}
            </button>
          ))}
        </div>
        {source === 'study' ? (
          <>
            <label>
              Controlled dataset
              <select value={chosen} onChange={(e) => choose(+e.target.value)}>
                {study.map(({ info: v }, i) => (
                  <option key={i} value={i}>
                    Set {v.dataset} · {nf(v.files)} files{i === 4 ? ' · 10% alternative' : ''}
                  </option>
                ))}
              </select>
            </label>
            <p>
              The C++ engine reads the embedded texts in this tab. Each scan starts fresh. Open
              Simulation to compare the saved cache runs.
            </p>
          </>
        ) : !engine.online && source === 'sample' ? (
          <>
            <p>
              Explore saved results from the C++ engine for 500 files. Change the threshold to see how
              the groups change.
            </p>
            <div className="switch">
              {[2, 5, 8].map((n) => (
                <button
                  key={n}
                  onClick={() => {
                    t(n)
                    setReuse(false)
                  }}
                  className={threshold === n ? 'active' : ''}
                >
                  {n} bits
                </button>
              ))}
            </div>
            {threshold === 5 && (
              <label>
                <input type="checkbox" checked={reuse} onChange={(e) => setReuse(e.target.checked)} />{' '}
                View the second scan with cached fingerprints
              </label>
            )}
            <small>
              {hasWasm
                ? 'Use My files to run C++ locally in your browser.'
                : 'Run npm start from frontend/ for live scans, or build with WebAssembly.'}
            </small>
          </>
        ) : source === 'sample' ? (
          <label>
            Demo dataset
            <select value={count} onChange={(e) => setCount(+e.target.value)}>
              {[500, 1000, 2000, 4000, 8000, 16000, 25000].map((n) => (
                <option value={n} key={n}>
                  {nf(n)} .txt files
                </option>
              ))}
            </select>
          </label>
        ) : source === 'root' ? (
          <p>
            The server will scan the folder you selected at startup, “{engine.root}”, including its
            subfolders.
          </p>
        ) : (
          <div className="pick">
            <div className="flex flex-wrap gap-2">
              <Button onClick={() => file.current?.click()}>
                <FilePlus2 />
                Files
              </Button>
              <Button onClick={() => folder.current?.click()}>
                <FolderOpen />
                Folder
              </Button>
            </div>
            <input
              hidden
              multiple
              ref={file}
              type="file"
              accept=".txt"
              onChange={(e) => pick(e.target.files)}
            />
            <input
              hidden
              multiple
              ref={folder}
              type="file"
              {...{ webkitdirectory: '' }}
              onChange={(e) => pick(e.target.files)}
            />
            <p>
              {files.length ? nf(files.length) + ' files · ' + size(bytes) : 'Nonempty .txt files only.'}{' '}
              {warning}
            </p>
            <small>
              {inMemory
                ? 'Up to 4,000 files and 16 MiB total. WebAssembly analyzes them in memory in this tab.'
                : 'Up to 25,000 files and 64 MiB total. The local server scans temporary copies and removes them when the scan finishes.'}
            </small>
            <button
              className="link example-link"
              onClick={() => {
                setFiles(
                  Object.entries(example)
                    .sort(([a], [b]) => a.localeCompare(b))
                    .map(([path, text]) => new File([text], path.split('/').pop()!)),
                )
                t(5)
                b(true)
                didExample(true)
                warn('Observatory example.')
              }}
            >
              Load 10 sample texts
            </button>
            {tooBig && (
              <p className="error">Select fewer files or start the server with the folder path.</p>
            )}
          </div>
        )}
        {(engine.online || source !== 'sample') && (
          <>
            {' '}
            <label>
              Hamming threshold · {threshold} of 64 bits
              <input
                type="range"
                min="0"
                max="64"
                value={threshold}
                onChange={(e) => t(+e.target.value)}
              />
            </label>
            {source !== 'files' && source !== 'study' && (
              <label>
                <input type="checkbox" checked={cache} onChange={(e) => c(e.target.checked)} /> Reuse
                fingerprints with the Cuckoo filter
              </label>
            )}
            <label>
              <input
                type="checkbox"
                disabled={!canCompare}
                checked={canCompare && base}
                onChange={(e) => b(e.target.checked)}
              />{' '}
              Compare with brute force for up to 500 files
            </label>
          </>
        )}
        <small>
          A higher threshold allows more differences between fingerprints and can increase search time.
        </small>
        {scan.isError && (
          <p role="alert" className="error">
            {scan.error.message}
          </p>
        )}
        <Button
          kind="primary"
          className="w-full"
          onClick={() => scan.mutate()}
          disabled={scan.isPending || (source === 'files' && (!files.length || tooBig))}
        >
          {scan.isPending ? (
            <>
              <LoaderCircle className="animate-spin" />
              {inMemory && loaded < pendingCount
                ? 'Loading ' + loaded + ' / ' + pendingCount
                : 'Scanning…'}
            </>
          ) : (
            <>
              <ScanLine />
              {engine.online || inMemory ? 'Start scan' : 'Open run'}
            </>
          )}
        </Button>
      </fieldset>
      {scan.isPending && inMemory && (
        <Button className="w-full mt-2" onClick={() => controller.current?.abort()}>
          Cancel
        </Button>
      )}
    </Modal>
  )
}
