import pcbnew,sys,math
b=pcbnew.LoadBoard(sys.argv[1]);m=1e6
h=[(t.GetPosition(),t.GetDrillValue()/2,t.GetNetname(),'via') for t in b.GetTracks() if t.GetClass()=='PCB_VIA']+[(p.GetPosition(),p.GetDrillSize().x/2,p.GetNetname(),f.GetReference()+'.'+p.GetNumber()) for f in b.GetFootprints() for p in f.Pads() if p.GetDrillSize().x]
for i,a in enumerate(h):
    for c in h[:i]:
        d=(math.hypot(a[0].x-c[0].x,a[0].y-c[0].y)-a[1]-c[1])/m
        if d<.25: print(round(d,3),a[2:],c[2:],a[0].x/m-50,a[0].y/m-20,c[0].x/m-50,c[0].y/m-20)
