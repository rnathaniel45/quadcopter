from pathlib import Path
import ctypes as C, csv, math, json, sys
root=Path(__file__).resolve().parents[1]
fixtures=root.parent/'integration/results'
dll=C.CDLL(str(Path(sys.argv[1]).resolve()))
def read(path):
    with path.open() as f:return [[float(x) for x in row] for row in csv.reader(f)]
records=[]
for inp in sorted(fixtures.glob('*_input.csv')):
    name=inp.name.removesuffix('_input.csv')
    u=read(inp); expected=read(fixtures/(name+'_reference.csv'))
    nav=read(root/'tests/nav_reference.csv') if name=='nominal' else None
    assert len(u)==len(expected)==2801
    dll.replay_reset();fails=[0]*27;first=None;nav_max=0
    for tick,(sample,ref) in enumerate(zip(u,expected)):
        y=(C.c_double*27)();split=(C.c_double*4)()
        dll.replay_row((C.c_double*20)(*sample),y,split)
        if nav:
            assert len(nav)==len(u)
            for j,(a,b) in enumerate(zip([*split,*list(y)[4:]],nav[tick])):
                err=abs(a-b);nav_max=max(nav_max,err)
                assert math.isfinite(err) and err<=(0 if j in (18,19,25,26) else 1e-9+1e-6*abs(b))
        for j,(a,b) in enumerate(zip(y,ref)):
            tol=(1e-4 if j<4 else 1e-6 if j<16 else 1e-9)+(1e-6 if j<16 else 1e-9)*abs(b)
            if j in (18,19,25,26):tol=0
            if not math.isfinite(a) or abs(a-b)>tol:
                fails[j]+=1
                if first is None:first=tick
    records.append(dict(case=name,failing_values=sum(fails),first_tick=first,by_channel=fails,nominal_nav_max_abs=nav_max if nav else None))
print(json.dumps(records,indent=1))
(root/'replay_results.json').write_text(json.dumps(records,indent=1))
sys.exit(int(any(r['failing_values'] for r in records)))
