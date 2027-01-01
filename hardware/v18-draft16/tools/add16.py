# add16.py draft15.kicad_pcb outdir [iterations] : MMC5983MA compass in above the Talk button, transistor Q10 moved up for it, routes only the wires that change
import pcbnew,sys,math,subprocess,shutil,os
from collections import defaultdict,Counter
from design import P
from geo import *
from dump import load
m=1e6; V=lambda x,y: pcbnew.VECTOR2I(int(round((x+OX)*m)),int(round((y+OY)*m))); ca=lambda p:(p.x/m-OX,p.y/m-OY)
b=pcbnew.LoadBoard(sys.argv[1]); out=sys.argv[2]; os.makedirs(out,exist_ok=True)
NEW=('U12','C39','C40'); MOVED=('Q10',)
FULL={'GPS_TX','I2S_DOUT','I2S_BCLK','I2S_WS','AMP_EN','SPK_P','SPK_N','CUT_OK','PWR_SW','CUT_IN'}
PATCH=(43.1,31.0,61.2,49.1)
for t in list(b.GetTracks()):
    n=t.GetNetname(); q=[ca(t.GetStart()),ca(t.GetEnd())]; lo,hi=min(p[1] for p in q),max(p[1] for p in q)
    v=t.GetClass()=='PCB_VIA'; x0=min(p[0] for p in q); L=t.GetLayer()
    d=(n=='VIB' and not v and L==pcbnew.F_Cu and x0>42.5) or (n=='VIB_K' and lo>57 and x0>57) or (n=='GND' and not v and L==pcbnew.F_Cu and x0>57 and 54<lo and hi<67.1)
    if d: b.Delete(t)
def net(n):
    x=b.FindNet(n)
    if not x or x.GetNetname()!=n: x=pcbnew.NETINFO_ITEM(b,n); b.Add(x)
    return b.FindNet(n)
for r in NEW:
    p=P[r]
    f=load(p[3]); f.SetFPID(pcbnew.LIB_ID(*p[3].split(':'))); f.SetReference(r); f.SetValue(p[2]); b.Add(f)
    for q in f.Pads():
        n=p[4].get(q.GetNumber())
        if n: q.SetNet(net(n))
    t=f.Reference(); t.SetTextSize(pcbnew.VECTOR2I(int(.6*m),int(.6*m))); t.SetTextThickness(int(.1*m)); f.Value().SetVisible(False)
    if r[0]=='C': t.SetLayer(pcbnew.F_Fab)
for r in NEW+MOVED: f=b.FindFootprintByReference(r); x,y,a=FIX[r]; f.SetPosition(V(x,y)); f.SetOrientationDegrees(a)
raw=out+'/raw.kicad_pcb'; pcbnew.SaveBoard(raw,b); b=pcbnew.LoadBoard(raw)
def ps(s): o=s.Outline(0); return [ca(o.CPoint(k)) for k in range(o.PointCount())]
def poly(p,ex=0): s=pcbnew.SHAPE_POLY_SET(); p.TransformShapeToPolygon(s,pcbnew.F_Cu,int(ex*m),5000); return s
def mk(pts):
    s=pcbnew.SHAPE_POLY_SET(); s.NewOutline(); [s.Append(V(*q)) for q in pts]; return s
lanes=lambda t: 30<ca(t.GetStart())[1]<54.3 and ca(t.GetStart())[0]>36.3
# ground vias that would sit in or at a pad of a new or moved part
np=[poly(p,.35) for r in NEW+MOVED for p in b.FindFootprintByReference(r).Pads()]
for t in list(b.GetTracks()):
    if t.GetNetname()!='GND': continue
    if t.GetClass()=='PCB_VIA':
        if any(s.Contains(t.GetPosition()) for s in np): b.Delete(t)
    elif t.GetLayer()==pcbnew.F_Cu and lanes(t) and any(s.Contains(pcbnew.VECTOR2I(int(t.GetStart().x+(t.GetEnd().x-t.GetStart().x)*k/6),int(t.GetStart().y+(t.GetEnd().y-t.GetStart().y)*k/6))) for s in np for k in range(7)): b.Delete(t)
