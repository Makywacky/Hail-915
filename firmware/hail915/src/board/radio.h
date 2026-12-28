// SX1276 (E32-900M30S) over SPI, LoRa, hopping over 50 channels. The hopping itself is in core/link.cpp.
// A task of its own on the second processor core looks after the chip, so drawing the screen never delays a hop.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "pins.h"
#include "../core/link.h"
struct Radio : hop::Phy {
  static constexpr uint8_t SYNC = 0x5D;                  // everyone must use the same
  int chipDbm = 2;                                       // SX1276 drive, 2 to 17. The module's amplifier adds to it. 2 = desk testing
  struct Packet { uint8_t n; int16_t rssi; uint8_t d[250]; };
  SPIClass spi{HSPI}; bool ok = false; hop::Link link{*this}; SemaphoreHandle_t lock = nullptr; QueueHandle_t inbox = nullptr; TaskHandle_t task = nullptr; volatile bool stop = false; bool tx = false;
  uint32_t rnd() override { return esp_random(); }
  uint8_t xfer(uint8_t a, uint8_t v) { spi.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LORA_CS, LOW); spi.transfer(a); uint8_t r = spi.transfer(v); digitalWrite(PIN_LORA_CS, HIGH); spi.endTransaction(); return r; }
  uint8_t rd(uint8_t a) { return xfer(a & 0x7F, 0); }
  void wr(uint8_t a, uint8_t v) { xfer(a | 0x80, v); }
  void mode(uint8_t m) { wr(0x01, 0x80 | m); }
  void tune(int ch) { uint32_t f = (uint32_t)((uint64_t)hop::khz(ch) * 16384 / 1000); wr(0x06, f >> 16); wr(0x07, f >> 8); wr(0x08, f); }
  void speed(hop::Speed s) { wr(0x1E, hop::SF[s] << 4 | 0x04); wr(0x24, hop::HOP_SYMBOLS[s]); }
  void listen(int ch, hop::Speed s) override {
    tx = false; digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_RXEN, HIGH); digitalWrite(PIN_5V_EN, LOW);
    mode(1); speed(s); tune(ch); wr(0x12, 0xFF); wr(0x0F, 0); wr(0x0D, 0); wr(0x40, 0x10); mode(5);        // DIO0 packet in, DIO1 change channel
  }
  void send(int ch, hop::Speed s, const uint8_t* p, size_t n) override {
    mode(1); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_5V_EN, HIGH); vTaskDelay(pdMS_TO_TICKS(4)); digitalWrite(PIN_TXEN, HIGH); delayMicroseconds(200);
    speed(s); tune(ch); wr(0x12, 0xFF); wr(0x0E, 0); wr(0x0D, 0); wr(0x22, n); for (size_t i = 0; i < n; i++) wr(0x00, p[i]); wr(0x40, 0x50); tx = true; mode(3);   // DIO0 packet out, DIO1 change channel
  }
  int hearing() override { if (rd(0x12) & 0x10) return 2; return rd(0x18) & 0x03 ? 1 : 0; }
  static void IRAM_ATTR isr(void* me) { BaseType_t w = pdFALSE; vTaskNotifyGiveFromISR(((Radio*)me)->task, &w); if (w) portYIELD_FROM_ISR(); }
  static void run(void* me) { ((Radio*)me)->work(); }
  void work() {
    static Packet in; xSemaphoreTake(lock, portMAX_DELAY); link.begin(millis()); xSemaphoreGive(lock);
    while (!stop) {
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2)); xSemaphoreTake(lock, portMAX_DELAY); uint8_t f = rd(0x12);
      if (f & 0x02) { tune(link.hopChannel(rd(0x1C) & 0x3F)); wr(0x12, 0x02); }                              // the next piece goes here
      if (tx) { if (f & 0x08) { wr(0x12, 0xFF); link.sent(millis()); } }
      else if (f & 0x40) {
        size_t n = rd(0x13); bool good = !(f & 0x20) && rd(0x1C) & 0x40 && n <= sizeof in.d; int rs = rd(0x1A) - 157; int8_t snr = rd(0x19); if (snr < 0) rs += snr / 4; uint32_t at = millis();
        if (good) { wr(0x0D, rd(0x10)); for (size_t i = 0; i < n; i++) in.d[i] = rd(0x00); if ((n = link.received(at, in.d, n))) { in.n = n; in.rssi = rs; xQueueSend(inbox, &in, 0); } } else link.broken(at);
      }
      link.tick(millis()); xSemaphoreGive(lock);
    }
    mode(0); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_5V_EN, LOW); task = nullptr; vTaskDelete(nullptr);
  }
  bool begin() {
    pinMode(PIN_LORA_CS, OUTPUT); digitalWrite(PIN_LORA_CS, HIGH); pinMode(PIN_RXEN, OUTPUT); pinMode(PIN_TXEN, OUTPUT); pinMode(PIN_5V_EN, OUTPUT); pinMode(PIN_LORA_DIO0, INPUT); pinMode(PIN_LORA_DIO1, INPUT);
    digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_5V_EN, LOW); spi.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, -1);
    delay(20); if (rd(0x42) != 0x12) return ok = false;
    wr(0x01, 0x00); delay(5); wr(0x01, 0x80); delay(5);  // LoRa can only be chosen while asleep
    wr(0x09, 0x80 | (constrain(chipDbm, 2, 17) - 2)); wr(0x4D, 0x84); wr(0x0B, 0x2B); wr(0x0C, 0x23); wr(0x0E, 0); wr(0x0F, 0);
    wr(0x1D, 0x82); wr(0x26, 0x04);                      // 250 kHz, 4/5, header; auto gain
    wr(0x20, 0); wr(0x21, hop::PREAMBLE); wr(0x39, SYNC); wr(0x31, rd(0x31) & 0x7F); wr(0x2F, 0x40); wr(0x30, 0x00);   // last three: Semtech's fix for false signals at 250 kHz
    lock = xSemaphoreCreateMutex(); inbox = xQueueCreate(6, sizeof(Packet)); if (!lock || !inbox || xTaskCreatePinnedToCore(run, "radio", 6144, this, 20, &task, 0) != pdPASS) return ok = false;
    attachInterruptArg(PIN_LORA_DIO0, isr, this, RISING); attachInterruptArg(PIN_LORA_DIO1, isr, this, RISING); return ok = true;
  }
  void end() { if (!ok) { mode(0); return; } detachInterrupt(PIN_LORA_DIO0); detachInterrupt(PIN_LORA_DIO1); stop = true; while (task) delay(2); ok = false; }
  // From the main program:
  bool get(Packet& p) { return ok && xQueueReceive(inbox, &p, 0) == pdTRUE; }
  template <class F> void with(F f) { if (!ok) return; xSemaphoreTake(lock, portMAX_DELAY); f(link); xSemaphoreGive(lock); }
};
