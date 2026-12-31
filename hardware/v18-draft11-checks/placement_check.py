# end to end: puts the library footprint of the exact part number on the board exactly as the placement file says, and looks on which copper each pin lands
import csv,json,math,pickle,re,numpy as np
G='/tmp/g11/'; D='/mnt/project-files/v18-draft11/factory-files/hail-915-v18-draft11-'
lab,F,rev=pickle.load(open(G+'net.pkl','rb')); H=lab['F_Cu'].shape[0]
from PIL import Image; mask=np.array(Image.open(G+'r/F_Mask.png').convert('L'))>127
def at(x,y):
    i,j=int(round(H-1-(y+130)/.02)),int(round((x-48)/.02)); v=int(lab['F_Cu'][i,j]); return ('/'.join(rev.get(F[v],['?'])) if v else '-'),bool(mask[i,j])
sch={}
for m in re.finditer(r'\(net \(code "?\d+"?\) \(name "([^"]*)"\)(.*?)(?=\n    \(net |\Z)',open(G+'sch.net').read(),re.S):
    for r,q in re.findall(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)',m[2]): sch[r,q]=m[1].lstrip('/')
comp={m[1]:m[2] for m in re.finditer(r'\(comp \(ref "([^"]+)"\)\s*\(value "([^"]*)"\)',open(G+'sch.net').read())}
bom={}
for r in csv.DictReader(open(D+'bom.csv')):
    for d in r['Designator'].split(','): bom[d.strip()]=r
pl=list(csv.DictReader(open(D+'placement.csv'))); print('placed',len(pl),'in parts list',len(bom),'only in one',set(bom)^{r['Designator'] for r in pl},'not top',[r['Designator'] for r in pl if r['Layer']!='Top'])
out=[];bad=0
for r in pl:
    ref=r['Designator']; c=bom[ref]['LCSC Part #']; X,Y,rot=float(r['Mid X'][:-2]),float(r['Mid Y'][:-2]),math.radians(float(r['Rotation']))
    f=c
    try: res=json.load(open(f'/tmp/ee/{f}.json'))['result']; ds=res['packageDetail']['dataStr']
    except Exception: res=None
    if ref=='J9': res=json.load(open('/tmp/ee/C114218.json'))['result']; ds=res['packageDetail']['dataStr']
    if not res: out.append((ref,c,'NO LIBRARY DATA')); bad+=1; continue
    ox,oy=ds['head']['x'],ds['head']['y']; hit=[];nm={}
    for s in res['dataStr']['shape']:
        if s.startswith('P~'):
            g=s.split('^^'); nm[g[4].split('~')[4]]=g[3].split('~')[4]
    for s in ds['shape']:
        q=s.split('~')
        if q[0]!='PAD': continue
        x,y=(float(q[2])-ox)*.254,-(float(q[3])-oy)*.254
        bx,by=X+x*math.cos(rot)-y*math.sin(rot),Y+x*math.sin(rot)+y*math.cos(rot); n,mk=at(bx,by); hit.append((q[8],nm.get(q[8],''),n,mk,sch.get((ref,q[8]))))
    w=[h for h in hit if h[4] is not None and h[4]!=h[2] and not (h[4].startswith('unconn') and False)]
    nx=[h for h in hit if h[4] is None]; nomask=[h[0] for h in hit if not h[3]]
    st='PASS' if not w and not nomask else 'LOOK'; bad+=st!='PASS'
    miss=[q for (a,q) in sch if a==ref and q not in {h[0] for h in hit}]
    out.append((ref,c,comp[ref],st,f"{len(hit)} pads",'wrong net '+str([(h[0],h[1],h[2],h[4]) for h in w][:4]) if w else '','not on bare copper '+str(nomask) if nomask else '','library pads without our number '+str([(h[0],h[2]) for h in nx][:5]) if nx else '','our pins not in library '+str(miss) if miss else '', ' '.join(f'{h[0]}:{h[1]}={h[2]}' for h in hit) if ref[0]=='D' or 2<len(hit)<15 else ''))
for o in out:
    if o[3]!='PASS' or o[9]: print(' | '.join(str(v) for v in o if v))
print('two-pad parts that pass',sum(o[3]=='PASS' and len(o[4])==6 and o[4][0]=='2' for o in out),'to look at',bad)
print('polar two-pad:'); 
for o in out:
    if o[0][0] in 'DL' and not o[9]: print(o[0],o[1],o[2],o[3])
json.dump(out,open(G+'plc.json','w'))
