# one picture per building step, from the 3D model. usage: steps.py stl_dir out_dir [step...]
import vtk,sys,os,glob
from PIL import Image,ImageDraw,ImageFont
D,O=sys.argv[1:3]; ONLY=sys.argv[3:]; os.makedirs(O,exist_ok=True)
HOT=(1,.45,.05); BASE={'front_shell':(.42,.44,.5),'back_cover':(.55,.58,.64),'battery_door':(.3,.5,.8),'board':(.13,.45,.24),'small':(.25,.27,.3),'screen':(.12,.12,.15),'screen_ribbon':(.85,.65,.25),'battery':(.9,.78,.4),'flashlight_LED':(1,1,.75),'spring_1':(1,.8,.1),'spring_2':(1,.8,.1),'plastic_sheet':(.75,.85,1)}
OTHER=(.72,.75,.78); W,H=1500,1050
def tube(pts,r=.6,c=HOT):
    p=vtk.vtkPoints(); [p.InsertNextPoint(x,-y,z) for x,y,z in pts]; s=vtk.vtkParametricSpline(); s.SetPoints(p); f=vtk.vtkParametricFunctionSource(); f.SetParametricFunction(s); f.SetUResolution(200)
    t=vtk.vtkTubeFilter(); t.SetInputConnection(f.GetOutputPort()); t.SetRadius(r); t.SetNumberOfSides(14); m=vtk.vtkPolyDataMapper(); m.SetInputConnection(t.GetOutputPort()); m.ScalarVisibilityOff(); a=vtk.vtkActor(); a.SetMapper(m); a.GetProperty().SetColor(*c); return a
def shot(name,parts,hot,cam,focus,scale,labels=(),move={},tubes=(),clip=None,up=(0,1,0),rot={},opa={}):
    if ONLY and name not in ONLY: return
    R=vtk.vtkRenderer(); R.SetBackground(1,1,1); w=vtk.vtkRenderWindow(); w.SetOffScreenRendering(1); w.SetSize(W,H); w.SetMultiSamples(8); w.AddRenderer(R)
    for k in parts:
        r=vtk.vtkSTLReader(); r.SetFileName(f'{D}/{k}.stl'); n=vtk.vtkPolyDataNormals(); n.SetInputConnection(r.GetOutputPort()); n.SetFeatureAngle(30); m=vtk.vtkPolyDataMapper(); m.SetInputConnection(n.GetOutputPort())
        a=vtk.vtkActor(); a.SetMapper(m); a.GetProperty().SetColor(*(HOT if k in hot else BASE.get(k,OTHER))); a.GetProperty().SetOpacity(opa.get(k,1))
        t=vtk.vtkTransform(); t.PostMultiply()
        if k in rot: ang,yy,zz=rot[k]; t.Translate(0,yy,-zz); t.RotateX(ang); t.Translate(0,-yy,zz)
        t.Translate(*move.get(k,(0,0,0))); a.SetUserTransform(t)
        if clip: p=vtk.vtkPlane(); p.SetOrigin(*clip[0]); p.SetNormal(*clip[1]); m.AddClippingPlane(p)
        R.AddActor(a)
    for t in tubes: R.AddActor(t)
    c=R.GetActiveCamera(); f=(focus[0],-focus[1],focus[2]); c.SetFocalPoint(*f); c.SetPosition(*(f[i]+cam[i] for i in range(3))); c.SetViewUp(*up); c.ParallelProjectionOn(); c.SetParallelScale(scale); R.ResetCameraClippingRange()
    w.Render(); g=vtk.vtkWindowToImageFilter(); g.SetInput(w); g.ReadFrontBufferOff(); g.Update(); q=vtk.vtkPNGWriter(); q.SetFileName('/tmp/_%s.png'%name); q.SetInputConnection(g.GetOutputPort()); q.Write()
    im=Image.open('/tmp/_%s.png'%name).convert('RGB'); d=ImageDraw.Draw(im); F=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',30)
    for txt,(x,y,z),(lx,ly) in labels:
        co=vtk.vtkCoordinate(); co.SetCoordinateSystemToWorld(); co.SetValue(x,-y,z); px,py=co.GetComputedDisplayValue(R); py=H-py; X,Y=lx*W,ly*H; b=d.textbbox((X,Y),txt,font=F,anchor='mm'); e=(b[0]-12,b[1]-9,b[2]+12,b[3]+9)
        d.line((px,py,min(max(px,e[0]),e[2]),min(max(py,e[1]),e[3])),fill=(20,20,20),width=4); d.ellipse((px-8,py-8,px+8,py+8),fill=(20,20,20)); d.rounded_rectangle(e,9,fill=(255,255,255),outline=(20,20,20),width=3); d.text((X,Y),txt,font=F,fill=(20,20,20),anchor='mm')
    im.save(f'{O}/{name}.png',optimize=True)

