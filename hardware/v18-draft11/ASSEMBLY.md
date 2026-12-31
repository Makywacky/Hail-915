# Hail 915 v18 draft 11: putting it together, 31 December 2026
Never built. For case v11. Practise the soldering on a spare blank board first.

## 1. Check the battery's polarity first
The BL-5C has three contacts at one short end. The outer two are used. Its label marks plus and minus.
1. Lay the battery the way it goes into the case: contacts toward the bottom, label toward the back door or toward the screen, whichever way its two outer contacts meet the two springs.
2. The board comes ready for **plus on the inner spring** (J2, nearer the middle of the board), minus on the outer spring (J8, nearer the power button).
3. If your battery is the other way round, unsolder R33 and R34 and fit them at R35 and R36 instead. Never fit all four, that shorts the battery.
4. If it is the wrong way round, the messenger just stays off. Two transistors block it. Do not plug in USB in that state.

## 2. Solder on the back of the board
1. USB-C socket, ESP32-S3, radio.
2. The USB-C legs end flush with the front, under the glass. Do not trim them. Solder from the back, no bump over 0.2 mm on the front, and cover the spots with heat-proof tape.
3. First power-up, before anything else goes on: FIRST-POWER-UP.md says which part to solder when.
4. GPS module flat on the board, its five pads to J7. GPS antenna glued beside it, ceramic side toward the back cover, below the row of J7 joints. It should end at least 1 mm before the radio's solder joints.
5. Speaker wires to J6, motor wires to J5. They pass over the top edge of the board.

## 3. Try the screen before taping it
1. Hold the screen upright, seen from its back. Pin 1 must be at the RIGHT end of the ribbon. Check with a meter: pins 5, 16 and 37 are ground.
2. Lay the ribbon flat against the back of the glass, contacts facing you, and pass its end through the slot in the board from the front.
3. Turn the end down in a soft loop, push it into J4 and close the lock. Do not crease it.
4. Power from USB, check picture and touch. Then tape the screen to the front of the board with 0.4 mm double-sided tape, none of it over the ribbon.

## 4. Fill the front shell
1. Button caps in from the inside. Antenna socket with its nut inside.
2. Speaker into its pocket behind the slots, sealed all around with a thin line of glue. Glue off the cone.
3. Motor beside it, toward the antenna, with thin double-sided tape on its flat side.
4. The two speaker wires run below the motor, one behind the other, between the motor and the top edge of the screen. The gap there is 1.1 mm.

## 5. Close it
1. Board and screen in from the back, glass into the window.
2. Memory card into its slot, contacts toward the board, until it clicks.
3. Antenna cable onto the radio. Coil the spare length in the space between the GPS antenna and the battery wall, not over the GPS antenna. Never send without the antenna.
4. 0.25 mm plastic sheet over the back of the screen in the battery bay, stuck at its edges.
5. Back cover on, bottom lug first, then the side lugs. Two M2 x 6 countersunk screws, only until snug.

## 6. Battery
1. Contact end in first, against the springs, then press the other end down.
2. Door: tongues at the left edge under the cover, then press the right edge until it clicks.
3. To open it, pull at the fingernail notch on the right side. No tools.
4. A thin strip of foam tape inside the door stops rattle if your battery is thinner than 5.9 mm.
