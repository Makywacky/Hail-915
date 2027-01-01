import re,uuid,subprocess,sys
from design import *
SY='/usr/share/kicad/symbols/'
def block(s,i):
    d=0;q=False;j=i
    while True:
        ch=s[j]
        if ch=='\\' and q: j+=2; continue
        if ch=='"': q=not q
        elif not q:
            if ch=='(':d+=1
            elif ch==')':
                d-=1
                if d==0:return s[i:j+1]
        j+=1
def getsym(lib,name):
    if lib=='Local': return local(name)
    s=open(SY+lib+'.kicad_sym').read(); b=block(s,s.index(f'(symbol "{name}"'))
    m=re.search(r'\(extends "([^"]+)"\)',b)
    if m:
        p=m.group(1); b=block(s,s.index(f'(symbol "{p}"')).replace(f'(symbol "{p}',f'(symbol "{name}')
    return b
def local(name):
    L={'E32-900M30S':([(21,'NRST','input'),(20,'DIO0','bidirectional'),(19,'DIO1','bidirectional'),(8,'DIO2','bidirectional'),(14,'DIO3','bidirectional'),(15,'DIO4','bidirectional'),(16,'DIO5','bidirectional'),(24,'SCK','input'),(22,'MISO','output'),(23,'MOSI','input'),(25,'NSS','input'),(7,'TXEN','input'),(6,'RXEN','input'),(13,'NC','no_connect')],[(27,'ANT','passive'),(9,'VCC','power_in'),(10,'VCC','passive'),(1,'GND','power_in')]+[(k,'GND','passive') for k in(2,3,4,5,11,12,17,18,26,28)]),
       'NS4168':([(1,'CTRL','input'),(2,'LRCLK','input'),(3,'BCLK','input'),(4,'SDATA','input')],[(6,'VDD','power_in'),(8,'VOP','output'),(5,'VON','output'),(7,'GND','power_in'),(9,'EP','passive')]),
       'SY6280':([(5,'IN','power_in'),(4,'EN','input'),(3,'ISET','passive')],[(1,'OUT','power_out'),(2,'GND','power_in')]),
       'MAX17048':([(2,'CELL','passive'),(3,'VDD','power_in'),(7,'SCL','input'),(8,'SDA','bidirectional'),(5,'~{ALRT}','open_collector')],[(6,'QSTRT','input'),(1,'CTG','passive'),(4,'GND','power_in'),(9,'EP','passive')]),
       'TP4056':([(4,'VCC','power_in'),(8,'CE','input'),(2,'PROG','passive'),(1,'TEMP','input'),(3,'GND','power_in')],[(5,'BAT','passive'),(7,'~{CHRG}','open_collector'),(6,'~{STDBY}','open_collector'),(9,'EP','passive')]),
       'QMC5883P':([(1,'SCL','input'),(16,'SDA','bidirectional'),(10,'C1','passive')]+[(i,'NC','no_connect') for i in(3,4,5,6,7)],[(2,'VDD','power_in'),(9,'GND','power_in'),(11,'GND','passive')]+[(i,'NC','no_connect') for i in(8,12,13,14,15)]),
       'MMC5983MA':([(1,'SCL','input'),(16,'SDA','bidirectional'),(4,'CS','input'),(10,'CAP','passive'),(5,'SDO','output'),(15,'INT','output')]+[(i,'NC','no_connect') for i in(3,6,7,8)],[(2,'VDD','power_in'),(13,'VDDIO','power_in'),(9,'GND','power_in'),(11,'GND','passive')]+[(i,'NC','no_connect') for i in(12,14)]),
       'NS2009':([(2,'XP','passive'),(3,'YP','passive'),(4,'XN','passive'),(5,'YN','passive'),(8,'A0','input')],[(1,'VDD','power_in'),(9,'SDA','bidirectional'),(10,'SCL','input'),(7,'~{PENIRQ}','output'),(6,'GND','power_in')]),
       'LSM6DS3TR':([(13,'SCL','input'),(14,'SDA','bidirectional'),(1,'SA0','input'),(2,'SDx','passive'),(3,'SCx','passive'),(12,'CS','input'),(4,'INT1','output'),(9,'INT2','output')],[(8,'VDD','power_in'),(5,'VDDIO','power_in'),(6,'GND','power_in'),(7,'GND','passive'),(10,'NC','no_connect'),(11,'NC','no_connect')]),
       'MAX-M10S':([(11,'RF_IN','input'),(8,'VCC','power_in'),(7,'V_IO','power_in'),(6,'V_BCKP','power_in'),(15,'VIO_SEL','input'),(3,'RXD','input'),(5,'EXTINT','input'),(9,'~{RESET}','input'),(18,'~{SAFEBOOT}','input')],[(2,'TXD','output'),(16,'SDA','bidirectional'),(17,'SCL','input'),(4,'TIMEPULSE','output'),(13,'LNA_EN','output'),(14,'VCC_RF','power_out'),(1,'GND','power_in'),(10,'GND','passive'),(12,'GND','passive')]),
       'GPS_PATCH':([(1,'FEED','passive')],[]),
       'T3902':([(4,'CLK','input'),(1,'DATA','output'),(2,'SELECT','input')],[(5,'VDD','power_in'),(3,'GND','power_in')]),
       'SPRING':([(1,'PIN','passive')],[]),
       'SSP61CC3002':([(3,'VIN','power_in'),(2,'VSS','power_in')],[(1,'OUT','output')]),
       'BD4934G':([(2,'VDD','power_in'),(3,'GND','power_in')],[(1,'OUT','output'),(4,'NC','no_connect'),(5,'NC','no_connect')]),
       'ESD2':([(1,'IO1','passive'),(2,'IO2','passive')],[(3,'GND','passive')]),
       'TPS61023':([(3,'VIN','power_in'),(2,'EN','input'),(4,'GND','power_in')],[(5,'SW','passive'),(6,'VOUT','power_out'),(1,'FB','input')])}[name]
    n=max(map(len,L)); h=n*2.54/2+1.27
    h=round(h/2.54)*2.54+1.27; top=h-2.54 if False else (n//2)*2.54
    ef='(effects (font (size 1.27 1.27)))'
    o=f'(symbol "{name}" (in_bom yes) (on_board yes) (property "Reference" "U" (at 0 {top+5} 0) {ef}) (property "Value" "{name}" (at 0 {top+3.5} 0) {ef}) (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide)) (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))'
    o+=f'(symbol "{name}_0_1" (rectangle (start -10.16 {top+2.54}) (end 10.16 {top-n*2.54}) (stroke (width 0.254) (type default)) (fill (type background))))(symbol "{name}_1_1"'
    for side,x,a in((L[0],-12.7,0),(L[1],12.7,180)):
        for i,(num,nm,t) in enumerate(side): o+=f'(pin {t} line (at {x} {top-i*2.54:.2f} {a}) (length 2.54) (name "{nm}" {ef}) (number "{num}" {ef}))'
    return o+'))'
def pins(b):
    out=[]
    for m in re.finditer(r'\(pin \w+ \w+',b):
        k=block(b,m.start())
        # skip DeMorgan alternates
        x,y,a=map(float,re.search(r'\(at (\S+) (\S+)(?: (\S+))?\)',k).groups(default=0))
        out.append((re.search(r'\(number "([^"]*)"',k).group(1),x,y,int(a)))
    return out
U=lambda:str(uuid.uuid4())
ROOT=U()
libs={};body=[];g=1.27
groups={}
for ref,p in P.items(): groups.setdefault(p[6],[]).append(ref)
def snap(v): return round(round(v/2.54)*2.54,2)
PW,PH=594,420
# columns of groups
boxes={'USB-C PORT':(20,20,260),'BATTERY + CHARGER':(20,160,260),'3.3 V':(20,335,260),'BATTERY CUT-OFF':(300,340,260),'5 V (TRANSMIT)':(20,420,260),'RADIO':(300,20,260),'ESP32-S3':(300,100,260),'SOUND':(300,240,260),'SCREEN':(300,440,260),'BUTTONS':(580,20,240),'GPS':(580,100,240),'MAP CARD':(580,270,240),'TEST PADS':(580,190,240),'FLASHLIGHT':(580,380,240),'MOTION':(580,455,240)}
flat={}
for grp,refs in groups.items():
    bx,by,bw=boxes[grp]
    body.append(f'(text "{grp}" (at {bx} {by} 0) (effects (font (size 3.5 3.5) bold) (justify left bottom)) (uuid {U()}))')
    x=bx;y=by+8;rowh=0
    for ref in sorted(refs,key=lambda q:-len(P[q][4])):
        lib,sym,val,fp,nets,_,_=P[ref]
        b=getsym(lib,sym); lid=f'{lib}:{sym}'
        libs[lid]=b.replace(f'(symbol "{sym}"',f'(symbol "{lid}"',1)
        ps=pins(b); xs=[q[1] for q in ps]; ys=[q[2] for q in ps]
        hor=any(q[3] in(0,180) for q in ps); ver=any(q[3] in(90,270) for q in ps)
        ml=26 if any(q[3]==0 for q in ps) else 9; mr=26 if any(q[3]==180 for q in ps) else 20 if lib=='Transistor_FET' else 12
        mt=20 if any(q[3]==270 for q in ps) else 9; mb=20 if any(q[3]==90 for q in ps) else 5
        w=max(xs)-min(xs)+ml+mr; h=max(ys)-min(ys)+mt+mb
        if x+w>bx+bw: x=bx;y+=rowh;rowh=0
        ox=snap(x+ml-min(xs)); oy=snap(y+mt+max(ys)); x+=w; rowh=max(rowh,h)
        ef='(effects (font (size 1.27 1.27))%s)'
        two=len(ps)<=2 and ver
        rx,ry,vx,vy=(ox+3,oy-1.3,ox+3,oy+1.3) if two else (ox+min(xs)+2.54 if hor else ox,oy-max(ys)-(6.5 if hor else 3),ox+min(xs)+2.54 if hor else ox,oy-max(ys)-(4.5 if hor else 1))
        if lib=='Transistor_FET': rx,ry,vx,vy=ox+5.5,oy-1.3,ox+5.5,oy+1.3
        if two or hor or lib=='Transistor_FET': j=' (justify left)'
        else: j=''
        s=f'(symbol (lib_id "{lid}") (at {ox} {oy} 0) (unit 1) (in_bom yes) (on_board yes) (dnp no) (uuid {U()}) (property "Reference" "{ref}" (at {rx:.2f} {ry:.2f} 0) {ef%j}) (property "Value" "{val}" (at {vx:.2f} {vy:.2f} 0) {ef%j}) (property "Footprint" "{fp}" (at {ox} {oy} 0) (effects (font (size 1.27 1.27)) hide)) (property "Datasheet" "" (at {ox} {oy} 0) (effects (font (size 1.27 1.27)) hide))'
        s+=''.join(f'(pin "{n}" (uuid {U()}))' for n in dict.fromkeys(q[0] for q in ps))
        s+=f'(instances (project "hail-915-v18" (path "/{ROOT}" (reference "{ref}") (unit 1)))))'
        body.append(s); done={}
        for num,px,py,a in ps:
            assert num in nets,(ref,num,'not assigned')
            net=nets[num]; X,Y=round(ox+px,2),round(oy-py,2)
            if (X,Y) in done: assert done[X,Y]==net,(ref,num); continue
            done[X,Y]=net
            if net is None: body.append(f'(no_connect (at {X} {Y}) (uuid {U()}))'); continue
            la,ju={0:(180,'right'),180:(0,'left'),90:(270,'right'),270:(90,'left')}[a]
            body.append(f'(global_label "{net}" (shape passive) (at {X} {Y} {la}) (effects (font (size 1.27 1.27)) (justify {ju})) (uuid {U()}))')
        extra=set(nets)-{q[0] for q in ps}
        assert not extra,(ref,'extra pins',extra,[q[0] for q in ps])
    print(grp,'ends y',y+rowh)
open('hail-915-v18.kicad_sch','w').write(f'(kicad_sch (version 20230121) (generator eeschema) (uuid {ROOT}) (paper "A0") (title_block (title "Hail 915 mainboard") (rev "v18 draft 16") (date "2026-12-31")) (lib_symbols {" ".join(libs.values())}) {" ".join(body)} (sheet_instances (path "/" (page "1"))))')
