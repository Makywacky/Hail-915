#!/usr/bin/env python3
"""Turns an OpenStreetMap extract into map tiles for the messenger's SD card.

  pip install osmium cairocffi pillow
  python3 make_map.py ontario.osm.pbf --box 43.55,-79.70,43.80,-79.20 --zoom 10-15 --out /path/to/SDCARD

Get extracts from https://download.geofabrik.de. Map data (c) OpenStreetMap contributors, ODbL.
Each tile is 256 x 256 with 256 colours: /maps/<zoom>/<x>/<y>.til, 66,048 bytes.
"""
import argparse,math,os,struct,sys,osmium,cairocffi as cairo
from PIL import Image
ROAD={'motorway':(9,0xE9824F,5),'trunk':(9,0xEE9A5E,5),'primary':(10,0xF3B96B,4),'secondary':(11,0xF7D98C,3.4),'tertiary':(12,0xFFFFFF,3),'unclassified':(13,0xFFFFFF,2.4),'residential':(13,0xFFFFFF,2.4),'living_street':(14,0xFFFFFF,2),'service':(15,0xFFFFFF,1.4),'pedestrian':(14,0xF4EFE6,2),'track':(13,0xB79B6C,1),'path':(13,0xA98D62,.8),'footway':(15,0xC9A98C,.8),'cycleway':(14,0x8FA7C9,.9),'bridleway':(14,0xA98D62,.8)}
AREA=[('water',10,0x9CC8E6),('wood',10,0xBBD6A5),('park',11,0xCBE3B4),('built',10,0xE0DBD0),('building',15,0xD2CBBD)]
LAND=0xEFECE4; PLACE={'city':(8,19),'town':(10,16),'suburb':(12,13),'village':(12,13),'neighbourhood':(14,12),'hamlet':(13,12)}
rgb=lambda c:((c>>16)/255,(c>>8&255)/255,(c&255)/255)
def xy(lon,lat): s=math.sin(math.radians(max(-85.05,min(85.05,lat)))); return lon/360+.5,.5-math.log((1+s)/(1-s))/(4*math.pi)
class Read(osmium.SimpleHandler):
    def __init__(s,box): super().__init__(); s.a={k:[] for k,_,_ in AREA}; s.r=[]; s.p=[]; s.w=[]; s.rail=[]; x0,y1=xy(box[1],box[0]); x1,y0=xy(box[3],box[2]); s.box=(x0,y0,x1,y1)
    def keep(s,p,to,extra):
        if len(p)<2: return
        X=[q[0] for q in p]; Y=[q[1] for q in p]; b=(min(X),min(Y),max(X),max(Y))
        if b[0]<s.box[2] and b[2]>s.box[0] and b[1]<s.box[3] and b[3]>s.box[1]: to.append((b,p,*extra))
    def node(s,n):
        if n.tags.get('place') in PLACE and 'name' in n.tags and n.location.valid(): s.p.append((*xy(n.location.lon,n.location.lat),n.tags['place'],n.tags['name']))
    def way(s,w):
        t=w.tags; h=(t.get('highway') or '').replace('_link','')
        if h=='steps': h='footway'
        pts=lambda:[xy(n.lon,n.lat) for n in w.nodes if n.location.valid()]
        if h in ROAD and t.get('area')!='yes': s.keep(pts(),s.r,(h,t.get('name','')))
        elif t.get('railway') in('rail','light_rail','tram'): s.keep(pts(),s.rail,())
        elif t.get('waterway') in('river','canal','stream'): s.keep(pts(),s.w,(t['waterway'],))
    def area(s,a):
        t=a.tags; n,l,u=t.get('natural'),t.get('leisure'),t.get('landuse')
        k='water' if n=='water' or u in('reservoir','basin') or t.get('waterway')=='riverbank' else 'wood' if n in('wood','scrub') or u=='forest' else 'park' if l in('park','garden','golf_course','nature_reserve','pitch') or u in('grass','meadow','recreation_ground','cemetery') else 'building' if 'building' in t else 'built' if u in('residential','industrial','commercial','retail') else None
        if not k: return
        for o in a.outer_rings():
            R=[[xy(q.lon,q.lat) for q in o]]+[[xy(q.lon,q.lat) for q in i] for i in a.inner_rings(o)]; X=[q[0] for q in R[0]]; Y=[q[1] for q in R[0]]; b=(min(X),min(Y),max(X),max(Y))
            if b[0]<s.box[2] and b[2]>s.box[0] and b[1]<s.box[3] and b[3]>s.box[1]: s.a[k].append((b,R))
def index(items,z):                                                          # which item touches which tile
    d={}; n=1<<z; m=.12
    for i,it in enumerate(items):
        b=it[0]
        for tx in range(int(b[0]*n-m),int(b[2]*n+m)+1):
            for ty in range(int(b[1]*n-m),int(b[3]*n+m)+1): d.setdefault((tx,ty),[]).append(it)
    return d
