# Hail 915 v18 DRAFT: L-shaped, every part on one side, for a bare 40-pin 4 inch screen. Not ordered, not built.
# Single source of truth: ref -> (symbol lib, symbol, value, footprint, {pin:net}, position, group).
R='Resistor_SMD:R_0603_1608Metric'; C='Capacitor_SMD:C_0603_1608Metric'; S23='Package_TO_SOT_SMD:SOT-23'; SMA='Diode_SMD:D_SMA'
P={}
def add(ref,lib,sym,val,fp,nets,pos,grp): assert ref not in P,ref; P[ref]=(lib,sym,val,fp,{str(k):v for k,v in nets.items()},pos,grp)
def r(ref,val,a,b,pos,g): add(ref,'Device','R',val,R,{1:a,2:b},pos,g)
def c(ref,val,a,pos,g,b='GND'): add(ref,'Device','C',val,C,{1:a,2:b},pos,g)
def nfet(ref,g_,s,d,pos,g): add(ref,'Transistor_FET','AO3400A','FDV301N',S23,{1:g_,2:s,3:d},pos,g)
def pfet(ref,g_,s,d,pos,g): add(ref,'Transistor_FET','AO3401A','MDD2301',S23,{1:g_,2:s,3:d},pos,g)
def ss34(ref,k,a,pos,g): add(ref,'Device','D_Schottky','SS34F',SMA,{1:k,2:a},pos,g)
u10='10u 25V'; u22='22u 6.3V'; n100='100n'

