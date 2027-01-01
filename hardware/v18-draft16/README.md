# Hail 915 board v18 draft 16 with case v14, 1 January 2027
Not ordered, not built. Replaces draft 15. Outside size 65 x 112.6 x 11.1 mm, as before.

## Changed since draft 15
- **Compass (U12), MEMSIC MMC5983MA** (LCSC C404329), so the messenger knows which way it points while you stand still. The factory fits it. It has no legs and its pads are hidden under it, so it is not a part for a soldering iron. C39 and C40 belong to it.
- **Place:** at the edge above the Talk button, 71 mm from the speaker, 63 mm from the motor, 46 mm from the battery springs.
- **Wires:** on the I2C wires (SDA GPIO44, SCL GPIO42) at address **0x30**, on the switched 3.3 V (GPIO6 low = on). Its product number register 0x2F reads 0x30. Its interrupt pin is not connected. No processor pin changed.
- **Axes, messenger upright and seen from the front:** the compass has X to the left, Y up and Z out of the screen. In the axes of the motion sensor (X up, Y right, Z out of the back) a reading is (Y, -X, -Z). This comes from the drawing in the data sheet, which shows the directions after a SET. Check the signs on the first board: in Canada the earth's field points steeply down.
- **It has to be calibrated** by turning the messenger around in the hand. The magnets and steel in the messenger are always at the same place, so that removes them. A compass points to magnetic north, which is roughly 10 degrees west of true north around Toronto, so the software has to add that for the map.
- Transistor Q10 moved up 3 mm to make room. The case stays v14.

### How much the messenger disturbs its own compass (calculated, worst case)
| Source | Effect |
| --- | --- |
| Speaker magnet, motor magnet | up to 21 and 30 uT, steady, removed by calibration. The chip measures up to 800 uT |
| Screen light, processor | under 0.5 degrees |
| Flashlight | up to 1.2 degrees |
| USB charging | up to 1.8 degrees |
| Radio while sending | up to 2.3 degrees, so the software should not read it then |
| Motor while buzzing | up to 2.8 degrees, and it shakes, so do not read it then |
| Steel in the screen frame, radio lid, card slot and buttons | not known, has to be measured. The screen frame is the closest large piece |

The sizes of the two magnets are guesses. tools/compass_field.py has the numbers.

## Changed in draft 15, since draft 14
- **New GPS: u-blox MAX-M10S (U11), soldered on the board by the factory.** It replaces the ATGM336H module. Its data sheet gives 10 positions a second with GPS, Galileo and GLONASS or BeiDou together (5 with all four), 1.5 m accuracy, and it holds weaker signals (-167 dBm instead of -162). It runs on 3.3 V and takes about 12 mA while tracking, where the old one took up to 25 mA. Those currents are typical values; 10 positions a second may take a little more.
- **Much bigger GPS antenna (AE1): ceramic, 18 x 18 x 4 mm**, where the old one was 11 x 16 mm. One pin goes straight through the board, 9 mm of 50 ohm wire leads to the chip, and the amplifier and filter are inside the chip. The antenna sits flat on the ground copper of the board.
- **Why not 25 x 25 mm:** the strip beside the battery is 25.6 mm wide. An antenna that size would touch the battery side and leave no way for the radio antenna's cable. Ready-made M10 modules with an 18 x 18 mm antenna are about 6 mm thick or more and would make the case thicker.
- **Set-up by software:** the chip starts at 1 position a second and 9600 baud. It is set to 10 a second over the I2C wires (SDA GPIO44, SCL GPIO42, address **0x42**), and still sends its positions to GPIO3. No processor pin changed. Without new software it works like the old GPS, once a second.
- Its memory stays powered while the messenger sleeps (about 32 uA), for quick starts.
- Moved to make room: speaker amplifier U5, C19, C20, C27, R18, R30, Q12 and test pad TP3. New: C37, C38. J7 is gone.
- **Case v14:** only the back cover is different. It is 0.3 mm thinner behind the GPS antenna, so 0.8 mm of air stays there, and it has a 0.5 mm deep groove for the radio antenna's cable. Over the radio there was only 0.9 mm of room before, too little for a cable of 1.1 to 1.4 mm.

