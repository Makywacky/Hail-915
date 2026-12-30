# Hail 915 board v16: build guide

Status: laid out, rule-checked and checked in 3D. **Never built.** Order the smallest batch first.

## Files
| File | For |
| --- | --- |
| hail-915-v16-gerbers.zip | the board, upload to JLCPCB |
| hail-915-v16-jlc-bom.csv, hail-915-v16-jlc-placement.csv | the factory soldering, upload to JLCPCB |
| hail-915-v16-assembly.step | 3D model of everything in place, open in Onshape |
| hail-915-v16.kicad_pro / _sch / _pcb | the design, KiCad 7 or newer |
| hail-915-v16-schematic.pdf | the circuit |

## Ordering at JLCPCB
1. Upload the gerbers. **4 layers**, 60.6 x 54.9 mm, quantity 5.
2. Thickness **1.0 mm**.
3. Colour **green**. JLCPCB's cheap assembly line (Economic) only takes 4-layer boards in green. Black needs the Standard line, which costs roughly US$36 more per order, plus edge rails because the board is under 70 mm.
4. Surface finish **HASL (with lead)**. The page can start on OSP, so change it: OSP is poor for hand soldering and for the bay contacts.
5. Min hole 0.3 mm. Leave the rest.
6. PCB Assembly on: Economic, top side, quantity 2, "Confirm parts placement" yes. Upload the two CSV files.
7. On the placement picture check, before paying:
   - U2, U3, U4, U5: pin 1 at the end the schematic shows
   - U7 (compass) and U8 (microphone): these two are new, so look at them twice. The microphone's round ring must sit on the round pad with the hole
   - D1, D2, D3, D8, D9, D4, D7: the band at the closed end of the outline
   - SW1 to SW3: tips off the sides
   - U9: pin 1 at the end the schematic shows

## Soldering by hand
All of these sit on the back, except the screen.
1. USB-C socket, ESP32-S3, radio.
2. Do the first power-up below, before the rest goes on.
3. GPS module flat on the board without its plastic spacer. Its row of pins goes to the marked holes.
4. Speaker, motor and battery wires, straight into their holes. Battery last, + to the square pad marked +.
5. **Cut the wire ends on the front flush, 0.4 mm at most.** Two speaker wires and the GPS 3V3 pin sit right behind the screen's touch connector, with 0.5 mm of room.
6. The screen: take off its loose P2 connector, push its 14 pins in from the front until the plastic touches the board (2.5 mm gap), solder on the back, trim to 1 mm.

The E32 has a small antenna socket and an antenna pad. Which of the two is live is not in its manual. Try the socket first. If the range is hopeless, solder a U.FL socket on J3 (COAX) and use that.

## First power-up
1. No battery, no screen, antenna fitted. Meter between BAT and GND: no short. Same for SYS, 5V and 3V3 (the five round pads).
2. Plug in USB. Expect SYS about 4.7 V, 3V3 3.3 V, 5V about 4.4 V (it rises to 5.0 V when the software switches the booster on), BAT about 4.2 V. The red light may flicker without a battery.
3. Best test for the cut-off, with a bench supply instead of the battery (current limit 0.5 A, no USB): start at 3.8 V, SYS must be on. Turn it down slowly: SYS must fall to 0 V near 3.45 V. Turn it up: SYS must come back near 3.6 V.
4. Check the battery's polarity with a meter before you solder it. A reversed battery is shorted by D8 until its own protection trips.
5. Never transmit without the antenna.

## Battery cut-off
When the battery falls to about **3.45 V**, the board cuts the power to everything by itself. No software is involved, so it also works when the software hangs.
- **The exact point** is 3.44 V by calculation. Because parts differ a little, expect 3.39 to 3.51 V.
- **Coming back:** by itself, once the battery is above about 3.6 V. So with an empty battery, plug in USB and give it a few minutes, like a phone. A very empty battery takes longer. The red light shows that it charges.
- **Without a battery** the board runs from USB, after about a second.
- **Sending** pulls the battery down a little. The board averages over about half a second, so short messages hardly count, but long talking can trip it when the battery would rest at 3.6 V. In the cold, or with an old battery, it trips earlier and may come back on right after.
- **What is left when off:** about 7 millionths of an amp, plus the leakage of the charger chip and one diode. Calculated, not measured. Do not leave it empty for many months.
- **This is not an on/off switch.** Above 3.45 V, off is the Power button (deep sleep).
- How it works: U9 is a 3.4 V detector. R30 and C27 average its input, and its own small current through R30 adds 0.04 V. While the battery is good, U9 keeps Q12 on, and Q12 holds the gate of Q11 low. Q11 feeds everything. R31 and C28 switch on softly, about 3 A at the peak in simulation. R29 keeps Q11 shut otherwise.

