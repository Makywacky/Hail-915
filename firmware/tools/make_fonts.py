# Turns four typefaces (all SIL Open Font License 1.1) into small 4-bit bitmaps for the screen.
# python make_fonts.py FOLDER ../hail915/src/core/typefaces.h, FOLDER as below. Inter comes from the Debian package fonts-inter, the others from github.com/google/fonts
import freetype,sys
D,OUT=sys.argv[1]+'/',sys.argv[2]; I='/usr/share/fonts/opentype/inter/Inter-'
CH=list(range(32,127))+list(range(160,256))
# name, about, regular and semibold as (file, weight axis or None), enlarged so that the small letters are as tall as Inter's
FAM=(('Modern','Inter',(I+'Regular.otf',None),(I+'SemiBold.otf',None),1),
     ('Rounded','Nunito',(D+'Nunito%5Bwght%5D.ttf',500),(D+'Nunito%5Bwght%5D.ttf',750),1.09),
     ('Easy reading','Atkinson Hyperlegible',(D+'AtkinsonHyperlegible-Regular.ttf',None),(D+'AtkinsonHyperlegible-Bold.ttf',None),1.08),
     ('Bookish','Zilla Slab',(D+'ZillaSlab-Medium.ttf',None),(D+'ZillaSlab-Bold.ttf',None),1.13))
out=['// Made by tools/make_fonts.py from '+', '.join(f[1] for f in FAM)+' (all SIL Open Font License 1.1)','#pragma once','#include "fonts.h"']; total=0
def make(name,file,px,grow,chars):
    global total; F=freetype.Face(file[0]); 
    if file[1]: F.set_var_design_coords([file[1]])
    F.set_char_size(int(px*grow*64),0,72,72); bits=[]; G=[]
    for c in chars:
        F.load_char(chr(c),freetype.FT_LOAD_RENDER); b=F.glyph.bitmap; at=len(bits); px4=[v>>4 for r in range(b.rows) for v in b.buffer[r*b.pitch:r*b.pitch+b.width]]
        px4+=[0]*(len(px4)&1); bits+=[px4[i]<<4|px4[i+1] for i in range(0,len(px4),2)]; G.append((at,b.width,b.rows,F.glyph.bitmap_left,F.glyph.bitmap_top,round(F.glyph.advance.x/64)))
    out.append(f'static const uint8_t {name}_b[]={{{",".join(map(str,bits))}}};'); out.append(f'static const Glyph {name}_g[]={{{",".join("{%d,%d,%d,%d,%d,%d}"%g for g in G)}}};'); total+=len(bits)+8*len(G)
    return f'{{{name}_b,{name}_g,{round(px*1.3)},{round(px*.98)},{px}}}'
fams=[]
for n,(name,about,reg,bold,grow) in enumerate(FAM):
    r=[make(f'T{n}r{p}',(I+'Medium.otf',None) if n==0 and p==13 else reg,p,grow,CH) for p in (13,16,19,23)]; b=[make(f'T{n}b{p}',bold,p,grow,CH) for p in (13,16,19,23,28,34)]
    fams.append(f'{{"{name}",{{{",".join(r)}}},{{{",".join(b)}}}}}')
out.append(f'const Family FAMILIES[{len(FAM)}]={{{",".join(fams)}}};')
open(OUT,'w').write('\n'.join(out)+'\n'); print(total,'bytes')
