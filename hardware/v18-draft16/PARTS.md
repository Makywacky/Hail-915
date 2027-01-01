# Hail 915: the one shopping list, board v18 draft 16 and case v14
1 January 2027. Canadian dollars, before tax and JLCPCB's shipping. US$1 = C$1.4426. Nothing is ordered or built.

## 1. From JLCPCB
| | For 2 messengers | For 5 messengers | |
| --- | --- | --- | --- |
| Board with 112 small parts soldered on | 5 boards, 2 of them with parts: C$169 | 5 boards, all with parts: C$254 | partly calculated, see QUOTE.md |
| Case v14, resin: front shell, back cover, battery door, Talk button, power button | 2 of each | 5 of each | price open |

With 2 messengers, 3 blank boards are left over for soldering practice. Choose one front shell: closed, or with an opening for the memory card.

## 2. What you buy and fit yourself
| Part | Exactly this | Where | For 2 | C$ | For 5 | C$ | Price |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Screen, 4 inch, resistive touch | LiangHaoCai "320x480 SPI Module 4.0/3.95 Inch", version "LCD With Touch, No PCB", ILI9488, 40-pin ribbon | AliExpress | 2 | 45.58 | 5 | 90.90 | seen |
| Radio | EBYTE E32-900M30S, not the T version | AliExpress | 2 | 25.98 | 5 | 64.95 | seen |
| Processor | ESP32-S3-WROOM-1-N16R8, not the 1U | AliExpress | 2 | 10.98 | 5 | 27.45 | seen |
| GPS antenna | ceramic, passive, 18 x 18 x 4 mm, 1575 MHz, **with a solder pin, without cable**. Checked: Kinghelm KH-GPS181804-WY, LCSC C962215. The GPS chip itself comes with the board | LCSC or AliExpress | 2 | 3.00 | 5 | 7.50 | seen at LCSC, without shipping |
| Antenna set | "868MHz 915MHz Antenna 3dbi SMA-Male Omnidirectional Foldable +15cm Extension Cord", option "Antenna 15cm Cable". The small plug has to be U.FL (IPEX1) | AliExpress | 1 set of 2 | 7.89 | 3 sets of 2 | 23.67 | seen |
| Battery | BL-5C, 1000 mAh, 53 x 34 x 5.7 mm (up to 5.8 fits freely, 5.9 just), "with Current Protection", pack of 2 | Amazon.ca | 1 pack of 2 | 15.98 | 3 packs of 2 | 47.94 | seen |
| Speaker | 15 x 11 x 3.2 mm, 8 ohm (ask the seller), 1 W, with wires | AliExpress | 1 pack of 2 | 5.21 | 3 packs of 2 | 15.63 | seen |
| Vibration motor | coin type, 10 x 2.7 mm, 3 V, with wires | AliExpress | 1 pack of 10 | 3.00 | 1 pack of 10 | 3.00 | seen |
| USB-C socket | TYPE-C-31-M-12, 16 pins | AliExpress | 2 (buy a few spare) | 1.00 | 5 | 2.50 | guess |
| Flashlight LED | white 2835 SMD LED, **3 V, 0.5 W, 150 mA**, 6000 to 6500 K (not the 6, 9 or 18 V kind, which looks the same). Checked: Honglitronic HL-AM-2835D1W-S1-08-HR3, LCSC C210324 | AliExpress or LCSC | 1 small pack | 2.00 | 1 small pack | 2.00 | guess; at LCSC 50 pieces are US$0.80 plus shipping |
| Screws, tapes, plastic sheet | M2 x 6 mm countersunk, 2 per messenger; 0.4 mm double-sided tape; heat-proof tape; 0.25 mm clear plastic sheet | any | 4 screws, 1 roll each | 3.00 | 10 screws, 1 roll each | 7.50 | guess |
| **Together** | | | | **124** | | **293** | |
| microSD card | 8 to 32 GB, for the maps (300 to 500 MB) | any | 2 | open | 5 | open | not in the total |

