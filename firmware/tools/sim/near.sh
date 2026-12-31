# near.sh NAME DIR SEEDS : texts between friends close by
D=$2; g++ -std=c++17 -O2 -w -I$D near.cpp $D/hail915/src/core/{node,link,seal,secret}.cpp -o nr_$1 || exit 1
for L in ${LL:-"2 20" "5 6"}; do seq 1 ${3:-12} | xargs -P4 -I{} sh -c "timeout 50 ./nr_$1 {} $L" | grep ^G > on_$1; for k in 2 3; do awk -v k=$k '{print $k}' on_$1 | sort -n | awk -v n="$1 [$L] $([ $k = 2 ] && echo text || echo tick)" '{a[NR]=$1; s+=$1} END{printf "%s  half %.1f  90%% %.1f  97%% %.1f  mean %.2f of %d\n",n,a[int(NR*.5)],a[int(NR*.9)],a[int(NR*.97)],s/NR,NR}'; done; done
