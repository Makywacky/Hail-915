# Hail 915 case v14 DRAFT for board v18 draft 15: swappable BL-5C behind a door that opens without tools. usage: python hail-915-case-v14.py board.step outdir [nocard]
# with "nocard" the wall has no opening for the memory card
# x right, y down from the inside top (STEP y = -y), z to the viewer, front face of the board z=0, parts on the back (z<-1)
import sys, os, itertools, cadquery as cq
from cadquery import Color
src,out=sys.argv[1],sys.argv[2]; CARD="nocard" not in sys.argv; os.makedirs(out,exist_ok=True)
def box(x0,x1,y0,y1,z0,z1): return cq.Workplane('XY').box(x1-x0,y1-y0,z1-z0,centered=False).translate((x0,-y1,z0))
def cylz(x,y,d,z0,z1): return cq.Workplane('XY').circle(d/2).extrude(z1-z0).translate((x,-y,z0))
def cylx(y,z,d,x0,x1): return cq.Workplane('YZ').circle(d/2).extrude(x1-x0).translate((x0,-y,z))
def cyly(x,z,d,y0,y1): return cq.Workplane('XZ').circle(d/2).extrude(y1-y0).translate((x,-y0,z))
def cone(d1,d2,h): return cq.Workplane(obj=cq.Solid.makeCone(d1/2,d2/2,h))
S10='/tmp/stl14' if CARD else '/tmp/stl14n'
T=3.9; TAPE=0.4; SY=11.35                    # screen with touch, tape under it, its top edge
ZB,ZC=-6.75,-5.75; ZF=TAPE+T+0.05; ZL=ZF-1.0
ZA=-0.85                                     # antenna axis
BZ=-2.25; PX=(26.2,60.6); PY=(-0.4,53.5)   # battery compartment: 34.4 wide, 53.9 long with the springs pressed
SP=(49.85,56.1)                               # the two springs
#                                   # side buttons
# ---- front shell
shell=box(-1.5,63.5,-1.5,110.1,ZC,ZF).edges('|Z').fillet(3).faces('>Z').edges().chamfer(0.5)
shell=shell.cut(box(0,62,0,108.6,ZC-1,ZL).edges('|Z').fillet(1.0))
G=0.3; shell=shell.cut(box(0.56-G,61.44+G,SY-G,SY+94.57+G,-1,20))
shell=shell.union(box(10.9,20.5,9.4,11.0,0.05,ZL+.1))                       # rests on the top edge of the board
shell=shell.union(box(0,6.6,106.3,108.6,0.05,ZL+.1)).union(box(55.6,62,106.3,108.6,0.05,ZL+.1))   # and on both bottom corners
shell=shell.cut(box(3.3,5.5,106.85,107.45,-1,20).edges("|Z").fillet(0.28))                                 # microphone
shell=shell.cut(box(0,1.2,0,1.2,-5.0,3.3))                                  # square corner for the antenna nut
collar=cyly(4.9,ZA,9.6,-2.5,-1.4)
shell=shell.union(collar)                                                   # 1 mm more wall around the socket, the 11 cm antenna is a long lever
shell=shell.cut(cyly(4.9,ZA,6.4,-3,1))
for i in range(5): shell=shell.cut(box(39.5,50.5,2.0+i*1.8,2.8+i*1.8,ZL-1,20).edges('|Z').fillet(0.38))   # speaker
shell=shell.cut(box(37.2,52.8,0,11.2,ZL-1,ZL+0.4))   # speaker sits 0.4 deeper in the front, so its back can breathe
shell=shell.cut(box(*PX,PY[0],0.2,ZC-1,0.1))                                # the battery reaches 0.4 into the top wall
shell=shell.union(box(34.6,36.4,1.2,9.6,0.12,ZL+.1)).union(box(53.4,59.6,0,10.9,0.12,ZL+.1))   # its front rests here
LAT=(15.0,40.0)                                                             # middles of the two catches
for y in LAT: shell=shell.cut(box(61.9,62.55,y-2.6,y+2.6,-5.05,-3.75))
shell=shell.cut(box(62.5,64,23.0,32.0,ZC-.1,ZC+1.1))                         # fingernail
def btn(s,y,L,x0,x1,xi0,xi1,q=.95): return s.cut(box(x0,x1,y-L/2-.2,y+L/2+.2,BZ-q,BZ+q)).cut(box(xi0,xi1,y-L/2-.9,y+L/2+.9,BZ-q-.35,BZ+q+.35))
shell=btn(shell,69.4,11.0,-3,1,-0.45,1,1.35); shell=btn(shell,63.7,5.0,61,65,61,62.45)
shell=shell.cut(cylx(72.2,BZ,1.4,61,65)).cut(cylx(102.1,-1.45,1.6,-3,1))
usbz=-2.64; UX=13.4
def slot(w,h,y0,y1): return box(UX-w/2,UX+w/2,y0,y1,usbz-h/2,usbz+h/2).edges('|Y').fillet(h/2-0.05)
shell=shell.cut(slot(9.6,3.9,108,111)).cut(box(UX-4.8,UX+4.8,108,111,ZC-1,usbz)).cut(slot(12.9,6.6,109.3,111))
LUG=[('R',54.0,59.0),('R',76.9,80.1)]
for s,y0,y1 in LUG: shell=shell.cut(box(*((61.9,62.9) if s=='R' else (-0.9,0.1)),y0-.3,y1+.3,-4.05,-2.2))
BL=(26.0,36.0); BL2=(1.8,6.0); shell=shell.cut(box(BL[0]-1,BL[1]+1,108.5,109.5,-4.5,-3.2)).cut(box(BL2[0]-.8,BL2[1]+.6,108.5,109.5,-4.5,-3.2))      # bottom lug, behind the ribbon connector
if CARD:      # memory card: slot in the wall and a dip for the fingernail
    shell=shell.cut(box(-3,1,81.9,93.9,-2.75,-1.0).edges('|X').fillet(.5)).cut(box(-3,-.75,84.0,91.8,-3.6,-.2).edges('|X').fillet(1.2))
