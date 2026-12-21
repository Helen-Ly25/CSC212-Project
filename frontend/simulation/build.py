"""Build the optional synthetic-data experiment for the DUPLEX interface."""
import base64
import gzip
import json
import os
from pathlib import Path
import subprocess
import tempfile

from evaluate import evaluate, groups, rows
from generate import ALT, PLAN, main as generate

FRONTEND = Path(__file__).resolve().parent.parent
ENGINE = FRONTEND / '.engine'
SUFFIX = '.exe' if os.name == 'nt' else ''


def capture(dataset, directory, cache, results, summary, timing):
    captured = subprocess.check_output(
        [ENGINE / ('report' + SUFFIX), directory, '5', cache, '0']
    )
    report = json.loads(captured)
    assert not report['errors'] and report['hits'] == int(timing['cache_hits'])
    assert report['read'] == int(timing['simhash_reads'])
    observed = rows(results / 'files.csv')
    assert [(f[0], f[2]) for f in report['files']] == [
        (f['file'], f['simhash64']) for f in observed
    ]
    for kind in ('exact', 'near'):
        assert groups(observed, kind + '_leader') == {
            tuple(sorted(report['files'][i][0] for i in g)) for g in report[kind]
        }
    report['label'] = f"Set {dataset} · Saved C++ run · {timing['pass']} cache"
    report['times'] = [
        float(timing[k + '_ms']) for k in ['scan', 'exact', 'simhash_stage', 'group']
    ]
    report['baseline'] = dict(
        ms=float(summary['exact_baseline_ms']),
        comparisons=int(summary['exact_baseline_pairs']),
        agrees=True,
    )
    return report


def numeric(row):
    return {k: float(v) if isinstance(v, str) and v.replace('.', '').isnumeric() else v
            for k, v in row.items()}


def main(work):
    data = work / 'data'
    measured = work / 'results'
    measured.mkdir()
    executable = work / ('verify' + SUFFIX)
    subprocess.run([
        os.environ.get('CXX', 'g++'), '-std=c++17', '-O2', '-I../include',
        '-I../include/dupfinder', 'simulation/check.cpp',
        *(ENGINE / (src.name + '.o') for src in sorted(Path('../src').glob('*.cpp'))),
        '-o', executable,
    ], cwd=FRONTEND, check=True)
    generate(data, write_pool=False)
    for name in [*PLAN, ALT]:
        subprocess.run([executable, data / name, measured / name], check=True)
    summaries, scores = evaluate(data, measured)
    bundle, texts = [], []
    for info in summaries:
        name, label = info['folder'], info['dataset']
        results, cache = measured / name, work / (name + '.cache')
        entry = {'info': numeric(info), 'scores': [numeric(r) for r in scores if r['dataset'] == label]}
        for timing in rows(results / 'passes.csv'):
            entry[timing['pass']] = capture(label, data / name, cache, results, info, timing)
        entry['files'] = {
            r['file']: r['group'] for r in rows(data / (name + '.csv')) if r['group']
        }
        bundle.append(entry)
        contents = [(data / name / f[0]).read_text() for f in entry['cold']['files']]
        compressed = gzip.compress(json.dumps(contents).encode(), mtime=0)
        texts.append(base64.b64encode(compressed).decode())
    for filename, values in [('study', bundle), ('texts', texts)]:
        (FRONTEND / 'src' / (filename + '.json')).write_text(
            json.dumps(values, separators=(',', ':')), encoding='utf8'
        )


if __name__ == '__main__':
    if not (ENGINE / ('report' + SUFFIX)).is_file():
        raise SystemExit('Run npm run setup in frontend first.')
    with tempfile.TemporaryDirectory(dir=ENGINE) as tmp:
        main(Path(tmp))
