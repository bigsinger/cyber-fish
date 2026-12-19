"""检查设计器导出的二进制 STL 面朝向、边配对和连通性。用普通模式运行 Python。"""
import struct,sys
from pathlib import Path
from collections import defaultdict, Counter
for p in map(Path,sys.argv[1:] or [Path(__file__).with_name('cyber-fish-stand.stl')]):
 b=p.read_bytes()
 es=Counter()
 links=defaultdict(list)
 v=0
 n=struct.unpack_from('<I',b,80)[0]
 assert len(b)==84+50*n
 for t in struct.iter_unpack('<12fH',b[84:]):
    a,c,d=t[3:6],t[6:9],t[9:12]
    for i,j in ((a,c),(c,d),(d,a)):
        es[(i,j)]+=1
        links[i].append(j)
    for k in range(3):
        i,j=(k+1)%3,(k+2)%3
        cr=(c[i]-a[i])*(d[j]-a[j])-(c[j]-a[j])*(d[i]-a[i])
        if t[k]:assert cr*t[k]>0
        else:assert cr==0
        v+=a[k]*(c[i]*d[j]-c[j]*d[i])/6
 assert all(es[(j,i)]==1==ct for (i,j),ct in es.items())
 seen=set()
 queue=[a]
 while queue:
    z=queue.pop()
    if z not in seen:
        seen.add(z);queue.extend(links[z])
 assert v>0 and len(seen)==len(links)
 dims=[round(max(ax)-min(ax),2) for ax in zip(*links)]
 print(p.name,n,dims,round(v/1000,2),'cm^3, one closed connected shell')
