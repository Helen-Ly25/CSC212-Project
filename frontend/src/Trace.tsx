import { useState, useEffect } from 'react'
import { motion } from 'framer-motion'
import {
  ArrowRight,
  ChevronRight,
  ChevronLeft,
  Files,
  Play,
  Pause,
  RotateCcw,
  SkipForward,
  SkipBack,
  ArrowUpRight,
  FolderOpen,
  Check,
} from 'lucide-react'
import { Report, stages, useLab, nf, padded, counts, samples, warm, indexOfRun, study } from './model'
import { Button } from './ui'

const hex = (x: number) => x.toString(16).padStart(3, '0').toUpperCase()
const empty = [
  'The scanner found no nonempty text files.',
  'Every file had a unique size, so the engine skipped the second map.',
  'The engine did not query the filter. Open the cached 5-bit demo to see both buckets.',
  'No new votes. The fingerprints may have come from the cache, or the texts may contain no words.',
  'The tree needs two representatives with fingerprints to show a node visit.',
  'No pairs met the threshold for a union.',
]
export function lengthFor(r: Report, step: number) {
  const t = r.trace
  return [
    Math.min(16, r.files.length),
    t.candidates.length,
    t.probes.length,
    t.signatures.length,
    t.query.steps.length,
    t.merges.length,
  ][step]
}
function ScannerStrip({ r, i }: { r: Report; i: number }) {
  const start = Math.min(Math.max(0, r.files.length - 4), Math.max(i - 1, 0))
  return (
    <>
      <div className="tray-title">
        <FolderOpen />
        {r.label}
      </div>
      <div className="scanner-strip">
        {r.files.slice(start, start + 4).map(([name, bytes], j) => (
          <div key={j + start} className={i === start + j ? 'scanned' : ''}>
            <Files />
            <span title={name}>{name}</span>
            <small>{nf(bytes)} B</small>
            <b>#{j + start}</b>
          </div>
        ))}
      </div>
      <p>
        ID <b>#{i}</b> identifies the same file across all data structures.
      </p>
    </>
  )
}
function Candidate({ r, i }: { r: Report; i: number }) {
  const x = r.trace.candidates[i],
    first = x.sameHash[0]
  const identical = x.confirmed.length > 1
  const rows: [string, string, number[]][] = [
    ['Size', nf(r.files[first][1]) + ' bytes', x.sameSize],
    ['FNV-1a', x.hash, x.sameHash],
    [
      'Content',
      identical
        ? 'Byte-for-byte match'
        : x.sameHash.length > 1
          ? 'Reference group'
          : 'No other candidate',
      x.confirmed,
    ],
  ]
  return (
    <>
      <div className="hash-flow">
        {rows.map(([name, key, ids], j) => (
          <motion.div
            key={name}
            initial={{ opacity: 0.1, x: -10 }}
            animate={{ opacity: 1, x: 0 }}
            transition={{ delay: j * 0.19 }}
          >
            <strong>
              {name}
              <small className="mono">{key}</small>
            </strong>
            <ArrowRight />
            <div className="idlist">
              {ids.map((id) => (
                <b title={r.files[id][0]} key={id}>
                  #{id}
                </b>
              ))}
            </div>
          </motion.div>
        ))}
      </div>
      <p>
        The size map leads to the hash of file <b>#{first}</b>. Each list shows up to eight IDs.
      </p>
    </>
  )
}
function Buckets({ r, i }: { r: Report; i: number }) {
  const x = r.trace.probes[i]
  return (
    <>
      <div className="tray-title">
        <span>#{x.id}</span>
        <ArrowRight />
        12-bit fingerprint <b className="mono">0x{hex(x.tag)}</b>
      </div>
      <div className="buckets">
        {[x.first, x.second].map((bucket, j) => (
          <div key={j}>
            <strong>
              Bucket {j ? 'B' : 'A'} · {j ? x.b : x.a}
            </strong>
            <div>
              {bucket.map((v, k) => (
                <motion.b
                  key={k}
                  initial={{ opacity: 0.1, y: 5 }}
                  animate={{ opacity: 1, y: 0 }}
                  transition={{ delay: (4 * j + k) * 0.07 }}
                  className={v === x.tag ? 'found' : ''}
                >
                  {v ? hex(v) : '–'}
                </motion.b>
              ))}
            </div>
          </div>
        ))}
      </div>
      <p>
        {x.reused
          ? 'The filter found the fingerprint. The key matches the disk index, so the engine reuses the SimHash.'
          : x.positive
            ? 'False positive. The filter found the fingerprint, but the index has no matching key.'
            : 'Neither bucket contains the fingerprint. The engine skips the disk lookup.'}
      </p>
    </>
  )
}
function Votes({ r, i }: { r: Report; i: number }) {
  const [selected, pick] = useState(0)
  const x = r.trace.signatures[i]
  const net = x.votes[selected],
    max = Math.max(...x.votes.map(Math.abs), 1)
  return (
    <>
      <div className="tray-title">
        #{x.id}
        <ArrowRight />
        {nf(x.shingles)} sequences <ArrowRight />
        <span className="mono">{r.files[x.id][2]}</span>
      </div>
      <div className="votes">
        {[...x.votes].reverse().map((v, j) => (
          <motion.button
            title={'Bit ' + (63 - j) + ' · ' + v + ' net votes'}
            aria-label={'Bit ' + (63 - j)}
            aria-pressed={selected === 63 - j}
            key={j}
            initial={{ opacity: 0.1 }}
            animate={{ opacity: 1 }}
            transition={{ delay: j * 0.009 }}
            onClick={() => pick(63 - j)}
            style={{
              backgroundColor:
                v > 0
                  ? 'rgba(47,216,198,' + (0.19 + (0.6 * Math.abs(v)) / max) + ')'
                  : 'rgba(115,85,233,' + (0.22 + (0.62 * Math.abs(v)) / max) + ')',
            }}
          >
            {+(v > 0)}
          </motion.button>
        ))}
      </div>
      <p>
        Bit <b>{selected}</b> · {(x.shingles + net) / 2} votes for and {(x.shingles - net) / 2} against.
        The net vote is {net}, so the bit is <b>{+(net > 0)}</b>. Select another bit to inspect it.
      </p>
    </>
  )
}
function Branches({ r, i }: { r: Report; i: number }) {
  const q = r.trace.query,
    step = q.steps[i],
    d = step.distance,
    t = r.threshold
  const low = Math.max(0, d - t),
    high = Math.min(64, d + t)
  const keep = (e: number) => low <= e && e <= high
  const [selected, pick] = useState<number | null>(null)
  const n = step.children.length
  const active = step.children.filter(([e]) => keep(e)).length
  const match = d <= t
  const width = Math.max(532, n * 32 + 16)
  return (
    <>
      <div className="tray-title">
        Query #{q.id} <ArrowRight /> Visit {step.order} of {q.count}
        <span className={'tag ' + (match ? 'cyan' : 'violet')}>
          {match ? 'Match' : 'Outside threshold'}
        </span>
      </div>
      <div className="branch-scroll">
        <svg
          viewBox={'0 0 ' + width + ' 172'}
          style={{ minWidth: Math.min(1750, width * 0.72) }}
          aria-label="Eligible and pruned branches"
        >
          {step.children.map(([edge, child], j) => {
            const x = width / 2 + (j - (n - 1) / 2) * Math.min(61, (width - 47) / Math.max(1, n - 1))
            const color = keep(edge) ? '#42ddd2' : '#686983'
            return (
              <g
                key={edge}
                role="button"
                tabIndex={0}
                aria-label={'Edge ' + edge}
                onClick={() => pick(j)}
                onKeyDown={(e) => {
                  if (e.key === 'Enter') pick(j)
                }}
                style={{ cursor: 'pointer' }}
              >
                <title>
                  Edge {edge} · Node {child}
                </title>
                <motion.line
                  x1={width / 2}
                  y1="41"
                  x2={x}
                  y2="127"
                  stroke={color}
                  strokeWidth={selected === j ? 3 : 1.45}
                  strokeDasharray={keep(edge) ? undefined : '3 4'}
                  initial={{ opacity: 0 }}
                  animate={{ opacity: 1 }}
                  transition={{ delay: j * 0.018 }}
                />
                <circle
                  cx={x}
                  cy="127"
                  r="14.5"
                  stroke={selected === j ? 'white' : color}
                  fill={keep(edge) ? '#154044' : '#1d1e2a'}
                />
                <text x={x} y="132" fill={keep(edge) ? '#9afff6' : '#c0bdd9'} fontSize="13">
                  {edge}
                </text>
              </g>
            )
          })}
          <rect
            x={width / 2 - 97}
            y="6"
            rx="13"
            width="194"
            height="46"
            fill="#2c224b"
            stroke="#b194ff"
          />
          <text x={width / 2} y="25" fill="white" fontSize="13">
            Node [{step.node}] · File #{step.file}
          </text>
          <text x={width / 2} y="42" fill="#c6adff" fontSize="12">
            d = {d} · t = {t}
          </text>
          {!n && (
            <text x={width / 2} y="116" fill="#a0a3b8" fontSize="15">
              Leaf node · No branches
            </text>
          )}
        </svg>
      </div>
      <p>
        {selected !== null
          ? 'Edge ' +
            step.children[selected][0] +
            ' leads to node [' +
            step.children[selected][1] +
            ']. '
          : ''}
        Range{' '}
        <b>
          [{low}, {high}]
        </b>{' '}
        · {active} eligible branches in turquoise and {n - active} pruned. Each circle shows the distance
        for that edge.
      </p>
    </>
  )
}
function Union({ r, i }: { r: Report; i: number }) {
  const x = r.trace.merges[i]
  return (
    <>
      <div className="tray-title mono">
        unite({x.a}, {x.b})
        <span className={'tag ' + (x.exact ? 'violet' : 'cyan')}>{x.exact ? 'Exact' : 'Similar'}</span>
      </div>
      <svg
        className="uniongraph"
        viewBox="0 0 480 180"
        aria-label="Representatives before and after the union"
      >
        {[x.left, x.right].map((id, j) => (
          <g key={j}>
            <text x={100 + j * 280} y="17" fill="#bfbdd5" fontSize="13">
              Root of #{j ? x.b : x.a}
            </text>
            <motion.path
              d={'M' + (100 + j * 280) + ' 54 Q' + (100 + j * 280) + ' 135 240 135'}
              fill="none"
              stroke="#8669fb"
              strokeWidth={2}
              initial={{ pathLength: 0 }}
              animate={{ pathLength: 1 }}
              transition={{ duration: 0.48 }}
            />
            <circle cx={100 + j * 280} cy="54" r="28" stroke="#b29afc" fill="#30234e" />
            <text x={100 + j * 280} y="59" fill="white" fontSize="13">
              {id}
            </text>
          </g>
        ))}
        <motion.g initial={{ opacity: 0.05 }} animate={{ opacity: 1 }} transition={{ delay: 0.44 }}>
          <rect x="170" y="106" width="140" height="59" rx="20" fill="#13363b" stroke="#47ded3" />
          <text x="240" y="130" fontSize="15" fill="#8ff9f0">
            Root {x.root}
          </text>
          <text x="240" y="150" fontSize="13" fill="#d5fffa">
            {x.size} files
          </text>
        </motion.g>
      </svg>
      <p>
        {x.left === x.right
          ? 'Both files already had the same representative. The group stays the same.'
          : 'The roots were different. Union by rank selects #' + x.root + ' as the set representative.'}
      </p>
    </>
  )
}
const charts = [ScannerStrip, Candidate, Buckets, Votes, Branches, Union]
export function Replay({ show = false }: { show?: boolean }) {
  const { r, step, go } = useLab()
  const [local, L] = useState(0),
    [index, I] = useState(0),
    [play, P] = useState(false),
    [speed, S] = useState(1)
  const s = show ? local : step
  const stage = stages[s],
    Chart = charts[s],
    n = lengthFor(r, s)
  const i = Math.min(index, Math.max(0, n - 1))
  function chapter(k: number) {
    P(false)
    I(0)
    if (show) L(k)
    else go('Pipeline', k)
  }
  function jump(k: number) {
    P(false)
    I(Math.min(Math.max(0, n - 1), Math.max(0, k)))
  }
  // In presentation mode show two representative records for each chapter.
  useEffect(() => {
    if (!play) return
    const timer = setTimeout(
      () => {
        if (show) {
          const end = s === 5 || s === 4 ? n - 1 : Math.min(1, n - 1)
          if (i === 0 && end > 0) I(end)
          else if (s < 5) {
            I(0)
            L(s + 1)
          } else P(false)
        } else if (i < n - 1) I(i + 1)
        else P(false)
      },
      (show ? 5800 : 1900) / speed,
    )
    return () => clearTimeout(timer)
  }, [i, n, play, s, show, speed])
  const current = study[indexOfRun(r)]
  const firstRun = current?.cold ?? samples[5]
  const repeatRun = current?.warm ?? warm
  const demoCache = s === 2 && (r === firstRun || r === repeatRun)
  const matching = s === 4 ? r.trace.query.steps.findIndex((v) => v.distance <= r.threshold) : -1
  const firstNear = s === 5 ? r.trace.merges.findIndex((v) => !v.exact) : -1
  const special = matching >= 0 ? matching : firstNear
  return (
    <section className={'replay ' + (show ? 'tour' : 'panel pad')} aria-label="Operation replay">
      {show && (
        <div className="chapters">
          {stages.map((item, j) => (
            <button key={j} onClick={() => chapter(j)} className={j === s ? 'now' : ''}>
              {padded(j + 1)} · {item.name}
            </button>
          ))}
        </div>
      )}
      <div className="replay-main">
        <div className="explanation">
          <div className="stage-label">
            <stage.icon /> {padded(s + 1)} / 06 · {stage.name}
          </div>
          <h2>{stage.title}</h2>
          <p>{stage.body}</p>
          <div className="fact">
            <Check />
            {counts(r)[s]}
          </div>
          {!show && (
            <>
              <p className="cost">{stage.cost}</p>
              <a
                className="link"
                href={'https://github.com/Helen-Ly25/CSC212-Project/blob/main/src/' + stage.file}
                target="_blank"
                rel="noreferrer"
              >
                {stage.file}
                <ArrowUpRight />
              </a>
            </>
          )}
          {demoCache && !show && (
            <button
              className="link"
              onClick={() => {
                useLab.getState().load(r === repeatRun ? firstRun : repeatRun)
                chapter(2)
              }}
            >
              {r === repeatRun ? 'View first run' : 'View second run'}
              <ArrowRight />
            </button>
          )}
        </div>
        <div className="trace-box">
          <div className="between">
            <small>C++ trace · {n ? 'Sample ' + (i + 1) + ' of ' + n : 'No records'}</small>
            {special >= 0 && (
              <button className="link" onClick={() => jump(special)}>
                {s === 4 ? 'Show match' : 'Show similarity union'} <ArrowRight />
              </button>
            )}
          </div>
          {n > 0 ? (
            <motion.div
              className="illustration"
              key={s + '-' + i}
              initial={{ opacity: 0.3, y: 4 }}
              animate={{ opacity: 1, y: 0 }}
            >
              <Chart r={r} i={i} />
            </motion.div>
          ) : (
            <div className="illustration">
              <p>{empty[s]}</p>
            </div>
          )}
          <div className="scrubber">
            <Button kind="icon" aria-label="Previous record" onClick={() => jump(i - 1)} disabled={!i}>
              <ChevronLeft />
            </Button>
            <input
              aria-label="Select record"
              type="range"
              min={0}
              max={Math.max(1, n - 1)}
              value={i}
              disabled={n < 2}
              onChange={(e) => jump(+e.target.value)}
            />
            <Button
              kind="icon"
              aria-label="Next record"
              onClick={() => jump(i + 1)}
              disabled={i >= n - 1}
            >
              <ChevronRight />
            </Button>
          </div>
        </div>
      </div>
      <div className="playbar">
        <Button
          kind="icon"
          aria-label="Reset"
          onClick={() => {
            P(false)
            I(0)
            L(0)
          }}
        >
          <RotateCcw />
        </Button>
        <Button aria-label="Previous" disabled={!s} onClick={() => chapter(s - 1)}>
          <SkipBack />
          <span>Previous stage</span>
        </Button>
        <Button
          kind="primary"
          disabled={!show && n < 2}
          onClick={() => {
            if (!play) {
              if (!show && i === n - 1) I(0)
              if (show && s === 5 && i === n - 1) {
                I(0)
                L(0)
              }
            }
            P(!play)
          }}
        >
          {play ? <Pause /> : <Play />}
          {play ? 'Pause' : show ? 'Play tour' : 'Play'}
        </Button>
        <Button aria-label="Next" disabled={s === 5} onClick={() => chapter(s + 1)}>
          <span>Next stage</span>
          <SkipForward />
        </Button>
        <button
          className="rate"
          title="Change speed"
          onClick={() => S(speed === 1 ? 2 : speed === 2 ? 0.5 : 1)}
        >
          {speed}×
        </button>
      </div>
      {show && <small>The tour follows all six stages using selected operations from this scan.</small>}
    </section>
  )
}
