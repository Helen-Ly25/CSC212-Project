import { create } from 'zustand'
import d5 from './demo.json'
import repeat from './repeat.json'
import d2 from './demo2.json'
import d8 from './demo8.json'
import { ScanLine, Hash, ListFilter, Binary, Network, GitMerge } from 'lucide-react'
export type Report = Omit<typeof d5, 'files' | 'baseline'> & {
  label: string
  files: [string, number, string | null][]
  baseline?: typeof d5.baseline
}
export const samples: Record<number, Report> = Object.fromEntries(
  [d2, d5, d8].map((v) => [v.threshold, { ...v, label: 'Demo · 500 files' } as Report]),
)
export const warm = { ...repeat, label: 'Demo · 500 files · Warm cache' } as unknown as Report
export const nf = (v: number) => v.toLocaleString('en-US', { useGrouping: true })
export const decimal = (x: number, n = 2) => x.toLocaleString('en-US', { maximumFractionDigits: n })
export const size = (v: number) =>
  v < 1024 ? v + ' B' : v < 1048576 ? decimal(v / 1024, 1) + ' KB' : decimal(v / 1048576, 1) + ' MB'
export const ms = (v: number) => (v === 0 ? '0 ms' : v < 0.01 ? '<0.01 ms' : decimal(v) + ' ms')
export const padded = (v: number) => String(v).padStart(2, '0')
export const bits = (s: string) =>
  BigInt('0x' + s)
    .toString(2)
    .padStart(64, '0')
export function distance(a: string | null, b: string | null) {
  if (a === null || b === null) return null
  return (BigInt('0x' + a) ^ BigInt('0x' + b)).toString(2).replaceAll('0', '').length
}
export type Group = { ids: number[]; near: boolean; idx: number }
export function summary(r: Report) {
  const groups: Group[] = [...r.exact, ...r.near].map((ids, idx) => ({
    ids,
    idx,
    near: idx >= r.exact.length,
  }))
  const matched = new Set(groups.flatMap((g) => g.ids))
  const unique = r.files.map((_, i) => i).filter((i) => !matched.has(i))
  const extra = r.exact.reduce((n, g) => n + g.length - 1, 0)
  const savings = r.exact.reduce((n, g) => n + (g.length - 1) * r.files[g[0]][1], 0)
  return {
    groups,
    unique,
    extra,
    savings,
    nearFiles: r.near.reduce((n, g) => n + g.length, 0),
    total: r.times.reduce((a, b) => a + b, 0),
  }
}
export type Summary = ReturnType<typeof summary>
export const stages = [
  {
    name: 'Scanner',
    icon: ScanLine,
    title: 'One ID per file',
    body: 'The scanner searches subfolders for nonempty .txt files and skips symbolic links. It sorts the paths and uses each file’s position in the list as its ID.',
    cost: 'Sorting n paths takes O(n log n) comparisons.',
    file: 'file_scanner.cpp',
  },
  {
    name: 'Hash Maps',
    icon: Hash,
    title: 'Check size first, then content',
    body: 'The first hash map groups files by size. Only files that share a size need an FNV-1a hash. A second map groups them by hash, then the engine checks each potential copy byte by byte.',
    cost: 'Lookups take O(1) time on average. Read time depends on the number of candidate bytes and hash collisions.',
    file: 'duplicate_finder.cpp',
  },
  {
    name: 'Cuckoo Filter',
    icon: ListFilter,
    title: 'Can we reuse this fingerprint?',
    body: 'The filter checks a key made from the file path, size, and modification time. A negative result skips the disk lookup. A positive result prompts a check of the sorted cache before the engine reuses the SimHash.',
    cost: 'Checking two buckets takes O(1) time. Searching the sorted index takes O(log n).',
    file: 'fingerprint_cache.cpp',
  },
  {
    name: 'SimHash',
    icon: Binary,
    title: 'From text to 64 bits',
    body: 'The engine ignores case and punctuation. Each pair of consecutive words votes on the bits of a fingerprint. The engine processes one representative per exact group and skips texts without words when checking for similarity.',
    cost: 'For m sequences, the engine counts 64 × m votes. Time grows linearly with m.',
    file: 'simhash.cpp',
  },
  {
    name: 'BK-Tree',
    icon: Network,
    title: 'Search by Hamming distance',
    body: 'Each query compares its fingerprint with earlier nodes. For distance d and threshold t, the search follows only branches labeled between d − t and d + t. The tree stores node indices in an array and runs each query before insertion.',
    cost: 'One search can visit O(n) nodes. A wider threshold prunes fewer branches, so all queries together can take O(n²) time.',
    file: 'bk_tree.cpp',
  },
  {
    name: 'Union-Find',
    icon: GitMerge,
    title: 'From pairs to connected components',
    body: 'The engine joins exact copies first, then pairs found by the BK-Tree. If A matches B and B matches C, all three belong to one group even when A and C exceed the threshold. A similar group can therefore include exact copies.',
    cost: 'With union by rank and path compression, each operation takes O(α(n)) amortized time. The three arrays use O(n) space.',
    file: 'union_find.cpp',
  },
]
export const counts = (r: Report) => [
  nf(r.files.length) + ' files',
  r.exact.length + ' groups',
  r.cache ? r.hits + ' reused' : 'Cache off',
  nf(r.read) + ' reads',
  nf(r.pairs) + ' pairs',
  r.near.length + ' similar groups',
]
type View = 'Simulation' | 'Overview' | 'Results' | 'Performance' | 'Pipeline'
type Store = {
  r: Report
  idx: number
  view: View
  step: number
  go: (v: View, i?: number) => void
  select: (i: number) => void
  load: (r: Report) => void
}
export const useLab = create<Store>((set) => ({
  r: samples[5],
  idx: 0,
  view: 'Overview',
  step: 0,
  go: (view, step = 0) => {
    set({ view, step })
    window.scrollTo(0, 0)
  },
  select: (idx) => set({ idx }),
  load: (r) => {
    set({ r, view: 'Overview', idx: 0, step: 0 })
    window.scrollTo(0, 0)
  },
}))

// The optional controlled experiment is generated locally from synthetic text.
// A regular installation needs neither Python nor the experiment's files.
type Study = {
  cold: Report
  warm: Report
  info: {
    dataset: string
    files: number
    singles: number
    exact_members: number
    extra_copies: number
    near_members: number
    planned_near_groups: number
    planned_exact_groups: number
    found_near_groups: number
    found_exact_groups: number
    cold_ms: number
    warm_ms: number
    reused: number
  }
  scores: Array<{
    t: number
    correct: number
    missed: number
    extra: number
    all_pairs: number
    bk_query_visits: number
  }>
  files: Record<string, string>
}
const savedStudy = import.meta.glob<Study[]>('./study.json', { eager: true, import: 'default' })[
  './study.json'
]
const texts = import.meta.glob<string[]>('./texts.json', { eager: true, import: 'default' })[
  './texts.json'
]
export const study = savedStudy?.length === 5 && texts?.length === 5 ? savedStudy : []
export function indexOfRun(r: Report) {
  return study.findIndex(
    (v) => v.cold === r || v.warm === r || r.label === 'Set ' + v.info.dataset + ' · Live WebAssembly',
  )
}
export async function getTexts(n: number): Promise<string[]> {
  if (typeof DecompressionStream === 'undefined')
    throw new Error('Open in an up-to-date browser to load the built-in texts.')
  const b = Uint8Array.from(atob(texts[n]), (x) => x.charCodeAt(0))
  return await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('gzip'))).json()
}
