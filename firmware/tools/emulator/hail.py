# One Hail in the emulator: H(number, image, board, three bytes per dot, gps=(lat, lon)). Orders go over sockets, see the end of hail.c
import threading,subprocess,struct,socket,os,time,shutil,re
D=os.environ.get('D','/tmp/w/qemu')+'/'; A=os.environ.get('AIR',D+'air/')
class H:
    def __init__(s,i,img,board=17,ili=False,extra=(),gps=None):
        s.i=i; s.f=f'{A}flash{i}.img'; s.log=f'{A}serial{i}.txt'; s.e=f'{A}efuse{i}.bin'; s.ofs=0
        shutil.copy(D+img,s.f)
        w=[0]*84; w[6]=0x11223300+i*0x1111; w[7]=0xAABB; w[12+4]=1|0x100<<4; w[12+5]=0; open(s.e,'wb').write(struct.pack('<84I',*w))
        env=dict(os.environ,HAIL_ID=str(i),HAIL_DIR=A[:-1],HAIL_BOARD=str(board)); 
        if ili: env['HAIL_ILI']='1'
        s.p=subprocess.Popen([D+'esrc/build/qemu-system-xtensa','-nographic','-machine','esp32s3','-m','8M','-drive',f'file={s.f},if=mtd,format=raw','-drive',f'file={s.e},if=none,format=raw,id=efuse','-global','driver=nvram.esp32s3.efuse,property=drive,value=efuse','-serial',f'file:{s.log}','-serial',f'unix:{A}gps{i},server=on,wait=off','-monitor','none','-qmp',f'unix:{A}mon{i},server,nowait','-global','driver=ssi_psram,property=is_octal,value=true',*extra],env=env,stdout=subprocess.DEVNULL,stderr=open(f'{A}err{i}.txt','w'))
        s.c=socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM)
        for _ in range(100):
            if os.path.exists(f'{A}ctl{i}'): break
            time.sleep(.05)
        s.gps=gps; s.hz=getattr(s,'hz',1)      # positions a second
        if gps: threading.Thread(target=s.feed,daemon=True).start()
    def feed(s):
        q=socket.socket(socket.AF_UNIX); 
        for _ in range(50):
            try: q.connect(f'{A}gps{s.i}'); break
            except OSError: time.sleep(.1)
        while s.p.poll() is None:
            w=1/s.hz; lag=.12 if s.hz==1 else .05; now=time.time()-lag; time.sleep(w-now%w); tick=round((time.time()-lag)/w)*w; t=time.gmtime(tick+.001); la,lo,kn,co,good=(*s.gps,0.1,'','A')[:5] if len(s.gps)==2 else (*s.gps,'A')[:5]      # also (lat, lon, knots, course) and a fifth: 'V' for no position
            f=lambda v,w: '%0*d%07.4f'%(w,int(abs(v)),(abs(v)%1)*60)
            hms=time.strftime('%H%M%S',t)+'.%02d'%round(tick%1*100%100); dmy=time.strftime('%d%m%y',t); ns='N' if la>=0 else 'S'; ew='E' if lo>=0 else 'W'; o=''
            for b in (f'GNRMC,{hms},{good},{f(la,2)},{ns},{f(lo,3)},{ew},{kn:.2f},{co},{dmy},,,A',f'GNGGA,{hms},{f(la,2)},{ns},{f(lo,3)},{ew},1,09,1.0,100.0,M,,,,'):
                c=0
                for x in b: c^=ord(x)
                o+='$%s*%02X\r\n'%(b,c)
            try: q.sendall(o.encode())
            except OSError: return
    def do(s,t):
        s.c.sendto(t.encode(),f'{A}ctl{s.i}')
    def tap(s,x,y,t=.12): s.do(f'touch {x} {y}'); time.sleep(t); s.do('up'); time.sleep(.25)
    def swipe(s,x0,y0,x1,y1,t=.3):
        n=int(t/.02)
        for k in range(n+1): s.do(f'touch {x0+(x1-x0)*k//n} {y0+(y1-y0)*k//n}'); time.sleep(.02)
        s.do('up'); time.sleep(.1)
    def shot(s,n):
        p=f'{A}{n}.ppm'; s.do('shot '+p); time.sleep(.15); subprocess.run(['python3','-I','-c','import sys;from PIL import Image;Image.open(sys.argv[1]).save(sys.argv[2])',p,D+n+'.png']); 
    def text(s):
        t=open(s.log,errors='replace').read(); r=t[s.ofs:]; s.ofs=len(t); return r
    def note(s): return open(f'{A}log{s.i}',errors='replace').read()
    def where(s,elf='/tmp/esp/out-q/hail915.ino.elf',cmds=()):
        import json,glob
        q=socket.socket(socket.AF_UNIX); q.connect(f'{A}mon{s.i}'); f=q.makefile('rw'); f.readline()
        def cmd(o):
            f.write(json.dumps(o)+'\n'); f.flush()
            while True:
                r=json.loads(f.readline())
                if 'return' in r or 'error' in r: return r.get('return')
        cmd({'execute':'qmp_capabilities'}); s.m=lambda c: cmd({'execute':'human-monitor-command','arguments':{'command-line':c}})
        A2=glob.glob('/root/.arduino15/packages/esp32/tools/*/*/bin/xtensa-esp32s3-elf-addr2line')[0]
        s.sym=lambda l: subprocess.run([A2,'-pfaCe',elf]+['%x'%x for x in l],capture_output=True,text=True).stdout
        for _ in range(3):
            o=s.m('info registers -a'); print(s.sym([int(x,16) for x in re.findall(r'PC=([0-9a-f]{8})',o)])); time.sleep(.05)
    def task(s,var='loopTaskHandle',elf='/tmp/esp/out-q/hail915.ino.elf'):
        import glob
        nm=glob.glob('/root/.arduino15/packages/esp32/tools/*/*/bin/xtensa-esp32s3-elf-nm')[0]
        a=[int(l.split()[0],16) for l in subprocess.run([nm,elf],capture_output=True,text=True).stdout.splitlines() if l.split()[-1]==var][0]
        rd=lambda a,n: [int(x,16) for l in s.m(f'x /{n}xw 0x{a:x}').splitlines() for x in l.split(':')[1].split()]
        tcb=rd(a,1)[0]; sp=rd(tcb,1)[0]; w=rd(sp,700); r=[]
        for v in w:
            if v>>30==2:
                t=v&0x3fffffff|0x40000000
                if (0x42000000<=t<0x42400000 or 0x40374000<=t<0x403e0000): r.append(t-3)
        print(var,hex(tcb),hex(sp)); print(s.sym(r[:45]))
    def end(s): s.p.terminate(); s.p.wait()
def clean():
    for f in os.listdir(A):
        if re.match(r'(air|ctl|gps|mon)\d',f): os.remove(A+f)
