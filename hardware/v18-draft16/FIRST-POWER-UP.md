# First power-up of board v18 draft 16
Never tried on a real board. Values are calculated; those marked (guess) are estimates.

**You need** a bench supply with a current limit, a multimeter, a 1 kohm resistor, a USB-C cable and a computer.
**Test pads:** TP1 = GND, TP2 = BAT, TP3 = SYS, TP4 = 5V, TP5 = 3V3.

**Rules**
- Never connect the bench supply and USB together. The charger would push current into the supply.
- "Stop" means: power off, wait a minute, find the cause. Do not raise the current limit.
- Stop at once for smoke, smell or a part too hot to touch.
- The normal software sends by itself 3 to 4 seconds after it starts. Do not load it before step 5, and never without the antenna.
- Finish one board before starting the second.

## 1. Bare board from the factory
Solder nothing yet, so a factory fault costs only the board.

| Do | Expect | Stop if |
| --- | --- | --- |
| Look at the parts with a magnifier, above all Q1, Q2, Q4, Q5, Q11, U3, U4 and the two springs | Legs sit on their pads, no bridges | A part is turned or missing |
| No power. Resistance from TP1 to TP2, TP3, TP4, TP5 | Climbs, then stays above 1 kohm (guess) | Below 100 ohm |
| Bench supply 3.80 V, limit 0.10 A, plus on spring J8 (the outer one, next to the case wall), minus on J2 (inner) | Under 1 mA after a second (guess) | Over 10 mA |
| Measure TP2 and TP3 | TP2 3.80 V, TP3 within 0.05 V of it | TP3 is 0 V |
| Measure TP5 | 3.25 to 3.35 V | Outside that. Do not fit the ESP32 |
| Measure TP4. The booster is off | 3.4 to 3.75 V (guess) | Above 4 V |

## 2. Battery cut-off
Hold the 1 kohm resistor between TP3 and TP1. Wait 3 seconds after every change, because the board averages the voltage.

| Do | Expect | Stop if |
| --- | --- | --- |
| Go down from 3.80 V to 3.15 V in 0.05 V steps | TP3 follows TP2 | TP3 drops above 3.15 V |
| Go on in 0.01 V steps | TP3 drops to 0 V near 3.05 V | Still on at 2.90 V, or it flickers |
| Go up in 0.01 V steps | TP3 comes back near 3.2 V | Still off at 3.45 V |
| Swap the two supply wires for a moment | TP3 stays 0 V, almost no current | Any current over 10 mA |

## 3. USB-C, ESP32, radio
Bench supply off. Solder one part, then test.

| Do | Expect | Stop if |
| --- | --- | --- |
| USB-C socket on. Resistance TP2 and TP3 to TP1 | As in step 1 | Below 100 ohm |
| Plug in USB, wait 2 s | TP2 about 4.2 V, TP3 about 4.7 V, TP4 about 4.4 V, TP5 3.3 V. The red light may flicker without a battery | TP2 above 4.3 V, TP3 above 5.2 V |
| Unplug, solder the ESP32. Resistance TP5 to TP1 | Above 1 kohm (guess) | Below 100 ohm |
| Plug into the computer. Hold Talk, tap Reset, let go | A new USB serial port appears | No port after two tries with a data cable |
| Unplug, solder the radio. Resistance TP4 to TP1 | Above 1 kohm (guess) | Below 100 ohm |

## 4. Is the radio's antenna socket live?
The radio's manual does not say whether its socket or its solder pad is connected. A similar module of the same maker uses the pad unless it is changed. This test only listens.

1. Look near the socket for a tiny resistor with an empty place beside it, and take a photo.
2. Load `hail915_listen_only-v2.ino` over USB and open the serial monitor at 115200. It should say "radio ok". "NOT FOUND" means bad solder joints at the radio.
3. Put something that sends on 902 to 928 MHz a few metres away, such as a wireless weather station. Note three "loudest" values without the antenna and three with it on the radio's socket. Do it twice.

| Result | Meaning |
| --- | --- |
| At least 10 dB louder with the antenna (guess) | The socket is live. Leave J3 empty and JP1 open |
| No difference | The socket is probably dead. Fit a U.FL socket on J3, close JP1 with solder, and repeat with the antenna on J3 |
| Neither the socket nor J3 is louder | Not proven. Do not load the normal software |

## 5. First sending
Antenna on the proven connection, USB charger or port of at least 1.5 A.

| Do | Expect | Stop if |
| --- | --- | --- |
| Load `firmware/hail-915-board18-ili9488.bin` at address 0x0 (or `hail-915-board18-st7796.bin` if the screen has that chip). Made for draft 12 or later. On draft 16 the GPS gives one position a second until the software sets it to 10 | "radio ok", no restarts | It restarts again and again |
| Meter on TP4, hold the maximum, wait 30 s | Jumps to about 5.06 V while it calls | Above 5.3 V |
| Touch the radio for a minute | Lukewarm at most | Hot |
| USB out, bench supply on the springs at 3.80 V, limit 2 A | Works as on USB | It switches on and off by itself |

## 6. Check the battery
1. Meter on DC volts across the two outer contacts of the BL-5C. A good one shows 3.6 to 4.2 V. A minus sign means the red probe is on minus.
2. Hold the battery the way it goes into the case. The contact that meets the outer spring J8 has to be plus.
3. If it is the inner one, move R35 and R36 to R33 and R34. Never fit all four.
4. USB out, battery in. TP2 and TP3 should be nearly the battery's voltage. If TP3 stays 0 V, the polarity is wrong. Nothing is broken, but do not plug in USB in that state.
5. Plug in USB and stay with it for the first charge. The red light is on and TP2 ends at 4.14 to 4.26 V. Stop if it goes over 4.27 V.

## 7. The rest
1. GPS antenna, speaker and motor one at a time, power off before each. TP5 stays at 3.25 to 3.35 V.
2. Flashlight: with the normal software, switch the torch on. The LED lights, TP4 shows about 5.06 V, and the battery supplies roughly 180 mA more. If it stays dark, check the LED's direction. Leave it on for 30 minutes once: warm is fine, too hot to touch is not. Listen test: the signal numbers of a second Hail should not get worse with the light on. The light goes out while the radio sends, that is intended.
3. Screen: first check that pins 5, 16 and 37 of the ribbon are ground, then follow BUILD-GUIDE.md.
4. The radio starts at low power. Raise it one step at a time: Settings, Signal, then Middle, then Full. Repeat the battery test at each step. The serial parts check shows how often the software had to lower the power for a weak battery.
5. Send a long text and a long voice message with a nearly full battery, then with a half-empty one. If the messenger switches off while sending, that battery is too weak for the peak. Try another brand.
6. Motion sensor: an I2C scan shows 0x30 (compass), 0x42 (GPS), 0x48 (touch) and 0x6A (motion). Held upright, its X axis reads about +1 g.
7. Compass: lay the messenger flat, screen up, away from metal. The field should point steeply down, in Canada. Turn it slowly all the way round: the direction has to follow. Compare with a phone after calibrating.
8. GPS: outside with a clear sky, back of the messenger up. The first position should come within about a minute. Note the number of satellites with the case open and closed.
9. Bluetooth: walk away from the phone with the case closed and note where it drops.
