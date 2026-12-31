# mk2.sh name nodesed linksed : variant of the working tree -> sl_name
F=/home/user/hail-915/firmware; cd /tmp/w; rm -rf t_$1; mkdir t_$1; cp -r $F/hail915 $F/test t_$1/; [ -n "$2" ] && { sed -i "$2" t_$1/hail915/src/core/node.cpp; cmp -s t_$1/hail915/src/core/node.cpp $F/hail915/src/core/node.cpp && echo node same $1; }
[ -n "$3" ] && { sed -i "$3" t_$1/hail915/src/core/link.cpp; cmp -s t_$1/hail915/src/core/link.cpp $F/hail915/src/core/link.cpp && echo link same $1; }
sed "s#/home/user/hail-915/firmware#/tmp/w/t_$1#" sl.cpp > t_$1/zz.cpp; g++ -std=c++17 -w -O2 t_$1/zz.cpp t_$1/hail915/src/core/{node,seal,secret,link}.cpp -o sl_$1
