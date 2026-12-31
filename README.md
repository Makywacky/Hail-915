# Hail 915

Hail 915 is a handheld LoRa radio messenger that works without internet or a phone network. Each one has its own radio number. You add friends by number, send texts, and see each other live on an offline map.

The name: to hail someone is to call out to them, and the radio works around 915 MHz.

**[Try it in your browser](https://woodenworkscanada-cell.github.io/Hail-915/demo/)** · [Project page](https://woodenworkscanada-cell.github.io/Hail-915/) · [Terms of Service](TERMS.md)

![Chats, a conversation, the map and a contact](docs/screens.png)

## Status: proof of concept

| Part | State |
| --- | --- |
| Schematic (v17) | Done |
| Circuit board (v17) | Laid out and rule-checked, never built. **Known fault:** the vibration motor and the GPS antenna do not fit beside the radio as the build guide says |
| Thinner board (v18) and its case | **Unbuilt draft**, in [`hardware/v18-draft7/`](hardware/v18-draft7/) and [`hardware/case-v9-draft/`](hardware/case-v9-draft/) |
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
| Screen | MSP4031, 4 inch, 320 x 480, touch, SD card slot |
| GPS / compass | ATGM336H / QMC5883P |
| Sound | NS4168 amplifier, T3902 microphone |
| Power | 1500 mAh LiPo, USB-C charging |

Planned size: 65 x 111.6 x 15 mm. The board is 60.6 x 54.9 mm with four copper layers.

![The v17 board, front and back](docs/board.png)

![Planned layout](docs/hail-915-v17-layout.png)

## What is in here

- [`PARTS.md`](PARTS.md): everything to buy, with prices and links
- `hardware/`: v17 schematic and board for KiCad 7, factory files in `order/`, a 3D model, and the [build guide](hardware/README.md)
- `hardware/v18-draft7/` and `hardware/case-v9-draft/`: a thinner board and its case, 65 x 111.6 x 10.4 mm. Drafts, never built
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
