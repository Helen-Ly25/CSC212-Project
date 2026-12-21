"""Evaluate C++ groups and pairs against the generator's file IDs.
Run as python3 evaluate.py DATA MEASUREMENTS. Writes CSVs to MEASUREMENTS.
"""
import csv,hashlib,sys,re
from pathlib import Path
from collections import Counter,defaultdict
from itertools import combinations
from generate import ALT, PLAN, write_csv

def rows(p):
    with p.open(encoding='utf8') as f:return list(csv.DictReader(f))

def groups(items,key):
    g=defaultdict(list)
    for row in items:
        if row[key]: g[row[key]].append(row['file'])
    return {tuple(sorted(v)) for v in g.values()}

def evaluate(data,results):
    scores=[]; summaries=[]; unexpected=[]; runs=[];sizes=[]
    for dataset in [*PLAN,ALT]:
        if not (data/dataset).exists(): continue
        label='C*' if dataset==ALT else dataset[0]
        base=results/dataset
        truth=rows(data/(dataset+'.csv'))
        files=rows(base/'files.csv')
        known={r['file']:r for r in truth}
        fp={r['file']:int(r['simhash64'],16) for r in files}
        assert len(fp)==len(files)==len(truth)==len(known)
        assert set(fp)==set(known)=={p.name for p in (data/dataset).iterdir()}
        total,hist_e,hist_n=PLAN[dataset] if dataset!=ALT else (2000,(30,15,5,3),(8,6,4,2))
        assert len(known)==total
        for name,record in known.items():
            b=(data/dataset/name).read_bytes()
            assert b and len(b)==int(record['size_bytes']) and hashlib.sha256(b).hexdigest()==record['sha256']
            assert (fp[name]^fp[record['reference_file']]).bit_count()==int(record['bits_from_reference'])
        expected_e=groups([r for r in truth if r['kind']=='exact'],'group')
        expected_n=groups([r for r in truth if r['kind']=='near'],'group')
        observed_e=groups(files,'exact_leader')
        observed_n=groups(files,'near_leader')
        assert observed_e==expected_e
        assert {g for g in groups(truth,'sha256') if len(g)>1}==expected_e
        for kind,gs,hist in [('exact',expected_e,hist_e),('near',expected_n,hist_n)]:
            counts=Counter(map(len,gs))
            assert tuple(counts[i] for i in range(2,6))==hist
            sizes.append(dict(dataset=label,kind=kind,groups=len(gs),members=sum(map(len,gs)),
                      groups_of_2=hist[0],groups_of_3=hist[1],groups_of_4=hist[2],groups_of_5=hist[3]))
        target={p for g in expected_n for p in combinations(g,2)}
        assert all(1<=(fp[a]^fp[b]).bit_count()<=5 for a,b in target)
        pairs={tuple(sorted([r['file_1'],r['file_2']])):int(r['distance_bits']) for r in rows(base/'pairs.csv')}
        assert all((fp[a]^fp[b]).bit_count()==v for (a,b),v in pairs.items())
        baseline=rows(base/'baseline.csv')[0]
        cold,warm=rows(base/'passes.csv')
        assert baseline['exact_groups_equal']=='yes'
        assert int(cold['simhash_reads'])==int(warm['cache_hits'])==len(set(r['sha256'] for r in truth))
        assert int(warm['simhash_reads'])==int(cold['cache_hits'])==0
        for run in (cold,warm): runs.append(dict(dataset=label,**run))
        for row in rows(base/'thresholds.csv'):
            t=int(row['t'])
            found={p for p,d in pairs.items() if d<=t}
            assert len(found)==int(row['matched_pairs']) and row['all_neighbor_lists_equal']=='yes'
            tp=len(found&target); extra=len(found-target); missed=len(target-found)
            if t==5:
                assert len(found)==int(cold['near_pairs'])
                assert expected_n<=observed_n
                for a,b in sorted(found-target):
                    unexpected.append(dict(dataset=label,file_1=a,file_2=b,distance_bits=pairs[a,b],
                          source_1=known[a]['source_file'],source_2=known[b]['source_file']))
            scores.append(dict(dataset=label,**row,planted_pairs=len(target),correct=tp,extra=extra,missed=missed,
                       precision_pct=round(100*tp/len(found),3) if found else '',recall_pct=round(100*tp/len(target),3)))
        ce=sum(map(len,expected_e));cn=sum(map(len,expected_n))
        summaries.append(dict(dataset=label,folder=dataset,files=total,singles=total-ce-cn,grouped_files=ce+cn,
            grouped_pct=round((ce+cn)*100/total,2),exact_members=ce,extra_copies=ce-len(expected_e),
            near_members=cn,planned_exact_groups=len(expected_e),found_exact_groups=len(observed_e),
            planned_near_groups=len(expected_n),found_near_groups=len(observed_n),correct_near_groups=len(expected_n&observed_n),
            detected_near_members=sum(map(len,observed_n)),cold_ms=cold['total_ms'],warm_ms=warm['total_ms'],
            reused=warm['cache_hits'],exact_baseline_pairs=baseline['comparisons'],exact_baseline_ms=baseline['elapsed_ms']))
    for filename,info in [('summary',summaries),('thresholds',scores),('group_sizes',sizes),('scan_passes',runs),('extra_pairs_t5',unexpected)]:
        if info:write_csv(results/(filename+'.csv'),info)
    return summaries,scores

if __name__=='__main__': evaluate(*map(Path,sys.argv[1:]))
