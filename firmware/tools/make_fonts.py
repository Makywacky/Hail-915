# Turns Inter (SIL Open Font License) into small 4-bit bitmaps for the screen.
import freetype,sys
D='/usr/share/fonts/opentype/inter/'; out=['// Made by tools/make_fonts.py from Inter (SIL Open Font License 1.1)','#pragma once','#include <stdint.h>','struct Glyph{uint32_t at;uint8_t w,h;int8_t x,y;uint8_t adv;};','struct Font{const uint8_t*bits;const Glyph*g;uint8_t line,base;};']
CH=list(range(32,127))+list(range(160,256))
for name,f,px in(('F13','Inter-Medium.otf',13),('F16','Inter-Regular.otf',16),('B16','Inter-SemiBold.otf',16),('B22','Inter-SemiBold.otf',22),('B34','Inter-SemiBold.otf',34)):
    F=freetype.Face(D+f); F.set_pixel_sizes(0,px); bits=[]; G=[]
    for c in CH:
        F.load_char(chr(c),freetype.FT_LOAD_RENDER); b=F.glyph.bitmap; at=len(bits); px4=[v>>4 for r in range(b.rows) for v in b.buffer[r*b.pitch:r*b.pitch+b.width]]
        px4+=[0]*(len(px4)&1); bits+=[px4[i]<<4|px4[i+1] for i in range(0,len(px4),2)]; G.append((at,b.width,b.rows,F.glyph.bitmap_left,F.glyph.bitmap_top,round(F.glyph.advance.x/64)))
    out.append(f'static const uint8_t {name}_b[]={{{",".join(map(str,bits))}}};'); out.append(f'static const Glyph {name}_g[]={{{",".join("{%d,%d,%d,%d,%d,%d}"%g for g in G)}}};')
    out.append(f'static const Font {name}={{{name}_b,{name}_g,{round(px*1.3)},{round(px*.98)}}};')
open(sys.argv[1],'w').write('\n'.join(out)+'\n')