# aerial wire, 50 ohm: pin of the antenna on the front copper, via, chip
def tr(a,c,w,L,n): t=pcbnew.PCB_TRACK(b); t.SetStart(V(*a)); t.SetEnd(V(*c)); t.SetWidth(int(w*m)); t.SetLayer(L); t.SetNet(b.FindNet(n)); b.Add(t)
def via(x,y,n): t=pcbnew.PCB_VIA(b); t.SetPosition(V(x,y)); t.SetDrill(int(.3*m)); t.SetWidth(int(.5*m)); t.SetNet(b.FindNet(n)); b.Add(t)
L3=[pcbnew.F_Cu,pcbnew.In2_Cu,pcbnew.B_Cu]
K={'VIB':0,'VIB_K':2,'I2C_SCL':0,'I2C_SDA':0,'3V3P':0,'MAG_CAP':2}
names=['GND']+list(K); E=[]   # element: net, layers, thru, name, x, y, pts
def cap(a,c,w):
    h=math.atan2(c[1]-a[1],c[0]-a[0]); return [(q[0]+w*math.cos(h+k*math.pi/8),q[1]+w*math.sin(h+k*math.pi/8)) for q,R_ in((c,range(-4,5)),(a,range(4,13))) for k in R_]
S=[]
for f in b.GetFootprints():
    for p in f.Pads():
        npth=p.GetAttribute()==pcbnew.PAD_ATTRIB_NPTH; n=p.GetNetname(); L=[0,1,2] if npth else [i for i,l in enumerate(L3) if p.IsOnLayer(l)]
        ex=.08 if npth else .07 if n in('RF_ANT','GPS_RF') else 0
        E.append([n,sum(1<<i for i in L),int(len(L)==3 and not npth),f.GetReference()+'.'+(p.GetNumber() or 'x'),*ca(p.GetPosition()),ps(poly(p,ex)),f.GetReference() in NEW+MOVED]); S.append(poly(p))
    for z in f.Zones(): o=z.Outline().Outline(0); E.append(['',1 if f.GetReference()=='J9' else 7,0,f.GetReference()+'.k',0,0,[ca(o.CPoint(k)) for k in range(o.PointCount())],0]); S.append(None)
for i,t in enumerate(b.GetTracks()):
    v=t.GetClass()=='PCB_VIA'; q=[ca(t.GetStart()),ca(t.GetEnd())]; n=t.GetNetname()
    E.append([n,7 if v else 1<<L3.index(t.GetLayer()),int(v),'t%d'%i,*q[0],cap(*q,t.GetWidth()/2/m+(.07 if n in('GPS_RF','RF_ANT') else 0)),0]); S.append(mk(cap(*q,t.GetWidth()/2/m)))
# which pieces of each wire still hang together
par=list(range(len(E)))
def F(i):
    while par[i]!=i: par[i]=par[par[i]]; i=par[i]
    return i
by=defaultdict(list)
for i,e in enumerate(E):
    if e[0] in K: by[e[0]].append(i)
def touch(i,j):
    if not E[i][1]&E[j][1]: return False
    s=pcbnew.SHAPE_POLY_SET(S[i]); s.BooleanIntersection(S[j],pcbnew.SHAPE_POLY_SET.PM_FAST); return s.OutlineCount()>0
for n,I in by.items():
    BB=[S[i].BBox() for i in I]
    for a in range(len(I)):
        for c in range(a):
            if BB[a].Intersects(BB[c]) and F(I[a])!=F(I[c]) and touch(I[a],I[c]): par[F(I[a])]=F(I[c])
