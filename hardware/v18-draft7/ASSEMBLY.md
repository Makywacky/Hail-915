# Hail 915 v18: putting it together, version 3, 31 December 2026
DRAFT, never built. For board v18 draft 7 and case v9. Practise the soldering on a spare blank board first.

## 1. Solder on the back of the board
1. USB-C socket, ESP32-S3, radio.
2. **The USB-C legs end flush with the front, under the glass** (1.01 mm long in the maker's drawing, the board is 1.0 mm). Do not trim them. Solder from the back, leave no solder bump over 0.2 mm on the front, and cover the spots with heat-proof tape.
3. First power-up, before anything else goes on: use the steps in the v17 build guide ("First power-up").
4. GPS module flat on the board, its five pads to J7. GPS antenna glued beside it.
5. Speaker wires to J6, motor wires to J5, battery wires to J2 last. They lie flat on pads on the back, so nothing comes through to the front. Check the battery's polarity with a meter first.

## 2. Try the screen before taping it
1. Hold the screen upright, seen from its back. Pin 1 must be at the RIGHT end of the ribbon. Check it with a meter: pins 5, 16 and 37 are ground. Never plug in a ribbon that you have not checked.
2. Lay the ribbon flat against the back of the glass, contacts facing you, and pass its end through the slot in the board from the front.
3. Turn the end down in a soft loop, push it into J4 and close the lock. Do not crease it.
4. Power from USB, check picture and touch. Then tape the screen to the flat front with 0.4 mm double-sided tape, none of it over the ribbon. The screen's back must not touch bare metal.

## 3. Fill the front shell
1. Put the two button caps in from the inside.
2. Screw in the antenna socket, nut inside.
3. Glue the speaker into its pocket behind the slots, slots side sealed all around with a thin line of glue. Without the seal, sound from its back cancels sound from its front. Keep glue off the cone.
4. Glue the motor beside it.

## 4. Close it
1. Slide the board and screen in from the back, glass into the window.
2. Memory card: contacts toward the board, push until it clicks. Push again to take it out.
3. Snap the antenna cable onto the radio. Never send without the antenna.
4. Lay the battery in beside the board, top corner. Do not bend or squeeze it.
5. Press the back cover on. Hook the bottom lug in first, then the three side lugs click into the shell.
6. Two M2 x 6 countersunk screws: one on top, one on the left side. They cut their own thread in the plastic, so stop when they are snug.
