# add14.py draft13.kicad_pcb positions out : adds two resistors for the light and the motion sensor, routes only their wires
import pcbnew,sys,math,subprocess
from design import P
from geo import *
from dump import load
m=1e6; V=lambda x,y: pcbnew.VECTOR2I(int(round((x+OX)*m)),int(round((y+OY)*m)))
b=pcbnew.LoadBoard(sys.argv[1]); out=sys.argv[3]
pos={l.split()[0]:list(map(float,l.split()[1:])) for l in open(sys.argv[2])}
ca=lambda p:(p.x/m-OX,p.y/m-OY)
def net(n):
    x=b.FindNet(n)
    if not x or x.GetNetname()!=n: x=pcbnew.NETINFO_ITEM(b,n); b.Add(x)
    return b.FindNet(n)
NEW=('R42','R43','U10','C36')
for r in NEW:
    p=P[r]; f=load(p[3]); f.SetFPID(pcbnew.LIB_ID(*p[3].split(':'))); f.SetReference(r); f.SetValue(p[2]); b.Add(f)
    for q in f.Pads():
        n=p[4].get(q.GetNumber())
        if n: q.SetNet(net(n))
    t=f.Reference(); t.SetTextSize(pcbnew.VECTOR2I(int(.6*m),int(.6*m))); t.SetTextThickness(int(.1*m)); f.Value().SetVisible(False)
    if r[0] in 'RC': t.SetLayer(pcbnew.F_Fab)
b.FindFootprintByReference('D10').SetValue(P['D10'][2])
for r,(x,y,a) in pos.items():
    if r in NEW: f=b.FindFootprintByReference(r); f.SetPosition(V(x,y)); f.SetOrientationDegrees(a)
for f in b.GetFootprints():
    for q in f.Pads():
        n=P[f.GetReference()][4].get(q.GetNumber())
        if f.GetReference() in('U1','U7') and n!=(q.GetNetname() or None) and q.GetNumber(): q.SetNet(net(n)) if n else q.SetNetCode(0)
raw=out+'/raw.kicad_pcb'; pcbnew.SaveBoard(raw,b); b=pcbnew.LoadBoard(raw)
R={'TORCH_A':2,'+5V':2,'3V3P':0,'I2C_SCL':0,'I2C_SDA':0}
ONLY={'+5V':{'R39.1','R40.1','R42.1','R43.1'},'TORCH_A':{'R39.2','R40.2','R42.2','R43.2'},'3V3P':{'C22.1','C36.1','U10.5','U10.8','U10.12'},'I2C_SCL':{'U7.10','U10.13'},'I2C_SDA':{'U7.9','U10.14'}}; GNDP={'U10.1','U10.6','C36.2'}
names=['GND']+list(R); L3=[pcbnew.F_Cu,pcbnew.In2_Cu,pcbnew.B_Cu]; pol=[]
def ps(s): o=s.Outline(0); return [ca(o.CPoint(k)) for k in range(o.PointCount())]
for f in b.GetFootprints():
    for p in f.Pads():
        n=p.GetNetname(); k=f.GetReference()+'.'+(p.GetNumber() or 'x'); npth=p.GetAttribute()==pcbnew.PAD_ATTRIB_NPTH
        own=(n in R and (n not in ONLY or k in ONLY[n])) or k in GNDP
        L=[0,1,2] if npth else [i for i,l in enumerate(L3) if p.IsOnLayer(l)]
        s=pcbnew.SHAPE_POLY_SET(); p.TransformShapeToPolygon(s,pcbnew.F_Cu,int(.08*m) if npth else int(.07*m) if n=='RF_ANT' else 0,5000)
        pol.append((names.index(n) if own else -3,sum(1<<i for i in L),int(len(L)==3 and not npth),k,*ca(p.GetPosition()),ps(s)))
    for z in f.Zones(): o=z.Outline().Outline(0); pol.append((-3,1 if f.GetReference()=='J9' else 7,0,f.GetReference()+'.k',0,0,[ca(o.CPoint(k)) for k in range(o.PointCount())]))
def cap(a,c,w):
    h=math.atan2(c[1]-a[1],c[0]-a[0]); return [(q[0]+w*math.cos(h+k*math.pi/8),q[1]+w*math.sin(h+k*math.pi/8)) for q,R_ in((c,range(-4,5)),(a,range(4,13))) for k in R_]
for i,t in enumerate(b.GetTracks()):
    s=pcbnew.SHAPE_POLY_SET(); via=t.GetClass()=='PCB_VIA'
    q=[ca(t.GetStart()),ca(t.GetEnd())]
    end=False
    pol.append((names.index('VIB_K') if end else -3,7 if via else 1<<L3.index(t.GetLayer()),int(via),('E' if end else 't')+str(i),*q[0],cap(*q,t.GetWidth()/2/m)))
g=.18; a,c,d,e=SLOT; pol.append((-3,7,0,'slot',0,0,[(a-g,c-g),(d+g,c-g),(d+g,e+g),(a-g,e+g)])); pol.append((-3,1,0,'gps',0,0,[(50.0,37.0),(61.2,37.0),(61.2,52.2),(50.0,52.2)]))
with open(out+'/in','w') as o:
    o.write(f'{len(names)}\nGND 0\n'); [o.write(f'{n} {k}\n') for n,k in R.items()]; o.write(f'{len(pol)}\n')
    for i,L,th,r,x,y,pts in pol: o.write(f'{i} {L} {th} {r} {x:.4f} {y:.4f} {len(pts)} '+' '.join(f'{u:.4f} {v:.4f}' for u,v in pts)+'\n')
    o.write(f'{len(OUT)} '+' '.join(f'{u} {v}' for u,v in OUT)+'\n'+' '.join(map(str,ANT))+'\n')
r=subprocess.run(['timeout','100','../v18c/rt.4',out+'/in',out+'/rt','60'],capture_output=True,text=True); print(r.stdout[-900:],r.stderr[-300:])
W={0:.15,1:.36,2:.25,3:.8}; paths=[]
for l in open(out+'/rt'):
    n,name,s,L,x,y,k=l.split()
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
from collections import Counter
ln=Counter()
for name,L,a,c,w in segs: t=pcbnew.PCB_TRACK(b); t.SetStart(V(*a)); t.SetEnd(V(*c)); t.SetWidth(int(w*m)); t.SetLayer(L3[L]); t.SetNet(b.FindNet(name)); b.Add(t); ln[name]+=math.dist(a,c)
for name,x,y in vs: t=pcbnew.PCB_VIA(b); t.SetPosition(V(x,y)); t.SetDrill(int(.3*m)); t.SetWidth(int(.5*m)); t.SetNet(b.FindNet(name)); b.Add(t)
f=out+'/hail-915-v18.kicad_pcb'; pcbnew.SaveBoard(f,b); b=pcbnew.LoadBoard(f); pcbnew.ZONE_FILLER(b).Fill(b.Zones()); pcbnew.SaveBoard(f,b)
import shutil; shutil.copy('good.kicad_pro',f.replace('_pcb','_pro')); print({k:round(v) for k,v in ln.items()},'vias',len(vs)); subprocess.run([sys.executable,'drc.py',f])
