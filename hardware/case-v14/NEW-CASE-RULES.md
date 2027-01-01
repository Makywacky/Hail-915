# What a new case must respect (board v18 draft 15)
Start from `hail-915-case-v14.step` (case only, five editable solids) or `hail-915-case-v14-with-parts.step` (with everything inside, to check against).

**Coordinates, in mm:** x to the right seen from the front (0 = left inner wall), y down from the inner top (in the STEP file y is negative), z toward the viewer. The front face of the board is z = 0. All parts of the board are on its back.

| Thing | x | y | z |
| --- | --- | --- | --- |
| Outside of the case now | -1.5 to 63.5 | -2.5 at the antenna, else -1.5, to 110.1 | -6.75 to 4.35 |
| Board, 1.0 mm thick, L-shaped | 0.7 to 61.65 | 9.3 to 108.3 | -1.0 to 0 |
| Cut-out of the board for the battery | 25.7 to 61.65 | 9.3 to 53.5 | |
| Cut-out of the board for the antenna socket | 0.7 to 11.0 | 9.3 to 12.3 | |
| Slot in the board for the screen ribbon | 20.3 to 41.7 | 83.9 to 87.3 | |
| Screen glass, taped on with 0.4 mm tape | 0.56 to 61.44 | 11.35 to 105.92 | 0.4 to 4.3 |
| Battery with springs pressed | 26.35 to 60.45 | -0.35 to 52.95 | -5.65 to 0.05 |
| Battery springs (centres x 49.85 and 56.1) | | 53 to 58.7 | centre -2.35 |
| Radio, the tallest soldered part | 4.7 to 43.3 | 54.85 to 78.95 | down to -4.87 |
| GPS antenna, nothing but plastic behind it | 0.85 to 18.85 | 31.05 to 49.05 | down to -5.25 |
| GPS chip | 6.25 to 15.95 | 20.15 to 30.25 | down to -3.7 |
| ESP32-S3 (no metal near its bottom end, from y 101) | 43 to 61 | 82 to 108 | down to -4.2 |
| Other small parts | | | down to about -3.2 |
| Speaker, its front sealed to the slots | 37.5 to 52.5 | 0.05 to 10.95 | 0.5 to 3.7 |
| Motor, 10 mm across | centre 28.8 | centre 5.2 | 0.45 to 3.15 |

**Openings**
| Opening | Where |
| --- | --- |
| USB-C | bottom wall, centre x 13.4, z -2.64, hole 9.6 x 3.9, wider outside for the plug |
| Antenna socket | top wall, x 4.9, z -0.85, hole 6.4, wall 2.5 thick there |
| Talk button | left wall, y 69.4, z -2.25, 11 x 2.3 |
| Power button | right wall, y 63.7, z -2.25 |
| Reset pin hole | right wall, y 72.2, 1.4 mm |
| Charge light | left wall, y 102.1, z -1.45, 1.6 mm |
| Flashlight | back, centre x 17.4, y 14.2. LED top at z -1.72. Cone 7 mm wide outside, 5.4 inside, with a collar of 6.4 mm down to z -3.6 |
| Microphone | front, x 4.4, y 107.15, slot 2.2 x 0.6 |
| Memory card, optional | left wall, y 81.9 to 93.9, z -2.75 to -1.0 |

**Rules**
- The board has no screw holes. It is held at its edges: on the front at the top edge and both bottom corners, on the back by the cover.
- Copies of the BL-5C can be up to about 5.9 mm thick. Leave that much room.
- An 11 cm antenna is a long lever: about 5 N at its tip loads the wall around the socket with roughly 16 MPa at 2.5 mm thickness and 44 MPa at 1.5 mm.
- The antenna socket goes in from the inside, thread first. Keep a way free for its 9.3 mm hexagon down to y 11.5.
- The back cover hooks in at the bottom and swings shut. Only its two catches on the right side have to spring, by 0.35 mm.
- Leave at least 0.3 mm around the board and glass, and 0.1 mm around the battery.
- Keep a thin plastic sheet (0.25 mm) between the battery and the back of the screen.
- The springs push the battery up with about 1.4 N. The case, not the solder joints, has to take the battery's weight in a drop, so support the battery on all sides.
- Only two of the battery's three contacts are used. They sit on the inner half of the battery's short end, which is why a battery put in the wrong way touches nothing.
- The antenna cable, 1.1 to 1.4 mm thick, crosses the radio from x 12, y 73 to x 19.5, y 53. Leave 1.4 mm between the radio and the cover there. It needs room for one loop over the GPS chip.
- Keep 0.8 mm of air between the GPS antenna and the cover.
- No metal and no metallic or carbon-filled plastic over the GPS antenna and the bottom end of the ESP32.
