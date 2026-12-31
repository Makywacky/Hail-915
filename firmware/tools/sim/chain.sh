cd /tmp/w/v; F=$1; python3 -I - $F <<'P'
import sys
F=sys.argv[1]; s=open(F+'/test/mesh_test.cpp').read(); s=s[:s.index('int main(int argc')].replace('"hop_test.cpp"','"%s/test/hop_test.cpp"'%F)
open('chain_.cpp','w').write(open('chain.cpp').read().replace('HEAD',s))
P
g++ -std=c++17 -O2 -w -I$F -I$F/test chain_.cpp $F/hail915/src/core/{node,seal,secret,link}.cpp -o chain || exit; mkdir -p ch; rm -f ch/*; seq 1 25 ${2:-600} | xargs -P4 -I{} sh -c "./chain {} 25 > ch/{}"; for l in 3 4; do cat ch/* | awk -v l=$l '$2==l{print $3}' | sort -n | awk -v l=$l '{a[NR]=$1; if($1>=1200)z++}END{print "len",l,NR,"p50",a[int(NR*.5)],"p90",a[int(NR*.9)],"p97",a[int(NR*.97)],"not",z+0}'; done
