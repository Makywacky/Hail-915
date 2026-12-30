# Hail 915 v15 schematic, for the board that fits behind the 4 inch MSP4031 screen (about 60.6 x 54.9 mm).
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
add('J2','Connector_Generic','Conn_01x02','BATTERY 1S LiPo, wires soldered in','Local:PADS_1x02',{1:'VBAT',2:'GND'},(31,3.2,270),G)
add('U2','Local','TP4056','TP4056','Package_SO:SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm_ThermalVias',{1:'GND',2:'ISET',3:'GND',4:'VBUS',5:'VBAT',6:None,7:'CHG',8:'VBUS',9:'GND'},(40.2,14.4,180),G)
c('C1',u10,'VBUS',(45.4,12.5,0),G); c('C2',u22,'VBAT',(34.6,12.5,180),G)
r('R1','2k','ISET','GND',(45.4,15.0,0),G); r('R2','2k','VBUS','GND',(45.4,10.4,0),G)
pfet('Q1','VBUS','SYS_RAW','VBAT',(36.6,4.2,180),G)
ss34('D1','SYS_RAW','VBUS',(43.9,5.8,270),G)
ss34('D9','SYS_RAW','VBAT',(40.3,5.8,270),G)      # keeps SYS up while Q1 is still switching over after USB is unplugged
ss34('D8','VBAT','GND',(30.4,9.6,180),G)      # battery plugged in backwards: this conducts and the battery's own protection trips
r('R25','2k','VBAT','LED_A',(3.2,9.4,270),G); add('D7','Device','LED','RED charging','LED_SMD:LED_0603_1608Metric',{1:'CHG',2:'LED_A'},(1.4,9.4,90),G)
c('C3',u22,'SYS_RAW',(38.9,1.3,0),G)
r('R3','100k','VBATS','BAT_SENSE',(31.95,13.0,270),G); r('R4','100k','BAT_SENSE','GND',(30.15,13.0,90),G); c('C23',n100,'BAT_SENSE',(28.35,13.0,90),G)
# ---------------------------------------------------------------- battery cut-off
# U9 compares the battery (through R31 / R32) with its own 1.242 V reference. Battery good: its open-drain output pulls the gates low, Q11 and Q12 conduct.
# Below 3.44 V it lets go, R29 shuts both transistors and nothing behind them has power. R33 gives the gap: the battery must reach 3.63 V to switch on again by itself.
# C28 averages over about 0.2 s, so the short dip of a transmission does not count. With USB plugged in Q13 switches everything on, whatever the battery does.
G='BATTERY CUT-OFF'
add('U9','Local','TLV3011','TLV3011','Package_TO_SOT_SMD:SOT-23-6',{1:'PWR_SW',2:'GND',3:'CUT_REF',4:'CUT_IN',5:'CUT_REF',6:'SYS_RAW'},(0,0,0),G)
r('R31','560k','VBAT','CUT_IN',(0,0,0),G); r('R32','300k','CUT_IN','GND',(0,0,0),G); r('R33','10M','SYS','CUT_IN',(0,0,0),G); c('C28','1u','CUT_IN',(0,0,0),G)
nfet('Q13','CUT_USB','GND','PWR_SW',(0,0,0),G); r('R34','10k','VBUS','CUT_USB',(0,0,0),G)
r('R30','10k','PWR_G','PWR_SW',(0,0,0),G); r('R29','1M','SYS_RAW','PWR_G',(0,0,0),G); c('C27',n100,'SYS_RAW',(0,0,0),G,'PWR_G')
pfet('Q11','PWR_G','SYS_RAW','SYS',(0,0,0),G)      # everything except:
pfet('Q12','PWR_G','VBAT','VBATS',(0,0,0),G)       # amplifier and battery voltage reading
# ---------------------------------------------------------------- 3.3 V, on unless the battery cut-off has tripped
G='3.3 V'
add('U3','Regulator_Linear','TLV75733PDBV','TLV75733PDBV','Package_TO_SOT_SMD:SOT-23-5',{1:'SYS',2:'GND',3:'SYS',4:None,5:'+3V3'},(57.6,20.2,270),G)
c('C4',u22,'SYS',(57.6,16.9,180),G); c('C5',u22,'+3V3',(59.4,24.2,90),G)
pfet('Q2','PER_G','+3V3','3V3P',(50.2,20.6,180),G)
r('R6','10k','PER_G','PER_EN',(52.2,24.2,270),G); r('R5','100k','+3V3','PER_G',(50.4,24.2,90),G); c('C6',n100,'+3V3',(48.6,24.2,90),G,'PER_G')
c('C7',u22,'3V3P',(46.8,24.2,270),G)
# ---------------------------------------------------------------- 5 V, only on to transmit or to feed the bay
G='5 V (TRANSMIT + BAY)'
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
add('U6','Local','E32-900M30S','E32-900M30S','Local:E32-900M30S',{**{i:'GND' for i in(1,2,3,4,5,11,12,17,18,26,28)},6:'LORA_RXEN',7:'LORA_TXEN',8:None,9:'+5V',10:'+5V',13:None,14:None,15:None,16:None,19:'LORA_DIO1',20:'LORA_DIO0',21:None,22:'LORA_MISO',23:'LORA_MOSI',24:'LORA_SCK',25:'LORA_NSS',27:'RF_ANT'},(20,67.7,270),G)
add('J3','Connector','Conn_Coaxial','COAX (only if the radio socket is dead)','Connector_Coaxial:U.FL_Hirose_U.FL-R-SMT-1_Vertical',{1:'RF_ANT',2:'GND'},(11.2,50.8,90),G)
c('C12',u10,'+5V',(42.6,75.4,0),G); c('C13',u10,'+5V',(42.6,77.2,0),G); c('C14',n100,'+5V',(42.6,79.0,0),G)
r('R10','10k','LORA_TXEN','GND',(29.6,32.4,180),G); r('R11','10k','LORA_RXEN','GND',(29.6,30.4,180),G)
# ---------------------------------------------------------------- MCU
G='ESP32-S3'
e={1:'GND',2:'+3V3',3:'ESP_EN',4:'PWR_BTN',5:'5V_EN',6:'PER_EN',7:'BAT_SENSE',8:'BAY_ON',9:'I2S_DOUT',10:'I2S_BCLK',11:'I2S_WS',12:'AMP_EN',13:'USB_DN',14:'USB_DP',15:'GPS_TX',16:'VIB',17:'LORA_RXEN',18:'LORA_TXEN',19:'LORA_NSS',20:'LORA_SCK',21:'LCD_CS',22:'LORA_MOSI',23:'LORA_MISO',24:'LCD_DC',25:'LCD_MOSI',26:'LCD_SCK',27:'TALK',28:None,29:None,30:None,31:'LORA_DIO0',32:'LCD_BL',33:'LORA_DIO1',34:'LCD_MISO',35:'I2C_SCL',36:'I2C_SDA',37:'SD_CS',38:'VBUS_SENSE',39:'I2S_DIN',40:'GND',41:'GND'}
add('U1','RF_Module','ESP32-S3-WROOM-1','ESP32-S3-WROOM-1-N16R8','RF_Module:ESP32-S3-WROOM-1',e,(53.1,38.5,270),G)
c('C15',n100,'+3V3',(57.6,24.2,90),G)
r('R12','10k','+3V3','ESP_EN',(55.8,24.2,270),G); c('C16',n100,'ESP_EN',(54.0,24.2,90),G)
add('SW3','Switch','SW_Push','EVQP7J01P RESET','Button_Switch_SMD:SW_SPST_EVQP7A',{1:'GND',2:'ESP_EN'},(64,21.6,90),G)
# ---------------------------------------------------------------- buttons
G='BUTTONS'
add('SW1','Switch','SW_Push','EVQP7J01P POWER','Button_Switch_SMD:SW_SPST_EVQP7A',{1:'GND',2:'PWR_BTN'},(64,12,90),G); r('R13','100k','+3V3','PWR_BTN',(62.3,16.8,0),G)
add('SW2','Switch','SW_Push','EVQP7J01P TALK','Button_Switch_SMD:SW_SPST_EVQP7A',{1:'GND',2:'TALK'},(2,17,270),G); r('R14','10k','+3V3','TALK',(36.6,48.4,0),G)
# ---------------------------------------------------------------- screen (LCDWiki MSP4031 14-pin order), plugs straight in
G='SCREEN'
add('J4','Connector_Generic','Conn_01x14','MSP4031 4.0 inch','Local:SCREEN_1x14',{1:'3V3P',2:'GND',3:'LCD_CS',4:'SCR_RST',5:'LCD_DC',6:'LCD_MOSI',7:'LCD_SCK',8:'LCD_BL',9:'LCD_MISO',10:'I2C_SCL',11:'SCR_RST',12:'I2C_SDA',13:None,14:'SD_CS'},(16.49,53.8,90),G)
c('C17',u22,'3V3P',(15.0,49.8,90),G)
r('R15','100k','3V3P','SCR_RST',(15.4,46.2,0),G); c('C18',n100,'SCR_RST',(19.0,46.2,0),G)
# ---------------------------------------------------------------- GPS, compass + expansion
G='GPS + COMPASS'
add('J7','Connector_Generic','Conn_01x05','GPS ATGM336H','Local:PADS_1x05',{1:'3V3P',2:'GND',3:'GPS_TX',4:None,5:None},(6.3,25.6,90),G)
add('U7','Local','QMC5883P','QMC5883P','Package_LGA:LGA-16_3x3mm_P0.5mm',{1:'I2C_SCL',2:'3V3P',9:'GND',10:'MAG_C1',11:'GND',16:'I2C_SDA',**{i:None for i in(3,4,5,6,7,8,12,13,14,15)}},(0,0,0),G)
c('C24',u10,'MAG_C1',(0,0,0),G); c('C25',n100,'3V3P',(0,0,0),G)
r('R16','5.1k','3V3P','I2C_SCL',(55.32,60.5,90),G); r('R17','5.1k','3V3P','I2C_SDA',(57.86,60.5,90),G)
# ---------------------------------------------------------------- sound
G='SOUND'
add('U5','Local','NS4168','NS4168','Package_SO:HSOP-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.1mm_ThermalVias',{1:'AMP_EN',2:'I2S_WS',3:'I2S_BCLK',4:'I2S_DOUT',5:'SPK_N',6:'VBATS',7:'GND',8:'SPK_P',9:'GND'},(17.5,4.4,180),G)
c('C19',u22,'VBATS',(12.2,4.4,270),G); c('C20',n100,'VBATS',(10.4,4.4,270),G); r('R18','100k','AMP_EN','GND',(18.6,8.4,180),G)
add('J6','Connector_Generic','Conn_01x02','SPEAKER 8R 2W','Local:PADS_1x02',{1:'SPK_N',2:'SPK_P'},(8.0,3.1,0),G)
# bottom-port microphone. It shares the amplifier's bit clock: talking and playing never happen at once
add('U8','Local','T3902','T3902','Sensor_Audio:Knowles_LGA-5_3.5x2.65mm',{1:'I2S_DIN',2:'GND',3:'GND',4:'I2S_BCLK',5:'3V3P'},(0,0,0),G)
c('C26',n100,'3V3P',(0,0,0),G)
add('J5','Connector_Generic','Conn_01x02','VIBRATION MOTOR','Local:PADS_1x02',{1:'3V3P',2:'VIB_K'},(14.6,39.6,0),G)
ss34('D3','3V3P','VIB_K',(18.6,40.9,270),G); nfet('Q10','VIB','GND','VIB_K',(22.6,41.6,180),G); r('R19','100k','VIB','GND',(22.6,38.4,180),G)
# ---------------------------------------------------------------- USB-C port
G='USB-C PORT'
add('J1','Connector','USB_C_Receptacle_USB2.0_16P','USB-C 16P','Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12',
 {**{k:'VBUS' for k in('A4','B4','A9','B9')},**{k:'GND' for k in('A1','B1','A12','B12','S1')},'A5':'CC1','B5':'CC2','A6':'USBC_DP','B6':'USBC_DP','A7':'USBC_DN','B7':'USBC_DN','A8':None,'B8':None},(53.3,77.4,0),G)