## Changed in draft 14, since draft 13
- **Brighter flashlight, about twice the light.** The LED is now a 0.5 W white 2835, Honglitronic HL-AM-2835D1W-S1-08-HR3 (LCSC C210324): 65 lumens typical at 150 mA, the same pads and direction as before. Four 68 ohm resistors instead of two (R39, R40, R42, R43) give it about 120 mA, which is about 50 lumens. It stays under the LED's limit of 150 mA even with the lowest LED voltage. Roughly a third of the light leaves the hole (estimate). A 0.2 W LED must not be fitted any more, it would get too much current.
- The light draws about 180 mA from the battery. **The software switches it off while the radio sends**, so the peak on the battery stays as it was.
- **Motion sensor (U10)**, ST LSM6DS3TR-C: acceleration and turning, no compass. The factory fits it. It sits by the Talk button on the touch chip's I2C wires (SDA GPIO44, SCL GPIO42) at address **0x6A**, its identity register 0x0F reads 0x6A. It is on the switched 3.3 V supply (GPIO6 low = on). Its interrupt pins are not connected, because no processor pin is free, so it cannot wake the messenger from deep sleep.
- Sensor axes, messenger upright and seen from the front: X points up, Y points right, Z points out of the back.
- No processor pin changed.

## Changed in draft 13, since draft 12
- **Motor and speaker joints (J5, J6) moved out of the antenna cable's way.** In draft 12 the motor joints sat right behind the antenna socket, where the cable has to bend. Now all four joints sit side by side between the light and the cable, with about 2.4 mm free beside the cable. The four pads are narrower for that, 1.3 x 2.8 mm.
- **Battery plus is now the outer spring J8.** The label of the chosen BL-5C shows plus at the outer contact, so the links R35 and R36 are fitted and R33 and R34 stay empty. A label is not proof: measure the real battery first. If the inner contact is plus after all, only two lines of the parts file and placement file change, not the board.
- Every other part, wire and processor pin is as in draft 12. The same software fits.

## Changed in draft 12, since draft 11
- **Flashlight LED (D10)** on the back of the board, near the top. It shines through a hole in the back cover, so no wire goes to the cover. The hole is 7 mm wide outside; its middle is 18.9 mm from the antenna-side edge of the case and 15.7 mm from the top edge. An antenna up to about 15 mm thick, folded straight down over the back, stays beside it.
- The LED of that draft was a white 2835, Honglitronic HL-AM-2835H489W-S1-08HL-HR3 (LCSC C210314): 27 lumens typical at 60 mA by its data sheet. That board gave it about 56 mA. Roughly a third of the light leaves the hole (estimate), as a spot of about 70 degrees.
- New small parts: transistor Q13, resistors R39, R40 and R41, capacitor C35. The factory fits them. You solder the LED itself.
- **GPIO15 now switches the LED** (high = on). It was the touch interrupt, which the software never used. The LED hangs on the 5 V booster, so GPIO5 has to stay on with it. **The ready-made board 18 software with the flashlight needs draft 12 or later. Do not use it with draft 11.**
- The pads for the motor (J5) and the speaker (J6) moved to make room. Every other part and wire is as in draft 11.
- **Case v13:** the hole for the light, with a collar inside. Only the back cover is different from v12.

