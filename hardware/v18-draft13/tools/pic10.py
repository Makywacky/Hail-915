import vtk,sys,glob,os
d,out=sys.argv[1:3]
col={'flashlight_LED':(1,1,.8),'front_shell':(.35,.36,.4),'back_cover':(.55,.57,.6),'battery_door':(.3,.5,.8),'battery':(.9,.75,.35),'plastic_sheet':(.95,.95,1),'spring_1':(1,.8,.1),'spring_2':(1,.8,.1),'talk_button':(1,.5,.1),'power_button':(1,.5,.1),'screen':(.05,.05,.08),'radio':(.75,.78,.82),'GPS_antenna':(.85,.75,.55),'GPS_module':(.1,.4,.6),'speaker':(.15,.15,.15),'motor':(.85,.7,.2),'antenna_socket':(.85,.7,.2),'USB-C':(.8,.8,.8),'screen_connector':(.95,.95,.9),'touch_connector':(.95,.95,.9),'card_slot':(.8,.8,.8),'microphone':(.8,.8,.3),'screen_ribbon':(.9,.55,.1),'small':(.1,.45,.2)}
def actor(f,c,dz=0,op=1):
    r=vtk.vtkSTLReader(); r.SetFileName(f); n=vtk.vtkPolyDataNormals(); n.SetInputConnection(r.GetOutputPort()); n.SetFeatureAngle(30)
    m=vtk.vtkPolyDataMapper(); m.SetInputConnection(n.GetOutputPort()); a=vtk.vtkActor(); a.SetMapper(m); a.GetProperty().SetColor(*c); a.GetProperty().SetOpacity(op); a.SetPosition(0,0,dz); return a
W=vtk.vtkRenderWindow(); W.SetOffScreenRendering(1); W.SetSize(2700,1150); W.SetMultiSamples(8)
def view(vp,skip,cam,up,scale,clip=None):
    R=vtk.vtkRenderer(); R.SetViewport(*vp); R.SetBackground(1,1,1); W.AddRenderer(R)
    for f in glob.glob(d+'/*.stl'):
        k=os.path.basename(f)[:-4]
        if k in skip: continue
        a=actor(f,col.get(k,(.5,.5,.5)))
        if clip: 
            p=vtk.vtkPlane(); p.SetOrigin(*clip[0]); p.SetNormal(*clip[1]); a.GetMapper().AddClippingPlane(p)
        R.AddActor(a)
    c=R.GetActiveCamera(); c.SetFocalPoint(31,-54.3,-1); c.SetPosition(31+cam[0],-54.3+cam[1],-1+cam[2]); c.SetViewUp(*up); c.ParallelProjectionOn(); c.SetParallelScale(scale); R.ResetCameraClippingRange()
view((0,0,.25,1),(),(60,-40,200),(0,1,0),62)
view((.25,0,.5,1),(),(-70,30,-200),(0,1,0),62)
view((.5,0,.75,1),('battery_door',),(-70,30,-200),(0,1,0),62)
view((.75,0,1,1),('battery_door','back_cover','battery'),(-30,30,-200),(0,1,0),62)
W.Render(); f=vtk.vtkWindowToImageFilter(); f.SetInput(W); f.Update(); w=vtk.vtkPNGWriter(); w.SetFileName(out); w.SetInputConnection(f.GetOutputPort()); w.Write()
