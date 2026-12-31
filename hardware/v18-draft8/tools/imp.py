# imp.py board routes out pw : tracks, vias, ground areas, rule check
import pcbnew,sys,re
from geo import *
import os; MIR=os.environ.get('MIRROR')=='1'; src,rt,out,pw=sys.argv[1:5]; m=1e6; b=pcbnew.LoadBoard(src)
W={0:.15,1:.36,2:.25,3:float(pw)}; Ls=[pcbnew.F_Cu,pcbnew.In2_Cu,pcbnew.B_Cu]
V=lambda x,y: pcbnew.VECTOR2I(int(round((x+OX)*m)),int(round((y+OY)*m)))
paths=[]
for l in open(rt):
    n,name,s,L,x,y,c=l.split(); 
    if s=='1': paths.append((name,[]))
    paths[-1][1].append((int(L),round(float(x),2),round(float(y),2),int(c)))
vs=set(); segs=set()
for name,p in paths:
    net=b.FindNet(name); q=[]
    for L,x,y,c in p:
        if c==4: vs.add((name,x,y))
    pts=[a for a in p if a[3]!=4]
    i=0
    while i<len(pts)-1:
        a=pts[i]; j=i+1
        if pts[j][0]!=a[0] or (pts[j][1:3]==a[1:3]): i+=1; continue
        d=(round(pts[j][1]-a[1],2),round(pts[j][2]-a[2],2)); w=min(W[a[3]],W[pts[j][3]])
        while j+1<len(pts) and pts[j+1][0]==a[0] and (round(pts[j+1][1]-pts[j][1],2),round(pts[j+1][2]-pts[j][2],2))==d and min(W[pts[j][3]],W[pts[j+1][3]])==w: j+=1
        t=(name,a[0],a[1:3],pts[j][1:3],w); segs.add(t); i=j
import heapq
from collections import defaultdict
g=defaultdict(list)
for name,p in paths:
    for a,c in zip(p,p[1:]):
        A=(name,)+a[:3]; B_=(name,)+c[:3]
        r=1.0 if a[0]!=c[0] else (.49 if a[0]!=1 else 1.0)*(((a[1]-c[1])**2+(a[2]-c[2])**2)**.5)/min(W.get(a[3],.5),W.get(c[3],.5))
        g[A].append((B_,r)); g[B_].append((A,r))
def res(net,p1,p2):
    pads=[(f.GetReference()+'.'+z.GetNumber(),z) for f in b.GetFootprints() for z in f.Pads() if z.GetNetname()==net]; grp=defaultdict(list); at=defaultdict(set)
    for k in list(g):
        if k[0]==net and k[1]==0:
            for i,(q,z) in enumerate(pads):
                if z.HitTest(V(k[2],k[3]),0): grp[i].append(k); at[k].add(q)
    ex=defaultdict(list)
    for v in grp.values():
        for k in v[1:]: ex[v[0]].append((k,0)); ex[k].append((v[0],0))
    H=[(0,k) for k in at if p1 in at[k]]; D={k:0 for _,k in H}; heapq.heapify(H)
    while H:
        d,k=heapq.heappop(H)
        if d>D[k]: continue
        if p2 in at.get(k,()): return round(d,1)
        for z,r in g[k]+ex[k]:
            if d+r<D.get(z,1e9)-1e-9: D[z]=d+r; heapq.heappush(H,(d+r,z))
PR=[res('BAT_A','J2.1','R33.1'),res('BAT_P','R33.2','Q4.3'),res('VBAT','Q4.2','Q1.3'),res('SYS_RAW','Q1.2','Q11.2'),res('SYS','Q11.3','L1.1'),res('+5V','U4.6','U6.9') or res('+5V','U4.6','U6.10')]
print('power path mOhm',PR,'sum',round(sum(x or 999 for x in PR),1))
for name,L,a,c,w in segs:
    t=pcbnew.PCB_TRACK(b); t.SetStart(V(*a)); t.SetEnd(V(*c)); t.SetWidth(int(w*m)); t.SetLayer(Ls[L]); t.SetNet(b.FindNet(name)); b.Add(t)
