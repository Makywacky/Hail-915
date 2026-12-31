#!/bin/bash
# relay.sh name dir [procs]: texts through sleeping relays, many runs
D=$2; N=${3:-24}; cd /tmp/w; python3 -I - $D > ry_$1.cpp <<'P'
import sys
D=sys.argv[1]; s=open(D+'/test/mesh_test.cpp').read().replace('"hop_test.cpp"','"%s/test/hop_test.cpp"'%D)
i=s.index('int main(int argc'); a=s.index('  puts("everyone asleep")'); b=s.index('  puts("live position over')
body=s[a:b].replace('r < 6; r++','r < 10; r++')
print(s[:i]+'int main(int argc,char**argv){seed_=atoi(argv[1]);\n'+body+'}')
P
g++ -std=c++17 -O2 -w ry_$1.cpp $D/hail915/src/core/{node,seal,secret,link}.cpp -o ry_$1 || exit 1
seq 501 $((500+N)) | xargs -P4 -I{} sh -c "./ry_$1 {}" | grep "arrived" | awk -v n=$1 '{for(i=1;i<=NF;i++){if($i~/%/&&$(i+1)~/arrived/)a+=$i; if($i=="within"&&!h){} } k++; match($0,/half within +[0-9]+/); h1+=substr($0,RSTART+11,RLENGTH-11); match($0,/10 within +[0-9]+/); n1+=substr($0,RSTART+9,RLENGTH-9)} END{printf "%s: %d runs, %.0f%% arrived, half %.0f s, 9/10 %.0f s\n",n,k*10,a/k,h1/k,n1/k}'
