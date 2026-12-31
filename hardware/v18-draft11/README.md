# Hail 915 board v18 draft 11 with case v12, 31 December 2026
Not ordered, not built. Replaces draft 10. Outside size 65 x 112.6 x 11.1 mm.

## Changed since draft 10
- **Placement file corrected. Do not use the one of draft 10 or older.** Nine small parts were turned the wrong way in it: Q1, Q2, Q4, Q5, Q11, U3, the springs J2 and J8 (all by a quarter turn) and U4 (half a turn). The positions of J4, J9 and U8 are corrected by up to 0.26 mm. The rotations were checked against the pad data of the JLCEDA/EasyEDA Official Library (https://lceda.cn/, https://easyeda.com). The factory's own preview before ordering is still the last check.
- The board itself, its wires, the parts and the gerbers are the same as in draft 10.
- **Case v12:** 0.2 mm more depth in the door for thicker BL-5C copies (up to about 5.9 mm), 1 mm more wall around the antenna socket, an 11 mm long Talk button for gloves, and a back cover that hooks in at the bottom and swings shut. It replaces v11, where the antenna socket could not be pushed in and the cover was hard to close.
- **[BUILD-GUIDE.md](BUILD-GUIDE.md)** shows every step with a picture. **[PARTS.md](PARTS.md)** is the one shopping list, for 2 and for 5.
- Checked against software v18: all 31 pins match, and it compiles for this board with both screen chips. The ready-made software file for older boards does not fit.
- FIRST-POWER-UP.md now covers the bare board, the radio and the antenna, with a listen-only test program.

## Changed since draft 8
- **Quieter screen wires:** 33 ohm resistors (R37, R38) at the ESP32 on the screen's clock and data lines. They slow the edges, because a harmonic of a 40 MHz clock lands at 920 MHz, inside the radio's band.
- **Cleaner antenna path:** the wire to the spare antenna socket J3 used to hang on the radio's antenna pad all the time. It now ends at an open solder link (JP1). Calculated, that wire could cost roughly 0.15 dB. Only if the radio's own socket turns out dead: fit J3 and close JP1 with a drop of solder.
- **GPS:** no wire crosses the ground copper right under the GPS antenna.
- No pin of the processor changed.

## Changed since draft 7
- **Swappable BL-5C battery** instead of a soldered 504050. Two spring contacts (YZF0027-21070-01, LCSC C5203985) on the board press on the battery's two outer contacts. The factory can fit them.
- **Battery door** in the back, opened by a fingernail notch, no tools. Two tongues on one side, two spring bars with catches on the other.
- **Wrong way round:** a battery put in backwards touches nothing. If the polarity is still wrong, two transistors (Q4, Q5) keep the board off. R33/R34 or R35/R36 choose which spring is plus, because the polarity still has to be confirmed on a real battery.
- **Lower cut-off:** 3.0 V instead of 3.4 V (U9). A BL-5C sags about 0.3 V while sending, and the old limit would have wasted about a third of its charge. The software limits have to follow.
- **More room for the motor and the GPS antenna**, see the table. The motor and speaker changed places, the GPS module moved up 1.8 mm, and diode D3 moved out of the antenna cable's way.
- No pin of the processor changed.

## Measured gaps
| Gap | mm |
| --- | --- |
| GPS antenna to the radio's solder pads | 1.4 (0.4 before) |
| GPS antenna to the radio | 2.25 |
| GPS antenna to the GPS module's solder pads | 1.0 (0.2 before) |
| GPS antenna to the back cover / battery / springs | 0.8 / 14.3 / 37 |
| Motor to the speaker | 3.7 |
| Motor to the screen edge, where the speaker wires pass | 1.15 |
| Motor to the battery, for its tape | 0.4 |
| Motor to the battery door / antenna socket | 5.3 / 14.6 |

Behind the GPS antenna there is only 0.8 mm of air and the plastic back. It looks out of the back of the case, since the screen covers the front.

## Battery
- Up to 1000 mAh, about two thirds of the 1500 mAh before. Cheap copies often hold less than the label says.
- Sending draws up to about 1.3 A for a moment. A maker's sheet allows 1.2 A for a 600 mAh BL-5C. Whether every copy's protection circuit allows the peak has to be tried.
- Messages stay saved during a swap. The clock comes back from GPS or from the other messenger. With USB plugged in it should stay on during a swap, which is not tested.

## Checked by computer
- All 389 pads match the circuit, no open connection, no spacing fault. Four courtyard overlaps are left on purpose.
- Narrowest line 0.15 mm, smallest hole 0.3 mm, copper 0.3 mm from the edge. 97 parts are placed by the factory.
- Every building step was tried in the 3D model, and an iron reaches every hand-made joint.
- Case v12, closed and with card opening: no collisions. Door and battery movement: free.

## Worst cases, calculated
| Battery, inside resistance | Open voltage at which full-power sending trips the 3.0 V cut-off |
| --- | --- |
| good, 0.15 ohm | about 3.45 V |
| middling, 0.25 ohm | about 3.6 V |
| poor copy, 0.35 ohm | about 3.7 V |

- Only long sending counts: the cut-off averages over about half a second. A poor battery can therefore switch off while talking with charge left. The software should send with less power, or stop talking, when the voltage under load gets low.
- The peak is then up to about 1.4 A, above the 1.2 A a maker's sheet allows for a 600 mAh BL-5C.
- USB plugged in or pulled out while sending, and the battery taken out on USB: no fault found on paper.
- Spare antenna wire: under 0.1 dB, whatever the exact layer spacing.
- **Bluetooth:** the ESP32's antenna sits about 1.4 mm behind the lower edge of the screen, so its range will be clearly shorter than that of a bare module. A phone in the same room should work, but that has to be tried. No other place on this board is free of the screen.

## Second sources, stock seen 31 December 2026
| Part | Fitted | Same footprint, if it runs out |
| --- | --- | --- |
| Voltage detector U9 | SSP61CC3002MR, C277924 | XC61CC3002MR-G C2456347 |
| Microphone U8 | T3902, C3171752 | SPH0641LM4H-1 C497724: same pins, outline and pad places, ground pad split in four |
| 3.3 V chip U3 | TLV75733PDYDR, C22399950 | TLV75733PDBVR C485517, but runs much hotter on USB |
| Card slot J9 | DM3AT-SF-PEJM5(21), C49260564 | the same slot, C597971, dearer |
| Battery springs | YZF0027-21070-01, C5203985, only 466 left | none found with the same shape |
| 5 V chip U4 | TPS61023DRLR, C919459, 1898 left | DRLT version C1852149, only 50 |

## Calculated losses and heat
- Copper between the battery and the radio, with the wide areas: about 20 milliohm. The battery itself has about 150, the three transistor stages about 100 together, so better copper would gain almost nothing.
- Charging from USB for a long time: the area around the charger gets about 37 C warmer than the air in the case, the 3.3 V chip about 18 C. Long talking: the 5 V chip about 30 C.
- Out of 100 other layouts tried, none was better by more than about 1 C or 5 milliohm.

## Not proven yet
1. Which outer contact of the BL-5C is plus.
2. The door catches in resin. Tough or ABS-like resin is safer than the standard one.
3. The bend of the screen ribbon, and the ribbon of the screen that arrives (check pins 5, 16, 37 = ground).
4. Bluetooth range behind the screen.
5. Speaker loudness, antenna details of the set that arrives.

## Files
PARTS.md, QUOTE.md, BUILD-GUIDE.md, FIRST-POWER-UP.md, kicad/, factory-files/, tools/. The case is in ../case-v12/: hail-915-case-v12.step to edit, NEW-CASE-RULES.md, and the print files (.stl).