legs=[p for f in b.GetFootprints() for p in f.Pads() if p.GetAttribute()==pcbnew.PAD_ATTRIB_PTH and p.GetDrillSize().x]
drop={v for v in vs if any(p.GetNetname()==v[0] and p.HitTest(V(v[1],v[2]),int(.1*m)) and p.GetDrillSize().x>int(.4*m) for p in legs)}; vs-=drop; print('vias dropped on through legs',drop)
for name,x,y in vs:
    t=pcbnew.PCB_VIA(b); t.SetPosition(V(x,y)); t.SetDrill(int(.3*m)); t.SetWidth(int(.5*m)); t.SetNet(b.FindNet(name)); b.Add(t)
# a second via beside each power via, where there is room
import math
PN=['VBAT','BAT_A','BAT_B','BAT_P','SYS','SYS_RAW','+5V','VBUS']; pads=[]
for f in b.GetFootprints():
    for z in f.Pads():
        s=pcbnew.SHAPE_POLY_SET(); z.TransformShapeToPolygon(s,pcbnew.F_Cu,0,5000); pads.append((z.GetNetname(),s,z.IsOnLayer(pcbnew.F_Cu)))
kz=[z.GetBoundingBox() for z in list(b.Zones())+[z for f in b.GetFootprints() for z in f.Zones()] if z.GetIsRuleArea()]
def pd(x,y,q):
    d=9
    o=q.Outline(0); P_=[(o.CPoint(i).x/m-OX,o.CPoint(i).y/m-OY) for i in range(o.PointCount())]
    ins=False
    for (x1,y1),(x2,y2) in zip(P_,P_[1:]+P_[:1]):
        L=(x2-x1)**2+(y2-y1)**2; t=max(0,min(1,((x-x1)*(x2-x1)+(y-y1)*(y2-y1))/L)) if L else 0
        d=min(d,math.hypot(x-x1-t*(x2-x1),y-y1-t*(y2-y1)))
        if (y1>y)!=(y2>y) and x<(x2-x1)*(y-y1)/(y2-y1)+x1: ins=not ins
    return 0 if ins else d
def sd(x,y,a,c):
    L=(c[0]-a[0])**2+(c[1]-a[1])**2; t=max(0,min(1,((x-a[0])*(c[0]-a[0])+(y-a[1])*(c[1]-a[1]))/L)); return math.hypot(x-a[0]-t*(c[0]-a[0]),y-a[1]-t*(c[1]-a[1]))
def inside(x,y):
    n=False
    for (x1,y1),(x2,y2) in zip(OUT,OUT[1:]+OUT[:1]):
        if (y1>y)!=(y2>y) and x<(x2-x1)*(y-y1)/(y2-y1)+x1: n=not n
    return n
def hit(q,x,y,r): return q.GetLeft()/m-OX-r<x<q.GetRight()/m-OX+r and q.GetTop()/m-OY-r<y<q.GetBottom()/m-OY+r
near=[(n,s,s.BBox()) for n,s,_ in pads]; new=[]
for name,x,y in [v for v in vs if v[0] in PN]:
    for k in range(24):
        r=.6 if k<12 else .75; X,Y=x+r*math.cos(k*math.pi/6),y+r*math.sin(k*math.pi/6); p_=V(X,Y)
        if not inside(X,Y): continue
        if any(hit(q,X,Y,.35) for q in kz): continue
        if SLOT[0]-.6<X<SLOT[2]+.6 and SLOT[1]-.6<Y<SLOT[3]+.6: continue
        if any(sd(X,Y,a,c)<.6 for a,c in zip(OUT,OUT[1:]+OUT[:1])): continue
        if any(math.hypot(X-a,Y-c)<(.57 if n==name else .66) for n,a,c in list(vs)+new): continue
        if any(n!=name and sd(X,Y,a,c)<.25+w/2+.14 for n,L,a,c,w in segs): continue
        if any(hit(q,X,Y,.6) and pd(X,Y,s)<(.28 if n==name else .47 if n=='RF_ANT' else .40) for n,s,q in near): continue
        new.append((name,X,Y)); break
print('extra power vias',len(new),'of',len([v for v in vs if v[0] in PN]))
for name,x,y in new:
    t=pcbnew.PCB_VIA(b); t.SetPosition(V(x,y)); t.SetDrill(int(.3*m)); t.SetWidth(int(.5*m)); t.SetNet(b.FindNet(name)); b.Add(t)
