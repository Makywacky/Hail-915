import pcbnew,json,sys,math
b=pcbnew.LoadBoard(sys.argv[1]); m=1e6; LN=[pcbnew.F_Cu,pcbnew.In1_Cu,pcbnew.In2_Cu,pcbnew.B_Cu]; P=[[],[],[],[]]; S=[[],[],[],[]]; via=[]
for t in b.GetTracks():
    if t.GetClass()=='PCB_VIA': via.append((t.GetPosition().x/m,t.GetPosition().y/m)); continue
    k=LN.index(t.GetLayer()); S[k].append((t.GetStart().x/m,t.GetStart().y/m,t.GetEnd().x/m,t.GetEnd().y/m,t.GetWidth()/m))
for z in b.Zones():
    for k,L in enumerate(LN):
        if z.IsOnLayer(L) and not z.GetIsRuleArea():
            s=z.GetFilledPolysList(L)
            for i in range(s.OutlineCount()): o=s.Outline(i); P[k].append([(o.CPoint(j).x/m,o.CPoint(j).y/m) for j in range(o.PointCount())])
for f in b.GetFootprints():
    for p in f.Pads():
        q=p.GetPosition(); 
        if p.GetDrillSize().x and p.GetAttribute()!=pcbnew.PAD_ATTRIB_NPTH: via.append((q.x/m,q.y/m))
        s=pcbnew.SHAPE_POLY_SET(); p.TransformShapeToPolygon(s,pcbnew.F_Cu,0,5000); o=s.Outline(0)
        if p.IsOnLayer(pcbnew.F_Cu): P[0].append([(o.CPoint(j).x/m,o.CPoint(j).y/m) for j in range(o.PointCount())])
hot={r:(b.FindFootprintByReference(r).GetPosition().x/m,b.FindFootprintByReference(r).GetPosition().y/m) for r in('U2','U3','U4')}
from geo import OUT,OX,OY
json.dump(dict(P=P,S=S,via=via,hot=hot,out=[(u+OX,v+OY) for u,v in OUT]),open(sys.argv[2],'w'))
