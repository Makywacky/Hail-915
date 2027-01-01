# Hail 915, software v18 (proof of concept)

Radio numbers, friends, texts and live positions on a map, with no internet. Encrypted between friends, see [Encryption](#encryption). Friends from v12 or older connect again by themselves, once both have v13.

It compiles for the ESP32-S3-WROOM-1 N16R8. The messaging is tested on simulated radios, and the compiled firmware starts, shows its pages, reads the map card, texts and goes to standby on an emulated chip (`tools/emulator`). It has never run on real hardware, so expect to fix things in the screen, radio, GPS and SD parts first.

## How it works
- Each messenger starts with a random seven-digit number. While setting it up, or in Settings until you add a friend, you can pick your own, from 100-0000 to 999-9999.
- A number you pick is checked over the radio for 3 minutes: a Hail in range that has it says so, without giving its name. **Nobody can check the ones out of range**, because there is no central list. A duplicate elsewhere cannot read your messages: a friend is whoever has the key, the number is only bound to it. You can even have two friends with the same number, as separate contacts. The second one has to ask you.
- Add someone by number, or from Nearby. They accept or decline. Only friends can write to you.
- A tick means the text arrived. Without one it is still waiting, and goes out when the friend is heard again.
- Positions go out every 9 to 14 s while moving with one other Hail around, less often with more of them (every 22 to 35 s with five or more), and every minute while still, only to the friends you pick (up to 8), for the time you pick.
- Up to 32 contacts. The last 150 messages are kept.
- **Left or right hand:** Settings (on the Me page) swaps Talk and Power, so Talk is always under your thumb. It is remembered, also when off. Update mode does not change: hold the button on the left side and tap Reset.

- **A text while the screen is off** buzzes and lights the screen for 20 s. It stays unread until you touch the Hail or press Power.
- **Quick texts:** next to the message field, nine ready-made texts with big buttons, for gloves. One press sends it. "I need help" also shares your location with that friend for an hour. The list is `QUICKS` in `ui.cpp`.
- **Battery:** boards v15 to v17 cut the power by themselves at 3.45 V, which is 0%. Board v18 with its swappable BL-5C goes down to 3.2 V.

## Settings, looks and help
- **Swipe down from the top edge** for quick settings: eight buttons (sound, quiet mode, torch, dark, talk, location, nearby, text size) and a slider for the light. The panel follows your finger. Swipe up or press below it to close. The torch is a light on the back of board v18 (draft 12 and later), and a white screen on older boards. A "Turn off" button, a tap anywhere or a press of Talk turns it off. The light can stay on while you use the Hail or while the screen is dark. It goes dark for a moment whenever the radio sends, because both use the same 5 V supply. It ends by itself after 30 minutes without use or when the battery is at 5%.
- **Light when picked up** (board v18 from draft 14 on, which has a motion sensor): the screen lights for 12 s when you lift the Hail to look at it. The first tap only tells that it is you and not a pocket, the next ones work as always. Not in standby, where the sensor has no power. It can be turned off in Settings. Older boards work without it. Tried in `test/motion_test.cpp`, not yet with a real sensor.
- **A steadier position** (`core/steady.h`): all sensors together say where you are. Standing still, your place on the map stands still too. While you walk, the speed that GPS measures, your steps, the turning sensor and the compass carry the place on, and every GPS position pulls it right by as much as it is worth at that moment; a sudden jump, as from a reflection, has to last 12 s before it counts. The compass keeps the walking direction from turning away and notices when the Hail is held another way. Where GPS drops out the rest carries on ("by your steps" on the Me page and the map): up to 5 minutes with the compass, 2 without. In a car it is GPS alone. On simulated walks with wandering GPS errors, reflections, uneven steps and a crooked compass (`test/steady_test.cpp`, ten positions a second):

  | | GPS alone | before | now |
  |---|---|---|---|
  | Standing 10 minutes, the place seems to move | 5650 m | 42 m | 28 m |
  | Walking in the woods, half within / 95% within | 9.8 / 23 m | 8.4 / 18 m | 7.9 / 17 m |
  | 110 s without GPS, half within | 91 m | 12 m | 9 m |
  | 110 s without GPS, taken out of a pocket meanwhile | 95 m | 32 m | 17 m |
  | 280 s without GPS | 135 m | no place | 18 m |

  GPS alone without GPS means its last place. An error that all satellites share for a minute cannot be seen by the other sensors, so walking under open sky gains little. Real steps are less regular than simulated ones, so expect less until it is tried. A phone that lends its position goes first.
- **Ten positions a second** (board v18 from draft 15 on, `board/ublox.h`): at every start the software sets the u-blox MAX-M10S over the wires of the touch chip (address 0x42) to ten positions a second with GPS, Galileo and GLONASS, and its serial line to 115200 baud. If nothing readable comes in, it sends that again and also listens at 9600. It also uses the correction satellites (WAAS, EGNOS), works out satellite paths by itself for a quicker start (the chip keeps its memory in standby), reckons with someone on foot up to 25 km/h, and reports how sure it is, which the steadier position uses. Older boards have another module that does not answer there, and keep one position a second. The parts check says which one it found. The messages are checked on the emulator, not on a real chip yet, and the delay of its clock signal (`GPS_LAG`) is a guess for both modules.
- **Which way you face** (board v18 from draft 16 on, which has a compass, `core/compass.h`): an arrow on the map shows where you look, also while you stand still, and the map can turn with you (tap the round button with the dot). It needs setting up once: Me, You face, then turn the Hail in all directions for 10 to 20 seconds. That teaches it the magnets inside the Hail. The compass is steadied by the turning sensor, corrected to true north with the World Magnetic Model 2025, and GPS direction takes part while you walk. Beside metal it says so and goes on by the turning sensor. In simulation half of the readings are within 2°, 95% within 7° (`test/compass_test.cpp`). Not measured on a real Hail: the screen's steel frame decides how good it really gets. Without a compass these pages stay away.
- **Your speed** is on the map and the Me page. GPS measures it directly, not from the distance between two places; it is averaged over about half a second.
- **Find them** (on a friend's page, `core/finder.h`): an arrow and the distance from afar, the strength of the radio close by. It beeps and buzzes faster and higher the closer you get, from 1.2 s to 0.1 s apart and from 700 to 2400 Hz. Both can be turned off. Without GPS, turn round once slowly with the Hail against your chest: your body weakens the signal from behind, and the arrow shows where it was strongest. In simulation that direction is right in 191 of 200 tries, half within 13° and 90% within 32° (`test/finder_test.cpp`).
  - The Hail asks the friend for a sign about every 2 s, on the usual shuffled channels, so the time limit for each channel holds. The friend's Hail answers with a fixed low power close by, shows that you are looking, and sends its place more often if it shares it with you. A sleeping Hail is woken first, which takes longer. A Hail that is off or out of range cannot be found; the last known place stays.
  - Both Hails need this version. On a Hail without a compass the arrow only works while you walk.
- **It says what is going on:** a text that has not arrived after 15 s says so under it. While the radio power is still on Low, as it is at first, that line and the Me page lead straight to it. The map tells what its buttons do, and that holding it drops a pin.
- **Look:** themes, accent colours, button shapes and four fonts, in Settings.
- **Easier to use:** bigger text, bold text, strong contrast, big keys, less movement, how long the screen stays on, and "Suggest words".
- **Words over the keyboard:** three suggestions while you type, and a missed neighbouring key is corrected when you press the word. Two spaces make a full stop. The list is `core/words.h` and nothing you type is stored or learned.
- **Time and sun:** a clock, sunrise and sunset where you are, how long it stays light, and the moon, worked out on the Hail itself (`core/sun.h`). "Dark after sunset" changes the theme by itself. The time zones know the changes of 2026 in British Columbia, Alberta, Manitoba and the Northwest Territories.
- **Remind me:** a text you have not seen buzzes again after one minute and after almost three. Off switch in Settings.
- **Tips:** short explanations, in Settings.
- **Pin:** hold the map for half a second to mark a place, then send it to a friend. It goes as the text "Meet here:" with the position, so it works with the phone app too. A press on such a text opens the map there.
- **Tap or hold a message** to send it on to someone else or to all friends, to write it again, or to delete it. A text to all friends goes out separately to each.
- **Trail:** the map draws the way you walked, 600 points at least 20 m apart, also after a restart. It never leaves your Hail. It pauses in standby, three minutes after the last use. Settings has "Always" for a walk that has to be complete, which keeps the Hail awake and uses more battery.
- **Range test**, on a friend's page: a small packet every ten seconds, in the quick mode and in the furthest one by turns, and which ones were answered. The map gets green, orange and red dots where you were. Every try goes to `range.csv` on the memory card too, with time, signal, position and distance. It stops after an hour.
- **Signal page**, in Settings: the noise on each of the 50 channels, how strong each friend comes in, and how many damaged packets were repaired. With it you can tell a noisy place from a bad antenna.

## Put it on an ESP32-S3
**Ready-made files:** `python -m esptool --chip esp32s3 write_flash 0x0 FILE`, with the file that fits your board. The wrong one does no good: the pins differ.

| Board | Screen chip | File |
| --- | --- | --- |
| v12 to v17 | ST7796S (MSP4031) | `hail-915-full.bin` |
| v18 | ILI9488 | `hail-915-board18-ili9488.bin` |
| v18 | ST7796 | `hail-915-board18-st7796.bin` |

The two files for board v18 need draft 12 of the board or later: pin 15 switches its light.

If the picture on a v18 is garbled or keeps scrolling, try the other v18 file.

**Board v18** (a draft, not final): to build it yourself, use `-DBOARD=18`, for example `arduino-cli compile -b esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi --build-property "compiler.cpp.extra_flags=-DBOARD=18" hail915`. Add `-DLCD_ST7796` if the screen has that chip instead of the ILI9488, and `-DLCD_INVERT` if all colours come out as their opposites. At the first start it asks you to press four crosses, because resistive touch has to be adjusted once. To do that again, hold a finger still on the screen for 15 seconds. With the screen off only the buttons wake it, so a pocket cannot. The memory card may be taken out and put back while the Hail is on. None of this has been tried on a real panel.

**Arduino IDE:** install "esp32 by Espressif" 3.2.0, open `hail915/hail915.ino`, choose ESP32S3 Dev Module and set: USB CDC On Boot = Enabled, Flash Size = 16MB, Partition Scheme = 16M Flash (3MB APP/9.9MB FATFS), PSRAM = OPI PSRAM. No other libraries needed.

**Parts check:** open a serial monitor at 115200. Ten seconds after the start it lists what answers: radio, touch, compass, memory card, GPS, sound, Bluetooth, battery voltage and buttons. Most keys show it again. For the bench: 1 to 4 set the speed of the screen's wire, 5 switches moving lists off and on. The Hail transmits by itself a few seconds after the start, so connect the antenna first. Pins are in `hail915/src/board/pins.h`.

## Maps
In the phone app, on the Map page, tap **Maps for the Hail**. Move the map to the place you want, choose what to show, and download. Then **Send to Hail**: the Hail opens its own Wi-Fi network for that, the phone asks if it may join, and the tiles go to the SD card (FAT32). If the connection drops, it goes on where it was. Update and Remove work the same way.

| Layer | From |
| --- | --- |
| Roads, bush roads, paths, water, camps, boat launches | OpenStreetMap |
| Snowmobile and ATV routes | OpenStreetMap. Patchy: many around Sudbury, almost none in Muskoka. The clubs' own trail map is not open data |
| Ontario trails | Ontario Trail Network, Ontario open data |
| Crown land, and Crown land in use (leases, permits) | Ontario open data, Ministry of Natural Resources |
| Lots and concessions | Ontario open data. Old survey lines, not who owns the land |
| My own tracks | GPX, KML or KMZ files, for example exported from another app |

- **Not possible:** the maps inside iHunter or Garmin. They are sold for use in those apps only. Private parcels with owners are not open data in Ontario either.
- **Size:** 66 kB for each tile on the card, at most 6000 tiles for one map.
- **Wi-Fi:** name and password are new every time and go to the phone over the paired Bluetooth link. It switches off when the map is there, or after 90 s without use.
- **Servers:** map data comes from `overpass.private.coffee`, with `ovp.dresel.systems` as a spare, both free for apps, and from `ws.lioservices.lrc.gov.on.ca`. The app draws the tiles itself, because openstreetmap.org does not allow its finished tiles to be downloaded for offline use.
- **Tested** with a simulated Hail over a network cable instead of Wi-Fi, once with the connection cut on purpose, and with the real map servers. Wi-Fi and the SD card have not been tried on a real Hail.

Maps are (c) OpenStreetMap contributors, ODbL, and contain information licensed under the Open Government Licence - Ontario.

**On a computer instead**, for whole provinces: download a .osm.pbf from https://download.geofabrik.de, then

    pip install osmium cairocffi pillow
    python tools/make_map.py ontario-latest.osm.pbf --box 43.55,-79.70,43.80,-79.20 --zoom 10-15 --out E:\

`--box` is south,west,north,east. The SD card must be FAT32. The biggest area costs the most space: each zoom step makes about four times as many tiles, 65 kB each. A whole province needs a computer with a lot of memory; cut the file down first with `osmium extract` if it runs out. Maps are (c) OpenStreetMap contributors, ODbL.

## Phone app (Android)
The app is in `../android`. Its texts, friends, map and settings all go through the Hail over Bluetooth Low Energy. GitHub builds it on every change: open Actions, the newest green "Android app" run, and download `app`.

- **Pairing:** once, with a six-digit code that the Hail shows. After that the link is encrypted. The app does not show the code to compare with a friend yet, the Hail does.
- **Range to the phone:** when the phone gets weak, the Hail asks it for Bluetooth 5's long distance mode, which is eight times slower and by its specification meant to be heard two to four times as far in the open; less in a pocket. Phones without it stay at the normal speed instead of the double one. Not tried with a real phone.
- **Holding on:** the Hail asks the phone to keep the connection through 10 s of silence (many give up after 5), and with nothing to say it listens only about every 0.2 s, which saves power. The phone may say no.
- **Standby:** a connected phone does not keep the Hail awake. After 2.5 minutes without use the app shows a warning with a "Stay connected" button, and 30 seconds later the Hail disconnects and sleeps. Typing counts as use, and unsent text is saved on the phone. Asleep, Bluetooth is off and the phone cannot find it until you press the power button or a friend's text wakes it.
- **Without GPS:** the app can lend the phone's position while it is on screen.
- **Look:** the same eight themes as on the Hail, or the one your phone uses. On the Hail page of the app.
- **Places in texts:** "Show on the map" under a text with a position. Hold the map to mark a place and send it to a friend.
- **Map:** OpenStreetMap over the internet. Places you have looked at stay on the phone. Maps for the Hail's own screen are separate, see Maps above.
- **Asks and restarts:** a friend request shows a notification, and after the phone restarts it finds the Hail again by itself.
- **Tested:** the app in an emulator against `test/fake_hail.cpp`, which runs this same code. Bluetooth itself has never been tried on real hardware.

The bytes between them are described in `hail915/src/core/phone.h`. `android/app/test-key.jks` is public on purpose, so an app signed with it proves nothing about who made it.

## Encryption
Everything between friends is encrypted: texts, voice messages, live talk, live positions and the ticks. It is on by itself, for every friendship separately. Both Hails need v13.

- **Compare the code once.** Open the friend on both Hails. Both show the same six digits, unless somebody sat between you while you became friends. Tap it when it matches. The chance that such a person gets the same code is one in a million.
- **Labels instead of numbers.** On the air a Hail uses a label that changes every 15 minutes. Only friends can tell whose it is; on screen nothing changes. Hails that pass things on follow the labels without knowing who they are.
- **Changed, forged and repeated packets are ignored.** Repeated texts also after a restart.
- **Live positions** have a key that only the friends you share with get. When you stop sharing with one of them, the others get a new one.

What it does not hide or stop:

- That a Hail is sending, when, how much, what kind of packet, and roughly from where.
- Your number and name while you add a friend, and all the time while "Show me nearby" is on. Turn that off to stay hidden behind the labels.
- Jamming, and disturbing the shared clock. Someone can also play your last packets again to look as if you were around, for up to half an hour, but not with new or old contents.
- Right after your Hail restarts, someone could play a recorded position or talk from the last 45 minutes to it once more.
- A friend you remove can no longer read anything, but can still recognise your labels until you delete all friends and take another number.
- Friends you share your position with could, with changed software, pass off a false position as yours to each other.
- Whoever holds your Hail can read what is stored on it. There is no PIN yet.

How: X25519 for a fresh key pair per friendship, with a fingerprint sent first so that six digits are enough; the private halves are erased afterwards. AES-256 in counter mode with a CMAC check value, which also gives the start value (like SIV), 48 bits. Ticks have 16 bits, to stay short. Live speech has 24 or 48 bits per packet, and 8 bits for each 0.16 s, so damaged packets stay useful. See `hail915/src/core/seal.cpp`. The mathematics is compared with a well-known library, and `test/secret_attacks.cpp` tries to break in. That is no replacement for an expert looking at it.

It costs 6 bytes per text and more for positions. At the very edge of the range, where a tenth of all pieces is lost, about a third longer.

## Mesh
Every Hail passes on texts, friend requests and live positions for others, up to 6 times. It needs no setup, and it also helps people who are not your friends. Turn it off, or keep a Hail always awake for it, in Settings or in the app.

- **Direct first:** a friend who was heard in the last 2 minutes gets four direct tries before others are asked.
- **Paths:** each Hail remembers whom it hears, and through whom it heard others. A known path is used first. Whoever misses twice is dropped, and then everyone who hears the text passes it on, holding back when somebody else already did.
- **Answers** go back the same way. A Hail that knows a text has arrived answers for the receiver, so it is not carried twice.
- **Sleeping Hails** in between are called awake one by one, also when others are awake but did not take the text on. Through one or two sleeping Hails a text takes 44 s on average (was 48), simulated.
- **Live positions** go through others about every 75 seconds or slower, only when a friend is out of direct reach. Voice clips are never passed on.
- **Private:** those in between cannot read what they carry, and do not learn who it is from or for.

Simulated hunting groups in forest: 1 W, full whips, everyone walking around in a square and sharing their position with all (`tools/sim/walk.sh`). Each number comes from 40 runs with 480 texts, and each text had 4 minutes:

| Group | Area | Texts arrive, direct only | With the mesh | Half of all texts there within | Friends live on the map, direct / mesh |
| --- | --- | --- | --- | --- | --- |
| 5 people | 2.5 x 2.5 km | 92% | 100% | 11 s | 89% / 98% |
| 5 people | 4 x 4 km | 71% | 94% | 23 s | 63% / 82% |
| 5 people | 5.5 x 5.5 km | 50% | 69% | 62 s | 43% / 52% |
| 8 people | 2.5 x 2.5 km | 94% | 100% | 21 s | 89% / 93% |
| 8 people | 4 x 4 km | 77% | 97% | 36 s | 65% / 80% |
| 8 people | 5.5 x 5.5 km | 57% | 82% | 71 s | 44% / 59% |

More people means more traffic on the same channels, so it gets slower. This has never run on real radios.

## Talking
Open a friend's chat (or use the last one) and hold **Talk**. Settings, on the Me page, sets what the button does, and how loud the speaker is.

- **Walkie-talkie:** it calls the friend, then sends while you speak, and they hear it while you speak. Let go, and they can answer. Only one can talk at a time.
- **Voice message:** it records up to 38 s and sends it when you let go. Lost pieces are sent again until all is there. It stays in the chat, tap it to hear it again.
- **Not heard live?** If the friend gets less than 60% of it, or cannot be reached live, the whole recording goes out as a voice message by itself. This only works up to 39 s, and not after it switched to the clear sound.
- **Two kinds of sound:** Far is Codec2 at 1300 bit/s, robotic. Clear is Opus at 6000 bit/s, close to a phone call. It starts with Far. The listener's Hail measures the signal and asks for Clear when it is strong, and for Far again when pieces get lost.
- **Lost pieces** are bridged with a short fading sound. In Clear, a sixth packet can replace any one of the five others in the same second. In Far, the good parts of a damaged packet are still used.
- Speech goes straight to the friend, never through others. Texts wait until the talking is over, but go in between the parts of a voice message.

Simulated, two Hails, 8 conversations of each kind with several sets of random numbers:

| | Speech heard | Delay at the start | An answer |
| --- | --- | --- | --- |
| Good signal, 30 s | 98 to 100% | 3 to 5 s | about 2 to 3 s |
| Only Far gets through | 99 to 100% | 4 to 6 s | about 2 to 3 s |
| 10% of packets lost | 84 to 92% | 4 to 8 s | about 2 to 3 s |
| Clear stops working halfway | 77 to 87% | 3 to 5 s | about 2 to 3 s |
| 5 of 50 channels jammed | 59 to 74% | 4 to 9 s | about 2 to 3 s |

Short talks of 2 to 5 s, simulated nearby: heard live 99.9% of the time, 97% after more than 3 quiet minutes, first word after 4 s. When the friend's Hail is asleep 97%, first word typically after 8.6 s, 9 of 10 within 13 s. When their "good night" was missed 90% (was 69%). The others arrive as a voice message. The microphone, the speaker and the speed of the compressors have never been tried on a real ESP32. The serial log counts frames that took too long.

`tools/get_codecs.py` makes `src/codec2` and `src/opus` from the original projects.

## The screen's speed
The display chip itself refreshes at up to about 112 pictures a second (ST7796S) or 117 (ILI9488), and that rate can change while it runs. The limit is the wire to it: a whole new picture takes about 61 ms at 40 MHz on the ST7796S, and about 138 ms at 26.67 MHz on the ILI9488, which needs three bytes for each dot. So only what changed is sent. Moving a list does not send the list again: the chip moves the picture in its own memory, and only the new lines go over the wire, about 1% of the dots. Calculated and checked against a simulated panel, not seen on a real one.

## Small test screen
If no 4 inch screen answers, a 0.96 inch 128 x 64 SSD1306 OLED shows the pairing code, your number and the last text. All on 3.3 V:

| OLED with 7 pins (SPI) | ESP32-S3 | | OLED with 4 pins (I2C) | ESP32-S3 |
| --- | --- | --- | --- | --- |
| D0 or SCK | GPIO45 | | SCL | GPIO42 |
| D1 or MOSI | GPIO48 | | SDA | GPIO44 |
| RES | GPIO39 | | | |
| DC | GPIO47 | | | |
| CS | GPIO13 | | | |

## Radio
Set in `hail915/src/core/link.h` and `hail915/src/board/radio.h`. All messengers must match, and all need v18: v17 cannot read the new second copies, and v16 and older are not heard at all.

- **Hopping:** 50 channels from 902.75 to 927.25 MHz. Everyone changes channel together every second, and packets also hop while they are sent. No unit uses one channel for more than 0.4 s in 20 s.
- **Shared time:** from GPS. Without GPS, units call until they find each other: on random channels, and every 21 s on a meeting channel of their own that follows from their number. A unit that has lost the time listens on its friends' meeting channels. In simulation half of them needed under 25 s, 9 of 10 about a minute, and a rare one 8 minutes.
- **Kept over a restart:** the shared time stays in the memory that survives a restart and being switched off, and the search starts around it. Simulated first text without GPS: after 1 minute off half are there within 3 s, after 5 minutes 24 s, after 15 minutes to hours about 35 s (9 of 10 within 1.5 minutes). To be checked on a real board.
- **Far mode order:** a packet walks through a shuffled list, and the next one starts 47 places further. So long packets can follow each other every 3 s without waiting for the 0.4 s limit. A 39 s voice message out of fast range takes about 2 minutes this way.

| Mode | Used for | Settings | A 45-letter text |
| --- | --- | --- | --- |
| Long | texts | SF12, 125 kHz, warm-up cut to 6 symbols | 2.9 s, sent twice |
| Far | positions, hellos, friends with a strong signal | SF11, 250 kHz | 0.7 s |
| Fast | speech, far sound | SF9, 250 kHz | |
| Clear | speech, clear sound | SF7, 500 kHz | |

Long only fits the 0.4 s limit because the warm-up is as short as the chip allows. The chip can first hop after the first header symbol, so the opening lasts 0.37 s. Everyone listens in long mode every third second. To a friend who was clearly strong in the last 2 minutes, texts go in far mode, with every sixth try in long mode.

**Texts go out twice.** In long mode the second copy follows the first directly, on other channels, without waiting for an answer. The second one is not a repeat: it holds repair data calculated from the text (Reed-Solomon, `core/parity.h`). Either one alone gives the text, and so do two damaged ones together, as long as the good stretches of both add up to the length of the text. Later rounds send new repair data, so every packet that comes in adds something. The checksum decides whether the result is right. If no answer comes, two more copies follow, so one round takes 12 s. The answer goes out twice too. Texts over about 130 letters send one part each round, because two would need too many channels within the 0.4 s limit.

**Texts are compressed** before they are encrypted (`core/squeeze.h`). Every Hail learns at its start from the same built-in list of words and sentences which letter is likely to come next, so an ordinary text takes about a third to a half of its letters: "Is the coffee ready?" goes out as 7 bytes instead of 20. A text that does not get shorter goes out as it is. Simulated texts of about 45 letters between friends whom only long mode reaches:

| | v17, half there within | v18, half there within | v17, 9 of 10 | v18, 9 of 10 |
| --- | --- | --- | --- | --- |
| 10% of the pieces lost | 12 s | 6 s | 41 s | 22 s |
| 20% lost | 37 s | 19 s | 107 s | 61 s |
| 20% of the blocks damaged | 19 s | 7 s | 40 s | 28 s |

The word list and the sentences are part of the format: after a change all Hails need the new version. The length of a packet now also depends on how ordinary the words are, and somebody listening can see that length.

**Repairs.** In far mode (nearby friends, and parts of voice messages) and for texts sent once, the receiver of a damaged packet sends back one fingerprint per chunk and gets only the wrong chunks again.

Simulated 45-letter texts in long mode, average time until the tick. v5 is the average of four runs of 80 texts:

| Hops lost | v4 | v5 |
| --- | --- | --- |
| 5% | 25 s | 16 s |
| 10% | 51 s | 24 s |
| 20% | 168 s | 84 s |

The text itself arrives before the tick: in a separate run half of them were in within 5 s at 5% loss, 8 s at 10% and 22 s at 20%.

With noise instead of lost pieces, v18 against v17. Texts whose tick came within 300 s, of 200:

| Text | Damaged blocks | v17 | v18 |
| --- | --- | --- | --- |
| 30 letters | 30% | 158 | 200 |
| 130 letters | 10% | 69 | 200 |
| 130 letters | 20% | 0 | 200 |

That is worth about 1 dB, so a little more range, and far fewer texts that hang at the edge of it.

**Tuning.** The receiver measures how far a friend's radio is off in frequency and corrects its own for it. It also measures the noise on every channel, also while the screen is being sent, for the signal page and the serial log. At every start, and about every 5 to 10 minutes, the receiver also calibrates itself against the mirror image of nearby channels, because that shifts with the temperature.

**Close by.** The answer to a packet in far mode may start at once, before anyone else's turn. Without GPS, Hails that have found company still look for other groups every 1 to 2 s during the first five minutes. Simulated (`tools/sim/near.sh` and `first.sh`):

| | v17 | v18 |
| --- | --- | --- |
| Two friends, time until the tick, average | 2.4 s | 2.0 s |
| Five friends, a text every 6 s, average | 4.0 s | 2.3 s |
| The same without GPS | 9.2 s | 3.3 s |
| Five Hails switched on without GPS, friends within, 9 of 10 | 276 s | 134 s |

**City range stays about the same.** Simulated downtown at 1 W, street to street: 92% of texts arrive at 0.6 km, 74% at 0.8 km and 50% at 1 km. Over open ground 94% arrive at 9 km and 87% at 10 km. With a clean signal the tick comes 3 to 4 s later than in v4, because the answer waits for the second copy. The text does not.

- **Saving** happens in a task of its own, in pieces of 4 kB (`board/keeper.h`). All messages together are 26 kB, about half a second of erasing and writing by usual flash timings: done in the main program, the screen would stand still and miss what you type. Never measured on a real board.
- **Standby:** after 3 minutes without use, the screen, GPS and SD card lose power and the radio and ESP32 sleep. Every 0.3 s the radio listens for 66 ms on its wake channel, which it tells in every packet. That channel stays the same for a day, so friends who were out of reach during your last standby still know it: a text to you then arrives after 6 to 8 s instead of 60 s (simulated averages). It follows from the key for your labels and the date, so a friend who has just been switched on knows it, too: 11 s with GPS (was 52), 21 s without (was 85).
- **Waking someone:** one 0.385 s burst of plain chirps on their wake channel, then a call packet that also sets their clock. If you missed their last wake channel, or it is jammed, a fixed spare channel per radio number works too. That took half of them about 1 minute in simulation, at worst 4. Standby does not start while charging or sharing a live position.
- **Room for the call:** a call needs nearly all the airtime allowed on six channels. So "I am awake again", position and search messages stay off the channels of sleeping friends, for up to 12 s, and a call and its text go ahead of them. When both had slept a short while, a text now arrives after 7 s with GPS (was 17) and 10 s without (was 20), simulated averages (`tools/sim/wake.cpp`). If the friend's "good night" was missed, the fifth try is a call, too: 35 to 45 s instead of 98 to 135.
- **First text after a standby, without GPS,** to a friend who stayed awake: typically 11 s when the clock kept good time (was 49), 34 s when it was up to 1% off (was 40), simulated. The Hail now listens for the answer in its own rhythm first, and a friend who hears it searching tells it that it has found them.
- **After a long standby** the sleeper's own clock can be far off. It checks a call against the time in the call itself, so it still knows the label its friend uses for it.
- **Battery in standby (calculated, never measured):** about 6 mA, so about 9 days on 1500 mAh, or 6 on a BL-5C of 1000 mAh.
- **The channel order is not secret.** It protects against interference and simple jammers, not against someone who has this code.
- **Power:** three steps in Settings, Signal: Low, Middle and Full. It starts with Low, for desk testing. The radio chip then gives 2, 10 or 17 dBm to the amplifier in the module. What comes out of the antenna socket at each step is not in the module's papers and has to be measured. All ranges here are for full power. While it sends, the Hail watches the battery and takes power back when that sags towards the voltage at which the board switches off, then tries more again after a minute (`core/ease.h`, calculated with a guessed battery). Never transmit without the antenna. Nothing here has been certified: check the ISED rules (RSS-247) before using full power.

Simulated texts delivered within 60 s to a nearby friend: 100% with 5 of 50 channels jammed, about 85% with 15, about 10% with 25, none with all jammed.

## Not in this version
A PIN. Talking from the phone app, and to more than one friend at once.

## Tests
    g++ -std=c++17 test/test.cpp hail915/src/core/{node,seal,secret}.cpp -o t && ./t
    g++ -std=c++17 -O2 test/hop_test.cpp hail915/src/core/{node,seal,secret,link}.cpp -o h && ./h

`./h 5` runs the radio test with other random numbers. A few checks fail now and then on unlucky numbers, in earlier versions too: voice drops from fast to far mode in a few clips, and sometimes a unit takes many minutes to pick up GPS time from the others or to wake up.

    g++ -std=c++17 test/phone_test.cpp hail915/src/core/{node,seal,secret,phone}.cpp -o p && ./p
    g++ -std=c++17 test/ui_test.cpp hail915/src/core/{node,seal,secret,ui,gfx}.cpp -o u && ./u
    g++ -std=c++17 test/secret_attacks.cpp hail915/src/core/{node,seal,secret}.cpp -o a && ./a
    python test/secret_test.py
    g++ -std=c++17 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all test/fuzz_test.cpp hail915/src/core/{node,seal,secret,phone,ui,gfx}.cpp -o f && ASAN_OPTIONS=detect_leaks=0 ./f 1 20000
    g++ -std=c++17 -O2 test/soak_test.cpp hail915/src/core/{node,seal,secret,link}.cpp -o s && ./s 1 30
    g++ -std=c++17 -O2 test/voice_test.cpp hail915/src/core/{node,seal,secret,link}.cpp -o v && ./v 1 200
    g++ -std=c++17 test/maps_test.cpp -o maps && ./maps
    g++ -std=c++17 test/parity_test.cpp -o y && ./y
    g++ -std=c++17 test/ease_test.cpp -o e && ./e
    g++ -std=c++17 -O2 test/squeeze_test.cpp -o q && ./q
    g++ -std=c++17 test/sun_test.cpp -o n && python3 test/sun_test.py | ./n
    g++ -std=c++17 -O2 test/mesh_test.cpp hail915/src/core/{node,seal,secret,link}.cpp -o m && ./m

Fonts: Inter, Nunito, Atkinson Hyperlegible and Zilla Slab, SIL Open Font License 1.1.