B=['board','small','screen_connector','card_slot','microphone','spring_1','spring_2','GPS_chip']; FL=['flashlight_LED']; G=['GPS_antenna']; back=(-45,-60,-200); M=['screen','screen_ribbon']
SH=['front_shell','antenna_socket','speaker','motor','talk_button','power_button']
shot('01-usb',B+['USB-C'],['USB-C'],(-60,-110,-200),(31,88,-2),28,[('USB-C socket',(13.4,103,-4.2),(.80,.9)),('screen connector',(31,104,-3.1),(.40,.93)),('battery springs',(53,57,-2.5),(.17,.1))])
shot('02-esp32',B+['USB-C','ESP32'],['ESP32'],back,(31,80,-2),36,[('antenna end, no solder here',(52,105.5,-2),(.24,.93)),('ESP32-S3',(52,92,-4.1),(.09,.45)),('USB-C',(13.4,103,-4.2),(.84,.93))])
shot('03-radio',B+['USB-C','ESP32','radio'],['radio'],back,(31,75,-2),40,[('radio E32-900M30S',(24,66,-4.9),(.5,.1)),('ESP32-S3',(52,92,-4.1),(.09,.6))])
shot('04-led',B+['USB-C','ESP32','radio']+FL,FL,(-40,40,-200),(17,17,-1.5),12.5,[('flashlight LED, D10',(17.4,14.2,-1.7),(.45,.75)),('+ side',(15.7,14.2,-1.4),(.82,.30)),('large pad: minus',(19.1,14.2,-1.4),(.16,.30)),('diode D3',(21.6,16,-3.2),(.13,.8))])
B=B+FL
shot('05-gps',B+['USB-C','ESP32','radio']+G,G,back,(31,50,-2),46,[('GPS antenna, silver side to you',(9.85,40,-5.25),(.2,.42)),('its pin goes through the board here',(9.85,39.2,-5.25),(.24,.25)),('GPS chip, already soldered',(11,25,-3.7),(.84,.14))])
shot('06-screen',B+['USB-C','ESP32','radio']+G+M,['screen_ribbon'],(190,35,-60),(31,72,2),42,[('screen',(61.4,35,3),(.12,.2)),('ribbon, flat behind the glass',(55,97,.25),(.75,.92)),('board',(61.6,75,-.5),(.88,.3))],move={k:(0,0,22) for k in M})
shot('07-ribbon',B+['ESP32','radio']+M,['screen_ribbon'],(200,0,0),(31,95,-.5),13.5,[('screen',(31,98,3),(.3,.12)),('through the slot in the board',(31,85.6,-1.4),(.80,.13)),('down to the connector',(31,95,-2.7),(.77,.5)),('screen connector J4',(31,104.5,-3.1),(.78,.88)),('flat behind the glass',(31,93,.18),(.25,.6))],clip=((31,0,0),(-1,0,0)))
shot('08-shell',SH,SH[1:],(-45,-60,-200),(31,52,0),60,[('antenna socket, nut outside',(4.9,-3,-.85),(.82,.07)),('motor',(28.8,5.2,.5),(.56,.03)),('speaker, sealed all around',(45,6,.5),(.18,.07)),('Talk button',(0,69,-2.2),(.9,.62)),('power button',(62,63.7,-2.2),(.1,.58))])
shot('09-board-in',SH+B+['USB-C','ESP32','radio']+G+M,[],(-150,-130,-120),(31,52,-12),66,[('straight in, screen first',(31,60,-31),(.5,.05)),('front shell',(0,30,3),(.86,.75))],move={k:(0,0,-28) for k in B+['USB-C','ESP32','radio']+G+M})
wires=[tube([(37.4,10.6,1.8),(30,10.8,1.8),(24,10.4,1.5),(21.5,8.9,0),(20,9.6,-2),(16.5,10.2,-2.4),(14.4,11.6,-2),(14.0,13.6,-1.4)],.4),tube([(37.4,10.8,2.6),(30,10.9,2.6),(23,10.5,2),(20,8.9,0),(18.6,9.5,-2.6),(15,9.8,-2.6),(12.7,11.4,-2),(12.2,13.6,-1.4)],.4)]
mw=[tube([(24,8,1.3),(20.5,8.9,.8),(19,9.2,-1.6),(15,9.4,-3.2),(11.2,10.4,-2.6),(10.4,13.6,-1.4)],.4,(.1,.4,.95)),tube([(24,8.6,2),(19,8.9,1),(17.5,9.2,-1.8),(13,9.6,-3.4),(9.4,10.6,-2.6),(8.6,13.6,-1.4)],.4,(.1,.4,.95))]
A=SH+B+['USB-C','ESP32','radio']+G+M
shot('10-wires',A,[],(-35,45,-200),(24,16,-1),21,[('J6: speaker',(13.1,14.6,-1.4),(.60,.85)),('J5: motor',(9.5,14.6,-1.4),(.80,.72)),('keep free: antenna cable',(4.9,12.5,-1.2),(.84,.24)),('over the top edge of the board',(20.5,8.9,.2),(.52,.05))],tubes=wires+mw)
cab=tube([(12,73,-5.25),(14.05,69,-5.53),(16.1,63,-5.53),(18.1,57,-5.53),(19.6,53.0,-5.0),(21.6,47,-3.7),(22.2,38,-3.6),(21.8,31,-3.4),(21,24.5,-2.7),(18.2,19.2,-2.6),(13,17.4,-2.9),(8.2,18,-4.2),(5.9,22.5,-4.7),(8.5,28,-4.7),(13.5,29.3,-4.7),(17.8,27,-4.8),(18.6,22.5,-4.7),(16,18.6,-4.7),(11,16.3,-4.5),(6.6,14,-2.8),(4.9,9.6,-.85)],.65)
shot('11-antenna',A,[],back,(31,45,-2),52,[('gold socket on the radio',(12,73,-5.1),(.82,.88)),('spare cable: one loop over the GPS chip',(13.5,29.3,-4.7),(.28,.50)),('down beside the GPS antenna, not over it',(22.2,38,-3.6),(.28,.70)),('antenna socket',(4.9,8,-1),(.86,.05))],tubes=[cab])
shot('12-sheet',A+['plastic_sheet'],['plastic_sheet'],back,(31,45,-2),56,[('0.25 mm plastic sheet',(45,30,.1),(.2,.35))],tubes=[cab])
shot('13-cover',A+['plastic_sheet','back_cover'],['back_cover'],(190,25,-80),(31,56,-14),70,[('1. bottom edge in first',(62,109,-6),(.75,.92)),('2. swing the top down',(62,60,-17),(.18,.35)),('3. press this side until it clicks',(63.5,70,-3),(.78,.6))],rot={'back_cover':(14,-108.6,-4.0)},tubes=[cab])
C=A+['plastic_sheet','back_cover']
shot('14-battery',C+['battery'],['battery'],(-70,40,-200),(36,45,-5),58,[('contacts first, against the springs',(45,53,-5.8),(.22,.72)),('screw',(15.7,-1.5,-3.1),(.8,.06)),('light',(17.4,14.2,-6.7),(.9,.2)),('screw',(-1.5,26,-3.1),(.9,.4))],rot={'battery':(18,-53,-4)})
shot('15-door',C+['battery','battery_door'],['battery_door'],(-70,40,-200),(36,45,-5),58,[('tongues under the cover first',(24.5,30,-12),(.76,.6)),('then press here until it clicks',(62,28,-12),(.17,.62))],move={'battery_door':(3,0,-9)})
