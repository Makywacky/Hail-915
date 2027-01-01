import math,pcbnew,json,sys
b=pcbnew.LoadBoard(sys.argv[1]); m=1e6; O={}
LN=[pcbnew.F_Cu,pcbnew.In2_Cu,pcbnew.B_Cu]
for n in('BAT_A','BAT_B','BAT_P','VBAT','SYS_RAW','SYS','+5V'):
    r={'poly':[[],[],[]],'via':[],'pads':{}}
    def add(s,k):
        for i in range(s.OutlineCount()):
            o=s.Outline(i); r['poly'][k].append([[ (o.CPoint(j).x/m,o.CPoint(j).y/m) for j in range(o.PointCount())]]+[[(s.Hole(i,h).CPoint(j).x/m,s.Hole(i,h).CPoint(j).y/m) for j in range(s.Hole(i,h).PointCount())] for h in range(s.HoleCount(i))])
    for t in b.GetTracks():
        if t.GetNetname()!=n: continue
        for k,L in enumerate(LN):
            if t.GetClass()=='PCB_VIA' or t.GetLayer()==L:
                A,C=(t.GetPosition(),)*2 if t.GetClass()=='PCB_VIA' else (t.GetStart(),t.GetEnd()); w=t.GetWidth()/2/m; g=math.atan2(C.y-A.y,C.x-A.x); r['poly'][k].append([[(q.x/m+w*math.cos(g+u*math.pi/8),q.y/m+w*math.sin(g+u*math.pi/8)) for q,R in((C,range(-4,5)),(A,range(4,13))) for u in R]])
        if t.GetClass()=='PCB_VIA': r['via'].append((t.GetPosition().x/m,t.GetPosition().y/m))
    for z in b.Zones():
        if z.GetNetname()==n:
            for k,L in enumerate(LN):
                if z.IsOnLayer(L): add(z.GetFilledPolysList(L),k)
    for f in b.GetFootprints():
        for p in f.Pads():
            if p.GetNetname()==n:
                s=pcbnew.SHAPE_POLY_SET(); p.TransformShapeToPolygon(s,pcbnew.F_Cu,0,5000); add(s,0); q=p.GetPosition(); r['pads'].setdefault(f.GetReference()+'.'+p.GetNumber(),[]).append((q.x/m,q.y/m))
    O[n]=r
json.dump(O,open(sys.argv[2],'w'))
