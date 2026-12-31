import cadquery as cq,sys,math
st=sys.argv[1]; L=lambda n: cq.importers.importStep(f'{st}/{n}.step').val(); V=cq.Vector
shell,cover,door,bat=[L(n) for n in('front_shell','back_cover','battery_door','battery')]
nob=cq.Workplane(obj=door).cut(cq.Workplane('XY').box(2,60,3,centered=False).translate((61.6,-55,-5.3))).val()
vol=lambda d,S:sum(d.intersect(s).Volume() for s in S)
print('door: tilt about its left edge, slide out along itself; overlap in mm3 (0 = free)')
for a in (2,4,8,12,18,25,32):
    o=[]
    for t in (0,.3,.7,1.2,1.8):
        d=nob.rotate(V(24.6,0,-5.75),V(24.6,1,-5.75),a).translate(V(t*math.cos(math.radians(a)),0,-t*math.sin(math.radians(a)))); o.append(round(vol(d,(shell,cover,bat)),2))
    print(a,o)
print('battery: springs end stays, top end lifts; smallest push towards the springs that is free')
for a in (1,2,4,6,9,12,16):
    b0=bat.rotate(V(0,-52.95,-5.65),V(1,-52.95,-5.65),-a); f=None
    for dy in (0,.1,.2,.3,.4,.5,.6,.7):
        if vol(b0.translate(V(0,-dy,-.05)),(shell,cover))<.02: f=dy;break
    print(a,f,'top end z',round(b0.BoundingBox().zmin,1))
for a,t in ((8,1.2),(18,.7),(18,1.8),(32,1.2)):
    d=nob.rotate(V(24.6,0,-5.75),V(24.6,1,-5.75),a).translate(V(t*math.cos(math.radians(a)),0,-t*math.sin(math.radians(a))))
    for n,s in (('shell',shell),('cover',cover),('battery',bat)):
        q=d.intersect(s)
        if q.Volume()>.01: b=q.BoundingBox(); print(a,t,n,round(q.Volume(),2),[round(v,2) for v in(b.xmin,b.xmax,-b.ymax,-b.ymin,b.zmin,b.zmax)])