def main():
    thin=lambda h:.55 if z==ROAD[h][0]==13 else 1
    p=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter); p.add_argument('osm'); p.add_argument('--box',required=True,help='south,west,north,east'); p.add_argument('--zoom',default='10-15'); p.add_argument('--out',default='.'); p.add_argument('--png',action='store_true',help='also write .png files to look at'); a=p.parse_args()
    box=list(map(float,a.box.split(','))); z0,z1=map(int,a.zoom.split('-'))
    if not(len(box)==4 and box[0]<box[2] and box[1]<box[3]): sys.exit('--box must be south,west,north,east')
    print('reading',a.osm); R=Read(box); R.apply_file(a.osm,locations=True); print(len(R.r),'roads,',sum(map(len,R.a.values())),'areas,',len(R.p),'places'); count=0
    for z in range(z0,z1+1):
        n=1<<z; x0,y1=xy(box[1],box[0]); x1,y0=xy(box[3],box[2]); I={k:index([i for i in v if (i[0][2]-i[0][0])*n*256>1.5 or z>14],z) for k,v in R.a.items() if z>=dict((q[0],q[1]) for q in AREA)[k]}; roads=index(sorted((r for r in R.r if ROAD[r[2]][0]<=z),key=lambda r:-ROAD[r[2]][0]),z); wat=index([w for w in R.w if w[2]!='stream' or z>12],z); rail=index(R.rail,z) if z>11 else {}
        W=min(1.9,.55+(z-9)*.22)
        for tx in range(int(x0*n),int(x1*n)+1):
            for ty in range(int(y0*n),int(y1*n)+1):
                S=cairo.ImageSurface(cairo.FORMAT_RGB24,256,256); c=cairo.Context(S); c.set_source_rgb(*rgb(LAND)); c.paint(); c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_fill_rule(cairo.FILL_RULE_EVEN_ODD)
                T=lambda q:((q[0]*n-tx)*256,(q[1]*n-ty)*256)
                def path(P):
                    c.move_to(*T(P[0])); [c.line_to(*T(q)) for q in P[1:]]
                for k,_,col in (AREA[3],AREA[1],AREA[2],AREA[0],AREA[4]):
                    c.set_source_rgb(*rgb(col))
                    for b,rings in I.get(k,{}).get((tx,ty),[]): [path(q) for q in rings]; c.fill()
                c.set_source_rgb(*rgb(0x9CC8E6))
                for b,P,k in wat.get((tx,ty),[]): c.set_line_width({'river':3.4,'canal':2.2,'stream':1}[k]*W); path(P); c.stroke()
                c.set_source_rgb(*rgb(0x9A958C)); c.set_line_width(1.1)
                for b,P in rail.get((tx,ty),[]): path(P); c.stroke()
                L=roads.get((tx,ty),[])
                if z>12:
                    c.set_source_rgb(*rgb(0xC3BBAA))
                    for b,P,h,nm in L:
                        if ROAD[h][2]>1.2: c.set_line_width(ROAD[h][2]*W*thin(h)+(1 if z<14 else 1.6)); path(P); c.stroke()
                for b,P,h,nm in L: c.set_source_rgb(*rgb(ROAD[h][1])); c.set_line_width(ROAD[h][2]*W*thin(h)); path(P); c.stroke()
                def label(s,x,y,size,ang=0,bold=False):
                    c.save(); c.select_font_face('Inter',cairo.FONT_SLANT_NORMAL,cairo.FONT_WEIGHT_BOLD if bold else cairo.FONT_WEIGHT_NORMAL); c.set_font_size(size); w=c.text_extents(s)[4]; c.translate(x,y); c.rotate(ang); c.move_to(-w/2,size*.36); c.text_path(s); c.set_source_rgb(*rgb(0xFBFAF6)); c.set_line_width(3); c.stroke_preserve(); c.set_source_rgb(*rgb(0x3A3F3D)); c.fill(); c.restore()
                if z>=14:                                                       # street names on the middle of a straight enough piece
                    done=set(); used=[]
                    for b,P,h,nm in reversed(L):
                        if not nm or nm in done or ROAD[h][2]<2: continue
                        best=max(zip(P,P[1:]),key=lambda e:math.dist(*e)); (ax,ay),(bx,by)=T(best[0]),T(best[1]); c.select_font_face('Inter'); c.set_font_size(11); w=c.text_extents(nm)[4]; mx_,my_=(ax+bx)/2,(ay+by)/2; g=math.atan2(by-ay,bx-ax); g=g-math.pi if g>math.pi/2 else g+math.pi if g<-math.pi/2 else g
                        ex,ey=abs(math.cos(g))*w/2+6,abs(math.sin(g))*w/2+6
                        if math.dist((ax,ay),(bx,by))<w*.8 or not(ex<mx_<256-ex and ey<my_<256-ey) or any(abs(mx_-u)<ex+eu and abs(my_-v)<ey+ev for u,v,eu,ev in used): continue
                        used.append((mx_,my_,ex,ey)); done.add(nm); label(nm,mx_,my_,11,g)
                for px,py,k,nm in R.p:
                    if PLACE[k][0]<=z:
                        x,y=T((px,py))
                        if -130<x<386 and -20<y<276: label(nm,x,y,PLACE[k][1],bold=True)
                im=Image.frombuffer('RGB',(256,256),bytes(S.get_data()),'raw','BGRX',S.get_stride(),1); q=im.quantize(256,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE); pal=(q.getpalette()+[0]*768)[:768]
                d=os.path.join(a.out,'maps',str(z),str(tx)); os.makedirs(d,exist_ok=True)
                with open(os.path.join(d,f'{ty}.til'),'wb') as f: f.write(b''.join(struct.pack('<H',(pal[i]>>3)<<11|(pal[i+1]>>2)<<5|pal[i+2]>>3) for i in range(0,768,3))+q.tobytes())
                if a.png: im.save(os.path.join(d,f'{ty}.png'))
                count+=1
        print('zoom',z,'done,',count,'tiles,',count*66048//1024//1024,'MB')
main()