# ground vias near the two hot chips carry their heat into the inner and front copper
hot=[b.FindFootprintByReference(r).GetPosition() for r in('U2','U3')]; ng=0
for h in hot:
    hx,hy=h.x/m-OX,h.y/m-OY
    for X,Y in sorted(((round(hx+i*.4,2),round(hy+j*.4,2)) for i in range(-15,16) for j in range(-15,16)),key=lambda q:math.hypot(q[0]-hx,q[1]-hy)):
        if not inside(X,Y): continue
        if any(hit(q,X,Y,.35) for q in kz) or (SLOT[0]-.6<X<SLOT[2]+.6 and SLOT[1]-.6<Y<SLOT[3]+.6): continue
        if any(sd(X,Y,a,c)<.6 for a,c in zip(OUT,OUT[1:]+OUT[:1])): continue
        if any(math.hypot(X-a,Y-c)<(1.1 if n=='GND' else .66) for n,a,c in list(vs)+new): continue
        if any(n!='GND' and sd(X,Y,a,c)<.25+w/2+.14 for n,L,a,c,w in segs): continue
        if any(n in PN and sd(X,Y,a,c)<1.0 for n,L,a,c,w in segs): continue      # leave the wide power copper whole
        if any(hit(q,X,Y,.6) and pd(X,Y,s)<.40 for n,s,q in near): continue
        new.append(('GND',X,Y)); ng+=1
        t=pcbnew.PCB_VIA(b); t.SetPosition(V(X,Y)); t.SetDrill(int(.3*m)); t.SetWidth(int(.5*m)); t.SetNet(b.FindNet('GND')); b.Add(t)
print('cooling vias',ng)
# copper areas over the power tracks: up to 2.2 mm wide where there is room
for pr,n in enumerate(PN,2):
    for L in Ls:
        s=pcbnew.SHAPE_POLY_SET()
        for t in b.GetTracks():
            if t.GetNetname()!=n or t.GetStart().y>(100.3+OY)*m: continue      # no wide 5 V copper under the USB socket's metal shell
            if t.GetClass()=='PCB_VIA': a=c=t.GetPosition(); r=.65*m
            elif t.GetLayer()==L: a,c=t.GetStart(),t.GetEnd(); r=1.1*m
            else: continue
            h=math.atan2(c.y-a.y,c.x-a.x); s.NewOutline()
            for k in range(18): q=c if k<9 else a; g_=h-math.pi/2+(k if k<9 else k-1)*math.pi/8; s.Append(int(q.x+r*math.cos(g_)),int(q.y+r*math.sin(g_)))
        s.Simplify(pcbnew.SHAPE_POLY_SET.PM_FAST)
        for i in range(s.OutlineCount()):
            z=pcbnew.ZONE(b); z.SetNet(b.FindNet(n)); z.SetLayer(L); z.SetAssignedPriority(pr); z.SetMinThickness(int(.25*m)); z.SetLocalClearance(int(.16*m)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
            o=z.Outline(); o.NewOutline(); c=s.Outline(i); [o.Append(c.CPoint(k)) for k in range(c.PointCount())]; b.Add(z)
# ground pins of the screen connector in one bar
f=b.FindFootprintByReference('J4'); P={p.GetNumber():p.GetPosition() for p in f.Pads()}
t=pcbnew.PCB_TRACK(b); A,B_=('9','25') if MIR else ('16','32'); t.SetStart(P[A]); t.SetEnd(P[B_]); t.SetWidth(int(.25*m)); t.SetLayer(pcbnew.F_Cu); t.SetNet(b.FindNet('GND')); b.Add(t)
for L in(pcbnew.F_Cu,pcbnew.In1_Cu,pcbnew.In2_Cu,pcbnew.B_Cu):
    z=pcbnew.ZONE(b); z.SetNet(b.FindNet('GND')); z.SetLayer(L); z.SetMinThickness(int(.2*m)); z.SetLocalClearance(int(.2*m)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL); z.SetThermalReliefGap(int(.25*m)); z.SetThermalReliefSpokeWidth(int(.3*m)); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    o=z.Outline(); o.NewOutline(); [o.Append(V(*q)) for q in OUT]; b.Add(z)
pcbnew.SaveBoard(out,b); b=pcbnew.LoadBoard(out); pcbnew.ZONE_FILLER(b).Fill(b.Zones()); pcbnew.SaveBoard(out,b)
import shutil,subprocess; shutil.copy('good.kicad_pro',out.replace('.kicad_pcb','.kicad_pro')); print(len(segs),'tracks',len(vs),'vias'); subprocess.run([sys.executable,'drc.py',out])
