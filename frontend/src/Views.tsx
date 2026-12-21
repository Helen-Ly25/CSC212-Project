import { TextPair } from './Simulation'
import { Replay } from './Trace'
import { Pruning } from './Pruning'
import { useState } from 'react'
import { ChevronRight, Search, ArrowRight } from 'lucide-react'
import { motion } from 'framer-motion'
import {
  indexOfRun,
  counts,
  stages,
  Summary,
  useLab,
  ms,
  decimal,
  nf,
  bits,
  distance,
  padded,
  size,
} from './model'
import { Button, Modal } from './ui'
export function Compare({ s, close }: { s: Summary; close: () => void }) {
  const { r, idx } = useLab(),
    g = s.groups[idx]
  const [a, A] = useState(g.ids[0]),
    [b, B] = useState(g.ids[1])
  const left = r.files[a],
    right = r.files[b],
    d = distance(left[2], right[2])
  const exact = r.exact.some((group) => group.includes(a) && group.includes(b))
  const row = (i: number, change: (i: number) => void, other: number, name: string) => (
    <label>
      {name}
      <select value={i} onChange={(e) => change(+e.target.value)}>
        {g.ids.map((id) => (
          <option value={id} key={id} disabled={id === other}>
            {r.files[id][0]} · {size(r.files[id][1])}
          </option>
        ))}
      </select>
    </label>
  )
  return (
    <Modal wide={indexOfRun(r) >= 0} title={'Compare · Group ' + padded(idx + 1)} close={close}>
      <div className="comparison">
        <div className="space-y-4">
          {row(a, A, b, 'File A')}
          {row(b, B, a, 'File B')}
          <div className="surface space-y-3">
            <div className="between">
              <h3>SimHash</h3>
              <span className="mono">{d === null ? 'No fingerprint' : d + ' / 64 bits differ'}</span>
            </div>
            {left[2] &&
              right[2] &&
              [0, 16, 32, 48].map((offset) => (
                <div key={offset} className="bitrow">
                  {[left, right].map(([, , fp], i) => (
                    <div key={i}>
                      {i ? 'B' : 'A'}{' '}
                      {bits(fp!)
                        .slice(offset, offset + 16)
                        .split('')
                        .map((v, j) => (
                          <span
                            className={
                              bits(left[2]!)[offset + j] !== bits(right[2]!)[offset + j] ? 'diff' : ''
                            }
                            key={j}
                          >
                            {v}
                          </span>
                        ))}
                    </div>
                  ))}
                </div>
              ))}
          </div>
          <p>
            {exact
              ? 'The engine verified that both files match byte for byte.'
              : d === null
                ? 'Two fingerprints are required for comparison.'
                : d <= r.threshold
                  ? 'The fingerprints are within the threshold of ' +
                    r.threshold +
                    ' bits. Similarity alone cannot confirm identical content.'
                  : 'This pair exceeds the threshold of ' +
                    r.threshold +
                    ' bits. Other files in the group connect them through Union-Find.'}
          </p>
        </div>
        <TextPair first={a} second={b} />
      </div>
    </Modal>
  )
}
export function Results({ s, compare }: { s: Summary; compare: () => void }) {
  const { r, select } = useLab()
  const [q, Q] = useState(''),
    [f, F] = useState(0),
    [n, N] = useState(30)
  const groups = s.groups.filter(
    (g) =>
      (!f || f === 1 + Number(g.near)) &&
      g.ids.some((i) => r.files[i][0].toLowerCase().includes(q.toLowerCase())),
  )
  return (
    <section className="panel pad">
      <div className="between gap-3 flex-wrap mb-5">
        <div className="switch">
          {['All', 'Exact', 'Similar'].map((v, i) => (
            <button
              key={v}
              className={f === i ? 'active' : ''}
              onClick={() => {
                F(i)
                N(30)
              }}
            >
              {v}
            </button>
          ))}
        </div>
        <label className="searchbox">
          <Search />
          <input
            placeholder="Search files"
            value={q}
            onChange={(e) => {
              Q(e.target.value)
              N(30)
            }}
          />
        </label>
      </div>
      <p>
        {groups.length} groups · Similar groups can include exact copies. Space savings count only extra
        exact copies.
      </p>
      {groups.slice(0, n).map((g) => (
        <details key={g.idx}>
          <summary>
            <span>Group {padded(g.idx + 1)}</span>
            <span className={'tag ' + (g.near ? 'cyan' : 'violet')}>{g.near ? 'Similar' : 'Exact'}</span>
            <small>{g.ids.length} files</small>
            <ChevronRight />
          </summary>
          <div className="surface">
            {g.ids.map((id) => (
              <div key={id} className="between py-2 gap-3">
                <span className="break-all">{r.files[id][0]}</span>
                <small>{size(r.files[id][1])}</small>
              </div>
            ))}
            <Button
              onClick={() => {
                select(g.idx)
                compare()
              }}
            >
              Compare files <ArrowRight />
            </Button>
          </div>
        </details>
      ))}
      {n < groups.length && <Button onClick={() => N(n + 30)}>Show more</Button>}
    </section>
  )
}
export function Pipeline({ lab = false }: { lab?: boolean }) {
  const { r, go, step } = useLab()
  return (
    <section className="panel pad pipeline">
      <div className="between">
        <h2>Detection pipeline</h2>
        {!lab && (
          <button className="link" onClick={() => go('Pipeline')}>
            View step by step <ArrowRight />
          </button>
        )}
      </div>
      <div className="steps">
        {stages.map(({ name, icon: Icon }, i) => (
          <button
            className={lab && step === i ? 'current' : ''}
            key={name}
            onClick={() => go('Pipeline', i)}
          >
            <span className="symbol">
              <Icon />
            </span>
            <strong>{name}</strong>
            <small>{counts(r)[i]}</small>
          </button>
        ))}
      </div>
    </section>
  )
}
export function Lab() {
  const { step, r } = useLab()
  return (
    <>
      <Pipeline lab />
      <Replay key={step} />
      {step === 4 && <Pruning threshold={r.threshold} />}
    </>
  )
}
export function Performance({ s }: { s: Summary }) {
  const { r } = useLab(),
    b = r.baseline
  return (
    <>
      <section className="panel pad space-y-6">
        <div className="between">
          <h2>Engine time</h2>
          <h2 className="mono">{ms(s.total)}</h2>
        </div>
        {['File scan', 'Exact duplicates', 'Cache and SimHash', 'BK-Tree and Union-Find'].map(
          (label, i) => (
            <div key={i}>
              <div className="between mb-2">
                <span>{label}</span>
                <span className="mono">{ms(r.times[i])}</span>
              </div>
              <div className="bar">
                <motion.div
                  initial={{ width: 0 }}
                  animate={{ width: (100 * r.times[i]) / (s.total || 1) + '%' }}
                />
              </div>
            </div>
          ),
        )}
        <small>
          One run on {nf(r.files.length)} files. Timings exclude file transfer, dataset generation, and
          rendering.
        </small>
      </section>
      <section className="panel pad space-y-4">
        <h2>Exact duplicate detection vs. brute force</h2>
        {b ? (
          <>
            <p>
              The engine took {ms(r.times[1])} to find exact duplicates. Brute force took {ms(b.ms)} to
              compare {nf(b.comparisons)} pairs.{' '}
              {b.agrees ? 'Both methods found the same groups.' : 'The results differ. Check the files.'}
            </p>
            <small>
              Brute-force time divided by exact detection time ·{' '}
              {r.times[1] ? decimal(b.ms / r.times[1]) + '×' : 'Insufficient data'}. Each measurement
              depends on the machine and disk cache.
            </small>
          </>
        ) : (
          <p>Enable the comparison in a new local scan with up to 500 files.</p>
        )}
      </section>
    </>
  )
}