own=set()
for n,I in by.items():
    if n in('SYS','VBAT'): I=[i for i in I if E[i][5]<54]   # further down copper areas join the pieces
    g=defaultdict(list); [g[F(i)].append(i) for i in I]; mv=[i for i in I if E[i][7]] or I
    cx=sum(E[i][4] for i in mv)/len(mv); cy=sum(E[i][5] for i in mv)/len(mv)
    print(n,len(g),'pieces:',end=' ')
    for c in g.values():
        vv=[i for i in c if E[i][2] and E[i][3][0]=='t'] if n[:3]=='I2C' and not any(E[i][7] for i in c) else None
        r=min(vv or c,key=lambda i:(E[i][3][0]=='t' and not E[i][2] and E[i][1]==2)*50+math.dist((E[i][4],E[i][5]),(cx,cy))-.5*E[i][2])
        if len(g)>1: own.add(r)
        print(E[r][3],(round(E[r][4],1),round(E[r][5],1)),end=' ')
    print()
pol=[]
for i,e in enumerate(E):
    k=names.index(e[0]) if i in own else -3
    if e[0]=='GND' and e[7] and not e[2] and not(e[3]=='U5.9'): k=0
    pol.append((k,*e[1:7]))
R=lambda a,c,d,e:[(a,c),(d,c),(d,e),(a,e)]
g=.18; a,c,d,e=SLOT; pol.append((-3,7,0,'slot',0,0,R(a-g,c-g,d+g,e+g)))
pol.append((-3,1,0,'patch',0,0,R(PATCH[0]+.1,PATCH[1]+.1,PATCH[2]-.1,PATCH[3]-.1))); pol.append((-3,1,0,'chip',0,0,R(47.3,20.3,54.5,30.1)))
pol.append((-3,2,0,'rfu1',0,0,R(51.0,29.5,53.3,41.0))); pol.append((-3,2,0,'rfu2',0,0,R(51.6,27.2,57,30.4)))
with open(out+'/in','w') as o:
    o.write(f'{len(names)}\nGND 0\n'); [o.write(f'{n} {k}\n') for n,k in K.items()]; o.write(f'{len(pol)}\n')
    for i,L,th,r,x,y,pts in pol: o.write(f'{i} {L} {th} {r} {x:.4f} {y:.4f} {len(pts)} '+' '.join(f'{u:.4f} {v:.4f}' for u,v in pts)+'\n')
    o.write(f'{len(OUT)} '+' '.join(f'{u} {v}' for u,v in OUT)+'\n'+' '.join(map(str,ANT))+'\n')
r=subprocess.run(['timeout','300','./rt.3',out+'/in',out+'/rt',sys.argv[3] if len(sys.argv)>3 else '60'],capture_output=True,text=True); print(r.stdout[-700:],r.stderr[-600:])
W={0:.15,1:.36,2:.25,3:.6}; paths=[]
for l in open(out+'/rt'):
    n,name,s,L,x,y,k=l.split(); pass
    if s=='1': paths.append((name,[]))
    paths[-1][1].append((int(L),round(float(x),2),round(float(y),2),int(k)))
vs=set(); segs=set()
for name,p in paths:
    vs|={(name,x,y) for L,x,y,k in p if k==4}; q=[a for a in p if a[3]!=4]; i=0
    while i<len(q)-1:
        a=q[i]; j=i+1
        if q[j][0]!=a[0] or q[j][1:3]==a[1:3]: i+=1; continue
        d=(round(q[j][1]-a[1],2),round(q[j][2]-a[2],2)); w=min(W[a[3]],W[q[j][3]])
        while j+1<len(q) and q[j+1][0]==a[0] and (round(q[j+1][1]-q[j][1],2),round(q[j+1][2]-q[j][2],2))==d and min(W[q[j][3]],W[q[j+1][3]])==w: j+=1
        segs.add((name,a[0],a[1:3],q[j][1:3],w)); i=j
ln=Counter()
for name,L,a,c,w in segs: tr(a,c,w,L3[L],name); ln[name]+=math.dist(a,c)
for v in vs: via(v[1],v[2],v[0])
f=out+'/hail-915-v18.kicad_pcb'; pcbnew.SaveBoard(f,b); b=pcbnew.LoadBoard(f); pcbnew.ZONE_FILLER(b).Fill(b.Zones()); pcbnew.SaveBoard(f,b)
shutil.copy('good.kicad_pro',f.replace('_pcb','_pro')); print({k:round(v) for k,v in ln.items()},'vias',len(vs)); subprocess.run([sys.executable,'drc.py',f])
