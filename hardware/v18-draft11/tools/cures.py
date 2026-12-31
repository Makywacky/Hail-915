import json,sys,numpy as np
from PIL import Image,ImageDraw
from scipy.sparse import coo_matrix
from scipy.sparse.linalg import spsolve
O=json.load(open(sys.argv[1])); h=.1; RS=[.49,1.1,.49]   # milliohm per square: 35 um outside, 15 um inside
X0,Y0,NX,NY=50,29,620,1000
def res(n,a,c):
    r=O[n]; M=[]
    for k in range(3):
        im=Image.new('1',(NX,NY)); 
        for g in r['poly'][k]:
            t=Image.new('1',(NX,NY)); d=ImageDraw.Draw(t); f=lambda q:[((x-X0)/h,(y-Y0)/h) for x,y in q]
            d.polygon(f(g[0]),fill=1); [d.polygon(f(q),fill=0) for q in g[1:] if len(q)>2]
            im.paste(1,mask=t)
        M.append(np.array(im))
    I=-np.ones((3,NY,NX),int); ms=np.array(M); N=ms.sum(); I[ms]=np.arange(N); R=[];C=[];V=[]
    def e(i,j,g): R.extend((i,j,i,j));C.extend((j,i,i,j));V.extend((-g,-g,g,g))
    Rr=[];Cc=[];Vv=[]
    for k in range(3):
        for A,B in((I[k][:,:-1],I[k][:,1:]),(I[k][:-1],I[k][1:])):
            w=(A>=0)&(B>=0); i,j=A[w],B[w]; g=np.full(len(i),1/RS[k]); Rr+= [i,j,i,j];Cc+=[j,i,i,j];Vv+=[-g,-g,g,g]
    ix=lambda k,x,y:I[k][int((y-Y0)/h),int((x-X0)/h)]
    for x,y in r['via']:
        L=[ix(k,x,y) for k in range(3)]; 
        for p,q in((0,1),(1,2),(0,2)):
            if L[p]>=0 and L[q]>=0: g=1/(.7 if q-p==1 else 1.0); R=[L[p],L[q]]; Rr+=[np.array([L[p],L[q],L[p],L[q]])];Cc+=[np.array([L[q],L[p],L[p],L[q]])];Vv+=[np.array([-g,-g,g,g])]
    A=coo_matrix((np.concatenate(Vv),(np.concatenate(Rr),np.concatenate(Cc))),shape=(N,N)).tocsr()
    def patch(P): return [I[0][int((y-Y0)/h)+dy,int((x-X0)/h)+dx] for q in P for x,y in r['pads'].get(q,[]) for dx in range(-2,3) for dy in range(-2,3) if I[0][int((y-Y0)/h)+dy,int((x-X0)/h)+dx]>=0]
    s,t=patch(a),patch(c); G=1e5; b=np.zeros(N); D=np.full(N,1e-9); 
    for i in s: D[i]+=G; b[i]+=G
    for i in t: D[i]+=G
    from scipy.sparse import diags
    v=spsolve((A+diags(D)).tocsc(),b); I_=sum(G*(1-v[i]) for i in s); return round(1/I_,2)
P=[('BAT_A',['J2.1'],['R33.1']),('BAT_P',['R33.2'],['Q4.3','Q5.3']),('VBAT',['Q4.2','Q5.2'],['Q1.3']),('SYS_RAW',['Q1.2'],['Q11.2']),('SYS',['Q11.3'],['L1.1']),('+5V',['U4.6'],['U6.9','U6.10']),('BAT_B',['J8.1'],['R34.1'])]
q=[res(*p) for p in P]; print(sys.argv[1],q,'battery side',round(sum(q[:5])+q[6],1),'total',round(sum(q),1))