else: shell=shell.cut(box(-.6,1,81.9,93.9,-2.75,-1.0))
ZS=-3.1
shell=shell.cut(cylx(26.0,ZS,2.3,-3,1)).cut(cone(4.0,2.3,.9).rotate((0,0,0),(0,1,0),90).translate((-1.5,-26.0,ZS)))
shell=shell.cut(cyly(15.7,ZS,2.3,-3,1)).cut(cone(4.0,2.3,.9).rotate((0,0,0),(1,0,0),90).translate((15.7,1.5,ZS)))
# ---- back cover
cover=box(-1.5,63.5,-1.5,110.1,ZB,ZC).edges('|Z').fillet(3).faces('<Z').edges().chamfer(0.4)
full=cover; cover=full.cut(box(25.4,70,-5,53.65,ZB-1,ZC+1)); door=full.intersect(box(25.55,70,-5,53.5,ZB-1,ZC+1))
TON=((8.0,18.0),(34.0,44.0))
rib=box(24.95,25.85,0.3,54.3,ZC-.2,-1.1).union(box(24.95,61.7,53.65,54.3,ZC-.2,-1.9))   # compartment walls
for y0,y1 in TON: rib=rib.cut(box(20,26.5,y0-.4,y1+.4,ZC-1,-4.5))
cover=cover.union(rib.intersect(box(24.95,25.4,-5,54.3,ZB,0)).union(rib.intersect(box(25.3,25.85,-5,53.65,ZC+.15,0))).union(rib.intersect(box(25.3,61.7,53.65,54.3,ZB,0))))
for x in SP: cover=cover.cut(box(x-1.15,x+1.15,53,55,-3.5,0))
for y0,y1 in TON:    # tongues, reach 1 mm under the cover; the slope lets the door come out past the battery
    cover=cover.cut(box(24.5,26,y0-.15,y1+.15,ZB-1,ZC+.1)); door=door.union(full.intersect(box(24.65,25.6,y0,y1,ZB-1,ZC)))
    t=cq.Workplane('XZ').polyline([(23.45,ZC+.1),(24.66,ZC+.1),(24.66,ZC-.2),(25.7,ZC-.2),(25.7,ZC),(24.6,ZC+.9),(23.8,ZC+.9),(23.45,ZC+.55)]).close().extrude(y1-y0).translate((0,-y0,0)); door=door.union(t)
