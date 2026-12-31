# can a soldering iron reach every hand-soldered pad? iron comes in at 45 degrees from outside the part, tip 2 mm wide
import json,math,sys,cadquery as cq
sys.path.insert(0,'/home/user/w/v18e'); from geo import *
import pickle
P=pickle.load(open('/tmp/padx13.pkl','rb')); S=[]
for s in cq.importers.importStep('/home/user/w/case2/board13.step').solids().vals():
    b=s.BoundingBox()
    if b.ylen<60: S.append((62-b.xmax,62-b.xmin,-b.ymax,-b.ymin,-b.zmin-1.0))   # board u,v, height above the back
S+= [(62-42.65,62-19.05,102.03,107.03,2.15),(62-17.23,62-1.07,80.5,94.4,1.75)]
S+= [(62-x-.76,62-x+.76,53.7,58.7,2.1) for x in(49.85,56.1)]
BIG={'D10':(42.85,46.35,12.8,15.6,.7),'U1':(1.1,19.1,82.7,108.2,3.2),'U6':(18.7,57.3,54.85,78.95,3.85),'J1':(44.1,53.1,100.8,108.55,3.24),'J7':(43.6,56.8,17.6,33.4,2.8),'GPSant':(50,61,36.6,52.6,3.9)}
for order,ref in enumerate(('J1','U1','U6','J7','J5','J6','D10')):
    done={'J1':[], 'U1':['J1'],'U6':['J1','U1'],'J7':['J1','U1','U6'],'J5':['J1','U1','U6','J7'],'J6':['J1','U1','U6','J7'],'D10':[]}[ref]
    pads=[p for p in P if p[0]==ref and p[7]]; cx,cy=(sum(p[2] for p in pads)/len(pads),sum(p[3] for p in pads)/len(pads)); bad=[]
    if ref in BIG: b=BIG[ref]; cx,cy=(b[0]+b[1])/2,(b[2]+b[3])/2
    for r,n,x,y,w,h,_,_2 in pads:
        best=None
        if ref in('J5','J6','J7','D10'): dirs=[(math.cos(a*math.pi/4),math.sin(a*math.pi/4)) for a in range(8)]
        else:
            b=BIG[ref]; e=min((abs(x-b[0]),(-1,0)),(abs(x-b[1]),(1,0)),(abs(y-b[2]),(0,-1)),(abs(y-b[3]),(0,1))); dirs=[e[1]]
            dirs+= [(e[1][0]*.8+e[1][1]*s,e[1][1]*.8+e[1][0]*s) for s in(.5,-.5)]
        for dx,dy in dirs:
            l=math.hypot(dx,dy); ux,uy=dx/l,dy/l; ob=0; who=None
            half=(w*abs(ux)+h*abs(uy))/2*.5
            for k in range(1,60):
                d=k*.15
                for q in(-.8,0,.8):
                    px,py=x+ux*(half+d)-uy*q,y+uy*(half+d)+ux*q
                    for o in S+[BIG[g] for g in done]+([BIG['U1']] if 0 else []):
                        if o[0]<=px<=o[1] and o[2]<=py<=o[3]:
                            over=o[4]-(d*1.0+.2)
                            if over>ob: ob=over; who=tuple(round(v,1) for v in o)
            if best is None or ob<best[0]: best=(round(ob,2),who)
        if best[0]>.4: bad.append((n,round(x,1),round(y,1),best))
    print(ref,len(pads),'pads, hard to reach:',len(bad)); [print('   ',*b) for b in bad]