## Changed in draft 11, since draft 10
- **Placement file corrected. Do not use the one of draft 10 or older.** Nine small parts were turned the wrong way in it: Q1, Q2, Q4, Q5, Q11, U3, the springs J2 and J8 (all by a quarter turn) and U4 (half a turn). The positions of J4, J9 and U8 are corrected by up to 0.26 mm. The rotations were checked against the pad data of the JLCEDA/EasyEDA Official Library (https://lceda.cn/, https://easyeda.com). The factory's own preview before ordering is still the last check.
- The board itself, its wires, the parts and the gerbers were the same as in draft 10.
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
- **Wrong way round:** a battery put in backwards touches nothing. If the polarity is still wrong, two transistors (Q4, Q5) keep the board off. Links choose which spring is plus: R35/R36 (fitted) for the outer one, R33/R34 for the inner one.
- **Lower cut-off:** 3.0 V instead of 3.4 V (U9). A BL-5C sags about 0.3 V while sending, and the old limit would have wasted about a third of its charge. The software limits have to follow.
- **More room for the motor and the GPS antenna**, see the table. The motor and speaker changed places, the GPS module moved up 1.8 mm, and diode D3 moved out of the antenna cable's way.
- No pin of the processor changed.

## Measured gaps
| Gap | mm |
| --- | --- |
| GPS antenna to the radio | 5.8 |
| GPS antenna to the GPS chip | 0.8 |
| GPS antenna to the battery | 7.5 |
| GPS antenna to the back cover / side wall | 0.8 / 0.85 |
| Motor to the speaker | 3.7 |
| Motor to the screen edge, where the speaker wires pass | 1.15 |
| Motor to the battery, for its tape | 0.4 |
| Motor to the battery door / antenna socket | 5.3 / 14.6 |

Behind the GPS antenna there is only 0.8 mm of air and the plastic back. It looks out of the back of the case, since the screen covers the front.

## Battery
- Up to 1000 mAh, about two thirds of the 1500 mAh before. Cheap copies often hold less than the label says.
- Sending draws up to about 1.3 A for a moment. A maker's sheet allows 1.2 A for a 600 mAh BL-5C. The chosen battery is rated 1C, about 1 A, so the peaks go over that in bursts. Whether its protection circuit allows them has to be tried.
- Messages stay saved during a swap. The clock comes back from GPS or from the other messenger. With USB plugged in it should stay on during a swap, which is not tested.

## Checked by computer
- All 460 connections match the circuit, no open connection, no spacing fault. 16 courtyard overlaps (parts standing close together) are left on purpose.
- Narrowest line 0.15 mm, smallest hole 0.3 mm, copper 0.3 mm from the edge. 112 parts are placed by the factory.
- Every building step was tried in the 3D model, and an iron reaches every hand-made joint.
- Case v14, closed and with card opening: no collisions. Door and battery movement: free.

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
| Motion sensor U10 | LSM6DS3TR-C, C967633 | LSM6DSLTR C126672: same pins and address |
| Compass U12 | MMC5983MA, C404329, 22193 left | none checked |
| GPS chip U11 | MAX-M10S-00B, C4153167, 1429 left | MAX-M10S-00B-01 C24834155: same family, a little dearer |
| GPS antenna | 18 x 18 x 4 mm with pin, LCSC C962215, 42 left | any passive 1575 MHz one of this size with a 0.8 mm pin up to 1.3 mm off the middle |
| Battery springs | YZF0027-21070-01, C5203985, only 466 left | none found with the same shape |
| 5 V chip U4 | TPS61023DRLR, C919459, 1898 left | DRLT version C1852149, only 50 |

## Calculated losses and heat
- Flashlight: about 180 mA from the battery. Left on for good, the board under the LED gets about 30 C warmer than the air in the case (calculated, 13 C in draft 13). The LED then stays below its limit, but the resin around it gets warm.
- Copper between the battery and the radio, with the wide areas: about 20 milliohm. The battery itself has about 150, the three transistor stages about 100 together, so better copper would gain almost nothing.
- Charging from USB for a long time: the area around the charger gets about 37 C warmer than the air in the case, the 3.3 V chip about 18 C. Long talking: the 5 V chip about 30 C.
- Out of 100 other layouts tried, none was better by more than about 1 C or 5 milliohm.

## Not proven yet
1. That the bought BL-5C copy matches the standard. The springs press 4.35 and 10.6 mm from its edge. A published printed holder ([HexRx](https://github.com/HexRx/nokia_bl5c_battery_holder)) uses 4.4 and 10.6 mm. A published connector board ([will127534](https://github.com/will127534/BL-5C-Battery-Breakout-Board)) has its contacts about 0.5 mm further in and also has plus on the outer contact.
2. The door catches in resin. Tough or ABS-like resin is safer than the standard one.
3. The bend of the screen ribbon, and the ribbon of the screen that arrives (check pins 5, 16, 37 = ground).
4. Bluetooth range behind the screen.
5. The flashlight: how bright it is in the hand, how warm it gets, and whether the 5 V booster, which runs with it, makes the radio hear worse.
6. The GPS: how many satellites it holds in the closed case, and with the radio sending. The antenna is made for a certain ground and plastic around it, so its best frequency can shift a little.
7. The compass: how well calibration removes the steel around it, and how far it is off after a battery swap. Expect several degrees, not one.
8. Speaker loudness, antenna details of the set that arrives.

## Files
PARTS.md, QUOTE.md, BUILD-GUIDE.md, FIRST-POWER-UP.md, kicad/, factory-files/, tools/. The case is in ../case/: hail-915-case-v14.step to edit, NEW-CASE-RULES.md, and the print folder.
