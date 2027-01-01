# length of the antenna cable's path and its room to everything around it
import vtk,sys,cadquery as cq,math
sys.argv=['x','/tmp']; 
OLD=[(12,73,-5.1),(13,62,-5.3),(14.5,54,-3.5),(18,46,-3),(23,42,-3),(21,37,-3),(15.5,41,-2.4),(15.5,47,-2.4),(21,47,-2.2),(23,38,-2.2),(21.5,28,-2.5),(21.6,21,-3.2),(20,17.3,-3.4),(14,17.6,-3.2),(8,17.2,-2.5),(5.3,13,-1.5),(4.9,9.6,-.85)]
NEW=eval(open('cab.txt').read())
def sp(pts,n=300):
    p=vtk.vtkPoints(); [p.InsertNextPoint(*q) for q in pts]; s=vtk.vtkParametricSpline(); s.SetPoints(p); o=[]
    for i in range(n+1): u=[i/n,0,0]; a=[0]*3; s.Evaluate(u,a,[0]*9); o.append(tuple(a))
    return o
for k,q in(('old',OLD),('new',NEW)): o=sp(q); print(k,'length',round(sum(math.dist(a,b) for a,b in zip(o,o[1:])),1))
pts=sp(NEW,160)
S={}
for n in('back_cover','GPS_antenna','GPS_chip','radio','battery','flashlight_LED','front_shell'): S[n]=cq.importers.importStep(f'/tmp/c14/parts_step/{n}.step').val()
for i,s in enumerate(cq.importers.importStep('board15.step').solids().vals()):
    b=s.BoundingBox()
    if b.xmin<27 and -b.ymax<56: S['part%d x%.1f-%.1f y%.1f-%.1f'%(i,b.xmin,b.xmax,-b.ymax,-b.ymin)]=s
r=[]
for n,s in S.items():
    b=s.BoundingBox()
    for p in pts[2:-4]:
        q=(p[0],-p[1],p[2])
        if max(b.xmin-q[0],q[0]-b.xmax,b.ymin-q[1],q[1]-b.ymax,b.zmin-q[2],q[2]-b.zmax)>1.2: continue
        r.append((s.distance(cq.Vertex.makeVertex(*q))-.65,n,tuple(round(v,1) for v in p)))
r.sort(); seen=set()
for d,n,p in r:
    if n not in seen and len(seen)<12: seen.add(n); print(round(d,2),n,p)
x=min((math.dist(a,b)-1.3,i,j) for i,a in enumerate(pts) for j,b in enumerate(pts) if j-i>14); print('cable to itself',round(x[0],2),[round(v,1) for v in pts[x[1]]])
# tightest bend
R=9
for a,b,c in zip(pts[::3],pts[3::3],pts[6::3]):
    A,B,C=math.dist(b,c),math.dist(a,c),math.dist(a,b); s=(A+B+C)/2; k=max(s*(s-A)*(s-B)*(s-C),1e-9)**.5; rr=A*B*C/4/k
    if rr<R: R=rr; w=b
print('tightest bend radius',round(R,1),[round(v,1) for v in w])
