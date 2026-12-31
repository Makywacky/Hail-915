import math
def st(V0,rb,P,cut=0):   # cut = ohms taken off the board's path
    ra=rb+.15-cut; rc=.085
    D=V0*V0-4*(ra+rc)*P
    if D<0: return None
    i=(V0-math.sqrt(D))/(2*(ra+rc)); return i,V0-i*ra,V0-i*(ra+rc)
PT=5.06*.65/.88+.12*3.6; PI=.12*3.6
def low(V0,rb,on,off,n,tau,cut=0):   # lowest averaged detector voltage, lowest SYS
    a,b=st(V0,rb,PT,cut),st(V0,rb,PI,cut)
    if a is None: return 0,0
    v=b[1]-.9e-6*47e3; lo=v
    for _ in range(n):
        v=a[1]-.04+(v-a[1]+.04)*math.exp(-on/tau); lo=min(lo,v); v=b[1]-.04+(v-b[1]+.04)*math.exp(-off/tau)
    return lo,a[2]
def trip(rb,on,off,n,tau,th=3.0,cut=0):
    lo,hi=3.0,4.2
    for _ in range(40):
        m=(lo+hi)/2
        if low(m,rb,on,off,n,tau,cut)[0]<th: lo=m
        else: hi=m
    return hi,low(hi,rb,on,off,n,tau,cut)[1]
use={'live talk .46 s of each s':(.46,.54,60),'long text 5.8 s':(5.8,1,1),'short 0.7 s':(.7,5,1)}
opt={'now 47k 10u':(.47,3.0,0),'C27 22u':(.47*2.0,3.0,0),'cut-off 2.8 V':(.47,2.8,0),'lower-loss parts -33 mohm':(.47,3.0,.033),'2x links/springs -50':(.47,3.0,.05)}
for rb in(.15,.25,.35):
    for u,(a,b,n) in use.items():
        print(rb,u,' | '.join('%s: %.2f V (SYS %.2f)'%(o,*trip(rb,a,b,n,t,th,c)) for o,(t,th,c) in opt.items()))
