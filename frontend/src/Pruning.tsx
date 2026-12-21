import { motion } from 'framer-motion'
import { useState } from 'react'
export function Pruning({ threshold }: { threshold: number }) {
  const [d, D] = useState(12),
    [t, T] = useState(threshold)
  const edges = [2, 5, 9, 12, 16, 20, 29, 38, 46, 54, 62]
  const low = Math.max(0, d - t),
    high = Math.min(64, d + t)
  const keep = (e: number) => e >= low && e <= high
  return (
    <section className="surface pruning">
      <div className="between flex-wrap gap-2">
        <h3>Pruning simulator</h3>
        <small>
          Example · {edges.filter(keep).length} of {edges.length} active branches
        </small>
      </div>
      <svg
        viewBox="0 0 650 174"
        role="img"
        aria-label={'Active branches between ' + low + ' and ' + high + ' bits'}
      >
        {edges.map((e, i) => {
          const x = 35 + i * 58,
            active = keep(e),
            c = active ? '#4dded6' : '#55586e'
          return (
            <g key={e}>
              <motion.line
                x1="325"
                y1="36"
                x2={x}
                y2="136"
                animate={{ stroke: c }}
                strokeWidth="1.6"
                strokeDasharray={active ? '' : '4 5'}
              />
              <motion.circle
                cx={x}
                cy="136"
                r="18"
                animate={{ stroke: c, fill: active ? '#164144' : '#191b28' }}
                strokeWidth="1.6"
              />
              <text
                x={x}
                y="141"
                textAnchor="middle"
                fill={active ? '#adfff8' : '#a6a8bf'}
                fontSize="15"
              >
                {e}
              </text>
            </g>
          )
        })}
        <rect x="267" y="10" width="116" height="40" rx="16" stroke="#b4a0ff" fill="#352754" />
        <text x="325" y="35" textAnchor="middle" fill="#fff" fontSize="15">
          d = {d}
        </text>
      </svg>
      <div className="grid gap-5 sm:grid-cols-2">
        <label>
          Distance d · {d} bits
          <input type="range" min="0" max="64" value={d} onChange={(e) => D(+e.target.value)} />
        </label>
        <label>
          Threshold t · {t} bits
          <input type="range" min="0" max="64" value={t} onChange={(e) => T(+e.target.value)} />
        </label>
      </div>
      <p className="mt-4">
        The node {d <= t ? 'matches' : 'falls outside the threshold'}. Compare each edge label with the
        range [{low}, {high}]. Only the turquoise branches could contain matches.
      </p>
      <small>
        These controls only affect the example. Start a new scan to change the engine threshold.
      </small>
    </section>
  )
}
