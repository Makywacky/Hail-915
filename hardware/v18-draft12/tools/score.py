import re,sys,glob,pcbnew
for f in sorted(glob.glob(sys.argv[1]+'.log')):
    t=open(f).read(); d=f[:-4]
    g=lambda p:(re.findall(p,t) or ['?'])[-1]
    try:
        b=pcbnew.LoadBoard(d+'/hail-915-v18.kicad_pcb'); L={}
        for q in b.GetTracks():
            if q.GetClass()!='PCB_VIA': L[q.GetNetname()]=L.get(q.GetNetname(),0)+q.GetLength()/1e6
        cv={}
        for r in('U2','U3'):
            c=b.FindFootprintByReference(r).GetPosition(); cv[r]=sum(1 for q in b.GetTracks() if q.GetClass()=='PCB_VIA' and q.GetNetname()=='GND' and (q.GetPosition()-c).EuclideanNorm()<6e6)
        gp=[0,0,0]
        for q in b.GetTracks():
            if q.GetClass()!='PCB_VIA':
                A,B=q.GetStart(),q.GetEnd(); k=[0,31,2].index(q.GetLayer()) if q.GetLayer() in(0,31,2) else 1; gp[k]+=q.GetLength()/1e6*sum(100<(A.x+(B.x-A.x)*t/20)/1e6<111.2 and 57<(A.y+(B.y-A.y)*t/20)/1e6<72.2 for t in range(21))/21
        gp=[round(v) for v in gp]
        print(d,'gpsTracks',gp,'fails',g(r'fails (\d+)'),'path',g(r'sum ([\d.]+)'),'cool',g(r'cooling vias (\d+)'),cv,'SCK %.0f MOSI %.0f 5V %.0f'%(L.get('LCD_SCK',0),L.get('LCD_MOSI',0),L.get('+5V',0)),'len',g(r'len ([\d.]+)'),re.findall(r"\{'[^}]*\}",t)[-1:],g(r'Found (\d+) unconnected'))
    except Exception as e: print(d,'broken',e)
