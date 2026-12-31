import sys; from PIL import Image,ImageDraw; from geo import *
S=14; im=Image.new('RGB',(62*S,109*S),'white'); d=ImageDraw.Draw(im); d.polygon([(a*S,b*S) for a,b in OUT],outline='black')
for b in BLOCK: d.rectangle([v*S for v in b],fill='#ddd')
d.rectangle([v*S for v in LOW],outline='green')
L=open('place.in').read().split('\n'); pos={l.split()[0]:list(map(float,l.split()[1:])) for l in open(sys.argv[1])}
n=int(L[0])
for l in L[1:n+1]:
    q=l.split(); b=list(map(float,q[1:5])); x,y,a=pos[q[0]]
    R={0:lambda x,y:(x,y),90:lambda x,y:(y,-x),180:lambda x,y:(-x,-y),270:lambda x,y:(-y,x)}[int(a)]
    p,r=R(b[0],b[1]),R(b[2],b[3]); X=sorted((x+p[0],x+r[0])); Y=sorted((y+p[1],y+r[1]))
    d.rectangle([X[0]*S,Y[0]*S,X[1]*S,Y[1]*S],outline='red' if q[0] in TALL else 'blue'); d.text((X[0]*S+2,Y[0]*S+2),q[0],fill='black')
im.crop((0,50*S,62*S,109*S)).save('/tmp/z/pl.png')
