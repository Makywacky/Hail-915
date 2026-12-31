# force on the wall at the antenna socket when the tip is pushed sideways, simple plate and lever estimate
import math
F=5; L=95
for t in(1.5,2.5):
    M=F*L; r=9.24/2   # nut radius; edge moment on the plate around the nut
    s=6*M/(math.pi*r*2*r*1)/t**2*r/ (r) ; print(t,'mm wall: about',round(3*M/(math.pi*r*t*t),0),'MPa for',F,'N at the tip')
print('saddle force',round(F*(L+8)/8,0),'N')
