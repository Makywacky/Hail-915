"""Copies the parts of Codec2 and Opus that the Hail needs into hail915/src, so the Arduino IDE can build them without settings.
Usage: python get_codecs.py <codec2 folder> <opus folder>     Changes: all files in one folder, only the 1300 bit/s mode of Codec2, Opus with whole numbers only."""
import os, re, shutil, subprocess, sys, glob, tempfile
c2, op = map(os.path.abspath, sys.argv[1:3]); out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'hail915', 'src')
def fresh(n): d = os.path.join(out, n); shutil.rmtree(d, ignore_errors=True); os.makedirs(d); return d
def flat(s, have): return re.sub(r'(#\s*include\s+)["<]([^">]+)[">]', lambda m: m[1] + '"' + os.path.basename(m[2]) + '"' if os.path.basename(m[2]) in have else m[0], s)

d = fresh('codec2'); s = c2 + '/src/'
names = 'codec2.c nlp.c sine.c quantise.c lpc.c lsp.c phase.c interp.c pack.c declick.c codec2_fft.c kiss_fft.c kiss_fftr.c newamp1.c mbest.c'.split() + [os.path.basename(h) for h in 'codec2.h codec2_comp.h codec2_fft.h codec2_internal.h comp_prim.h debug_alloc.h defines.h declick.h dump.h interp.h kiss_fft.h kiss_fftr.h lpc.h lsp.h machdep.h mbest.h newamp1.h nlp.h os.h phase.h quantise.h sine.h bpf.h bpfb.h _kiss_fft_guts.h'.split()]
names = [n for n in names if os.path.exists(s + n)]
for n in names:
    t = open(s + n).read()
    if n == 'codec2.h': t = re.sub(r'#include <codec2/version.h>\n', '#define GIT_HASH "hail"\n', t); t = t.replace('#define CODEC2_MODE_EN_DEFAULT 1', '#define CODEC2_MODE_EN_DEFAULT 0   // Hail: only one mode\n#define CODEC2_MODE_1300_EN 1')
    open(f'{d}/{n}', 'w').write(flat(t, names))
with tempfile.TemporaryDirectory() as w:
    subprocess.run(['cc', '-w', '-o', w + '/gen', s + 'generate_codebook.c', '-lm'], check=True); B = s + 'codebook/'
    for f, cb, l in [('codebook', 'lsp_cb', [f'lsp{i}.txt' for i in range(1, 11)]), ('codebookge', 'ge_cb', ['gecb.txt'])]:
        open(f'{d}/{f}.c', 'w').write(flat(subprocess.run([w + '/gen', cb] + [B + x for x in l], check=True, capture_output=True, text=True).stdout.replace(B, ''), names))
shutil.copy(c2 + '/COPYING', d + '/COPYING'); open(d + '/README.md', 'w').write('Part of Codec2 (https://github.com/drowe67/codec2), LGPL 2.1, see COPYING. Copied and trimmed by `tools/get_codecs.py`: only the 1300 bit/s mode.\n')

d = fresh('opus'); src = []
for mk, keep in [('celt_sources.mk', ['CELT_SOURCES']), ('silk_sources.mk', ['SILK_SOURCES', 'SILK_SOURCES_FIXED']), ('opus_sources.mk', ['OPUS_SOURCES'])]:
    for k in keep: src += re.search(r'^' + k + r'\s*=\s*((?:.*\\\n)*.*)', open(f'{op}/{mk}').read(), re.M)[1].replace('\\', ' ').split()
src = [x for x in src if not re.search('multistream|projection|mapping_matrix', x)]
heads = [h for g in ('include', 'celt', 'silk', 'silk/fixed', 'src') for h in glob.glob(f'{op}/{g}/*.h')]
have = [os.path.basename(x) for x in src + heads]; dup = {x for x in have if have.count(x) > 1}
if dup: print('same name twice:', dup)
for f in [op + '/' + x for x in src] + heads:
    t = open(f, encoding='utf-8', errors='replace').read(); t = re.sub(r'#\s*ifdef HAVE_CONFIG_H\s*\n#\s*include "config.h"\s*\n#\s*endif', '#include "config.h"', t); t = flat(t, have)
    if f.endswith('.c') and '#include "config.h"' not in t: t = '#include "config.h"\n' + t
    open(f'{d}/{os.path.basename(f)}', 'w').write(t)
open(d + '/config.h', 'w').write('// Hail: Opus with whole numbers only\n#pragma once\n#define OPUS_BUILD 1\n#define FIXED_POINT 1\n#define DISABLE_FLOAT_API 1\n#define VAR_ARRAYS 1\n#define HAVE_STDINT_H 1\n#define HAVE_LRINTF 1\n#define HAVE_LRINT 1\n#define PACKAGE_VERSION "hail"\n')
shutil.copy(op + '/COPYING', d + '/COPYING'); open(d + '/README.md', 'w').write('Part of Opus (https://opus-codec.org), BSD licence, see COPYING. Copied into one folder by `tools/get_codecs.py`.\n')
