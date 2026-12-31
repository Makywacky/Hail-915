# many.sh first last : place and route several variants, four at a time
one(){ s=$1; ./place $s 25 p10.out > /dev/null; bash full2.sh p$s.out V$s > V$s.log 2>&1; }
export -f one; seq $1 $2 | xargs -P 4 -I{} bash -c 'one {}'
