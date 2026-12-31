import pcbnew,json
from design import P
from geo import *
m=1e6
def load(fp):
    l,n=fp.split(':'); return pcbnew.FootprintLoad('Local.pretty' if l=='Local' else f'/usr/share/kicad/footprints/{l}.pretty',n)
def cy(f):
    b=None
    for g in list(f.GraphicalItems()):
        if g.GetLayer()==pcbnew.F_CrtYd:
            q=g.GetBoundingBox(); v=[q.GetX()/m,q.GetY()/m,q.GetRight()/m,q.GetBottom()/m]
            b=v if b is None else [min(b[0],v[0]),min(b[1],v[1]),max(b[2],v[2]),max(b[3],v[3])]
    return b
if __name__=='__main__':
    nets={}; 
    with open('place.in','w') as o:
        o.write(f'{len(P)}\n')
        for r,p in P.items():
            f=load(p[3]); b=cy(f)
            if r=='U1': b=[-9.6,-12.9,9.6,13.1]
            if r=='U6': b=[-13.0,-20.3,13.0,19.25]
            fx=FIX.get(r)
            if not fx and r not in('U4','C8','C9','L1'): b=[b[0]-.15,b[1]-.15,b[2]+.15,b[3]+.15]
            o.write(f"{r} {' '.join(f'{v:.3f}' for v in b)} {1 if fx else 0} {' '.join(map(str,fx or (0,0,0)))}")
            pins={}
            for q in f.Pads():
                n=p[4].get(q.GetNumber())
                if n and n!='GND': pins.setdefault((q.GetNumber(),n),q.GetPosition())
            o.write(f' {len(pins)}')
            for (k,n),q in pins.items(): o.write(f' {k} {nets.setdefault(n,len(nets))} {q.x/m:.3f} {q.y/m:.3f}')
            o.write('\n')
        o.write(f'{len(nets)}\n'); W={'VBAT':4,'BAT_A':4,'BAT_B':4,'BAT_P':4,'SYS':4,'SYS_RAW':4,'+5V':4,'VBUS':2,'SW5':20,'RF_ANT':4,'SCK_R':8,'MOSI_R':6,'3V3P':.4,'+3V3':.8,'SPK_P':2,'SPK_N':2,'USB_DP':2,'USB_DN':2,'LCD_SCK':1.5,'FB5':4,'BAT_SENSE':1,'LED_K':2,'LED_AN':2}
        for n in nets: o.write(f'{n} {W.get(n,1)}\n')
        prs='''R37 U1.26 2;R38 U1.25 2;C4 U3.1 4;D1 Q1.2 5;D1 J1.A4 1;U3 Q11.3 1;Q1 Q4.2 4;Q4 J2.1 3;Q5 Q4.3 5;R33 J2.1 4;R35 J8.1 3;R34 J8.1 4;R36 J2.1 3;R32 Q4.1 1;Q11 Q1.2 4;L1 Q11.3 3;C5 U3.5 4;C15 U1.2 4;C16 U1.3 3;C17 J4.7 3;C29 J4.7 5;R26 J4.33 3;C21 J9.4 5;C22 J9.4 3;C26 U8.5 5;C19 U5.6 5;C20 U5.6 5;C12 U6.9 6;C13 U6.9 5;C14 U6.9 9;U2 Q4.2 2;C30 U7.1 8;C31 U7.4 4;C32 U7.3 4;C33 U7.2 4;C34 U7.5 4;C10 U4.6 6;C11 U4.6 5;C1 U2.4 4;C2 U2.5 4;R1 U2.2 4;C27 U9.3 3;C23 U1.7 3;D4 J1.A4 6;D5 J1.A6 8;D3 J5.2 3;R20 J1.A5 4;R21 J1.B5 4;C9 U4.6 40;C8 U4.3 30;C18 J4.15 1;D2 U4.6 4;C7 Q2.3 3;C3 Q1.2 3;R7 U4.1 10;R8 U4.1 12;R9 U4.2 3;R6 Q2.1 1;R3 U1.7 1;R4 U1.7 1;L1 U4.5 25;C6 Q2.1 2;D9 Q1.2 3'''.split(';')
        o.write(f'{len(prs)}\n'+'\n'.join(q.replace('.',' ',1) if 0 else ' '.join([q.split()[0],*q.split()[1].split('.'),q.split()[2]]) for q in prs)+'\n')
        # allowed area as blocked rectangles outside the outline
        bl=BLOCK+[(-900,-900,36.4,53.6),(-900,-900,900,9.4),(51,-900,900,12.4),(61.2,-900,900,900),(-900,-900,0.8,900),(-900,108.0,900,900)]
        o.write(f'{len(bl)}\n'+'\n'.join(' '.join(map(str,b)) for b in bl)+'\n')
        o.write(' '.join(map(str,LOW))+f' {len(TALL)} '+' '.join(TALL)+'\n')
