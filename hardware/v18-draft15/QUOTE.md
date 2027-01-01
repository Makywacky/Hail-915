# Price check, board v18 draft 15, 1 January 2027
US$1 = C$1.4426. Nothing was ordered or put in a cart.

| | 2 assembled | 5 assembled | How sure |
| --- | --- | --- | --- |
| 5 bare boards, 61 x 99 mm, 4 layers, 1.0 mm | US$8.00 | US$8.00 | read from JLCPCB's calculator |
| Assembly with parts | about US$101 | about US$154 | worked out from the fees and live part prices |
| **Together** | **about US$109 (C$157)** | **about US$162 (C$234)** | |
| Shipping to Canada | about $8 | about $8 | from an earlier look, not checked for this order |
| Tax and duty | open | open | needs a signed-in quote |
| Case, resin | open | open | needs a quote with the print files |

The assembly line holds the setup (US$8.18), stencil (US$1.53), 14 part types with a US$3.07 loading fee, 351 solder joints, and the parts. The GPS chip costs US$9.72 a board and one of the loading fees. Minimum quantities for tiny parts can add a few dollars.

## Get the exact board price (about 5 minutes)
1. Sign in at https://cart.jlcpcb.com/quote and set "Ship to" to Canada.
2. Add gerber file: `factory-files/hail-915-v18-draft15-gerbers.zip`.
3. Set: 4 layers, 5 boards, thickness 1.0 mm, green, HASL with lead. Leave the rest as it is.
4. Turn on PCB Assembly: Economic, top side, quantity 2 (then look again with 5).
5. Next, then upload `hail-915-v18-draft15-bom.csv` and `hail-915-v18-draft15-placement.csv`.
6. The quote page then shows parts, assembly and shipping. Look at Account > Coupons too.

## Get the exact case price
1. Open https://jlc3dp.com/3d-printing-quote and upload the five files in the case print folder.
2. Choose SLA resin, 9600 Resin, quantity 2 (then 5), and Canada.
3. The site advises walls over 1.2 mm. Some walls here are 0.6 to 1.0 mm, so it may ask to accept a warning. Tough or ABS-like resin suits the door catches better than standard resin.
