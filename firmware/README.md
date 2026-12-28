# Hail 915, software v1 (proof of concept)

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
**Ready-made file** (made for the v12 pins): `python -m esptool --chip esp32s3 write_flash 0x0 hail-915-full.bin`

**Arduino IDE:** install "esp32 by Espressif" 3.2.0, open `hail915/hail915.ino`, choose ESP32S3 Dev Module and set: USB CDC On Boot = Enabled, Flash Size = 16MB, Partition Scheme = 16M Flash (3MB APP/9.9MB FATFS), PSRAM = OPI PSRAM. No other libraries needed.

A bare ESP32-S3 shows its number and what it found over USB serial at 115200. Pins are in `hail915/src/board/pins.h`.

## Maps
Download your province from https://download.geofabrik.de as .osm.pbf, then on a computer:

    pip install osmium cairocffi pillow
    python tools/make_map.py ontario-latest.osm.pbf --box 43.55,-79.70,43.80,-79.20 --zoom 10-15 --out E:\

`--box` is south,west,north,east. The SD card must be FAT32. The biggest area costs the most space: each zoom step makes about four times as many tiles, 65 kB each. A whole province needs a computer with a lot of memory; cut the file down first with `osmium extract` if it runs out. Maps are (c) OpenStreetMap contributors, ODbL.

## Radio settings
`hail915/src/board/radio.h`: 915 MHz, 500 kHz wide, SF10. All messengers must match. `chipDbm` is 2 (lowest) for desk testing. Never transmit without the antenna. Before using full power, check the ISED rules for the way it transmits (RSS-247).

## Not in this version
Encryption, talk-then-send voice, anti-jam channel hopping, passing messages on, compass, sound, USB bay.

## Tests
    g++ -std=c++17 test/test.cpp hail915/src/core/node.cpp -o t && ./t
Fonts: Inter, SIL Open Font License 1.1.
