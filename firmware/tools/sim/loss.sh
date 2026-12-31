# loss.sh dir hops loss
cd /tmp/w/v; F=$1; python3 -I - $F <<'P'
import sys
F=sys.argv[1]; s=open(F+'/test/mesh_test.cpp').read(); s=s[:s.index('int main(int argc')].replace('"hop_test.cpp"','"%s/test/hop_test.cpp"'%F)
open('loss_.cpp','w').write(open('loss.cpp').read().replace('HEAD',s))
P
g++ -std=c++17 -O2 -w -DHOPS=${2:-4} -DPL=${3:-.1} -I$F -I$F/test loss_.cpp $F/hail915/src/core/{node,seal,secret,link}.cpp -o loss || exit; mkdir -p ls; rm -f ls/*; seq 1 5 ${4:-120} | xargs -P4 -I{} sh -c "./loss {} 5 > ls/{}"; cat ls/* | grep DONE | awk '{print $3}' | sort -n | awk '{a[NR]=$1; if($1>=900)z++}END{print NR,"p50",a[int(NR*.5)],"p90",a[int(NR*.9)],"p97",a[int(NR*.97)],"not",z+0}'
