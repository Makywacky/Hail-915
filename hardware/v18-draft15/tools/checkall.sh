# checkall.sh boarddir : schematic, factory files, circuit rebuilt from the factory files, placement check
set -e; cd /home/user/w/v18g; B=$1/hail-915-v18.kicad_pcb
python3 sch.py >/dev/null; kicad-cli sch export netlist hail-915-v18.kicad_sch -o n.net >/dev/null; sed -i "s#LoadBoard('[^']*'#LoadBoard('$B'#" nc12.py; python3 nc12.py
rm -rf qfab; python3 fab.py $B bom.csv qfab > fab.log; head -1 fab.log
G=/tmp/g15; rm -f $G/b-*; cp qfab/g/* $G/; cp n.net $G/sch.net; cp qfab/TEST-placement.csv $G/ff/hail-915-v18-draft15-placement.csv; cp bom.csv $G/ff/hail-915-v18-draft15-bom.csv
python3 - $B <<'P'
import pcbnew,json,pickle,sys
b=pcbnew.LoadBoard(sys.argv[1]); m=1e6; F=[(f,p) for f in b.GetFootprints() for p in f.Pads() if p.GetNumber() and p.GetAttribute()!=pcbnew.PAD_ATTRIB_NPTH]
json.dump([[f.GetReference(),p.GetNumber(),round(p.GetPosition().x/m,4),round(-p.GetPosition().y/m,4),not p.IsOnLayer(0),p.GetAttribute()==pcbnew.PAD_ATTRIB_PTH,p.GetDrillSize().x/m] for f,p in F],open('/tmp/g15/pads.json','w'))
o=[]
for f,p in F: bb=p.GetBoundingBox(); o.append((f.GetReference(),p.GetNumber(),p.GetPosition().x/m-50,p.GetPosition().y/m-20,bb.GetWidth()/m,bb.GetHeight()/m,p.GetDrillSize().x/m,p.IsOnLayer(0)))
pickle.dump(o,open('/tmp/padx15.pkl','wb'))
P
cd $G; for l in F_Cu In1_Cu In2_Cu B_Cu F_Mask B_Mask; do (gerbv -x png -B 0 -D 1270 -O 1.889764x-5.118110 -W 2.5976x4.0551 -a -f '#ffffffff' -b '#000000' -o r/$l.png b-$l.g* 2>r/$l.err) & done; wait
/home/user/cq/bin/python nl.py | cut -c1-400 | tail -4; /home/user/cq/bin/python pc.py > pc.txt; grep -c "PASS" pc.txt; grep "| LOOK |" pc.txt | cut -c1-40; grep "two-pad parts" pc.txt; head -1 pc.txt
