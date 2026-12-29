// Which ESP32-S3 pin goes where. Same for the v12 and v13 boards.
#pragma once
#define PIN_TALK 0
#define PIN_VBUS 2
#define PIN_GPS_TX 3          // GPS sends, we listen, 9600 baud
#define PIN_POWER 4
#define PIN_5V_EN 5
#define PIN_PER_EN 6          // low = screen, SD card, GPS and compass powered
#define PIN_BAT 7
#define PIN_AMP_EN 8
#define PIN_RXEN 9
#define PIN_TXEN 10
#define PIN_LORA_CS 11
#define PIN_LORA_SCK 12
#define PIN_LCD_CS 13
#define PIN_LORA_MOSI 14
#define PIN_BAY_ON 15
#define PIN_LORA_MISO 21
#define PIN_LORA_DIO0 38
#define PIN_LCD_BL 39
#define PIN_LORA_DIO1 40
#define PIN_LCD_MISO 41
#define PIN_SCL 42
#define PIN_SD_CS 43
#define PIN_SDA 44
#define PIN_LCD_SCK 45
#define PIN_VIB 46
#define PIN_LCD_DC 47
#define PIN_LCD_MOSI 48
#define PIN_MIC 1
#define PIN_I2S_DOUT 16
#define PIN_I2S_BCLK 17
#define PIN_I2S_WS 18
