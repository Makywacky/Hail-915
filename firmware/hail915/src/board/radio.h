// SX1276 (E32-900M30S) over SPI, LoRa, one fixed channel. Proof of concept: no channel hopping yet.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "pins.h"
struct Radio {
  // Everyone must use the same settings. 500 kHz wide, SF10: about 0.2 s for a short packet.
  static constexpr float MHZ = 915.0; static constexpr int SF = 10; static constexpr uint8_t SYNC = 0x5D;
  int chipDbm = 2;                                       // SX1276 drive, 2 to 17. The module's amplifier adds to it. 2 = desk testing
  SPIClass spi{HSPI}; bool ok = false, sending = false; uint32_t sentAt = 0, waitUntil = 0, busySince = 0;
  uint8_t xfer(uint8_t a, uint8_t v) { spi.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LORA_CS, LOW); spi.transfer(a); uint8_t r = spi.transfer(v); digitalWrite(PIN_LORA_CS, HIGH); spi.endTransaction(); return r; }
  uint8_t rd(uint8_t a) { return xfer(a & 0x7F, 0); }
  void wr(uint8_t a, uint8_t v) { xfer(a | 0x80, v); }
  void mode(uint8_t m) { wr(0x01, 0x80 | m); }
  void listen() { digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_RXEN, HIGH); digitalWrite(PIN_5V_EN, LOW); mode(1); wr(0x12, 0xFF); wr(0x0F, 0); wr(0x0D, 0); wr(0x40, 0x00); mode(5); }
  bool begin() {
    pinMode(PIN_LORA_CS, OUTPUT); digitalWrite(PIN_LORA_CS, HIGH); pinMode(PIN_RXEN, OUTPUT); pinMode(PIN_TXEN, OUTPUT); pinMode(PIN_5V_EN, OUTPUT); pinMode(PIN_LORA_DIO0, INPUT);
    digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_5V_EN, LOW); spi.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, -1);
    delay(20); if (rd(0x42) != 0x12) return ok = false;
    wr(0x01, 0x00); delay(5); wr(0x01, 0x80); delay(5);  // LoRa can only be chosen while asleep
    uint32_t f = (uint32_t)(MHZ * 16384.0); wr(0x06, f >> 16); wr(0x07, f >> 8); wr(0x08, f);
    wr(0x09, 0x80 | (constrain(chipDbm, 2, 17) - 2)); wr(0x4D, 0x84); wr(0x0B, 0x2B);
    wr(0x0C, 0x23); wr(0x0E, 0); wr(0x0F, 0);
    wr(0x1D, 0x92); wr(0x1E, SF << 4 | 0x04); wr(0x26, 0x04);          // 500 kHz, 4/5, header, checksum, auto gain
    wr(0x20, 0); wr(0x21, 10); wr(0x39, SYNC); wr(0x36, 0x02); wr(0x3A, 0x64);   // last two: Semtech's 500 kHz sensitivity fix
    listen(); return ok = true;
  }
  bool quiet() { return !sending && (int32_t)(millis() - waitUntil) >= 0 && !(rd(0x18) & 0x0B); }   // nobody's signal, sync or header right now
  void send(const uint8_t* p, size_t n) {
    mode(1); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_5V_EN, HIGH); delay(4); digitalWrite(PIN_TXEN, HIGH); delayMicroseconds(200);
    wr(0x12, 0xFF); wr(0x0E, 0); wr(0x0D, 0); wr(0x22, n); for (size_t i = 0; i < n; i++) wr(0x00, p[i]); wr(0x40, 0x40); mode(3); sending = true; sentAt = millis();
  }
  // Returns the length of a received packet, or 0
  size_t poll(uint8_t* p, int& rssi) {
    if (!ok) return 0;
    if (sending) { if ((rd(0x12) & 0x08) || millis() - sentAt > 4000) { sending = false; waitUntil = millis() + 60 + esp_random() % 200; listen(); } return 0; }
    uint8_t f = rd(0x12); if (!(f & 0x40)) return 0; wr(0x12, 0xFF); if (f & 0x20) return 0;       // broken packet
    size_t n = rd(0x13); if (!(rd(0x1C) & 0x40)) return 0; wr(0x0D, rd(0x10)); for (size_t i = 0; i < n; i++) p[i] = rd(0x00);
    rssi = rd(0x1A) - 157; int8_t snr = rd(0x19); if (snr < 0) rssi += snr / 4; waitUntil = millis() + 20 + esp_random() % 80; return n;
  }
  void holdOff() { waitUntil = millis() + 40 + esp_random() % 160; }
};
