import trimesh,manifold3d as m3,numpy as np,itertools,sys,glob,time
D=sys.argv[1]
def M(f):
    t=trimesh.load(f); t.merge_vertices(); m=m3.Manifold(m3.Mesh(np.asarray(t.vertices,np.float32),np.asarray(t.faces,np.uint32))); assert m.status()==m3.Error.NoError,(f,m.status()); return m
c=M(D+'/back_cover.stl'); T={}
for n in('front_shell','USB-C','radio','GPS_module','GPS_antenna','screen_connector','antenna_socket','motor','spring_1','spring_2','card_slot'): T[n]=M(f'{D}/{n}.stl')
s=trimesh.load(D+'/small.stl')
for i,b in enumerate(s.split(only_watertight=True)): 
    m=m3.Manifold(m3.Mesh(np.asarray(b.vertices,np.float32),np.asarray(b.faces,np.uint32)))
    if m.status()==m3.Error.NoError and abs(b.volume)>.3: T[f'b{i}']=m
print('parts',len(T))
sh=T['front_shell']
def pose(ang,dx,dy,dz): return c.translate((0,108.6,4.0)).rotate((-ang,0,0)).translate((dx,-108.6+dy,-4.0+dz))
for ang in(0,.5,1,1.5,2,3,4,5,6,8,10,12,15):
    best=None
    for dy,dz,dx in itertools.product(np.arange(-.9,1.3,.15),np.arange(-1.2,.61,.2),(0,)):
        q=pose(ang,dx,dy,dz); I=q^sh; v=I.volume()
        if best is None or v<best[0]-1e-3: best=(v,dy,dz)
    q=pose(ang,0,best[1],best[2]); o=[]
    for n,t in T.items():
        I=q^t
        if I.volume()>1e-3:
            for d in I.decompose()[:4]: b=d.bounding_box(); o.append((n,round(d.volume(),2),[round(b[0],2),round(b[3],2),round(-b[4],1),round(-b[1],1)]))
    print('tilt',ang,'top end at',round(q.bounding_box()[2],1),'best',round(best[0],2),'move',round(best[1],2),round(best[2],2),o[:4],flush=True)
