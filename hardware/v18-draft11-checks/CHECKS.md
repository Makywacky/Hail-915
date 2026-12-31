# Checks of board v18 draft 11, 31 December 2026
Draft 11 itself is unchanged. These checks use only its factory files and the schematic. Nothing was tested on a real board.

## Result
| Check | Result |
| --- | --- |
| Circuit rebuilt from the gerbers and drill files alone (4 copper layers, 360 plated holes) against the schematic | all 389 pins on the right net, 93 nets, 0 open, 0 shorted, no stray copper |
| Placement file: library footprint of each exact part number put on the board as the file says, all 97 parts | 97 pass |
| Side | all on top, as designed |
| Part numbers against value and package | all 34 lines agree |
| Do the checks notice faults? | yes: draft 10's file fails at Q1, Q2, Q4, Q5, Q11, U3 and U4 (its springs J2 and J8 had the right pad but pointed the wrong way), and an added short circuit was found |

Method: gerbv draws the copper at 0.02 mm per dot, touching copper is joined through the plated holes, and every pin is looked up in that picture. The library footprints come from the JLCEDA/EasyEDA Official Library (https://lceda.cn/, https://easyeda.com). JLCPCB's staff can still turn a part by hand, so look at the preview before paying.

## Placement, part by part
"Where the pins land" is what the copper picture says at the place of each pin.

| Part | JLCPCB number | Value | Rotation | Result | Where the pins land |
| --- | --- | --- | --- | --- | --- |
| U2 | C16581 | TP4056 | 180 | Pass | its one pad |
| Q1 | C427391 | MDD2301 | 90 | Pass | its one pad |
| Q11 | C427391 | MDD2301 | 270 | Pass | its one pad |
| Q2 | C427391 | MDD2301 | 0 | Pass | its one pad |
| Q4 | C427391 | MDD2301 | 0 | Pass | its one pad |
| Q5 | C427391 | MDD2301 | 0 | Pass | its one pad |
| D1 | C18199199 | SS34F | 0 | Pass | both pads |
| D9 | C18199199 | SS34F | 90 | Pass | both pads |
| D2 | C18199199 | SS34F | 90 | Pass | both pads |
| D3 | C18199199 | SS34F | 90 | Pass | both pads |
| D7 | C2286 | RED charging | 90 | Pass. The library numbers this LED the other way round; its cathode (K) lands on CHG and its anode on LED_A, as it must | both pads |
| U9 | C277924 | SSP61CC3002MR | 270 | Pass | its one pad |
| Q12 | C20069151 | FDV301N | 0 | Pass | its one pad |
| Q10 | C20069151 | FDV301N | 270 | Pass | its one pad |
| U3 | C22399950 | TLV75733PDYD | 90 | Pass | its one pad |
| U4 | C919459 | TPS61023DRLR | 180 | Pass | its one pad |
| SW3 | C2828254 | EVQP7J01P RESET | 270 | Pass | its one pad |
| SW1 | C2828254 | EVQP7J01P POWER | 270 | Pass | its one pad |
| SW2 | C2828254 | EVQP7J01P TALK | 90 | Pass | its one pad |
| J4 | C225713 | LCD 40P 0.5mm | 180 | Pass | all 40 contacts and both side tabs |
| Q3 | C20917 | AO3400A | 90 | Pass | its one pad |
| J9 | C49260564 | microSD DM3AT push-push | 90 | Pass, checked with the library data of the same Hirose slot (C114218), because C49260564 has none. Only the card-detect switch, which is not used, has its two pads numbered the other way round | its one pad |
| U5 | C910588 | NS4168 | 0 | Pass | its one pad |
| U8 | C3171752 | T3902 | 0 | Pass. The centre of pad 3 is the sound hole; the ring around it is ground | its one pad |
| D4 | C19077497 | SMF5.0A | 180 | Pass | both pads |
| D5 | C20615824 | H5VUT2U | 180 | Pass | both pads |
| U7 | C219024 | NS2009 | 90 | Pass | its one pad |
| J2 | C5203985 | BATTERY SPRING, inner | 270 | Pass. One pad, so the direction was read from the library drawing: the pin points up at the battery | its one pad |
| J8 | C5203985 | BATTERY SPRING, outer | 270 | Pass. As J2 | its one pad |

The other 68 are resistors, capacitors and one coil without a direction. All pass: C1, C27, C9, C10, C11, C12, C13, C22, C2, C3, C4, C5, C7, C8, C17, C19, R1, R2, R25, R3, R4, C23, C30, C28, C6, C14, C15, C16, C29, C21, C18, C20, C26, R30, R31, R6, R8, R10, R11, R12, R14, R28, R32, R29, R5, R9, R13, R27, R15, R18, R19, R23, R24, L1, R7, R26, R16, R17, R20, R21, C31, C32, C33, C34, R33, R34, R37, R38.

## Cut-out with a weak battery
Calculated for full radio power. The table gives the resting voltage below which the 3.0 V cut-off trips. The board then switches off and starts again.

| Battery, inside resistance | Live talk (sends about 46 % of the time, estimated) | Long text (5.8 s without a pause) |
| --- | --- | --- |
| good, 0.15 ohm | 3.37 V | 3.47 V |
| middling, 0.25 ohm | 3.48 V | 3.61 V |
| poor copy, 0.35 ohm | 3.60 V | 3.75 V |

So live talk is safer than draft 11's README says, because it pauses between packets. The hardest case is a long text. With a good battery almost all of the charge is used. A poor copy cuts out with perhaps a third of its charge left (rough guess, no battery measured).

| Change on the board | Gain | Verdict |
| --- | --- | --- |
| Bigger averaging capacitor (22u for C27) | live talk 0.04 to 0.06 V, long text nothing | no: the supply dips lower before the cut-off acts |
| Cut-off at 2.8 V | 0.13 to 0.17 V | no: the supply falls to about 2.5 V in the dips, below what the ESP32 and the memory card need |
| Lower-loss transistors (33 milliohm less) | 0.04 to 0.05 V | no: about C$0.70 a board for a few percent of the charge |
| Large buffer capacitor | nothing useful | a long text draws the extra amp for 5.8 s, no capacitor that fits can supply that |

The board stays as it is. What decides is the battery: take one with a low inside resistance, and measure it. With the voltage at rest U0 and U1 under a load of current I, the resistance is (U0 - U1) / I. Under 0.2 ohm is good.

In the dips the 3.3 V supply can already fall to about 2.6 to 2.8 V with a poor, nearly empty battery. The ESP32's maker asks for 3.0 V. It may restart then, before the cut-off acts. Only a real board can show that.

## Bluetooth behind the screen
- The antenna end of the ESP32 lies at y 102 to 108.3 mm, the screen covers it to y 105.9 mm, and the screen's ribbon crosses part of the rest. The battery is 49 mm away and does not matter.
- The antenna already sits at the edge of the board. It cannot stick out further: the case ends 0.3 mm beyond it, and the screen cannot move up, because the speaker and motor fill the strip above it. Free of the glass would take a case about 4 mm longer, and the ribbon would still cross it.
- Rough estimate: even with 12 dB lost to the screen and 20 dB to a body and the phone's own antenna, about 10 m remain. That is enough for a phone in the same room or pocket.
- Way out if a real one disappoints, **without a new board**: the ESP32-S3-WROOM-1U-N16R8 fits the same pads and has a socket for an outside antenna. A small 2.4 GHz antenna, at most about 10 x 8 mm, could go in the top strip between the motor and the antenna socket. The motor wires would have to move aside. No antenna of that size was chosen.

## Proven on paper, and not proven
**Proven from the files:** the copper matches the schematic, every part number, side, position and rotation fits its pads, the case parts do not collide.

**Only a real board can show:** that the circuit itself does what was calculated (charging, cut-off, 5 V under load, heat), the fit of the real battery, screen ribbon and springs, which battery contact is plus, whether the radio's antenna socket is live, radio and Bluetooth range, GPS reception beside the radio, speaker loudness, and whether a given battery holds up while sending.