## Pin map
| GPIO | Signal | GPIO | Signal |
| --- | --- | --- | --- |
| 0 | Talk button, active low, wakes, boot select | 18 | I2S word clock |
| 1 | Microphone data | 19 / 20 | USB D- / D+ |
| 2 | USB voltage / 2 (ADC) | 21 | Radio MISO |
| 3 | GPS TX into the ESP32, 9600 baud | 38 | Radio DIO0 |
| 4 | Power button, active low, wakes | 39 | Screen backlight (PWM) |
| 5 | 5 V booster on | 40 | Radio DIO1 |
| 6 | Peripherals on, **active low** | 41 | Screen / SD MISO |
| 7 | Battery voltage / 2 (ADC) | 42 | I2C SCL (touch, compass) |
| 8 | Amplifier on | 43 | SD card CS |
| 9 | Radio RXEN | 44 | I2C SDA |
| 10 | Radio TXEN | 45 | Screen / SD clock |
| 11 | Radio NSS | 46 | Vibration motor |
| 12 | Radio SCK | 47 | Screen DC |
| 13 | Screen CS | 48 | Screen / SD MOSI |
| 14 | Radio MOSI | 35 to 37 | used by the module's memory |
| 15 | Module bay on | | |
| 16 | Speaker data | | |
| 17 | I2S bit clock | | |

## Rules for the software
- **Transmit:** booster on (GPIO5), wait 3 ms, RXEN low, TXEN high, send. Then TXEN low, booster off.
- **Listen:** RXEN high, TXEN low, booster off. The radio then runs straight from the battery. Below 3.6 V keep the booster on.
- **Off with the Power button** is deep sleep: radio in sleep mode, RXEN and TXEN low, peripherals off. About 0.1 mA. At about 3.45 V the board cuts the power itself, without warning the software, so save as you go.
- Before switching the peripherals off, set every pin that goes to them low or floating.
- **Bay on** needs the booster on first. The USB-C data lines are cut while the bay is on. Charging goes on.
- To talk to a computer over USB-C, take the module out of the bay first.
- Hold the button on the left side (Talk) and tap Reset for update mode, also when the two buttons are swapped for right-hand use.
- The radio has no reset line (it resets itself at power-up). Use DIO1 for the hop signal. The touch panel has no interrupt line, so poll it.
- Full 1 W in Canada is for hopping over 50 or more channels in 902 to 928 MHz (RSS-247). The anti-jam hopping needs that anyway.

- The microphone shares the amplifier's clock, so never record and play at the same time.

## Case
Outside 65 x 111.6 x 15 mm, inside 62 x 108.6 mm. From the back: 1.0 back cover, 7.55 of room (board face 5.05 from the cover), 6.45 screen. Positions from the inside top left, seen from the front, in mm:

| What | Where |
| --- | --- |
| Screen board | 60.88 x 108, at x 0.56, y 0.3 |
| Main board | x 0.7 to 61.3, y 53.4 to 108.3, corners radius 2 |
| Screws M2.5 | (3.6, 105.4) (3.6, 78.6) (58.5, 56.3) |
| Battery | x 20.7 to 61.7, y 0.5 to 52.5, 5.2 thick, no wider than 41 |
| Speaker | x 0.2 to 20.2, y 12.7 to 42.7, 7 thick, sound to the back |
| Antenna hole | centre x 4.9, top wall, 6.4 mm, axis 3.5 mm in front of the back cover |
| GPS antenna | room for 11 x 16 x 3.9 at x 27 to 43, y 60.5 to 71.5 |
| Talk button | left side, y 69.4 |
| Power / reset | right side, y 63.7 / y 72.2 (reset is a pinhole) |
| Charge light | left side, y 87.9 |
| Microphone | x 9.3, y 104.7, hole in the board opens to the back |
| USB-C | bottom, x 54.5 |
| Module bay contacts | centre of the back (31, 56): four pads 1.8 x 4 mm, 2.54 apart |

- The antenna socket's nut needs a pocket 0.55 mm deep in the back cover or the metal above it.
- Leave the back over the GPS antenna, the ESP32 antenna (right side, y 76 to 95) and the bay in plastic or glass, not metal.
- The screen's back has a small unused connector (P2) that must come off.
