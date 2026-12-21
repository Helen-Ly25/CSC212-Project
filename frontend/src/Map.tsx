import { useState, useRef } from 'react'
import { scaleSqrt } from 'd3-scale'
import {
  Plus,
  Minus,
  Maximize,
  Scan,
  FileText,
  ArrowRight,
  ChevronLeft,
  ChevronRight,
} from 'lucide-react'
import { useLab, Group, Summary, padded, size, distance } from './model'
import { Button, Modal } from './ui'
// Fixed anchors keep group positions stable across selection and zoom.
// A halo indicates the selected group. A dashed edge requires a direct match.
const anchors = [
  [408, 188],
  [344, 334],
  [785, 45],
  [186, 46],
  [535, 75],
  [109, 237],
  [704, 72],
  [549, 283],
  [261, 66],
  [773, 289],
  [369, 53],
  [161, 322],
  [753, 156],
  [299, 185],
  [481, 331],
  [618, 126],
  [585, 191],
  [200, 171],
  [56, 164],
  [41, 310],
  [270, 288],
  [134, 105],
  [668, 218],
  [535, 151],
]
const radius = scaleSqrt().domain([2, 5]).range([18, 41]).clamp(true)
const rand = (i: number) => {
  const n = Math.sin(i * 14.281 + 37.4) * 43992.8
  return n - Math.floor(n)
}
const colors = ['#9a78ff', '#32e0da']
function Cluster({ g, x, y, slot }: { g: Group; x: number; y: number; slot: number }) {
  const { idx, select, r } = useLab()
  const on = g.idx === idx,
    c = colors[+g.near],
    n = Math.min(8, g.ids.length)
  const rad = slot === 0 ? 62 : radius(n)
  const pts = Array.from({ length: n }, (_, j) => {
    const a = (j * 2 * Math.PI) / n + slot * 1.37 - 0.3
    return [Math.cos(a) * rad, Math.sin(a) * rad * 0.87]
  })
  return (
    <g
      role="button"
      tabIndex={0}
      aria-label={'Group ' + (g.idx + 1) + ' · ' + g.ids.length + ' files'}
      className="cluster"
      aria-pressed={on}
      onClick={() => select(g.idx)}
      onKeyDown={(e) => {
        if (e.key === 'Enter' || e.key === ' ') {
          e.preventDefault()
          select(g.idx)
        }
      }}
      transform={'translate(' + x + ' ' + y + ')'}
    >
      <title>
        Group {padded(g.idx + 1)} · {g.ids.length} files
      </title>
      <circle r={rad + 22} fill="transparent" />
      <circle
        pointerEvents="none"
        r={rad + 50}
        fill={'url(#glow' + Number(g.near) + ')'}
        opacity={on ? 1 : 0.55}
      />
      {on && (
        <>
          <circle
            r={rad + 19}
            stroke={c}
            strokeDasharray="4 5"
            opacity=".78"
            fill={c}
            fillOpacity=".07"
          />
          <circle r={rad + 15} stroke={c} opacity=".2" fill="none" />
        </>
      )}
      {pts.map(([a, b], i) =>
        pts.slice(i + 1).map(([u, v], j) => {
          const d = distance(r.files[g.ids[i]][2], r.files[g.ids[i + j + 1]][2])
          if (g.near && (d === null || d > r.threshold)) return null
          return (
            <line
              key={i + '-' + j}
              x1={a}
              y1={b}
              x2={u}
              y2={v}
              stroke={c}
              strokeWidth={on ? 1.7 : 1.25}
              strokeOpacity={on ? 0.86 : 0.62}
              strokeDasharray={g.near ? '4 4' : ''}
            />
          )
        }),
      )}
      {pts.map(([a, b], j) => (
        <g key={j} transform={'translate(' + a + ' ' + b + ')'}>
          <circle r={on ? 22 : 16} fill={'url(#glow' + Number(g.near) + ')'} />
          <circle
            r={(on ? 9 : 5.5) + rand(slot * 19 + j) * 3}
            stroke={g.near ? '#92fff7' : '#c7b4ff'}
            strokeWidth="1.3"
            fill={'url(#ball' + Number(g.near) + ')'}
          />
        </g>
      ))}
      {on && (
        <g transform={'translate(0 ' + (y > 270 ? -rad - 26 : rad + 27) + ')'}>
          <rect x="-42" y="-13" width="84" height="25" rx="7" fill="#1d1e30" stroke={c} />
          <text y="4" fill="#fff" textAnchor="middle" fontSize="13" fontWeight="550">
            Group {padded(g.idx + 1)}
          </text>
        </g>
      )}
    </g>
  )
}
export function MapPanel({ s }: { s: Summary }) {
  const { idx, r } = useLab()
  const [chosen, setFilter] = useState(-1),
    [zoom, z] = useState(1),
    [full, expand] = useState(false)
  const [offset, pan] = useState([0, 0])
  const drag = useRef<number[] | null>(null)
  const filter = s.groups[idx] && +s.groups[idx].near !== chosen ? -1 : chosen
  const filtered = s.groups.filter((g) => filter === -1 || +g.near === filter)
  // Reserve a few places for similarity components in larger reports.
  const firstNear = filtered.findIndex((g) => g.near)
  const shown =
    firstNear >= 24
      ? [...filtered.slice(0, 20), ...filtered.slice(firstNear, firstNear + 4)]
      : filtered.slice(0, 24)
  if (shown.length && !shown.some((g) => g.idx === idx) && filtered.some((g) => g.idx === idx))
    shown[shown.length - 1] = s.groups[idx]
  const compact = shown.length <= 6
  const small = [
    [418, 174],
    [145, 110],
    [700, 206],
    [206, 275],
    [598, 82],
    [540, 302],
  ]
  const spots = shown.map((_, i) =>
    compact
      ? shown.length === 2
        ? [
            [255, 185],
            [585, 185],
          ][i]
        : small[i]
      : anchors[i],
  )
  const area = (
    <div className="maparea">
      <div className="legend flex flex-wrap gap-4">
        {['Exact', 'Similar'].map((label, i) => (
          <button
            key={i}
            disabled={!s.groups.some((g) => +g.near === i)}
            aria-pressed={filter === i}
            className={filter !== -1 && i !== filter ? 'dim' : ''}
            onClick={() => {
              const f = filter === i ? -1 : i
              setFilter(f)
              const g = s.groups.find((g) => +g.near === f)
              if (g) useLab.getState().select(g.idx)
            }}
          >
            <i style={{ background: colors[i] }} />
            {label}
          </button>
        ))}
        <span>
          <i style={{ background: '#65718b' }} />
          Ungrouped
        </span>
      </div>
      <svg
        className="graph"
        viewBox="0 0 838 382"
        aria-label="File groups"
        onPointerDown={(e) => {
          if (zoom <= 1 || (e.target as Element).closest('.cluster')) return
          drag.current = [e.clientX, e.clientY, ...offset]
          e.currentTarget.setPointerCapture(e.pointerId)
        }}
        onPointerMove={(e) => {
          if (!drag.current) return
          const [x, y, a, b] = drag.current
          const k = 838 / e.currentTarget.clientWidth
          const bound = (p: number, h: number) => Math.max(-h * (zoom - 1), Math.min(h * (zoom - 1), p))
          pan([bound(a + k * (e.clientX - x), 419), bound(b + k * (e.clientY - y), 191)])
        }}
        onPointerUp={() => (drag.current = null)}
        onPointerCancel={() => (drag.current = null)}
        style={{ touchAction: zoom > 1 ? 'none' : 'pan-y', cursor: zoom > 1 ? 'grab' : 'default' }}
      >
        <defs>
          {colors.map((c, i) => (
            <radialGradient key={i} id={'glow' + i}>
              <stop stopColor={c} stopOpacity=".38" />
              <stop offset="1" stopColor={c} stopOpacity="0" />
            </radialGradient>
          ))}
          {colors.map((c, i) => (
            <radialGradient key={i} id={'ball' + i} cx=".3" cy=".25" r=".8">
              <stop stopColor={i ? '#8ffff7' : '#d9caff'} />
              <stop offset=".5" stopColor={c} />
              <stop offset="1" stopColor={i ? '#0ca9b5' : '#6e43f6'} />
            </radialGradient>
          ))}
        </defs>
        <g
          transform={
            'translate(' +
            (offset[0] + 419) +
            ' ' +
            (offset[1] + 191) +
            ') scale(' +
            zoom +
            ') translate(-419 -191)'
          }
        >
          {s.unique.slice(0, 450).map((id, i) => {
            const x = rand(i * 4) * 830,
              y = rand(i * 4 + 1) * 374
            return (
              <circle
                key={i}
                cx={x}
                cy={y}
                r={1.1 + rand(i * 4 + 2) ** 3 * 2.9}
                fill="#71809f"
                opacity={0.18 + rand(i * 4 + 3) * 0.56}
              >
                <title>{r.files[id][0]}</title>
              </circle>
            )
          })}
          {shown.map((g, i) => (
            <Cluster key={g.idx} g={g} x={spots[i][0]} y={spots[i][1]} slot={compact ? 0 : i} />
          ))}
        </g>
      </svg>
      {!shown.length && <span className="empty">No groups in this view</span>}
      <div className="zoom">
        <Button kind="icon" aria-label="Zoom in" onClick={() => z(Math.min(3, zoom + 0.4))}>
          <Plus />
        </Button>
        <Button
          kind="icon"
          aria-label="Zoom out"
          onClick={() => {
            z(Math.max(1, zoom - 0.4))
            pan([0, 0])
          }}
        >
          <Minus />
        </Button>
        <Button
          kind="icon"
          aria-label="Recenter"
          onClick={() => {
            z(1)
            pan([0, 0])
          }}
        >
          <Scan />
        </Button>
      </div>
      <span className="caption">
        {shown.length} of {filtered.length} groups{' '}
        {filtered.length > 24 || s.unique.length > 450 || shown.some((g) => g.ids.length > 8)
          ? '· Sample'
          : ''}
      </span>
    </div>
  )
  return (
    <section className="panel map">
      <div className="between panelhead">
        <h2>Similarity map</h2>
        <Button kind="icon" aria-label="Expand map" onClick={() => expand(true)}>
          <Maximize />
        </Button>
      </div>
      {full ? (
        <Modal title="Similarity map" wide close={() => expand(false)}>
          {area}
        </Modal>
      ) : (
        area
      )}
    </section>
  )
}
export function Inspector({ s, compare }: { s: Summary; compare: () => void }) {
  const { r, idx, select } = useLab(),
    g = s.groups[idx],
    n = s.groups.length
  if (!g)
    return (
      <section className="panel inspector">
        <h2>No matches</h2>
        <p>Try another folder or raise the threshold to find similar texts.</p>
      </section>
    )
  return (
    <section className="panel inspector">
      <div className="between">
        <h2>Group {padded(idx + 1)}</h2>
        <div className="flex gap-1">
          <Button kind="icon" aria-label="Previous group" onClick={() => select((idx + n - 1) % n)}>
            <ChevronLeft />
          </Button>
          <Button kind="icon" aria-label="Next group" onClick={() => select((idx + 1) % n)}>
            <ChevronRight />
          </Button>
        </div>
      </div>
      <div className="flex gap-3 items-center mt-2 mb-3">
        <span className={'tag ' + (g.near ? 'cyan' : 'violet')}>{g.near ? 'Similar' : 'Exact'}</span>
        <small>{g.ids.length} files</small>
      </div>
      <div className="filelist">
        {g.ids.map((i) => (
          <div className="file" key={i}>
            <FileText />
            {g.near && g.ids.length === 3 && <small>#{i}</small>}
            <span title={r.files[i][0]}>{r.files[i][0]}</span>
            <small>{size(r.files[i][1])}</small>
          </div>
        ))}
      </div>
      {g.near && g.ids.length === 3 && (
        <div className="triangle">
          {[
            [0, 1],
            [1, 2],
            [0, 2],
          ].map(([a, b]) => {
            const d = distance(r.files[g.ids[a]][2], r.files[g.ids[b]][2])
            return (
              <span key={a + '-' + b} className={d !== null && d <= r.threshold ? 'cyan' : 'outside'}>
                #{g.ids[a]} ↔ #{g.ids[b]}
                <b>{d ?? '—'} bits</b>
              </span>
            )
          })}
        </div>
      )}
      <Button className="w-full mt-4" onClick={compare}>
        Compare files <ArrowRight />
      </Button>
    </section>
  )
}
