import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from hail import *; clean()
K = {c: (16 + 32 * i, 324) for i, c in enumerate('qwertyuiop')}; K.update({c: (32 + 32 * i, 368) for i, c in enumerate('asdfghjkl')}); K.update({c: (64 + 32 * i, 412) for i, c in enumerate('zxcvbnm')}); K[' '] = (128, 456)
def typ(x, t):
    for c in t: x.tap(*K[c], .06)
a, b = h = [H(0, 'q.img', gps=(43.65, -79.38)), H(1, 'q.img', gps=(43.652, -79.379))]
for x in h:
    while 'Hail 915' not in open(x.log, errors='replace').read(): time.sleep(.1)
time.sleep(1.5); typ(a, 'max'); typ(b, 'sam')
for x in h: x.tap(278, 456)
time.sleep(1)
for x in h: x.tap(235, 78)          # nearby
time.sleep(20); a.tap(264, 84); time.sleep(8); b.tap(264, 84); time.sleep(9)       # add, accept
for x in h: x.tap(20, 28); x.tap(40, 456); x.tap(120, 84)
time.sleep(.5); typ(a, 'hello sam'); a.tap(278, 456); time.sleep(4); typ(b, 'hi max'); b.tap(278, 456); time.sleep(5)
a.shot('text0'); b.shot('text1'); [x.do('info') for x in h]; time.sleep(.3); print(a.note(), b.note()); [x.end() for x in h]
