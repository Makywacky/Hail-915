# full.sh placement dir
mkdir -p $2; python3 build.py $1 $2/raw.kicad_pcb; python3 rexp.py $2/raw.kicad_pcb $2/in; timeout 110 ./rt.4$3 $2/in $2/rt 80 > $2/log; tail -3 $2/log; python3 imp.py $2/raw.kicad_pcb $2/rt $2/hail-915-v18.kicad_pcb .8
