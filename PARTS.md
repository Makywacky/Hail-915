# Parts list

For **two** messengers with the v15 board. Prices are in Canadian dollars, before tax and most shipping. "Seen" was a live listing in December 2026, "guess" is an estimate.

| Part | Exactly this | Where | Each | Qty | Total | Price |
| --- | --- | --- | --- | --- | --- | --- |
| Main boards, small parts soldered on | 5 four-layer green boards, 2 of them with parts. Files in [hardware/order](hardware/order), settings in the [build guide](hardware/README.md) | [JLCPCB](https://cart.jlcpcb.com/quote) | 92 | 1 | 92.00 | live fees for v13, plus about 10 for the battery cut-off |
| Processor | ESP32-S3-WROOM-1, **N16R8**, built-in antenna (not the 1U) | AliExpress | 7.00 | 2 | 14.00 | guess |
| Screen | MSP4031, 4.0 inch, capacitive touch, ST7796S with FT6336U | AliExpress | 27.92 | 2 | 55.84 | seen |
| Radio | EBYTE **E32-900M30S**. The T version does not fit | [RobotShop](https://ca.robotshop.com/products/botstore-e32-900m30s-sx1276-chip-868-915mhz-lora-tm-smd-wireless-module-1) or AliExpress | 12.59 | 2 | 25.18 | seen |
| Battery | 504050, 3.7 V 1500 mAh, with protection board, no wider than 41 mm | [eBay.ca](https://www.ebay.ca/itm/115332052919) or [Amazon.ca](https://www.amazon.ca/1500mAh-504050-Battery-Rechargeable-Connector/dp/B09GFQY6ZR) | 11.54 | 2 | 23.08 | seen |
| Antenna, everyday | Linx **ANT-916-CW-RH-SMA**, 5 cm stub, SMA male | [DigiKey](https://www.digikey.ca/en/products/detail/te-connectivity-linx/ANT-916-CW-RH-SMA/1962849) | 13.52 | 2 | 27.04 | seen |
| Antenna cable | IPEX1 (U.FL) to SMA female, panel mount, 15 cm | AliExpress | 2.00 | 2 | 4.00 | guess |
| GPS | ATGM336H module, 5 pins, small antenna of at most 11 x 16 x 3.9 mm | AliExpress | 7.00 | 2 | 14.00 | guess |
| Speaker | 2030 cavity speaker, 8 ohm 2 W, 30 x 20 x 7 mm, with wires | AliExpress | 3.00 | 2 | 6.00 | guess |
| Vibration motor | Coin type, 10 x 2.7 mm, 3 V, with wires | AliExpress | 1.00 | 2 | 2.00 | guess |
| USB-C socket | TYPE-C-31-M-12, 16 pins | AliExpress | 0.50 | 2 | 1.00 | guess |
| Screws | M2.5 x 5 mm | any | 0.15 | 10 | 1.50 | guess |

**Total: about C$266, or C$133 per messenger.** The case is not included.

## Optional

| Part | For | Each |
| --- | --- | --- |
| Full-size whip, Linx [ANT-916-CW-HW-SMA](https://www.digikey.ca/en/products/detail/te-connectivity-linx/ANT-916-CW-HW-SMA/2694126) or a soft black 17 cm whip for 915 MHz | more range: about 1.8 km instead of 1.1 km in simulated forest | 14.49 |
| 0.96 inch OLED, 128 x 64, SSD1306 | testing a bare ESP32-S3 without the 4 inch screen. Wiring is in the [newer firmware notes](https://github.com/woodenworkscanada-cell/Hail-915/blob/android-app/firmware/README.md) | |
| NanoVNA | only for making or tuning your own antenna | |

Every antenna must be **SMA male with the pin inside, not RP-SMA**, and made for 902 to 928 MHz.

## Soldered by the factory
You do not buy these. JLCPCB takes them from [this file](hardware/order/hail-915-v15-jlc-bom.csv).

| Part | Job |
| --- | --- |
| 10u 25V (8) | capacitors |
| 22u 6.3V (8) | capacitors |
| 100n (11) | capacitors |
| SS34F (SMAF) (5) | diodes |
| SMF5.0A (1) | USB surge protection |
| H5VUT2U (2) | USB static protection |
| Red LED 0603 (1) | charge light |
| SWPA4020S1R0NT (1) | coil for the 5 V supply |
| MDD2301 (5) | power switches |
| FDV301N (6) | small signal switches |
| 2k (3) | resistors |
| 100k (12) | resistors |
| 10k (10) | resistors |
| 300k, 560k, 1M, 10M (1 each) | resistors |
| 1u 50V (1) | capacitor |
| 75k (1) | resistor |
| 5.1k (4) | resistors |
| EVQP7J01P (3) | side buttons |
| TLV3011AIDBVR (1) | battery cut-off at 3.45 V |
| TP4056 (1) | battery charger |
| TLV75733PDBVR (1) | 3.3 V supply |
| TPS61023DRLR (1) | 5 V supply for sending |
| NS4168 (1) | speaker amplifier |
| QMC5883P (1) | compass |
| MMICT390200012 (1) | microphone |
