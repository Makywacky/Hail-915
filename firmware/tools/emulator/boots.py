import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from hail import *; clean()
img = sys.argv[1]; Q = int(sys.argv[2]); T = float(sys.argv[3]); elf = f'/tmp/esp/out-{img}/hail915.ino.elf'; b18 = '18' in img; new = lambda i: (H(i, img + '.img', 18 if b18 else 17, b18), time.time()); t0 = time.time(); n = 0; s = [new(i) for i in range(Q)]
while time.time() - t0 < T:
    for i, (x, t) in enumerate(s):
        if 'Hail 915' in open(x.log, errors='replace').read(): n += 1; x.end(); s[i] = new(i)
        elif time.time() - t > 25: print('HANG after', n, 'starts'); print(x.text()[-300:]); x.where(elf); x.task(elf=elf); [y.end() for y, _ in s]; sys.exit(1)
    time.sleep(.1)
print(n, 'starts, all fine'); [y.end() for y, _ in s]
