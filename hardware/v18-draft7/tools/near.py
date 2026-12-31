import pcbnew,sys
# distance of each capacitor to the pin it serves, mm
for d in sys.argv[1:]:
    b=pcbnew.LoadBoard(d+'/hail-915-v18.kicad_pcb');m=1e6
    P=lambda r,n:[p.GetPosition() for p in b.FindFootprintByReference(r).Pads() if p.GetNumber()==n][0]
    o=[]
    for q in 'C9.1 U4.6;C8.1 U4.3;L1.2 U4.5;C10.1 U4.6;C12.1 U6.10;C14.1 U6.10;C4.1 U3.1;C5.1 U3.5;C15.1 U1.2;C16.1 U1.3;C30.1 U7.1;C31.1 U7.4;C32.1 U7.3;C33.1 U7.2;C34.1 U7.5;C21.1 J9.4;C22.1 J9.4;C27.1 U9.2;C19.1 U5.6;C2.1 U2.5;C1.1 U2.4;R7.2 U4.1;R8.1 U4.1;C26.1 U8.5;C29.1 J4.7;C17.1 J4.7;D5.1 J1.A7;D4.1 J1.A4;R1.1 U2.2'.split(';'):
        a,c=[P(*x.split('.')) for x in q.split()]; o.append((round((abs(a.x-c.x)+abs(a.y-c.y))/m,1),q))
    rf=[t for t in b.GetTracks() if t.GetNetname()=='RF_ANT']
    print(d,'RF',round(sum(t.GetLength() for t in rf)/m,1),'mm',sum(t.GetClass()=='PCB_VIA' for t in rf),'vias; far:',[x for x in sorted(o)[::-1] if x[0]>4.5],'boost',[x[0] for x in o[:4]])
    u,v=b.FindFootprintByReference('U2').GetPosition(),b.FindFootprintByReference('U3').GetPosition(); print('  U2-U3',round(((u.x-v.x)**2+(u.y-v.y)**2)**.5/m,1))
