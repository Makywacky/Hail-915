# Hail 915

Hail 915 is a handheld LoRa radio messenger that works without internet or a phone network. Each one has its own radio number. You add friends by number, send texts, and see each other live on an offline map.

The name: to hail someone is to call out to them, and the radio works around 915 MHz.

**[Try it in your browser](https://makywacky.github.io/Hail-915/demo/)** · [Project page](https://makywacky.github.io/Hail-915/) · [Terms of Service](TERMS.md)

![Chats, a conversation, the map and a contact](docs/screens.png)

## Status: proof of concept

| Part | State |
| --- | --- |
| Circuit board (v18, draft 16) | Laid out and checked by computer, never built. See [`hardware/`](hardware/) |
| Case (v10) | Drawn and checked in 3D, never printed |
| Software (v17) | Compiles, tested on simulated radios, never run on real hardware |
| Encryption | Between friends: texts, voice, live positions. Our own design, **not checked by an expert**. See [what it hides](firmware/README.md#encryption) |

Do not rely on it in an emergency.

## What it does

- **Radio numbers:** seven digits, like 492-9467, plus a name you choose
- **Friends:** ask by number or from a list of people nearby. They accept or decline. Up to 32 contacts
- **Texts:** a tick shows a text arrived. If a friend is out of range, it waits and sends when they are heard again
- **Live location:** share with up to 8 friends for 15 minutes, 1 hour, 8 hours or until you stop
- **Quick texts:** nine ready-made texts, easy to press with gloves
- **Offline maps:** pick an area in the phone app, with trails, snowmobile routes, Crown land and lot lines, and send it to the Hail over Wi-Fi. Kept on an SD card
- **Android app:** texts, friends and map on your phone, over Bluetooth. First version, not yet tried with real Bluetooth
- **Mesh:** every Hail passes on texts and positions for others who can't reach each other
- **Two copies:** a long-range text goes out twice in a row, and the receiver combines the good parts of damaged copies
- **Talking:** hold the Talk button. Your friend hears you a few seconds later, while you are still speaking. Out of reach, it goes as a voice message
- **Channel hopping:** 50 channels, a new one every second, against interference and simple jammers
- **Standby:** both radio and processor sleep, and a friend's call wakes them in about ten seconds

Encrypted between friends since v13, with labels on the air that change every 15 minutes instead of your number.

## Hardware

| Part | Choice |
| --- | --- |
| Processor | ESP32-S3-WROOM-1, 16 MB flash, 8 MB PSRAM |
| Radio | EBYTE E32-900M30S (SX1276, up to 1 W, 902 to 928 MHz) |
| Screen | bare 4 inch panel, ILI9488, 320 x 480, resistive touch that works with gloves. microSD slot on the board |
| GPS | u-blox MAX-M10S with an 18 x 18 mm antenna |
| Compass | MEMSIC MMC5983MA |
| Sound | NS4168 amplifier, T3902 microphone |
| Power | swappable BL-5C battery, about 1000 mAh, USB-C charging |

Size: 65 x 112.6 x 11.1 mm. The board has four copper layers and is 1.0 mm thick.

![Board v18 in case v14: front, back, battery bay, inside](docs/hail-915-v18.png)

## What is in here

- [`hardware/`](hardware/): the current board v18 and case v14, with [parts and prices](hardware/v18-draft16/PARTS.md) and a [build guide with pictures](hardware/v18-draft16/BUILD-GUIDE.md)
- Board v17 is replaced. Its files are still in `hardware/`, with [`PARTS.md`](PARTS.md) and the [old build guide](hardware/README-v17.md)
- `firmware/`: the ESP32 program, tests, map maker and a ready-to-flash file. Setup steps are in [its README](firmware/README.md). Scripts that measure it on simulated radios are in [`firmware/tools/sim/`](firmware/tools/sim/)
- `docs/`: the project page and browser demo
- `demo/`: the source of the browser demo. `demo/build.sh` builds it from the firmware

## Before you transmit

- Always attach the antenna first. Transmitting without one can destroy the radio.
- Radio rules differ by country. This band is not free to use everywhere. In Canada see ISED's RSS-247; in the United States, FCC Part 15.
- LiPo batteries can catch fire if shorted, crushed, punctured or charged badly.

## Using this project

You may build and change it for personal use. You may not sell it, sell devices made from it, or use it to make money. See section 8 of the [Terms of Service](TERMS.md).

## Credits

Demo map data © OpenStreetMap contributors, [ODbL](https://www.openstreetmap.org/copyright). Font: Inter, SIL Open Font License 1.1. Speech: [Codec2](https://github.com/drowe67/codec2) (LGPL 2.1) and [Opus](https://opus-codec.org) (BSD).
