# v18 geometry, seen from the back of the messenger (u = 62 - x of the case, y = down from the inside top)
OX,OY=50.0,20.0   # KiCad offset
OUT=[(41.9,9.3),(51.0,9.3),(51.0,12.3),(61.3,12.3),(61.3,108.3),(0.35,108.3),(0.35,82.3),(0.7,82.3),(0.7,53.5),(41.9,53.5)]
SLOT=(20.3,83.9,41.7,87.3)   # the screen's ribbon lies flat on the back of the glass, comes through here and turns down into J4
ANT=(0.2,101.9,20.0,108.4)   # no copper under the ESP32 antenna
FIX={'U3':(27.5,91.0,180),'U6':(38.0,66.9,90),'U1':(10.15,95.3,180),'J1':(48.6,104.75,0),'J4':(31.15,105.3,180),'U8':(57.6,106.25,0),
 'SW1':(2.7,63.7,270),'SW3':(2.7,72.2,270),'SW2':(59.3,69.4,90),'J9':(52.6,87.45,90),'J6':(45.0,14.2,0),'J5':(50.8,14.2,0),'J7':(50.2,36.4,0),'J2':(10.0,55.4,0),'C12':(16.85,55.95,270),'C13':(15.3,55.95,270),'C14':(13.75,55.95,270),'J3':(41.6,81.55,90),'U5':(44.9,46.1,90),'R18':(43.0,51.75,270),'C19':(45.55,40.55,90),'C20':(43.7,40.55,90),'D7':(60.1,102.1,90)}
# areas without parts: GPS module (13.2 x 15.8, glued on), GPS antenna 11 x 16 (4 thick)
BLOCK=[(43.4,19.4,57.0,35.2),(49.8,37.8,61.2,53.4),(57.2,21.5,61.3,30.5),   # side screw block of the back cover
 (0.7,53.5,3.2,59.5),(0.3,76.4,3.2,80.6),(58.6,95.8,61.3,100.2),   # lugs of the back cover
 (41.9,9.3,51.0,12.4),   # the front shell rests here
 (20.0,83.65,42.0,87.6),(19.0,100.2,43.2,102.1)]   # ribbon slot, mouth of J4
LOW=(20.0,87.0,42.0,102.0); TALL={'U2','D1','D2','D3','D8','D9','L1'}   # under the ribbon only parts up to about 1.1 mm
