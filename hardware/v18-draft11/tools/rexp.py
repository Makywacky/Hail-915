import pcbnew,sys
from geo import *
EO=getattr(pcbnew,"ERROR_OUTSIDE",getattr(pcbnew,"ERROR_INSIDE",0)); f=sys.argv[1]; b=pcbnew.LoadBoard(f); m=1e6
P5={'VBUS','BAT_A','BAT_B','BAT_P','VBAT','SYS','SYS_RAW','+5V','SW5'}; P2={'3V3P','+3V3','VIB_K','LED_K','LED_AN','SPK_P','SPK_N'}
nets=[]; polys=[]
def nid(n):
    if n not in nets: nets.append(n)
    return nets.index(n)
nid('GND')
for fp in b.GetFootprints():
    for p in fp.Pads():
        n=p.GetNetname(); np=p.GetAttribute()==pcbnew.PAD_ATTRIB_NPTH; i=-3 if np or not n else nid(n)
        L=[k for k,l in enumerate((pcbnew.F_Cu,pcbnew.In2_Cu,pcbnew.B_Cu)) if p.IsOnLayer(l)]
        if np: L=[0,1,2]
        s=pcbnew.SHAPE_POLY_SET(); p.TransformShapeToPolygon(s,pcbnew.F_Cu,int(.08*m) if np else int(.07*m) if n=='RF_ANT' else 0,5000)
        o=s.Outline(0); pts=[(o.CPoint(k).x/m-OX,o.CPoint(k).y/m-OY) for k in range(o.PointCount())]
        th=len(L)==3 and not np
        polys.append((i,sum(1<<k for k in L),int(th),fp.GetReference()+'.'+(p.GetNumber()or'x'),p.GetPosition().x/m-OX,p.GetPosition().y/m-OY,pts))
    for z in fp.Zones():
        o=z.Outline().Outline(0); pts=[(o.CPoint(k).x/m-OX,o.CPoint(k).y/m-OY) for k in range(o.PointCount())]; print(fp.GetReference(),'keepout',z.GetLayerSet().FmtHex()[-8:],pts)
        polys.append((-3,1 if fp.GetReference()=='J9' else 7,0,fp.GetReference()+'.k',0,0,pts))
a,c,d,e=SLOT; g=.18; polys.append((-3,7,0,'slot',0,0,[(a-g,c-g),(d+g,c-g),(d+g,e+g),(a-g,e+g)]))
polys.append((-3,1,0,'gps',0,0,[(50.0,37.0),(61.2,37.0),(61.2,52.2),(50.0,52.2)]))   # whole front ground under the GPS antenna
with open(sys.argv[2],'w') as o:
    o.write(f'{len(nets)}\n'); [o.write(f"{n} {3 if n in P5 else 2 if n in P2 else 1 if n=='RF_ANT' else 0}\n") for n in nets]
    o.write(f'{len(polys)}\n')
    for i,L,th,r,x,y,pts in polys: o.write(f'{i} {L} {th} {r} {x:.4f} {y:.4f} {len(pts)} '+' '.join(f'{a:.4f} {c:.4f}' for a,c in pts)+'\n')
    o.write(f'{len(OUT)} '+' '.join(f'{a} {c}' for a,c in OUT)+'\n'+' '.join(map(str,ANT))+'\n')
