# step.sh board.kicad_pcb out.step : board with small parts, turned into the case's coordinates
sed -i '0,/(thickness 1.6)/s//(thickness 1)/' $1
kicad-cli pcb export step $1 --subst-models --force --grid-origin -o raw.step >/dev/null 2>&1
/home/user/cq/bin/python - $2 <<'P'
import cadquery as cq,sys
s=cq.importers.importStep('raw.step').solids().vals()
s=[q.rotate(cq.Vector(0,0,0),cq.Vector(0,1,0),180).translate(cq.Vector(112,20,.6)) for q in s]
s=[q for q in s if q.BoundingBox().ylen<60]
sys.path.insert(0,'../v18c'); from geo import OUT,SLOT
s.append(cq.Workplane('XY').polyline([(62-u,-y) for u,y in OUT]).close().extrude(-1.0).cut(cq.Workplane('XY').box(SLOT[2]-SLOT[0],SLOT[3]-SLOT[1],3).translate((62-(SLOT[0]+SLOT[2])/2,-(SLOT[1]+SLOT[3])/2,-.5))).val())
cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound(s)),sys.argv[1])
for q in s:
    b=q.BoundingBox()
    if b.zmin<-2.75 or b.xlen>12 or b.zmax>0: print(*(round(v,2) for v in(b.xmin,b.xmax,-b.ymax,-b.ymin,b.zmin,b.zmax)))
P
