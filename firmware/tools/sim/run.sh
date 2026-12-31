#!/bin/bash
# run.sh name dir [seeds]: wake test summary
D=$2; N=${3:-12}; cd /tmp/w; python3 -I mk.py $D/test/hop_test.cpp $D > w_$1.cpp && g++ -std=c++17 -O2 -w w_$1.cpp $D/hail915/src/core/{node,link,seal,secret}.cpp -o w_$1 || exit 1
seq 101 $((100+N)) | xargs -P4 -I{} sh -c "./w_$1 {} > r_$1_{}.txt"
python3 -I - $1 $N <<'P'
import sys,re,glob
n,N=sys.argv[1],int(sys.argv[2]);m=[[] for _ in range(6)]
d=0
for s in range(101,101+N):
    t=open(f'/tmp/w/r_{n}_{s}.txt').read(); d+=t.count('FAIL  within 400')
    for i,x in enumerate(re.findall(r'(\d+) of 30 delivered, half within (\d+) s, 9 of 10 within (\d+) s, slowest (\d+)',t)): m[i].append(list(map(int,x)))
print(n,'dwell fails',d)
for i,a in enumerate(m): print(['known  ','missed ','clock1%','jammed ','20%loss','40m off'][i], sum(x[0] for x in a),"of",30*len(a),'half %.0f  90%% %.0f  worst %d'%(sum(x[1] for x in a)/len(a),sum(x[2] for x in a)/len(a),max(x[3] for x in a)))
P