r('R20','5.1k','CC1','GND',(50.2,69.8,90),G); r('R21','5.1k','CC2','GND',(56.4,69.8,90),G)
add('D4','Device','D_TVS','SMF5.0A','Diode_SMD:D_SOD-123F',{1:'VBUS',2:'GND'},(59.4,69.6,90),G)
add('D5','Local','ESD2','H5VUT2U',S23,{1:'USBC_DN',2:'USBC_DP',3:'GND'},(53.3,69.6,90),G)
r('R23','100k','VBUS','VBUS_SENSE',(60.4,59.6,180),G); r('R24','100k','VBUS_SENSE','GND',(60.4,61.2,0),G)
# USB-C data switches: on whenever USB power is present and the bay is off, so a charger can never disturb a module in the bay
nfet('Q7','USBC_G','USBC_DN','USB_DN',(50.8,65.3,90),G); nfet('Q8','USBC_G','USBC_DP','USB_DP',(54.6,65.3,90),G)
nfet('Q9','BAY_ON','GND','USBC_G',(47.0,65.3,90),G); r('R22','10k','VBUS','USBC_G',(48.4,69.8,90),G)
# ---------------------------------------------------------------- module bay on the back
G='MODULE BAY (BACK)'
add('J10','Connector_Generic','Conn_01x04','USB MODULE BAY','Local:USB_BAY_1x04',{1:'BAY_5V',2:'USB_DN',3:'USB_DP',4:'GND'},(33,13.9,180),G)
pfet('Q3','BAY_G','+5V','BAY_5V',(37.0,20.4,180),G); r('R26','100k','+5V','BAY_G',(39.7,20.4,270),G); c('C21',n100,'+5V',(41.3,20.4,270),G,'BAY_G')
r('R27','10k','BAY_G','BAY_GD',(42.9,20.4,90),G); nfet('Q4','BAY_ON','GND','BAY_GD',(45.8,20.4,180),G); r('R28','100k','BAY_ON','GND',(45.0,24.2,90),G)
add('D6','Local','ESD2','H5VUT2U',S23,{1:'USB_DN',2:'USB_DP',3:'GND'},(33.0,18.4,270),G); c('C22',u10,'BAY_5V',(33.3,21.1,180),G)
# ---------------------------------------------------------------- test pads
G='TEST PADS'
BACK={'J10'}
for i,(n,x,y) in enumerate((('GND',54.2,19.0),('VBAT',35.2,7.45),('SYS',54.0,3.2),('+5V',48.25,16.3),('+3V3',61.6,26.2)),1):
    add(f'TP{i}','Connector','TestPoint',n,'TestPoint:TestPoint_Pad_D1.5mm',{1:n},(x,y,0),G)
NAME='hail-915-v15'
