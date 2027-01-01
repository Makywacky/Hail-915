# rebuilds the circuit from the factory's copper and drill files only (rendered by gerbv), then compares with the schematic
import re,json,csv,math,glob,numpy as np
from PIL import Image; Image.MAX_IMAGE_PIXELS=None
from scipy import ndimage as nd
S=.02; X0,Y0=48.0,-130.0; L=['F_Cu','In1_Cu','In2_Cu','B_Cu']; G='/tmp/g14/'
M={l:np.array(Image.open(G+f'r/{l}.png').convert('L'))>127 for l in L+['F_Mask','B_Mask']}; H,W=M['F_Cu'].shape; print('size',W,H)
px=lambda x,y:(int(round(H-1-(y-Y0)/S)),int(round((x-X0)/S)))
lab={}; off=0
for l in L: a,n=nd.label(M[l]); lab[l]=np.where(a>0,a+off,0); off+=n; print(l,n,'islands')
p=list(range(off+1))
def F(a):
    while p[a]!=a: p[a]=p[p[a]]; a=p[a]
    return a
t=None; T={}; nh=0; lone=0; holes=[]
for s in open(G+'b-PTH.drl'):
    s=s.strip()
    if m:=re.match(r'T(\d+)C([\d.]+)',s): T[m[1]]=float(m[2])
    elif m:=re.match(r'T(\d+)$',s): t=T.get(m[1])
    elif m:=re.match(r'X([-\d.]+)Y([-\d.]+)(?:G85X([-\d.]+)Y([-\d.]+))?$',s):
        x,y=float(m[1]),float(m[2]); x2,y2=(float(m[3]),float(m[4])) if m[3] else (x,y)
        n=max(1,int(math.hypot(x2-x,y2-y)/.05)); r=t/2+.03; I=set()
        for k in range(n+1):
            cx,cy=x+(x2-x)*k/n,y+(y2-y)*k/n
            for l in L:
                for a in range(0,360,15):
                    i,j=px(cx+r*math.cos(math.radians(a)),cy+r*math.sin(math.radians(a))); v=lab[l][i,j]
                    if v: I.add(int(v))
        I=list(I); nh+=1; holes.append((x,y,t)); lone+=len(I)==0
        for a in I[1:]: p[F(a)]=F(I[0])
print('plated holes',nh,'without copper',lone)
sch={}; s=open(G+'sch.net').read()
for m in re.finditer(r'\(net \(code "?\d+"?\) \(name "([^"]*)"\)(.*?)(?=\n    \(net |\Z)',s,re.S):
    for r,q in re.findall(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)',m[2]): sch[r,q]=m[1].lstrip('/')
P=json.load(open(G+'pads.json'))   # only where each pad number sits, no nets
def at(x,y,ls,r=.0):
    for l in ls:
        i,j=px(x,y)
        if lab[l][i,j]: return F(int(lab[l][i,j]))
    return 0
net={}; nogo=[]; pad={}
for ref,num,x,y,back,th,dr in P:
    c=at(x,y,['B_Cu'] if back and not th else ['F_Cu']) 
    if not c and dr: c=next((at(x+(dr/2+.06)*math.cos(a),y+(dr/2+.06)*math.sin(a),['F_Cu','B_Cu']) for a in (0,1.57,3.14,4.71) if at(x+(dr/2+.06)*math.cos(a),y+(dr/2+.06)*math.sin(a),['F_Cu','B_Cu'])),0)
    if not c: nogo.append((ref,num)); continue
    pad.setdefault((ref,num),set()).add(c); n=sch.get((ref,num))
    if n is not None: net.setdefault(n,{}).setdefault(c,[]).append(f'{ref}.{num}')
print('pads',len(P),'schematic pins',len(sch),'pads without copper',nogo,'pins missing on the board',sorted(set(sch)-set(pad)))
op=[(n,{k:v[:4] for k,v in c.items()}) for n,c in net.items() if len(c)>1]
rev={}
for n,c in net.items():
    for k in c: rev.setdefault(k,set()).add(n)
sh=[v for v in rev.values() if len(v)>1]
print('nets',len(net),'OPEN',op,'SHORTED',sh)
used=set(rev); al=[ (l,int((lab[l]==i).sum()*S*S*100)/100) for l in L for i in np.unique(lab[l])[1:] if F(int(i)) not in used] if 1 else 0
print('copper islands on no net',len(al),al[:8])
import pickle; pickle.dump((lab,[F(i) for i in range(off+1)],{k:sorted(v) for k,v in rev.items()}),open(G+'net.pkl','wb'))
