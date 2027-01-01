# fab.py board.kicad_pcb bom.csv outdir : takes the paste off hand-soldered parts, writes gerbers, drill, parts and placement lists, checks factory limits
import pcbnew,sys,os,csv,subprocess,zipfile,glob,math,re
brd,bom,out=sys.argv[1:4]; os.makedirs(out,exist_ok=True); m=1e6
b=pcbnew.LoadBoard(brd); HAND=('U1','U6','J1','J3','D10')
for r in HAND:
    for p in b.FindFootprintByReference(r).Pads():
        l=p.GetLayerSet(); l.RemoveLayer(pcbnew.F_Paste); p.SetLayerSet(l)
tmp=out+'/b.kicad_pcb'; pcbnew.SaveBoard(tmp,b)
g=out+'/g'; os.makedirs(g,exist_ok=True)
L='F.Cu,In1.Cu,In2.Cu,B.Cu,F.Mask,B.Mask,F.Paste,F.Silkscreen,B.Silkscreen,Edge.Cuts'
def run(*a): 
    r=subprocess.run(a,capture_output=True,text=True); assert r.returncode==0,(a,r.stderr[-400:],r.stdout[-400:])
run('kicad-cli','pcb','export','gerbers',tmp,'-l',L,'--subtract-soldermask','-o',g+'/'); run('kicad-cli','pcb','export','drill',tmp,'--excellon-separate-th','-o',g+'/')
ROT={'MSOP-10_NS2009':270,'SOT-23':180,'SOT-23-5':180,'SOT-23-5_DYD_ThermalPad':180,'SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm_ThermalVias':270,'HSOP-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.1mm':270}
# measured against the factory's own footprints (pads matched by number): extra turn and offset of these parts
ROTC={'C404329':180,'C427391':270,'C22399950':270,'C919459':180,'C5203985':270}; OFF={'C225713':(0,-.1),'C49260564':(-.08,-.17),'C3171752':(0,-.26)}
LC={r:x['LCSC Part #'] for x in csv.DictReader(open(bom)) for r in x['Designator'].split(',')}
refs=[r for x in csv.DictReader(open(bom)) for r in x['Designator'].split(',')]; assert len(refs)==len(set(refs))
with open(out+'/TEST-placement.csv','w') as o:
    o.write('Designator,Mid X,Mid Y,Layer,Rotation\n')
    for r in refs:
        f=b.FindFootprintByReference(r); assert f and f.GetLayer()==pcbnew.F_Cu,r
        q=f.GetPosition(); h=math.radians(f.GetOrientationDegrees()); dx,dy=OFF.get(LC[r],(0,0)); q=pcbnew.wxPoint(int(q.x+(dx*math.cos(h)+dy*math.sin(h))*m),int(q.y+(-dx*math.sin(h)+dy*math.cos(h))*m)); o.write(f"{r},{q.x/m:.4f}mm,{-q.y/m:.4f}mm,Top,{(f.GetOrientationDegrees()+ROTC.get(LC[r],ROT.get(str(f.GetFPID().GetLibItemName()),0)))%360:.1f}\n")
left=[f.GetReference() for f in b.GetFootprints() if f.GetReference() not in refs]
open(out+'/TEST-parts.csv','w').write(open(bom).read())
with zipfile.ZipFile(out+'/TEST-gerbers.zip','w',zipfile.ZIP_DEFLATED) as z:
    for f in sorted(glob.glob(g+'/*')): z.write(f,os.path.basename(f))
# limits
w=min(t.GetWidth() for t in b.GetTracks() if t.GetClass()!='PCB_VIA')/m; v=[t for t in b.GetTracks() if t.GetClass()=='PCB_VIA']
hd=min([t.GetDrillValue() for t in v]+[p.GetDrillSize().x for f in b.GetFootprints() for p in f.Pads() if p.GetDrillSize().x])/m
ring=min((t.GetWidth()-t.GetDrillValue())/2 for t in v)/m
E=[s for s in b.GetDrawings() if s.GetLayer()==pcbnew.Edge_Cuts]
def d(p,s):
    a,c=s.GetStart(),s.GetEnd(); dx,dy=c.x-a.x,c.y-a.y; t=max(0,min(1,((p.x-a.x)*dx+(p.y-a.y)*dy)/(dx*dx+dy*dy))); return math.hypot(p.x-a.x-t*dx,p.y-a.y-t*dy)
ed=min((min(d(q,s) for s in E)-t.GetWidth()/2)/m for t in b.GetTracks() for q in((t.GetPosition(),) if t.GetClass()=='PCB_VIA' else(t.GetStart(),t.GetEnd())))
holes=[(t.GetPosition(),t.GetDrillValue()/2) for t in v]+[(p.GetPosition(),p.GetDrillSize().x/2) for f in b.GetFootprints() for p in f.Pads() if p.GetDrillSize().x]
hh=min(math.hypot(a[0].x-c[0].x,a[0].y-c[0].y)-a[1]-c[1] for i,a in enumerate(holes) for c in holes[:i])/m
print(brd,'narrowest line',w,'smallest hole',hd,'via ring',round(ring,3),'copper to edge',round(ed,3),'hole to hole',round(hh,3),'| placed',len(refs),'not placed',left)
for f in sorted(glob.glob(g+'/*')): 
    s=open(f).read(); print('  ',os.path.basename(f),len(s), 'flashes',len(re.findall('D03',s)))
