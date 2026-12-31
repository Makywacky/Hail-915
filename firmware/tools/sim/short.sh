cd /tmp/w; rm -f sh_*.txt; seq 1 40 ${1:-320} | xargs -P4 -I{} sh -c './short {} 40 > sh_{}.txt'; cat sh_*.txt | grep "^R" | python3 -c "
import sys
from collections import defaultdict
d=defaultdict(list)
for l in sys.stdin:
  f=l.split(); since=float(f[14]); d['quiet <2 min' if since<120 else '2-3 min' if since<170 else 'over 3 min'].append((int(f[8]),float(f[10]),int(f[4]),int(f[6])))
for k,v in d.items():
  n=len(v); t=sorted(x[1] for x in v if x[1]>=0); print(k,n,'live %.1f%%'%(100*sum(x[0]==1 for x in v)/n),'clip %.1f%%'%(100*sum(x[0]==2 for x in v)/n),'too far %.1f%%'%(100*sum(x[0]==3 for x in v)/n),'first word p50 %.0f p90 %.0f ms'%(t[len(t)//2],t[int(len(t)*.9)]))
"
