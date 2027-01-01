import json,sys,numpy as np
from PIL import Image,ImageDraw
from scipy.sparse import coo_matrix,diags
from scipy.sparse.linalg import cg
O=json.load(open(sys.argv[1])); h=.25; X0,Y0=50,29; NX,NY=int(62/h),int(100/h); H=8e-6   # W/mm2K, still air inside the case
f=lambda q:[((x-X0)/h,(y-Y0)/h) for x,y in q]
im=Image.new('1',(NX,NY)); ImageDraw.Draw(im).polygon(f(O['out']),fill=1); B=np.array(im); n=B.sum(); I=-np.ones((4,NY,NX),int)
for k in range(4): I[k][B]=np.arange(n)+k*n
N=4*n; KT=[385e-3*t for t in(.035,.0152,.0152,.035)]; FR=.3e-3*.25
R=[];C=[];V=[]
def E(i,j,g): R.extend((i,j,i,j)) or C.extend((j,i,i,j)) or V.extend((-g,-g,g,g))
for k in range(4):
    im=Image.new('1',(NX,NY)); d=ImageDraw.Draw(im)
    for q in O['P'][k]:
        if len(q)>2: d.polygon(f(q),fill=1)
    for a,b_,c,e,w in O['S'][k]: d.line(f([(a,b_),(c,e)]),fill=1,width=max(1,round(w/h)))
    G=np.where(np.array(im),KT[k],0)+FR
    for A,B_,ga,gb in((I[k][:,:-1],I[k][:,1:],G[:,:-1],G[:,1:]),(I[k][:-1],I[k][1:],G[:-1],G[1:])):
        w=(A>=0)&(B_>=0); E(A[w],B_[w],2*ga[w]*gb[w]/(ga[w]+gb[w]))
for k,t in((0,.21),(1,.55),(2,.21)): E(I[k][B],I[k+1][B],np.full(n,.3e-3/t*h*h))
for x,y in O['via']:
    i,j=int((y-Y0)/h),int((x-X0)/h)
    if 0<=i<NY and 0<=j<NX and B[i,j]:
        for k,t in((0,.21),(1,.55),(2,.21)): E(I[k][i,j:j+1],I[k+1][i,j:j+1],np.array([385e-3*np.pi*.3*.02/t]))
D=np.zeros(N); D[I[0][B]]=H*h*h; D[I[3][B]]=H*h*h
A=coo_matrix((np.concatenate(V),(np.concatenate(R),np.concatenate(C))),shape=(N,N)).tocsr()+diags(D)
r={}
for name,Q in(('charging',{'U2':.75,'U3':.25}),('talking',{'U4':.45,'U3':.1})):
    p=np.zeros(N); S={}
    for u,q in Q.items():
        x,y=O['hot'][u]; s=1.2 if u!='U4' else .6; i,j=int((y-Y0)/h),int((x-X0)/h); c=int(s/h); ids=I[0][i-c:i+c+1,j-c:j+c+1].ravel(); ids=ids[ids>=0]; S[u]=ids; p[ids]+=q/len(ids)
    t,_=cg(A,p,rtol=1e-6,M=diags(1/A.diagonal())); r[name]={u:round(float(t[i].mean()),1) for u,i in S.items()}
print(sys.argv[1],r)
