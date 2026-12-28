# Hail 915, software v4 (proof of concept)

Radio numbers, friends, texts and live positions on a map, with no internet. **Nothing is encrypted**: anyone with a similar radio can read messages and positions, or pretend to be a number.

It compiles for the ESP32-S3-WROOM-1 N16R8. The messaging is tested on simulated radios. It has never run on real hardware, so expect to fix things in the screen, radio, GPS and SD parts first.

## How it works
- Each messenger picks a seven-digit number at first start and keeps it. Two in range with the same number notice it; one without friends takes a new number by itself.
- Add someone by number, or from Nearby. They accept or decline. Only friends can write to you.
- A tick means the text arrived. Without one it is still waiting, and goes out when the friend is heard again.
- Positions go out every 9 to 14 s while moving and every minute while still, only to the friends you pick (up to 8), for the time you pick.
- Up to 32 contacts. The last 150 messages are kept.
- Direct range only: messengers do not pass messages on for each other yet.

## Put it on an ESP32-S3
**Ready-made file** (v12 and v13 boards): `python -m esptool --chip esp32s3 write_flash 0x0 hail-915-full.bin`

**Arduino IDE:** install "esp32 by Espressif" 3.2.0, open `hail915/hail915.ino`, choose ESP32S3 Dev Module and set: USB CDC On Boot = Enabled, Flash Size = 16MB, Partition Scheme = 16M Flash (3MB APP/9.9MB FATFS), PSRAM = OPI PSRAM. No other libraries needed.

A bare ESP32-S3 shows its number and what it found over USB serial at 115200. Pins are in `hail915/src/board/pins.h`.

## Maps
Download your province from https://download.geofabrik.de as .osm.pbf, then on a computer:

    pip install osmium cairocffi pillow
    python tools/make_map.py ontario-latest.osm.pbf --box 43.55,-79.70,43.80,-79.20 --zoom 10-15 --out E:\

`--box` is south,west,north,east. The SD card must be FAT32. The biggest area costs the most space: each zoom step makes about four times as many tiles, 65 kB each. A whole province needs a computer with a lot of memory; cut the file down first with `osmium extract` if it runs out. Maps are (c) OpenStreetMap contributors, ODbL.

## Radio
Set in `hail915/src/core/link.h` and `hail915/src/board/radio.h`. All messengers must match, so v4 cannot talk to v1 or v2. It can talk to v3, but repairs need v4 on both sides.

- **Hopping:** 50 channels from 902.75 to 927.25 MHz. Everyone changes channel together every second, and packets also hop while they are sent. No unit uses one channel for more than 0.4 s in 20 s.
- **Shared time:** from GPS. Without GPS, units call on random channels until they find each other. In simulation this took about half a minute, at worst under 3 minutes.

| Mode | Used for | Settings | A 45-letter text |
| --- | --- | --- | --- |
| Long | texts | SF12, 125 kHz, warm-up cut to 6 symbols | 2.7 s |
| Far | positions, hellos, friends with a strong signal | SF11, 250 kHz | 0.7 s |
| Fast | voice clips | SF9, 250 kHz | |

Long only fits the 0.4 s limit because the warm-up is as short as the chip allows. The chip can first hop after the first header symbol, so the opening lasts 0.37 s. Everyone listens in long mode every fourth second. Without an answer, every fourth try of a text is in far mode.

**Repairs.** The first try of a text carries nothing extra. If it arrives damaged, the receiver sends back one byte of fingerprint per chunk (5 bytes in long mode, 10 in far mode). The sender compares them with what it sent and sends only the wrong chunks, plus a checksum of the whole packet. The text is only accepted when that checksum is right. This cannot help when the opening or the header is lost, because then nothing was received. Voice clips already resend only their missing parts.

Simulated 45-letter texts in long mode only, average time until the tick over four runs of 80 texts:

| Hops lost | Whole text again | Repairs |
| --- | --- | --- |
| 5% | 34 s | 25 s |
| 10% | 86 s | 51 s |
| 20% | 214 s | 168 s |

**City range barely changes.** Simulated downtown at 1 W, street to street: 85% of texts arrived at 0.6 km without repairs and 90% with them, and 60% and 70% at 0.8 km. From 1 km on there is no clear difference. Over open ground the range stays around 8 to 9 km.

- **Standby:** after 3 minutes without use, the screen, GPS and SD card lose power and the radio and ESP32 sleep. Every 0.3 s the radio listens for 66 ms on the wake channel this unit chose and told its friends about in every packet.
- **Waking someone:** one 0.385 s burst of plain chirps on their wake channel, then a call packet that also sets their clock. If they missed the last wake channel, a fixed spare channel per radio number works too, but takes minutes. Standby does not start while charging or sharing a live position.
- **Battery in standby (calculated, never measured):** about 6 mA, so about 9 days on 1500 mAh.
- **The channel order is not secret.** It protects against interference and simple jammers, not against someone who has this code.
- **Power:** `chipDbm` is 2 (lowest) for desk testing. Never transmit without the antenna. Nothing here has been certified: check the ISED rules (RSS-247) before using full power.

Simulated texts delivered within 60 s to a nearby friend: 100% with 5 of 50 channels jammed, about 80% with 15, about 20% with 25, none with all jammed.

## Not in this version
Encryption, passing messages on, compass, sound, USB bay. Voice: the sending part works in simulation (`Node::sendClip`), but recording, compressing and playing do not exist yet.

## Tests
    g++ -std=c++17 test/test.cpp hail915/src/core/node.cpp -o t && ./t
    g++ -std=c++17 -O2 test/hop_test.cpp hail915/src/core/node.cpp hail915/src/core/link.cpp -o h && ./h

`./h 5` runs the radio test with other random numbers. A few checks fail now and then on unlucky numbers, in v3 too: voice drops from fast to far mode in about 3% of clips, and sometimes a unit takes many minutes to pick up GPS time from the others or to wake up.

Fonts: Inter, SIL Open Font License 1.1.