shell=shell.cut(box(37.5,48.5,-2,0,ZC-1,ZC+2.4)); door=door.union(box(37.7,48.3,-1.5,-.6,ZC-.2,ZC+2.25))   # finger gap to lift the battery, closed by a lip on the door
for y in LAT:   # a thin bar held at both ends, its middle bends 0.35 mm
    door=door.union(box(60.95,61.85,y-10,y+10,ZC-.2,-3.6)).cut(box(60.8,61.95,y-8.6,y+8.6,ZC,ZC+.45))
    bump=cq.Workplane('XZ').polyline([(61.7,-4.95),(61.85,-4.95),(62.35,-4.6),(62.35,-4.3),(61.85,-3.85),(61.7,-3.85)]).close().extrude(4).translate((0,-y+2,0)); door=door.union(bump)
def lugb(s,y0,y1):    # sloped in front, so it slides over the edge of the wall
    p=[(61.6,-3.8),(62.35,-3.8),(62.35,-3.3),(61.8,-2.5),(61.6,-2.5)] if s=='R' else [(.4,-3.75),(-.6,-3.75),(-.6,-3.3),(-.05,-2.5),(.4,-2.5)]
    return cq.Workplane('XZ').polyline(p).close().extrude(y1-y0).translate((0,-y0,0))
cover=cover.union(box(0.9,4.6,22.0,30.0,ZC-.2,-1.1)).cut(cylx(26.0,ZS,1.7,-3,4.7))
cover=cover.union(box(12.4,18.9,0.3,8.8,ZC-.2,-0.2)).cut(cyly(15.7,ZS,1.7,-3,7.5))
for s,y0,y1 in LUG:
    a=(59.2,61.7) if s=='R' else (0.3,2.8); b=(61.6,62.6) if s=='R' else (-.6,.4)
    cover=cover.union(box(*a,y0,y1,ZC-.2,-1.1)).union(lugb(s,y0,y1))