# ---------------------------------------------------------------- power in, charger, battery / USB change-over
G='BATTERY + CHARGER'
# BL-5C in a compartment, two springs lying on their side press on its outer contacts. Nothing uses the middle contact.
# The label of the chosen BL-5C shows plus at the outer contact: R35+R36 are fitted. R33+R34 instead if a meter shows the inner contact is plus. Never all four.
add('J2','Local','SPRING','BATTERY SPRING, inner','Local:SPRING_YZF0027',{1:'BAT_A'},(0,0,0),G)
add('J8','Local','SPRING','BATTERY SPRING, outer','Local:SPRING_YZF0027',{1:'BAT_B'},(0,0,0),G)
R8='Resistor_SMD:R_0805_2012Metric'
for q,v,x,y in(('R33','0R not fitted','BAT_A','BAT_P'),('R34','0R not fitted','BAT_B','GND'),('R35','0R','BAT_B','BAT_P'),('R36','0R','BAT_A','GND')): add(q,'Device','R',v,R8,{1:x,2:y},(0,0,0),G)
# battery put in backwards: Q4 and Q5 stay off, so nothing gets a wrong voltage. The right way round they conduct, for charging too.
pfet('Q4','RP_G','VBAT','BAT_P',(0,0,0),G); pfet('Q5','RP_G','VBAT','BAT_P',(0,0,0),G); r('R32','10k','RP_G','GND',(0,0,0),G)
add('U2','Local','TP4056','TP4056','Package_SO:SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm_ThermalVias',{1:'GND',2:'ISET',3:'GND',4:'VBUS',5:'VBAT',6:None,7:'CHG',8:'VBUS',9:'GND'},(40.2,14.4,180),G)
c('C1',u10,'VBUS',(45.4,12.5,0),G); c('C2',u22,'VBAT',(34.6,12.5,180),G)
r('R1','2k','ISET','GND',(45.4,15.0,0),G); r('R2','2k','VBUS','GND',(45.4,10.4,0),G)
pfet('Q1','VBUS','SYS_RAW','VBAT',(36.6,4.2,180),G)
ss34('D1','SYS_RAW','VBUS',(43.9,5.8,270),G)
ss34('D9','SYS_RAW','VBAT',(40.3,5.8,270),G)      # keeps SYS up while Q1 is still switching over after USB is unplugged
r('R25','2k','VBAT','LED_A',(3.2,9.4,270),G); add('D7','Device','LED','RED charging','LED_SMD:LED_0603_1608Metric',{1:'CHG',2:'LED_A'},(1.4,9.4,90),G)
c('C3',u22,'SYS_RAW',(38.9,1.3,0),G)
r('R3','300k','VBAT','BAT_SENSE',(31.95,13.0,270),G); r('R4','300k','BAT_SENSE','GND',(30.15,13.0,90),G); c('C23',n100,'BAT_SENSE',(28.35,13.0,90),G)
# ---------------------------------------------------------------- battery cut-off
# U9 is a 3.0 V detector on the battery. Above it: output high, Q12 holds the gate of Q11 low and everything has power.
# Below: Q12 opens, R29 shuts Q11 and nothing behind it has power, with or without USB. The battery still charges, and it comes back above about 3.2 V.
# R30 with C27 averages over half a second, so the dips of a transmission do not count. R31 with C28 switches on softly.
# 3.4 V before: a small phone battery sags about 0.3 V while sending, so the old limit would have cut off with a third of the charge left.
G='BATTERY CUT-OFF'
add('U9','Local','SSP61CC3002','SSP61CC3002MR','Package_TO_SOT_SMD:SOT-23',{1:'CUT_OK',2:'GND',3:'CUT_IN'},(0,0,0),G)
r('R30','47k','VBAT','CUT_IN',(0,0,0),G); c('C27',u10,'CUT_IN',(0,0,0),G)
nfet('Q12','CUT_OK','GND','PWR_SW',(0,0,0),G); r('R31','10k','PWR_G','PWR_SW',(0,0,0),G); c('C28',n100,'SYS_RAW',(0,0,0),G,'PWR_G'); r('R29','1M','SYS_RAW','PWR_G',(0,0,0),G)
pfet('Q11','PWR_G','SYS_RAW','SYS',(0,0,0),G)
# ---------------------------------------------------------------- 3.3 V, on unless the battery cut-off has tripped
G='3.3 V'
add('U3','Regulator_Linear','TLV75733PDBV','TLV75733PDYD','Local:SOT-23-5_DYD_ThermalPad',{1:'SYS',2:'GND',3:'SYS',4:None,5:'+3V3'},(57.6,20.2,270),G)
c('C4',u22,'SYS',(57.6,16.9,180),G); c('C5',u22,'+3V3',(59.4,24.2,90),G)
pfet('Q2','PER_G','+3V3','3V3P',(50.2,20.6,180),G)
r('R6','10k','PER_G','PER_EN',(52.2,24.2,270),G); r('R5','100k','+3V3','PER_G',(50.4,24.2,90),G); c('C6',n100,'+3V3',(48.6,24.2,90),G,'PER_G')
c('C7',u22,'3V3P',(46.8,24.2,270),G)
# ---------------------------------------------------------------- 5 V, only on to transmit
G='5 V (TRANSMIT)'
add('U4','Local','TPS61023','TPS61023DRLR','Package_TO_SOT_SMD:SOT-563',{1:'FB5',2:'5V_EN',3:'SYS',4:'GND',5:'SW5',6:'+5V'},(57.1,10.6,180),G)
add('L1','Device','L','1uH 4x4mm','Inductor_SMD:L_Sunlord_SWPA4020S',{1:'SYS',2:'SW5'},(51.9,10.6,0),G)
c('C8',u22,'SYS',(57.1,8.2,180),G)
c('C9',u10,'+5V',(54.95,10.6,90),G)           # sits right across the converter: smallest possible switching loop
c('C10',u10,'+5V',(53.0,14.9,270),G); c('C11',u10,'+5V',(51.2,14.9,270),G)
r('R7','75k','+5V','FB5',(57.8,14.0,90),G); r('R8','10k','FB5','GND',(59.6,14.0,270),G)
r('R9','100k','5V_EN','GND',(60.0,10.6,0),G)
ss34('D2','+5V','SYS',(47.5,5.8,90),G)
# ---------------------------------------------------------------- radio
G='RADIO'
add('U6','Local','E32-900M30S','E32-900M30S','Local:E32-900M30S',{**{i:'GND' for i in(1,2,3,4,5,11,12,17,18,26,28)},6:'LORA_RXEN',7:'LORA_TXEN',8:None,9:'+5V',10:'+5V',13:None,14:None,15:None,16:None,19:'LORA_DIO1',20:'LORA_DIO0',21:None,22:'LORA_MISO',23:'LORA_MOSI',24:'LORA_SCK',25:'LORA_NSS',27:'RF_PAD'},(20,67.7,270),G)
add('J3','Connector','Conn_Coaxial','COAX (only if the radio socket is dead)','Connector_Coaxial:U.FL_Hirose_U.FL-R-SMT-1_Vertical',{1:'RF_ANT',2:'GND'},(11.2,50.8,90),G)
# joins the radio's antenna pad to J3. Left open, so the wire to J3 does not load the radio's own antenna socket
add('JP1','Connector_Generic','Conn_01x02','SOLDER LINK, open','Local:SOLDER_LINK_RF',{1:'RF_PAD',2:'RF_ANT'},(0,0,0),G)
c('C12',u10,'+5V',(42.6,75.4,0),G); c('C13',u10,'+5V',(42.6,77.2,0),G); c('C14',n100,'+5V',(42.6,79.0,0),G)
r('R10','10k','LORA_TXEN','GND',(29.6,32.4,180),G); r('R11','10k','LORA_RXEN','GND',(29.6,30.4,180),G)
# ---------------------------------------------------------------- MCU
G='ESP32-S3'
e={1:'GND',2:'+3V3',3:'ESP_EN',4:'PWR_BTN',5:'5V_EN',6:'PER_EN',7:'BAT_SENSE',8:'TORCH',9:'I2S_DOUT',10:'I2S_BCLK',11:'I2S_WS',12:'AMP_EN',13:'USB_DN',14:'USB_DP',15:'GPS_TX',16:'VIB',17:'LORA_RXEN',18:'LORA_TXEN',19:'LORA_NSS',20:'LORA_SCK',21:'LCD_CS',22:'LORA_MOSI',23:'LORA_MISO',24:'LCD_DC',25:'MOSI_R',26:'SCK_R',27:'TALK',28:None,29:None,30:None,31:'LORA_DIO0',32:'LCD_BL',33:'LORA_DIO1',34:'LCD_MISO',35:'I2C_SCL',36:'I2C_SDA',37:'SD_CS',38:'VBUS_SENSE',39:'I2S_DIN',40:'GND',41:'GND'}
add('U1','RF_Module','ESP32-S3-WROOM-1','ESP32-S3-WROOM-1-N16R8','RF_Module:ESP32-S3-WROOM-1',e,(53.1,38.5,270),G)
c('C15',n100,'+3V3',(57.6,24.2,90),G)
r('R12','10k','+3V3','ESP_EN',(55.8,24.2,270),G); c('C16',n100,'ESP_EN',(54.0,24.2,90),G)
add('SW3','Switch','SW_Push','EVQP7J01P RESET','Button_Switch_SMD:SW_SPST_EVQP7A',{1:'GND',2:'ESP_EN'},(64,21.6,90),G)
# ---------------------------------------------------------------- buttons
G='BUTTONS'
add('SW1','Switch','SW_Push','EVQP7J01P POWER','Button_Switch_SMD:SW_SPST_EVQP7A',{1:'GND',2:'PWR_BTN'},(64,12,90),G); r('R13','100k','+3V3','PWR_BTN',(62.3,16.8,0),G)
add('SW2','Switch','SW_Push','EVQP7J01P TALK','Button_Switch_SMD:SW_SPST_EVQP7A',{1:'GND',2:'TALK'},(2,17,270),G); r('R14','10k','+3V3','TALK',(36.6,48.4,0),G)
# ---------------------------------------------------------------- bare screen, the common 40-pin tail (Z400IT005, ER-TFT040-5, 3.97 inch ST7796S all agree), 4-wire SPI = IM 111
G='SCREEN'
import os
J4N={1:'TP_XL',2:'TP_YU',3:'TP_XR',4:'TP_YD',8:None,14:None,5:'GND',6:'3V3P',7:'3V3P',9:'LCD_CS',10:'LCD_DC',11:'LCD_SCK',12:'3V3P',13:'LCD_MOSI',15:'SCR_RST',16:'GND',**{i:'GND' for i in range(17,33)},33:'LED_AN',34:'LED_K',35:'LED_K',36:'LED_K',37:'GND',38:'3V3P',39:'3V3P',40:'3V3P'}
# the connector stands turned round (mouth up), so its pad 1 is on the right seen from the back: that is where pin 1 of the seller's ribbon CL40BC1019-40A arrives
add('J4','Connector_Generic','Conn_01x40','LCD 40P 0.5mm','Connector_FFC-FPC:Omron_XF2M-4015-1A_1x40-1MP_P0.5mm_Horizontal',J4N,(0,0,0),G)
# resistive touch: the four wires are pins 1 to 4 of the same tail (XL, YU, XR, YD). NS2009 measures them, I2C address 0x48
add('U7','Local','NS2009','NS2009','Local:MSOP-10_NS2009',{1:'3V3P',2:'TP_XR',3:'TP_YU',4:'TP_XL',5:'TP_YD',6:'GND',7:None,8:'GND',9:'I2C_SDA',10:'I2C_SCL'},(0,0,0),G)
c('C30',n100,'3V3P',(0,0,0),G)
for k,n in enumerate(('TP_XL','TP_YU','TP_XR','TP_YD')): c(f'C{31+k}','1n 50V',n,(0,0,0),G)      # quiet the noise of the screen light and the SPI lines
r('R26','2R2','3V3P','LED_AN',(0,0,0),G); add('Q3','Transistor_FET','AO3400A','AO3400A',S23,{1:'LCD_BL',2:'GND',3:'LED_K'},(0,0,0),G); r('R27','100k','LCD_BL','GND',(0,0,0),G)
c('C29',n100,'3V3P',(0,0,0),G)
for q,a,b in(('R37','SCK_R','LCD_SCK'),('R38','MOSI_R','LCD_MOSI')): add(q,'Device','R','33R','Resistor_SMD:R_0402_1005Metric',{1:a,2:b},(0,0,0),G)     # slower edges on the screen wires: less noise in the radio band
G='MAP CARD'
add('J9','Connector_Generic','Conn_01x11','microSD DM3AT push-push','Connector_Card:microSD_HC_Hirose_DM3AT-SF-PEJM5',{1:None,2:'SD_CS',3:'LCD_MOSI',4:'3V3P',5:'LCD_SCK',6:'GND',7:'LCD_MISO',8:None,9:None,10:None,11:'GND'},(0,0,0),G)
r('R28','10k','3V3P','SD_CS',(0,0,0),G); c('C21',n100,'3V3P',(0,0,0),G); c('C22',u10,'3V3P',(0,0,0),G)
G='SCREEN'
c('C17',u22,'3V3P',(15.0,49.8,90),G)
r('R15','100k','3V3P','SCR_RST',(15.4,46.2,0),G); c('C18',n100,'SCR_RST',(19.0,46.2,0),G)
# ---------------------------------------------------------------- GPS
G='GPS'
# u-blox M10 on the board: 3.3 V, 10 Hz, its own low noise amplifier and filter inside, so the bare ceramic antenna goes straight to it.
# It is set up over I2C (address 0x42). V_BCKP stays on while the peripherals are off: quick starts, and the settings stay.
add('U11','Local','MAX-M10S','MAX-M10S-00B','RF_GPS:ublox_MAX',{1:'GND',2:'GPS_TX',3:None,4:None,5:None,6:'+3V3',7:'3V3P',8:'3V3P',9:None,10:'GND',11:'GPS_RF',12:'GND',13:None,14:None,15:None,16:'I2C_SDA',17:'I2C_SCL',18:None},(0,0,0),G)
c('C37',u10,'3V3P',(0,0,0),G); c('C38',n100,'3V3P',(0,0,0),G)
add('AE1','Local','GPS_PATCH','GPS ANTENNA 18x18x4','Local:PATCH_18x18',{1:'GPS_RF'},(0,0,0),G)
r('R16','5.1k','3V3P','I2C_SCL',(55.32,60.5,90),G); r('R17','5.1k','3V3P','I2C_SDA',(57.86,60.5,90),G)
# ---------------------------------------------------------------- sound
G='SOUND'
add('U5','Local','NS4168','NS4168','Package_SO:HSOP-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.1mm',{1:'AMP_EN',2:'I2S_WS',3:'I2S_BCLK',4:'I2S_DOUT',5:'SPK_N',6:'SYS',7:'GND',8:'SPK_P',9:'GND'},(17.5,4.4,180),G)
c('C19',u22,'SYS',(12.2,4.4,270),G); c('C20',n100,'SYS',(10.4,4.4,270),G); r('R18','100k','AMP_EN','GND',(18.6,8.4,180),G)
add('J6','Connector_Generic','Conn_01x02','SPEAKER 8R 2W','Local:WIRE_1x02N',{1:'SPK_N',2:'SPK_P'},(8.0,3.1,0),G)
# bottom-port microphone. It shares the amplifier's bit clock: talking and playing never happen at once
add('U8','Local','T3902','T3902','Sensor_Audio:Knowles_LGA-5_3.5x2.65mm',{1:'I2S_DIN',2:'GND',3:'GND',4:'I2S_BCLK',5:'3V3P'},(0,0,0),G)
c('C26',n100,'3V3P',(0,0,0),G)
add('J5','Connector_Generic','Conn_01x02','VIBRATION MOTOR','Local:WIRE_1x02N',{1:'3V3P',2:'VIB_K'},(14.6,39.6,0),G)
ss34('D3','3V3P','VIB_K',(18.6,40.9,270),G); nfet('Q10','VIB','GND','VIB_K',(22.6,41.6,180),G); r('R19','100k','VIB','GND',(22.6,38.4,180),G)
# ---------------------------------------------------------------- flashlight on the back, fed from the 5 V booster so its brightness does not follow the battery
G='FLASHLIGHT'
add('D10','Device','LED','WHITE 2835, 0.5 W','Local:LED_2835_HAND',{1:'TORCH_K',2:'TORCH_A'},(0,0,0),G)
for q in('R39','R40','R42','R43'): r(q,'68R','+5V','TORCH_A',(0,0,0),G)     # together 17 ohm: about 120 mA, at most 145 mA with the lowest LED voltage
add('Q13','Transistor_FET','AO3400A','AO3400A',S23,{1:'TORCH',2:'GND',3:'TORCH_K'},(0,0,0),G); r('R41','100k','TORCH','GND',(0,0,0),G)
c('C35',n100,'+5V',(0,0,0),G)
# ---------------------------------------------------------------- motion sensor on the touch chip's I2C wires, address 0x6A
G='MOTION'
add('U10','Local','LSM6DS3TR','LSM6DS3TR-C','Package_LGA:LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y',{1:'GND',2:'GND',3:'GND',4:None,5:'3V3P',6:'GND',7:'GND',8:'3V3P',9:None,10:None,11:None,12:'3V3P',13:'I2C_SCL',14:'I2C_SDA'},(0,0,0),G)
c('C36',n100,'3V3P',(0,0,0),G)
add('U12','Local','MMC5983MA','MMC5983MA compass','Local:LGA-16_3x3mm_MMC5983MA',{1:'I2C_SCL',2:'3V3P',3:None,4:'3V3P',5:None,6:None,7:None,8:None,9:'GND',10:'MAG_CAP',11:'GND',12:None,13:'3V3P',14:None,15:None,16:'I2C_SDA'},(0,0,0),G)
c('C39',u10,'MAG_CAP',(0,0,0),G); c('C40',u10,'3V3P',(0,0,0),G)
# ---------------------------------------------------------------- USB-C port
G='USB-C PORT'
add('J1','Connector','USB_C_Receptacle_USB2.0_16P','USB-C 16P','Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12',
 {**{k:'VBUS' for k in('A4','B4','A9','B9')},**{k:'GND' for k in('A1','B1','A12','B12','S1')},'A5':'CC1','B5':'CC2','A6':'USB_DP','B6':'USB_DP','A7':'USB_DN','B7':'USB_DN','A8':None,'B8':None},(53.3,77.4,0),G)
r('R20','5.1k','CC1','GND',(50.2,69.8,90),G); r('R21','5.1k','CC2','GND',(56.4,69.8,90),G)
add('D4','Device','D_TVS','SMF5.0A','Diode_SMD:D_SOD-123F',{1:'VBUS',2:'GND'},(59.4,69.6,90),G)
add('D5','Local','ESD2','H5VUT2U',S23,{1:'USB_DN',2:'USB_DP',3:'GND'},(53.3,69.6,90),G)
r('R23','100k','VBUS','VBUS_SENSE',(60.4,59.6,180),G); r('R24','100k','VBUS_SENSE','GND',(60.4,61.2,0),G)
# ---------------------------------------------------------------- test pads
G='TEST PADS'
BACK=set()
for i,(n,x,y) in enumerate((('GND',54.2,19.0),('VBAT',35.2,7.45),('SYS',54.0,3.2),('+5V',48.25,16.3),('+3V3',61.6,26.2)),1):
    add(f'TP{i}','Connector','TestPoint',n,'TestPoint:TestPoint_Pad_D1.5mm',{1:n},(x,y,0),G)
NAME='hail-915-v18'
