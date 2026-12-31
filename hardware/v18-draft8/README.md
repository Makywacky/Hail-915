# Hail 915 board v18 draft 8 with case v10, 31 December 2026
Not ordered, not built. Replaces draft 7 and case v9. Outside size 65 x 111.6 x 11.1 mm (0.7 mm thicker than before).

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
- All 383 pads match the circuit, no open connection, no spacing fault. Five courtyard overlaps are left on purpose.
- Narrowest line 0.15 mm, smallest hole 0.3 mm, copper 0.3 mm from the edge. 95 parts are placed by the factory.
- Case v10, closed and with card opening: no collisions. Door and battery movement: free.

## Not proven yet
1. Which outer contact of the BL-5C is plus.
2. The door catches in resin. Tough or ABS-like resin is safer than the standard one.
3. The bend of the screen ribbon, and the ribbon of the screen that arrives (check pins 5, 16, 37 = ground).
4. Speaker loudness, antenna details of the set that arrives.

## Files
PARTS.md, QUOTE.md, ASSEMBLY.md, kicad/, factory-files/, tools/. The case is in ../case-v10/: hail-915-case-v10.step to edit, NEW-CASE-RULES.md, and the print files (.stl).
