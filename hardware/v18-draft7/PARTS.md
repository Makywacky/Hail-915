# Hail 915 v18: parts list, version 5, 31 December 2026
DRAFT. Not ordered, not built.
Canadian dollars, before tax and shipping. US$1 = C$1.4426. "Seen" = a live price in December 2026. "Guess" = an estimate. "Listing" = a price on a listing that was not checked.

| For one messenger | Exactly this | Where | Price | |
| --- | --- | --- | --- | --- |
| Board, small parts soldered on | v18, 4 layers, 1.0 mm, order of 5 boards with 2 assembled, C$100 shared by two | JLCPCB | 50 | worked out from live fees and part prices; bare board price not quoted |
| Screen | LiangHaoCai "320x480 SPI Module 4.0/3.95 Inch", version "LCD With Touch, No PCB Red SPI Adapter", ILI9488, resistive touch | AliExpress | 22.79 (18.18 each from 3) | seen |
| Radio | EBYTE E32-900M30S (not the T version) | AliExpress | 12.99 | listing |
| Battery | 504050, 3.7 V 1500 mAh, with protection board, no wider than 41 mm | eBay.ca or Amazon.ca | 11.54 | seen |
| Antenna with cable | folding, 11 cm, 3 dBi, for 902 to 928 MHz, with a thin 15 cm U.FL (IPEX1) to SMA female cable with nut; set of 2 for 7.89 | AliExpress | 3.95 | listing |
| Processor | ESP32-S3-WROOM-1-N16R8 (not the 1U) | AliExpress | 5.49 | listing |
| GPS | ATGM336H module, 5 pins, antenna of at most 11 x 16 x 3.9 mm | AliExpress | 6.50 | listing |
| Speaker | 15 x 11 x 3.2 mm, 8 ohm (to be confirmed), 1 W; pack of 2 for 5.21 | AliExpress | 2.61 | listing |
| Vibration motor | coin type, 10 x 2.7 mm, 3 V, with wires; 10 for 3.00 | AliExpress | 0.30 | listing, about |
| USB-C socket | TYPE-C-31-M-12 | AliExpress | 0.50 | guess |
| Screws | 2 x M2 x 6 mm, countersunk | any | 0.30 | guess |
| Tape | thin double-sided tape, 0.4 mm; heat-proof (Kapton) tape | any | 1 | guess |

**Total: about C$118 per messenger (US$82).** The case is not included. Print it in resin (SLA): several walls are thinner than nylon allows. A microSD card (32 GB is plenty) is not included either.

## If more are assembled at once
The order is 5 boards either way. Only the number with parts on them changes. Estimates:

| Assembled | Board, each | Whole messenger, each |
| --- | --- | --- |
| 2 | C$50 | C$118 |
| 4 | C$31 | C$99 |
| 5 | C$27 | C$95 |

## Ways to save
- JLCPCB says it gives every customer a US$9 assembly coupon each month (US$1 minimum order). It would take about C$6.50 off each messenger. Look for it under Account > Coupons before paying. Their article is from 2024, so it may have changed.
- New JLCPCB customers are also offered coupons for 3D printing (two of US$10) that could go toward the case.
- Ten part types on the board cost US$3.07 extra each per order. A search found no free part that fits in their place. The fee stays the same for more boards, so each messenger gets cheaper if more are assembled at once.

All 31 part types on the board were in stock in the search index used (jlcsearch.tscircuit.com). Lowest: battery cut-off chip 1,863, 5 V chip 1,898, card slot 2,461.

The other screen, YOINNOVATI (store 1195234), costs C$13.18 plus C$8.38 shipping. It fits the same board on paper. Its page does not say which chip comes with it, or how to set it to SPI.
