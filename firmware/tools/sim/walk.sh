# walk.sh NAME DIR SEEDS [0: without passing on] : hunting groups that walk around, see the Mesh part of README.md. Scratch files go to a new folder in /tmp
H=$(dirname "$0"); O=$(mktemp -d); g++ -std=c++17 -O2 -w -I$2 -I$2/test "$H"/walk.cpp -DON=${4:-1} $2/hail915/src/core/{node,link,seal,secret}.cpp -o $O/run || exit 1; seq 1 ${3:-8} | xargs -P4 -I{} sh -c "timeout 100 $O/run {} > $O/{}.txt"
cat $O/*.txt | python3 -I -c '
import sys
from collections import defaultdict
t=defaultdict(list); l=defaultdict(list)
for x in sys.stdin:
  f=x.split()
  if len(f)<3 or f[0] not in "TL" or "_" not in f[1]: continue
  (t if f[0]=="T" else l)[f[1]].append([float(v) for v in f[2:]])
for k in sorted(t):
  a=sorted(v[0] for v in t[k]); n=len(a); print(sys.argv[1],k,"arrived %.1f%%"%(100*sum(v<240 for v in a)/n),"half %.1f"%a[n//2],"mean %.1f"%(sum(a)/n),"of",n,"live %.1f%% age %.0f"%tuple(sum(v[i] for v in l[k])/len(l[k]) for i in (0,1)))' $1
