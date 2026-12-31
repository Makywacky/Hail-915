import pcbnew,sys,re
from collections import Counter
out=sys.argv[1]; b=pcbnew.LoadBoard(out); pcbnew.ZONE_FILLER(b).Fill(b.Zones())
pcbnew.WriteDRCReport(b,out+'.rpt',pcbnew.EDA_UNITS_MILLIMETRES,True); r=open(out+'.rpt').read()
SK={'text_height','lib_footprint_issues','silk_over_copper','silk_overlap','silk_edge_clearance'}
r=chr(10).join(q for q in re.split(r'\n(?=\[)',r) if not(q.startswith('[courtyards') and 'Footprint U1' in q)) if 0 else r
print({k:v for k,v in Counter(re.findall(r'^\[(\w+)\]',r,re.M)).items() if k not in SK}, re.findall(r'\*\* Found.*unconn.*',r))
seen=Counter()
for q in re.split(r'^(?=\[)',r,flags=re.M)[1:]:
    k=q[1:q.index(']')]
    if k=='courtyards_overlap' and 'Footprint U1' in q: continue
    if k in SK or seen[k]>=int(sys.argv[2] if len(sys.argv)>2 else 5): continue
    seen[k]+=1; print(' '.join(q.split())[:330])
