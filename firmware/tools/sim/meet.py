r=[list(map(float,l.split())) for l in open('meet.txt')]
for g in (0,1):
  for k,n in ((2,'join'),(3,'request'),(4,'accept')):
    v=sorted(x[k] for x in r if x[1]==g);N=len(v);print('gps' if g else 'none',n,[v[int(N*q)] for q in (.5,.9,.99,.999)],v[-1])
