# how far magnets and currents near the compass could turn it. Worst case: every magnet points straight at the compass, no steel yoke catches its field, currents return 5 mm beside their wire
import math
mu=4e-7*math.pi; C=(59.3,62.7); H=18.0   # compass place on the board (u,y); level part of the earth's field around Toronto, microtesla (rounded)
def mag(name,u,y,vol,Br=1.2):
    r=math.dist(C,(u,y))*1e-3; m=Br*vol*1e-9/mu; B=mu/(4*math.pi)*2*m/r**3*1e6; print(f'{name}: {r*1e3:.0f} mm away, at most {B:.1f} uT, steady, calibrated out; 800 uT is the limit of the chip')
mag('speaker magnet, 8 x 5 x 1 mm',17,5.5,40); mag('motor magnet, ring of 8 x 1 mm',33.2,5.2,40)
def cur(name,I,d,gap=5): B=mu*I*gap*1e-3/(2*math.pi*(d*1e-3)**2)*1e6; print(f'{name}: {I*1e3:.0f} mA, {d} mm away: {B:.2f} uT, turns the needle by up to {math.degrees(math.atan(B/H)):.1f} degrees')
cur('screen light',.12,40); cur('processor and screen, from the battery',.25,45); cur('flashlight',.18,22); cur('radio while sending, 5 V side',.9,35); cur('motor while buzzing, past Q10',.08,6,2); cur('USB charging',.9,40); cur('charge lamp wire right under it',.002,1.2,1.2)
