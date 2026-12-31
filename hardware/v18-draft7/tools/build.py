import pcbnew,sys,os
from design import P,NAME
from geo import *
from dump import load
m=1e6; V=lambda x,y: pcbnew.VECTOR2I(int(round((x+OX)*m)),int(round((y+OY)*m)))
def make(place,out):
    b=pcbnew.BOARD(); b.SetCopperLayerCount(4); b.GetDesignSettings().SetBoardThickness(int(1.0*m))
    nets={}
    for p in P.values():
        for n in p[4].values():
            if n and n not in nets: i=pcbnew.NETINFO_ITEM(b,n); b.Add(i); nets[n]=i
    pos={l.split()[0]:l.split()[1:] for l in open(place)}
    for r,p in P.items():
        f=load(p[3]); f.SetFPID(pcbnew.LIB_ID(*p[3].split(':'))); f.SetReference(r); f.SetValue(p[2]); b.Add(f)
        x,y,a=map(float,pos[r]); f.SetPosition(V(x,y)); f.SetOrientationDegrees(a)
        if r=='U1':
            for z in list(f.Zones()): f.Remove(z)
        for q in f.Pads():
            if q.GetAttribute()==pcbnew.PAD_ATTRIB_PTH and q.GetDrillSize().x<int(.3*m): q.SetDrillSize(pcbnew.VECTOR2I(int(.3*m),int(.3*m))); q.SetSize(pcbnew.VECTOR2I(max(q.GetSize().x,int(.5*m)),max(q.GetSize().y,int(.5*m))))
            n=p[4].get(q.GetNumber())
            if n: q.SetNet(nets[n])
            elif q.GetNumber()=='MP': q.SetNet(nets['GND'])
        t=f.Reference(); t.SetTextSize(pcbnew.VECTOR2I(int(.6*m),int(.6*m))); t.SetTextThickness(int(.1*m)); f.Value().SetVisible(False)
        if r[0] in 'RC' : t.SetLayer(pcbnew.F_Fab)
    for i,a in enumerate(OUT):
        s=pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(V(*a)); s.SetEnd(V(*OUT[(i+1)%len(OUT)])); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(int(.1*m)); b.Add(s)
    x0,y0,x1,y1=SLOT; q=[(x0,y0),(x1,y0),(x1,y1),(x0,y1)]
    for i,a in enumerate(q):
        s=pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(V(*a)); s.SetEnd(V(*q[(i+1)%4])); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(int(.1*m)); b.Add(s)
    z=pcbnew.ZONE(b); z.SetIsRuleArea(True); z.SetDoNotAllowCopperPour(True); z.SetDoNotAllowTracks(True); z.SetDoNotAllowVias(True); z.SetDoNotAllowPads(False); z.SetDoNotAllowFootprints(False)
    ls=pcbnew.LSET(); [ls.AddLayer(l) for l in(pcbnew.F_Cu,pcbnew.In1_Cu,pcbnew.In2_Cu,pcbnew.B_Cu)]; z.SetLayerSet(ls)
    o=z.Outline(); o.NewOutline(); [o.Append(V(*q)) for q in((ANT[0],ANT[1]),(ANT[2],ANT[1]),(ANT[2],ANT[3]),(ANT[0],ANT[3]))]; b.Add(z)
    pcbnew.SaveBoard(out,b); return b
if __name__=='__main__': make(sys.argv[1],sys.argv[2])
