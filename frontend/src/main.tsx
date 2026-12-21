import { Simulation, GroundTruth } from './Simulation'
import { FlaskConical } from 'lucide-react'
import { useMemo, useState } from 'react'
import { createRoot } from 'react-dom/client'
import { QueryClient, QueryClientProvider, useQuery } from '@tanstack/react-query'
import { MotionConfig, motion } from 'framer-motion'
import {
  LayoutDashboard,
  Files,
  ChartNoAxesCombined,
  Workflow,
  Folder,
  Copy,
  Layers,
  HardDrive,
  Download,
  Plus,
  Menu,
  X,
  Github,
  ArrowUpRight,
  CircleHelp,
  Clock3,
  Presentation,
} from 'lucide-react'
import { study, useLab, stages, size, nf, ms, summary, Summary } from './model'
import { Button, Modal } from './ui'
import { Compare, Results, Pipeline, Lab, Performance } from './Views'
import { MapPanel, Inspector } from './Map'
import { hasWasm } from './browserEngine'
import { Scanner, status } from './Scan'
import '@fontsource/jetbrains-mono/latin-400.css'
import './style.css'
import './trace.css'
import { Replay } from './Trace'
const client = new QueryClient()
function Stats({ s }: { s: Summary }) {
  const { r } = useLab()
  const items = [
    {
      name: 'Files scanned',
      value: nf(r.files.length),
      desc: '.txt documents',
      icon: Files,
      color: 'blue',
    },
    {
      name: 'Exact copies',
      value: nf(s.extra),
      desc: r.exact.length + ' exact groups',
      icon: Copy,
      color: 'violet',
    },
    {
      name: 'Similar files',
      value: nf(s.nearFiles),
      desc: r.near.length + ' similar groups',
      icon: Layers,
      color: 'cyan',
    },
    {
      name: 'Recoverable space',
      value: size(s.savings),
      desc: 'Exact copies only',
      icon: HardDrive,
      color: 'green',
    },
  ]
  return (
    <div className="stats">
      {items.map(({ name, value, desc, icon: Icon, color }) => (
        <div key={name} className="panel stat">
          <div className="flex items-center gap-2">
            <div className={'ico ' + color}>
              <Icon />
            </div>
            {name}
          </div>
          <strong>
            {value.split(' ')[0]} <em>{value.split(' ')[1]}</em>
          </strong>
          <small>{desc}</small>
        </div>
      ))}
    </div>
  )
}
function App() {
  const { r, view, step, go } = useLab(),
    s = useMemo(() => summary(r), [r])
  const engine = useQuery({ queryKey: ['status'], queryFn: status, retry: false }).data || {
    online: false,
  }
  const [modal, M] = useState(''),
    [menu, toggle] = useState(false)
  const close = () => M(''),
    compare = () => M('compare')
  const nav = (v: typeof view, i = 0) => {
    go(v, i)
    toggle(false)
  }
  const save = () => {
    const a = document.createElement('a')
    a.href = URL.createObjectURL(
      new Blob(
        [
          JSON.stringify(
            { schema: 'duplex/2', columns: ['relativePath', 'bytes', 'simHash64Hex'], ...r },
            null,
            2,
          ),
        ],
        { type: 'application/json' },
      ),
    )
    a.download = 'duplex-' + r.files.length + '-t' + r.threshold + '.json'
    a.click()
    setTimeout(() => URL.revokeObjectURL(a.href), 5000)
  }
  return (
    <>
      {menu && <button aria-label="Close menu" className="mobileShade" onClick={() => toggle(false)} />}
      <aside className={menu ? 'show' : ''}>
        <div className="between">
          <button className="brand" onClick={() => nav('Overview')}>
            <svg viewBox="0 0 40 40" aria-hidden="true">
              <defs>
                <linearGradient id="logo" x1="0" y1="0" x2="1" y2="1">
                  <stop stopColor="#be9bff" />
                  <stop offset="1" stopColor="#6941ff" />
                </linearGradient>
              </defs>
              <path
                fill="url(#logo)"
                fillRule="evenodd"
                d="M2 10 20 1l18 9-18 9z M12 10l8-4 8 4-8 4z M2 16l5-2.5L20 20l13-6.5 5 2.5v4L20 29 2 20z M2 26l5-2.5L20 30l13-6.5 5 2.5v4L20 39 2 30z"
              />
            </svg>
            DUPLEX
          </button>
          <Button className="mobile" kind="icon" aria-label="Close" onClick={() => toggle(false)}>
            <X />
          </Button>
        </div>
        <nav>
          <h4>Workspace</h4>
          {(
            [
              ...(study.length ? [['Simulation', FlaskConical] as const] : []),
              ['Overview', LayoutDashboard],
              ['Results', Files],
              ['Performance', ChartNoAxesCombined],
            ] as const
          ).map(([name, Icon]) => (
            <button key={name} className={view === name ? 'active' : ''} onClick={() => nav(name)}>
              <Icon />
              {name}
              {name === 'Results' && <b>{s.groups.length}</b>}
            </button>
          ))}
          <h4>Learning Lab</h4>
          <button
            className={view === 'Pipeline' && step === 0 ? 'active' : ''}
            onClick={() => nav('Pipeline')}
          >
            <Workflow />
            Pipeline
          </button>
          {stages.slice(1).map(({ name, icon: Icon }, i) => (
            <button
              key={name}
              className={view === 'Pipeline' && step === i + 1 ? 'active' : ''}
              onClick={() => nav('Pipeline', i + 1)}
            >
              <Icon />
              {name}
            </button>
          ))}
        </nav>
        <div className="bottom">
          <button onClick={() => M('help')}>
            <CircleHelp />
            Quick guide
          </button>
          <a href="https://github.com/Helen-Ly25/CSC212-Project" target="_blank" rel="noreferrer">
            <Github />
            CSC212-Project
            <ArrowUpRight className="ml-auto" />
          </a>
          <div className="engine">
            <i className={'live'} />
            {engine.online ? 'Local C++ engine' : hasWasm ? 'C++ · WebAssembly' : 'Saved C++ scans'}
          </div>
        </div>
      </aside>
      <main>
        <div className="page">
          <header className="between">
            <div>
              <div className="flex items-center gap-2">
                <Button kind="icon" className="mobile" aria-label="Menu" onClick={() => toggle(true)}>
                  <Menu />
                </Button>
                <h1>
                  {view === 'Overview' ? 'Scan overview' : view === 'Pipeline' ? 'Learning Lab' : view}
                </h1>
              </div>
              {view === 'Simulation' ? (
                <div className="meta">
                  <span>CSC 212</span>
                  <span>7,500 generated .txt files</span>
                  <span>4 independent scans</span>
                </div>
              ) : (
                <div className="meta">
                  <span>
                    <Folder />
                    {r.label}
                  </span>
                  <span>
                    <Clock3 />
                    {ms(s.total)}
                  </span>
                  <span>t = {r.threshold} bits</span>
                </div>
              )}
            </div>
            <div className="actions flex gap-2">
              {view !== 'Simulation' && (
                <>
                  <Button
                    className="present"
                    title="Start presentation"
                    aria-label="Present"
                    onClick={() => M('show')}
                  >
                    <Presentation />
                    <span>Present</span>
                  </Button>
                  <Button onClick={save} title="Export JSON report" aria-label="Export JSON report">
                    <Download />
                    <span>Export</span>
                  </Button>
                </>
              )}
              <Button kind="primary" onClick={() => M('scan')}>
                <Plus />
                New scan
              </Button>
            </div>
          </header>
          {!!r.errors && <p className="error">{r.errors} read errors. Results may be incomplete.</p>}
          {!r.files.length && <p className="error">No nonempty .txt files found in this selection.</p>}
          <motion.div
            className="stack"
            key={view + r.label + r.threshold}
            initial={{ opacity: 0.35, y: 6 }}
            animate={{ opacity: 1, y: 0 }}
            transition={{ duration: 0.3 }}
          >
            {view === 'Simulation' ? (
              <Simulation compare={compare} />
            ) : view === 'Overview' ? (
              <>
                <Stats s={s} />
                <GroundTruth />
                <div className="workspace">
                  <MapPanel key={JSON.stringify(r.times)} s={s} />
                  <Inspector s={s} compare={compare} />
                </div>
                <Pipeline />
              </>
            ) : view === 'Results' ? (
              <Results s={s} compare={compare} />
            ) : view === 'Pipeline' ? (
              <Lab />
            ) : (
              <Performance s={s} />
            )}
          </motion.div>
        </div>
      </main>
      {modal === 'show' && (
        <Modal wide title="DUPLEX · How duplicate detection works" close={close}>
          <Replay show />
        </Modal>
      )}
      {modal === 'scan' && <Scanner engine={engine} close={close} />}
      {modal === 'compare' && <Compare s={s} close={close} />}
      {modal === 'help' && (
        <Modal title="Quick guide" close={close}>
          <div className="space-y-4">
            <h3>01 · Scan a folder</h3>
            <p>
              The initial view shows a saved native C++ scan. Choose New scan to explore a demo or
              analyze .txt files on your computer. DUPLEX leaves the originals untouched.
            </p>
            <h3>02 · Explore groups</h3>
            <p>
              Select a cluster to see its files. Solid lines connect exact copies. Dashed lines connect
              members of a similar group whose fingerprints meet the threshold. The distance on screen
              does not measure similarity. The map shows up to 24 groups, 8 nodes per group, and 450
              ungrouped files. Results lists every group.
            </p>
            <h3>03 · Compare files</h3>
            <p>
              Look for differences between fingerprints. Similar groups can contain exact copies, so the
              counts may overlap. The space estimate assumes you keep one copy of each distinct file.
            </p>
            <h3>04 · Follow the algorithm</h3>
            <p>
              The lab explains each stage using figures from the current scan. Export saves relative
              paths, sizes, fingerprints, groups, timings, and sample operations in JSON.
            </p>
          </div>
        </Modal>
      )}
    </>
  )
}
createRoot(document.getElementById('root')!).render(
  <QueryClientProvider client={client}>
    <MotionConfig reducedMotion="user">
      <App />
    </MotionConfig>
  </QueryClientProvider>,
)
