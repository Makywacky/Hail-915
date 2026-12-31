# First power-up of board v18 draft 10
Values are calculated, not measured. You need a multimeter. A bench supply with a current limit helps a lot.
Test pads: TP1 = GND, TP2 = BAT, TP3 = SYS, TP4 = 5V, TP5 = 3V3.

## 1. Before any power
Radio, ESP32 and USB-C soldered, no battery, no screen, antenna on the radio. Measure from TP1 to TP2, TP3, TP4 and TP5. None may read close to 0 ohm. If one does, stop and look for a solder bridge.

## 2. USB only
Plug in a USB power adapter.

| Pad | Expect |
| --- | --- |
| TP3 SYS | about 4.7 V, after about a second |
| TP5 3V3 | 3.3 V |
| TP4 5V | about 4.4 V, and 5.0 V once the software turns the booster on |
| TP2 BAT | about 4.2 V. The red light may flicker without a battery |

If something gets too hot to touch, unplug it.

## 3. Which battery contact is plus
1. Set the meter to DC volts and measure across the two outer contacts of the BL-5C. A good one shows 3.6 to 4.2 V. A minus sign means the red probe is on minus.
2. Hold the battery the way it goes into the case. The contact that meets the inner spring (J2, nearer the middle of the board) has to be plus.
3. If it is the outer one, move R33 and R34 to R35 and R36. Never fit all four.

## 4. Battery only
Unplug USB, put in the battery, wait a second. TP2 and TP3 should be nearly the same as the battery, TP5 3.3 V. If TP2 stays near 0 V, the polarity is wrong. Nothing is broken: take the battery out and go back to step 3. Do not plug in USB while it is wrong.

## 5. Battery cut-off
Best with a bench supply (limit 0.5 A) on the two springs, no USB. Start at 3.8 V, SYS is on. Turn it down slowly: SYS must drop to 0 V near 3.05 V. Turn it up: SYS must come back near 3.2 V.

## 6. Screen
First check pins 5, 16 and 37 of the ribbon: they are ground. Then follow ASSEMBLY.md.

## 7. Peak current of the battery
Send a long voice message with the battery nearly full and watch TP3. If the messenger switches off while sending, that battery's protection gives up too early. Try another brand.

Never send without the antenna.
