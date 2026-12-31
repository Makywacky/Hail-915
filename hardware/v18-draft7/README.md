# Hail 915 board v18 draft 7 and case v9, 31 December 2026

> **Replaced** by [board v18 draft 11](../v18-draft11/) and [case v12](../case-v12/).

> **UNBUILT DRAFT.** Nobody has made or tested this board or this case. It is here to be looked at and checked. There are no factory files on purpose.

The case is in [`../case-v9-draft/`](../case-v9-draft/). The parts list is [`PARTS.md`](PARTS.md), the assembly steps are in [`BUILD-GUIDE.md`](BUILD-GUIDE.md).

## Changed since draft 6
- The LiangHaoCai drawing arrived. Its ribbon is 45.72 mm long, not about 41 mm as judged from the photo. The ribbon connector sits 1.3 mm lower and the slot is 0.4 mm taller to take it. The board was placed and routed again. The circuit and all pins are the same.
- The drawing marks pin 1 at the front left and pin 40 at the front right, with the contacts on the front. That is how the board is wired.
- Case v8: the bottom lug changed, to clear the connector. Case v9: the speaker pocket is 0.1 mm deeper for a 3.2 mm speaker. The front is 0.6 mm thick there, and the speaker has 0.33 mm of air behind it.
- The parts list has newer prices and the 11 cm folding antenna.

## Changed since draft 5
- Fault fixed: the supply capacitor of the touch chip sat about 65 mm away from it, and one of its four filter capacitors about 20 mm. All are now beside it.
- The 3.3 V chip moved away from the battery charger, because both get hot. 30 extra ground vias carry their heat away.
- No pin of the processor changed.

## Changed since draft 3
- Resistive touch, which works with gloves. The four touch wires are pins 1 to 4 of the screen's own ribbon. A small chip, NS2009 (U7), reads them on the I2C wires, address 0x48. The separate touch socket is gone.
- New layout for the real ribbon. The sellers' ribbon is about 42 mm long, drafts 1 to 3 assumed a short one. It now lies flat behind the glass, comes through a slot in the board and turns down into J4.
- Only one board version is left. J4 stands turned round, so its pad 1 is where pin 1 of the ribbon arrives.
- The memory card slot (J9) is now a push-push socket at the left edge, seen from the front. The card can be swapped from outside. Case v9 comes with that opening, or closed with the front shell "no-card-opening".
- The radio lies sideways and the ESP32's antenna sits at the bottom corner.
- USB-C moved to the bottom left, seen from the front.
- Size unchanged: 65 x 111.6 x 10.4 mm.

## Which screen
| | LiangHaoCai | YOINNOVATI (CL40BC1019-40A) |
| --- | --- | --- |
| Outline | 60.88 x 94.57 x 3.90 mm | 60.88 x 94.57 x 3.62 mm |
| 40 pins | same order | same order |
| Ribbon | 20.5 mm wide, 20.19 mm from the left edge | the same |
| Ribbon length | 45.72 mm, from the drawing | 42.1 mm, from the drawing |
| Pin 1 | front left, marked in the drawing | front left, from the wiring of the seller's adapter board |
| Chip | ILI9488 | ILI9488 or ST7796, not stated |
| SPI setting | IM2, IM1, IM0 all high, stated. That is how the board is wired | not stated |

- The loop should take ribbons from about 42 to 46.5 mm. This is an estimate from the geometry.
- Screen light: 2.9 to 3.3 V, 3.1 V typical, from a 3.3 V supply through 2.2 ohm. That gives roughly 90 to 130 mA, under the 160 mA that eight normal LEDs take. It may be a little below full brightness.

## Checked by computer
- Every connection is made and matches the circuit (371 pads).
- KiCad rule check: no spacing faults, no open connections. Left over are 10 courtyard overlaps: the ESP32's antenna area, and a few parts placed close together on purpose.
- 3D check of case v9, open and closed version: no collisions. The large parts are plain boxes from their stated sizes. The ribbon is a simple model.
- Power path resistance from the battery to the radio: 72 milliohm (draft 6: 41, draft 4: 81).

## Not sure yet
1. Sellers sometimes change a ribbon without changing the drawing. Check pins 5, 16 and 37 (ground) with a meter when the screen arrives, before plugging it in.
2. Bending the ribbon through the slot has not been tried on a real one.
3. The card slot is Hirose DM3AT-SF-PEJM5. The factory sells it as DM3AT-SF-PEJM5(21), 2,461 in stock. The number in brackets is taken as a packing code.
4. The card opening is not sealed against rain or dust.
5. Antenna: the seller has to confirm 902 to 928 MHz, an SMA male antenna, and an SMA female cable end with a nut. The cable has to be the thin kind (about 1.1 to 1.4 mm), because a 1.8 mm or thicker one does not fit over the parts. The hinge sits above the case. An 11 cm antenna pulls harder on the 1.5 mm plastic wall than a 5 cm stub does.
6. Speaker loudness, thin case walls (0.6 to 0.7 mm at the lugs) and battery thickness (5.2 mm at most): as in draft 3.

## Rebuild (Linux, KiCad 7, g++, Python with cadquery)
Copy tools/ and kicad/ into one folder. `sch.py` draws the circuit from `design.py`. `dump.py` and `place` find a placement, `full2.sh PLACEMENT FOLDER` routes and checks. It needs `rt.4`: `g++ -O3 -march=native -DPW=.4 -o rt.4 rt.cpp`. `good.kicad_pro` is the .kicad_pro file. `p7.out` is the placement used.