cover=cover.union(box(1.6,8.2,7.0,9.4,ZC-.2,ZA-1).cut(cyly(4.9,ZA,6.8,6,10)))
FL=(17.4,14.2)                                                              # flashlight LED on the back of the board
cover=cover.union(cylz(*FL,6.4,ZC-.2,-3.6)).cut(cone(7.0,4.8,3.4).translate((FL[0],-FL[1],ZB-.01)))      # opens to the outside; the collar keeps the light out of the case
cover=cover.union(box(*BL,106.7,108.3,ZC-.2,-3.4)).union(box(*BL,108.2,109.2,-4.25,-3.4).faces('<Y').edges('>Z').chamfer(.4))
cover=cover.union(box(*BL2,106.7,108.3,ZC-.2,-3.4)).union(box(*BL2,108.2,109.2,-4.25,-3.4).faces('<Y').edges('>Z').chamfer(.4))      # the bottom hooks in first, then the cover swings down and the right side snaps in
cover=cover.cut(box(.4,19.3,30.6,49.5,ZC-.3,ZC+.01))      # 0.8 mm of air behind the GPS antenna
import math as _m
_a,_b=(12.0,75.0),(19.5,53.0); _l=_m.dist(_a,_b); _g=cq.Workplane('XY').box(2.8,_l,.51,centered=(True,True,False)).edges('|Z').fillet(1.3).rotate((0,0,0),(0,0,1),_m.degrees(_m.atan2(_b[0]-_a[0],_a[1]-_b[1]))*-1).translate(((_a[0]+_b[0])/2,-(_a[1]+_b[1])/2,ZC-.5))
cover=cover.cut(_g)      # groove for the antenna cable where it crosses the radio: 1.4 mm of room
door=door.cut(box(26.3,60.5,-.3,52.9,ZC-.2,ZC+.01))      # 0.2 deeper over the battery: copies up to about 5.9 mm
cover=cover.cut(slot(12.9,6.6,109.3,111))
talk=box(-0.25,0.35,63.3,75.5,BZ-1.52,BZ+1.52).union(box(-2.4,0,63.9,74.9,BZ-1.15,BZ+1.15).edges('<X').chamfer(.3))
power=box(61.65,62.25,60.4,67.0,BZ-1.12,BZ+1.12).union(box(62,64.1,61.2,66.2,BZ-.75,BZ+.75))
door=door.cut(box(62.8,64,24.0,31.0,ZC-.35,ZC+.1))
case={'front shell':(shell,'gray60'),'back cover':(cover,'gray40'),'battery door':(door,'steelblue'),'talk button':(talk,'orange'),'power button':(power,'orange')}
for k,(w,_) in case.items(): assert len(w.solids().vals())==1 and w.val().isValid(),(k,len(w.solids().vals()))
# ---- what goes in
elec={}
for i,s in enumerate(cq.importers.importStep(src).solids().vals()):
    if s.BoundingBox().ylen>60 or s.Volume()>1: elec[f'board part {i}']=s
elec['USB-C']=box(8.9,17.9,100.8,108.55,-4.26,-1.02).val()
elec['screen connector']=box(19.05,42.65,102.03,107.03,-3.15,-1.02).val()
elec['card slot']=box(1.07,17.23,80.5,94.4,-2.75,-1.02).val(); elec['microphone']=box(3.02,5.78,104.45,108.05,-2.0,-1.02).val()
elec['memory card']=box(-.33,14.5,82.4,93.35,-2.2,-1.5).val()
elec['radio']=box(4.7,43.3,54.85,78.95,-4.87,-1.02).val()
elec['GPS chip']=box(6.25,15.95,20.15,30.25,-3.72,-1.02).val()      # u-blox MAX-M10S, soldered on the board
elec['GPS antenna']=box(.85,18.85,31.05,49.05,-5.25,-1.05).val()      # ceramic, 18 x 18 x 4 mm with its tape
elec['battery']=box(26.35,60.45,-.35,52.95,-5.65,0.05).val()      # BL-5C, 53.3 x 34.1 x 5.7
elec['plastic sheet']=box(26.3,60.5,11.5,53.3,0.1,0.35).val()      # keeps the battery off the back of the screen
for i,x in enumerate(SP): elec[f'spring {i+1}']=box(x-.76,x+.76,56.4,58.7,-3.12,-1.02).union(cyly(x,-2.35,1.5,53.7,56.4)).union(cyly(x,-2.35,.9,52.95,53.8)).val()
elec['screen']=box(0.56,61.44,SY,SY+94.57,TAPE,TAPE+T).val()
elec['speaker']=box(37.5,52.5,0.05,10.95,0.5,3.7).val()
elec['speaker wires']=box(20.7,37.4,10.4,11.2,1.0,2.8).val(); elec['motor wires']=box(19.5,24.3,8.0,9.2,1.0,2.6).val()
elec['flashlight LED']=box(15.65,19.15,12.8,15.6,-1.72,-1.02).val()
elec['motor']=cylz(28.8,5.2,10,0.45,3.15).val()
hexn=cq.Workplane('XZ').polygon(6,9.24).extrude(2.0).rotate((0,0,0),(0,1,0),0).translate((4.9,-0.1,ZA))
elec['antenna socket']=hexn.union(cyly(4.9,ZA,6.2,-9,9.9)).val()
def ring(y,z,R,x0,x1,up): # half turn of the ribbon
    w=cylx(y,z,2*R,x0,x1).cut(cylx(y,z,2*R-.3,x0-1,x1+1)); return w.cut(box(x0-1,x1+1,y,y+9,z-9,z+9) if up else box(x0-1,x1+1,y-9,y,z-9,z+9))
