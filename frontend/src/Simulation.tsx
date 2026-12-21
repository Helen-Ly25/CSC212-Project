import { useEffect, useState } from 'react'
import { ArrowRight, CircleCheck, ScanSearch } from 'lucide-react'
import { nf, ms, study, getTexts, indexOfRun, useLab } from './model'
import { Button } from './ui'
import './study.css'

export function Simulation({ compare }: { compare: () => void }) {
  const [cache, c] = useState<'cold' | 'warm'>('cold')
  const [variant, v] = useState(false)
  const [t, change] = useState(5)
  const { load, select } = useLab()
  const active = [study[0], study[1], variant ? study[4] : study[2], study[3]]
  const stats = active.map((s) => s.scores.find((o) => o.t === t)!)
  const hit = stats.reduce((n, s) => n + s.correct, 0)
  const missed = stats.reduce((n, s) => n + s.missed, 0)
  const extra = stats.reduce((n, s) => n + s.extra, 0)
  const all = stats.reduce((n, s) => n + s.all_pairs, 0)
  const visits = stats.reduce((n, s) => n + s.bk_query_visits, 0)
  function openCase() {
    const report = study[3][cache]
    load(report)
    select(
      report.exact.length +
        report.near.findIndex((g) => g.some((i) => report.files[i][0] === 'D_0232.txt')),
    )
    compare()
  }
  return (
    <>
      <section className="panel pad simPanel">
        <div className="between flex-wrap gap-3">
          <div>
            <h2>Duplicate groups at 5 bits</h2>
            <p>Each row shows the files we generated and the groups the C++ engine found.</p>
          </div>
          <div className="switch">
            <button className={cache === 'cold' ? 'active' : ''} onClick={() => c('cold')}>
              First scan
            </button>
            <button className={cache === 'warm' ? 'active' : ''} onClick={() => c('warm')}>
              Repeat scan
            </button>
          </div>
        </div>
        <div className="tablewrap">
          <table className="studytable">
            <thead>
              <tr>
                {[
                  'Set',
                  'Files',
                  'Single files',
                  'Exact files',
                  'Near files',
                  'Exact groups',
                  'Near groups',
                  cache === 'cold' ? 'SimHashes' : 'Reused',
                  'Time',
                  '',
                ].map((h, i) => (
                  <th key={h}>
                    {h}
                    {(i === 5 || i === 6) && <small>found / planned</small>}
                  </th>
                ))}
              </tr>
            </thead>
            <tbody>
              {active.map(({ info: s }) => (
                <tr key={s.dataset}>
                  <td>{s.dataset}</td>
                  <td>{nf(s.files)}</td>
                  <td>{nf(s.singles)}</td>
                  <td className="grape">{s.exact_members}</td>
                  <td className="mint">{s.near_members}</td>
                  <td>
                    <strong>{s.found_exact_groups}</strong> / {s.planned_exact_groups}
                  </td>
                  <td>
                    <strong className={s.found_near_groups > s.planned_near_groups ? 'amber' : ''}>
                      {s.found_near_groups}
                    </strong>{' '}
                    / {s.planned_near_groups}
                  </td>
                  <td>{nf(s.reused)}</td>
                  <td>{ms(cache === 'warm' ? s.warm_ms : s.cold_ms)}</td>
                  <td>
                    <button
                      className="explore"
                      aria-label={'Explore set ' + s.dataset}
                      onClick={() => load(study.find((o) => o.info.dataset === s.dataset)![cache])}
                    >
                      Explore <ArrowRight />
                    </button>
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
        <div className="belowtable">
          <span>
            <CircleCheck /> All exact groups match the byte-by-byte baseline.
          </span>
          <span>
            {cache === 'cold'
              ? 'One SimHash per distinct file content.'
              : 'The second scan reused every saved SimHash.'}
          </span>
        </div>
        <label className="altline">
          <input type="checkbox" checked={variant} onChange={(e) => v(e.target.checked)} />
          Use set C* for 10% duplicates.{' '}
          <span>
            C has 120 exact and 60 near files (9%). C* adds ten exact pairs by using 20 single files.
          </span>
        </label>
      </section>
      <div className="simSplit">
        <section className="panel pad simPanel">
          <div className="between gap-3 flex-wrap">
            <h2>How the threshold affects near matches</h2>
            <div className="switch">
              {[3, 5, 8].map((k) => (
                <button key={k} className={t === k ? 'active' : ''} onClick={() => change(k)}>
                  {k} bits
                </button>
              ))}
            </div>
          </div>
          <p>Pair counts across the four scans. We planted 265 pairs of related texts.</p>
          <div className="resultbar" aria-label="Pair outcomes">
            <i style={{ flex: hit, background: '#53d8c8' }} />
            <i style={{ flex: missed, background: '#8871ec' }} />
            <i style={{ flex: extra, background: '#ffc67c' }} />
          </div>
          <div className="outcomes">
            {[
              [hit, 'Correct pairs', 'mint'],
              [missed, 'Missed pairs', 'grape'],
              [extra, 'Extra pairs', 'amber'],
            ].map(([n, k, cl]) => (
              <div key={k}>
                <strong className={String(cl)}>{n}</strong>
                <small>{k}</small>
              </div>
            ))}
          </div>
          <div className="studyline">
            <b>{((100 * hit) / (hit + extra)).toFixed(1)}% precision</b>
            <b>{((100 * hit) / (hit + missed)).toFixed(1)}% recall</b>
          </div>
          <p>
            The BK-tree visited <b>{nf(visits)}</b> nodes. Checking all <b>{nf(all)}</b> fingerprint
            pairs returned exactly the same matches.
          </p>
        </section>
        <section className="panel pad simPanel example">
          <div className="flag">
            <ScanSearch /> Set D · 5 bits
          </div>
          <h2>Why did DUPLEX find an extra group?</h2>
          <p>
            The reports from Wolf Camp and Poplar Creek were generated independently. Their 64-bit
            fingerprints differ in exactly five positions, so both searches flagged them as similar.
          </p>
          <Button onClick={openCase}>
            Compare the two reports <ArrowRight />
          </Button>
        </section>
      </div>
      <p className="simFoot">
        We edited one to three words per variant and selected groups whose fingerprints differ by 1–5
        bits for every pair. These results describe a controlled test. Each time comes from one native
        C++ scan. With WebAssembly enabled, choose New scan and then Study to rescan the embedded files.
      </p>
    </>
  )
}

export function GroundTruth() {
  const { r } = useLab()
  const k = indexOfRun(r)
  if (k < 0) return null
  const s = study[k].info
  return (
    <div className="ground">
      Set {s.dataset} contains {s.exact_members} files in {s.planned_exact_groups} exact groups,
      including one original per group. That leaves {s.extra_copies} extra copies. We planted{' '}
      {s.planned_near_groups} near groups with {s.near_members} files.
      {k === 3 && r.threshold === 5
        ? ' One extra pair accounts for the two additional similar files.'
        : ''}
    </div>
  )
}

export function TextPair({ first, second }: { first: number; second: number }) {
  const { r } = useLab()
  const k = indexOfRun(r)
  const [texts, set] = useState<string[]>([])
  const [error, err] = useState('')
  useEffect(() => {
    if (k < 0) return
    let active = true
    getTexts(k)
      .then((data) => {
        if (active) set(data)
      })
      .catch((e) => err(e.message))
    return () => {
      active = false
    }
  }, [k])
  if (k < 0) return null
  if (error) return <p>{error}</p>
  const ids = [first, second]
  const group = ids.map((i) => study[k].files[r.files[i][0]])
  const related = !!group[0] && group[0] === group[1]
  const contents = ids.map(
    (j) => texts[study[k].cold.files.findIndex(([name]) => name === r.files[j][0])],
  )
  const tokens = contents.map((s) => s?.split(/(\s+)/))
  return (
    <div className="showtext">
      <div className="between gap-2 flex-wrap">
        <h3>Source texts</h3>
        <span className={related ? 'mint' : 'amber'}>
          {related
            ? contents[0] === contents[1]
              ? 'Byte-for-byte match'
              : 'Edited words highlighted'
            : 'Independent source reports'}
        </span>
      </div>
      {texts.length > 0 &&
        tokens.map((t, j) => (
          <div className="excerpt" key={j}>
            <b className="mono">
              {j ? 'B' : 'A'} · {r.files[ids[j]][0]}
            </b>
            <p>{t.map((w, i) => (related && w !== tokens[1 - j][i] ? <mark key={i}>{w}</mark> : w))}</p>
          </div>
        ))}
    </div>
  )
}
