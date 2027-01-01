# Hail 915 hardware: board v18 and case v14

**Current design:** board v18 draft 16 and case v14. Checked by computer, **never built**. Order the smallest batch first.

![Case v14: front, back, battery bay, inside](case-v14/hail-915-case-v14.png)

65 x 112.6 x 11.1 mm, with a swappable BL-5C battery behind a door that opens without tools, and a flashlight on the back.

| Folder or file | For |
| --- | --- |
| [`v18-draft16/`](v18-draft16/) | the board: overview, KiCad files, circuit as PDF, 3D model |
| [`v18-draft16/factory-files/`](v18-draft16/factory-files/) | gerbers, parts list and placement for JLCPCB |
| [`v18-draft16/PARTS.md`](v18-draft16/PARTS.md), [`QUOTE.md`](v18-draft16/QUOTE.md), [`BUILD-GUIDE.md`](v18-draft16/BUILD-GUIDE.md), [`FIRST-POWER-UP.md`](v18-draft16/FIRST-POWER-UP.md) | what to buy, what the board costs, how to build it with a picture for each step, and how to test it |
| [`v18-draft16-checks/`](v18-draft16-checks/CHECKS.md) | proof that the factory files match the circuit, and what only a real board can show |
| [`case-v14/`](case-v14/) | the case: STEP to edit, print files, and [what a new case must respect](case-v14/NEW-CASE-RULES.md) |

The motor and the GPS antenna fit beside the radio in this version. The measured gaps are in the [overview](v18-draft16/README.md#measured-gaps).

**Older, replaced:** board v17 (files in this folder and `order/`, [its build guide](README-v17.md)), `v18-draft7/` and `case-v9-draft/`.

## Battery cut-off
When the battery falls to about 3.05 V, the board cuts the power to everything by itself. It comes back by itself at about 3.2 V. Calculated, not measured. This is not the on/off switch, that is the Power button (deep sleep).

## Pin map
| GPIO | Signal | GPIO | Signal |
| --- | --- | --- | --- |
| 0 | Talk button, active low, wakes, boot select | 18 | I2S word clock |
| 1 | Microphone data | 19 / 20 | USB D- / D+ |
| 2 | USB voltage / 2 (ADC) | 21 | Radio MISO |
| 3 | GPS TX into the ESP32, 9600 baud at start | 38 | Radio DIO0 |
| 4 | Power button, active low, wakes | 39 | Screen backlight (PWM) |
| 5 | 5 V booster on | 40 | Radio DIO1 |
| 6 | Peripherals on, **active low** | 41 | Screen / SD MISO |
| 7 | Battery voltage / 2 (ADC) | 42 | I2C SCL (touch, motion sensor) |
| 8 | Amplifier on | 43 | SD card CS |
| 9 | Radio RXEN | 44 | I2C SDA |
| 10 | Radio TXEN | 45 | Screen / SD clock |
| 11 | Radio NSS | 46 | Vibration motor |
| 12 | Radio SCK | 47 | Screen DC |
| 13 | Screen CS | 48 | Screen / SD MOSI |
| 14 | Radio MOSI | 35 to 37 | used by the module's memory |
| 15 | Flashlight LED, high = on | | |
| 16 | Speaker data | | |
| 17 | I2S bit clock | | |

## Rules for the software
- **Transmit:** booster on (GPIO5), wait 3 ms, RXEN low, TXEN high, send. Then TXEN low, booster off.
- **Listen:** RXEN high, TXEN low, booster off. The radio then runs straight from the battery. Below 3.6 V keep the booster on. A BL-5C battery sags about 0.3 V while sending, so measure at rest.
- **Off with the Power button** is deep sleep: radio in sleep mode, RXEN and TXEN low, peripherals off. About 0.1 mA. At about 3.05 V the board cuts the power itself, without warning the software, so save as you go.
- Before switching the peripherals off, set every pin that goes to them low or floating.
- Hold the button on the left side (Talk) and tap Reset for update mode, also when the two buttons are swapped for right-hand use.
- The radio has no reset line (it resets itself at power-up). Use DIO1 for the hop signal. The touch chip is an NS2009 at I2C address 0x48. Its interrupt line is not connected. From draft 15 the GPS is a u-blox MAX-M10S, set up over I2C at address 0x42. From draft 16 the compass MMC5983MA is on the same wires at 0x30. The motion sensor LSM6DS3TR-C (draft 14 and later) is on the same wires at 0x6A, also without an interrupt line.
- **Flashlight:** GPIO15 high. Keep the 5 V booster (GPIO5) on with it, otherwise the LED is only dim. Off before deep sleep and while the radio sends.
- Full 1 W in Canada is for hopping over 50 or more channels in 902 to 928 MHz (RSS-247). The anti-jam hopping needs that anyway.

- The microphone shares the amplifier's clock, so never record and play at the same time.
