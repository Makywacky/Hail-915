import re,pcbnew
s=open('n.net').read(); net={}
for m in re.finditer(r'\(net \(code "?\d+"?\) \(name "([^"]*)"\)(.*?)(?=\n    \(net |\Z)',s,re.S):
    for r,p in re.findall(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)',m[2]): net[r,p]=m[1].lstrip('/')
b=pcbnew.LoadBoard('R1/hail-915-v18.kicad_pcb'); bad=0; seen=set()
for f in b.GetFootprints():
    for p in f.Pads():
        k=(f.GetReference(),p.GetNumber()); n=p.GetNetname()
        if not k[1] or k[1]=='MP': continue
        seen.add(k); e=net.get(k,''); e='' if e.startswith('unconnected') else e
        if e!=n: bad+=1; print(k,e,n)
print('pads',len(seen),'schematic pins',len(net),'differences',bad, 'missing',len(set(net)-seen))