**With the boards: about C$293 for 2 (C$147 each), about C$547 for 5 (C$109 each).** The case, JLCPCB's shipping, tax and memory cards come on top.

## 3. Who solders what
| JLCPCB | You |
| --- | --- |
| all 112 small parts: chips, resistors, capacitors, diodes, buttons, microphone, GPS chip, motion sensor, compass, screen connector, card slot, battery springs | USB-C socket, ESP32-S3, radio, flashlight LED, 1 GPS antenna pin, 2 speaker wires, 2 motor wires |

## 4. On the table
Soldering iron with a fine tip, 0.5 mm solder, flux, solder braid, tweezers, multimeter, USB-C cable, small screwdriver, thin glue, epoxy. A bench supply with a current limit helps a lot. For step 2 of the first power-up: one 1 kohm resistor.

Only if the radio's own antenna socket turns out dead: a U.FL socket for J3, such as C88374.

## 5. What JLCPCB fits, per board
This comes from the parts file that is uploaded, so nothing here has to be bought.

| Quantity | Part | JLCPCB number | Places |
| --- | --- | --- | --- |
| 1 | TP4056 | C16581 | U2 |
| 11 | 10u 25V | C96446 | C1, C27, C9, C10, C11, C12, C13, C22, C37, C39, C40 |
| 8 | 22u 6.3V | C59461 | C2, C3, C4, C5, C7, C8, C17, C19 |
| 3 | 2k | C22975 | R1, R2, R25 |
| 5 | MDD2301 | C427391 | Q1, Q11, Q2, Q4, Q5 |
| 4 | SS34F (SMAF) | C18199199 | D1, D9, D2, D3 |
| 1 | Red LED 0603 | C2286 | D7 |
| 2 | 300k | C23024 | R3, R4 |
| 15 | 100n | C14663 | C23, C30, C28, C6, C14, C15, C16, C29, C21, C18, C20, C26, C35, C36, C38 |
| 1 | SSP61CC3002MR | C277924 | U9 |
| 1 | 47k | C25819 | R30 |
| 2 | FDV301N | C20069151 | Q12, Q10 |
| 9 | 10k | C25804 | R31, R6, R8, R10, R11, R12, R14, R28, R32 |
| 1 | 1M | C22935 | R29 |
| 1 | TLV75733PDYDR | C22399950 | U3 |
| 10 | 100k | C25803 | R5, R9, R13, R27, R15, R18, R19, R23, R24, R41 |
| 1 | TPS61023DRLR | C919459 | U4 |
| 1 | SWPA4020S1R0NT | C91254 | L1 |
| 1 | 75k | C23242 | R7 |
| 3 | EVQP7J01P | C2828254 | SW3, SW1, SW2 |
| 1 | XF2M-4015-1A | C225713 | J4 |
| 1 | 2.2R | C22939 | R26 |
| 2 | AO3400A | C20917 | Q3, Q13 |
| 1 | Hirose DM3AT-SF-PEJM5(21) | C49260564 | J9 |
| 4 | 5.1k | C23186 | R16, R17, R20, R21 |
| 1 | NS4168 | C910588 | U5 |
| 1 | MMICT390200012 | C3171752 | U8 |
| 1 | SMF5.0A | C19077497 | D4 |
| 1 | H5VUT2U | C20615824 | D5 |
| 1 | NS2009 | C219024 | U7 |
| 4 | 1n 50V | C1588 | C31, C32, C33, C34 |
| 2 | 0R 2A | C17477 | R35, R36 |
| 2 | YZF0027-21070-01 spring pin | C5203985 | J2, J8 |
| 2 | 33R 0402 | C25105 | R37, R38 |
| 4 | 68R | C27592 | R39, R40, R42, R43 |
| 1 | LSM6DS3TR-C motion sensor | C967633 | U10 |
| 1 | MAX-M10S-00B GPS | C4153167 | U11 |
| 1 | MMC5983MA compass | C404329 | U12 |