F=(20.75,41.25)      # 45.7 mm ribbon: flat behind the glass, half turn through the slot, down into the connector
elec['screen ribbon']=box(9.3,54.8,92.7,106,.1,.25).union(box(*F,85.5,95.6,.1,.25)).union(ring(105.95,1.3,1.2,9.3,54.8,False)).union(ring(85.6,-1.25,1.5,*F,True)).union(box(*F,85.5,101.9,-2.75,-2.6)).val()
print('== case vs electronics')
bad=0
def rep(a,sa,b,sb_):
    global bad
    if {a,b}=={'card slot','memory card'}: return
    A,B=sa.BoundingBox(),sb_.BoundingBox(); m=.3
    if A.xmin-m>B.xmax or B.xmin-m>A.xmax or A.ymin-m>B.ymax or B.ymin-m>A.ymax or A.zmin-m>B.zmax or B.zmin-m>A.zmax: return
    v=sa.intersect(sb_).Volume()
    if v>1e-3: bad+=1; I=sa.intersect(sb_).BoundingBox(); print(f'CLASH {a} / {b}: {v:.3f} mm3 at x {I.xmin:.1f}..{I.xmax:.1f} y {-I.ymax:.1f}..{-I.ymin:.1f} z {I.zmin:.2f}..{I.zmax:.2f}')
    else:
        d=sa.distance(sb_) if not b.startswith('board') else 9
        if d<.15: print(f'  gap {d:.2f} {a} / {b}')
for k,(w,_) in case.items():
    for n,s in elec.items(): rep(k,w.val(),n,s)
print('== case parts')
for (a,(x,_)),(b,(y,_)) in itertools.combinations(case.items(),2): rep(a,x.val(),b,y.val())
print('== electronics')
big=[(n,s) for n,s in elec.items() if not n.startswith('board')]
for (a,x),(b,y) in itertools.combinations(big,2): rep(a,x,b,y)
for a,x in big:
    for n,s in elec.items():
        if n.startswith('board'): rep(a,x,n,s)
def asm(parts,name):
    a=cq.Assembly(name=name)
    for n,(o,c) in parts.items(): a.add(o,name=n,color=Color(c))
    return a
asm(case,'Hail 915 case v14').export(f'{out}/hail-915-case-v14.step')
col=lambda n:{'screen':'black','battery':'khaki','plastic sheet':'white','spring 1':'gold','spring 2':'gold','radio':'lightsteelblue','GPS antenna':'tan','speaker':'gray20','antenna socket':'gold','motor':'gold'}.get(n,'green4')
asm({**case,**{n:(s,col(n)) for n,s in elec.items()}},'Hail 915 case v14 with parts').export(f'{out}/hail-915-case-v14-with-parts.step')
b=cq.Compound.makeCompound([shell.val(),cover.val()]).BoundingBox(); print('outside',round(b.xlen,2),round(b.ylen,2),round(b.zlen,2),'clashes',bad)
os.makedirs(S10+'',exist_ok=True); cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound([s for n,s in elec.items() if n.startswith('board')])),S10+'/small.stl',tolerance=.03)
for k,(w,_) in {**case,**{n:(cq.Workplane(obj=s),0) for n,s in big}}.items(): cq.exporters.export(w,S10+f'/{k.replace(" ","_")}.stl',tolerance=.03)

os.makedirs(f'{out}/parts_step',exist_ok=True)
for k,o in {**{k:w.val() for k,(w,_) in case.items()},**{n:s for n,s in big}}.items(): cq.exporters.export(cq.Workplane(obj=o),f'{out}/parts_step/{k.replace(" ","_")}.step')
