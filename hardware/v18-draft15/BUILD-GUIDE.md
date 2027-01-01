# Building the Hail 915: board v18 draft 15, case v14
Never built. The order was tried in the 3D model: every part goes in without hitting another, and a soldering iron reaches every joint. Orange is what the step is about.

The factory has already soldered 109 small parts. What to buy and what you need on the table is in [PARTS.md](PARTS.md). Practise on a spare blank board first.

## 1. Solder the USB-C socket
![Solder the USB-C socket](pictures/01-usb.png)

- Do steps 1 and 2 of [FIRST-POWER-UP.md](FIRST-POWER-UP.md) first, while the board is still bare.
- Put it on the back of the board, the side with all the parts. Tack one leg, check that it sits flat and straight, then do the small pins with flux and very little solder. Remove bridges with braid.
- Solder the four legs from this side too. They end flush with the front, so **do not trim them**, and leave no bump over 0.2 mm on the front. Cover the four spots on the front with heat-proof tape, because the glass lies on them.

## 2. Solder the ESP32-S3
![Solder the ESP32-S3](pictures/02-esp32.png)

- The antenna end points to the bottom edge of the board. Tack two opposite corners, check that every pin sits on its pad, then solder all three rows.
- The square pad under it cannot be reached with an iron. It can stay unsoldered, the ground pins at the edges do the job.
- The top row is close to a diode. Hold the iron steeply there.
- Now do the USB test in step 3 of FIRST-POWER-UP.md.

## 3. Solder the radio
![Solder the radio](pictures/03-radio.png)

- Same way: tack two corners, check, solder both rows.
- Then do steps 3 to 5 of FIRST-POWER-UP.md. **Never let the normal software run without the antenna on the radio**, it sends by itself after a few seconds.

## 4. Solder the flashlight LED
![Solder the flashlight LED](pictures/04-led.png)

- Use the 0.5 W LED (150 mA). A 0.2 W one looks the same but would get too much current.
- Two pads, D10. **The large metal pad of the LED is minus and goes on the large pad**, on the side of diode D3. The board has a + at the other end.
- To be sure of the direction, hold a multimeter in diode mode on the LED: it glows faintly when the red probe is on plus.
- Put a little solder on one pad, slide the LED into it, then solder the other. The iron at 300 C at most, under 3 seconds per pad. It has to lie flat, and its yellow face must stay clean.

## 5. Solder the GPS antenna
![Solder the GPS antenna](pictures/05-gps.png)

- The GPS chip is already on the board. You only add the ceramic antenna, one joint.
- The pin is a little off the middle. Turn the antenna so that the pin is nearer to the GPS chip, peel its tape and press it flat into the printed square, pin through the board.
- Solder the pin on the front of the board, quickly and with little solder. Cut it off so that no bump over 0.2 mm is left.
- Cover the joint with heat-proof tape, because the screen lies on it.

## 6. Bring the screen to the board
![Bring the screen to the board](pictures/06-screen.png)

- The screen goes on the front, the side without parts. Its ribbon comes out at the bottom.
- With a meter, check that pins 5, 16 and 37 of the ribbon are ground. Seen from the back of the screen, pin 1 is at the right end.
- Lay the ribbon flat against the back of the glass, contacts facing you.

## 7. Thread the ribbon (cut from the side)
![Thread the ribbon (cut from the side)](pictures/07-ribbon.png)

- Pass the end of the ribbon through the slot in the board, from the front to the back.
- Turn it down in a soft loop, push it into J4 and close the lock. Do not crease it.
- Power from USB and check picture and touch **before** taping.
- Then tape the screen to the front of the board with 0.4 mm double-sided tape. No tape over the ribbon.

## 8. Fill the front shell
![Fill the front shell](pictures/08-shell.png)

- Push the two button caps in from the inside.
- Push the antenna socket through its hole from the inside, thread first. The washer and nut go on outside. At least 5 mm of thread must stay free for the antenna. If less is left, leave the nut off and glue the socket in from the inside with epoxy.
- Speaker into its pocket behind the slots, with a thin line of glue all around. No glue on the cone.
- Motor beside it, flat side down, on thin double-sided tape.
- Let the wires of both stick out towards you.

## 9. Put the board into the shell
![Put the board into the shell](pictures/09-board-in.png)

- Lower it straight in, screen first. The USB-C socket drops into its open slot at the bottom.
- Keep the speaker and motor wires clear of the edges. Check that both buttons click.

## 10. Solder the speaker and motor wires
![Solder the speaker and motor wires](pictures/10-wires.png)

- Lead the wires over the top edge of the board, between the board and the top wall. Shorten them, but leave about 5 mm of slack.
- Lead them above the flashlight LED, not over it. Speaker to J6, the pair beside the light. Motor to J5, the pair beside the antenna cable. The gap between two pads is 0.5 mm, so use little solder and check for bridges. Keep the corner next to J5 free for the antenna cable. The colours do not matter.
- Test sound, vibration and the flashlight now, before closing.

## 11. Connect the antenna cable
![Connect the antenna cable](pictures/11-antenna.png)

- Press the small plug straight down onto the gold socket of the radio until it clicks. The place of the socket in the picture is approximate, look at your radio.
- Lead the cable from the radio up beside the GPS antenna, in the groove of the back cover. Lay the spare cable in one loop over the GPS chip. Nothing may lie over the GPS antenna or the flashlight LED.

## 12. Lay in the plastic sheet
![Lay in the plastic sheet](pictures/12-sheet.png)

- 0.25 mm thick, cut to 34 x 41.5 mm. It keeps the battery off the back of the screen. Fix it at its edges with thin tape.

## 13. Close the back
![Close the back](pictures/13-cover.png)

- Hold the cover open at the top and hook its bottom edge into the shell.
- If you like, cover the light hole from the inside with a piece of clear tape against dust.
- Swing it down. Check that no wire is trapped, that the antenna cable lies in its groove, and that none lies in front of the LED.
- Press the right side, seen from the front, until its two catches click.
- Two M2 x 6 mm countersunk screws, one in the top edge and one in the side, only until snug.

## 14. Put in the battery
![Put in the battery](pictures/14-battery.png)

- Check its polarity once, as in step 6 of FIRST-POWER-UP.md.
- Contacts first, against the springs, then press the other end down.
- A thin strip of foam inside the door stops rattle if your battery is thinner than 5.9 mm.

## 15. Close the door
![Close the door](pictures/15-door.png)

- Slide the two tongues under the cover, then press the opposite edge until it clicks.
- To open it, pull at the fingernail notch. No tools.
- Memory card: in the version with a card opening it goes in from the side. In the closed version put it in before step 13, contacts towards the board.

## If you have to open it again
Take the battery out, remove the two screws, press the wall outwards at the two catches on the side of the power button and swing the cover up. The screen stays taped to the board.
