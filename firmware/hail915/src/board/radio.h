// SX1276 (E32-900M30S) over SPI, LoRa, hopping over 50 channels. The hopping itself is in core/link.cpp.
// A task of its own on the second processor core looks after the chip, so drawing the screen never delays a hop.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <esp_intr_alloc.h>
#include <hal/gpio_ll.h>
#include <soc/interrupts.h>
#include <esp_sleep.h>
#include "pins.h"
#include "../core/link.h"
#include "../core/ease.h"
// The battery in mV; the board halves the voltage. The radio and the rest of the program run on two processor cores, and the converter turns away whoever asks while
// it is busy with the other: that gives 0. So ask again, and else go by the last good answer.
inline float batteryMv() {
  static volatile int last = 0; int v = 0; for (int i = 0; i < 6 && !(v = analogReadMilliVolts(PIN_BAT)); i++) delayMicroseconds(70);
  if (v) last = v; return last * 2.f;
}
struct Radio : hop::Phy {
  static constexpr uint8_t SYNC = 0x5D;                  // everyone must use the same
  volatile bool weak = false;                            // battery below 3.6 V: the module needs the booster for listening too
  // The light on the back runs on the same booster as the radio's amplifier. It goes off for as long as the radio sends, so the booster never feeds both
  volatile bool torch = false, sending = false;
  static void light(bool on) {
#if BOARD >= 18
    digitalWrite(PIN_TORCH, on);
#endif
  }
  void setTorch(bool on) { if (lock && ok) xSemaphoreTake(lock, portMAX_DELAY); torch = on; if (!sending) { if (on) digitalWrite(PIN_5V_EN, HIGH); light(on); } if (lock && ok) xSemaphoreGive(lock); }      // going off, the booster follows at the next change of channel
  volatile int chipDbm = 2;                              // SX1276 drive, 2 to 17. The module's amplifier adds to it. From the settings
  struct Packet { uint8_t n, mode; int16_t rssi; uint8_t d[255]; };
  SPIClass spi{HSPI}; bool ok = false; hop::Link link{*this}; SemaphoreHandle_t lock = nullptr; QueueHandle_t inbox = nullptr; TaskHandle_t task = nullptr; volatile bool stop = false; bool tx = false; intr_handle_t alarm = nullptr;
  uint32_t rnd() override { return esp_random(); }
  // How loud it is on every channel while nobody sends, in dBm for 250 kHz. busy: the screen is being sent its picture, to see on the bench whether that disturbs the radio
  int8_t noise[hop::CHANNELS] = {0}; uint32_t noiseAt = 0; volatile bool busy = false; long loud[2] = {0}, looks[2] = {0};
  void listenIn() { int ch = link.hopChannel(0); if (ch < 0 || ch >= hop::CHANNELS || hearing()) return; bool b = busy; int v = rd(0x1B) - 157, s = link.airSpeed(); v += s == hop::LONG ? 3 : s == hop::CLEAR ? -3 : 0; if (v < -127 || v > 0) v = v > 0 ? 0 : -127; int d = noise[ch] ? v - noise[ch] : v; noise[ch] += !noise[ch] || d == 0 ? d : abs(d) < 8 ? (d > 0 ? 1 : -1) : d / 8; if (looks[b] < 1000000) { loud[b] += v; looks[b]++; } }
  uint8_t xfer(uint8_t a, uint8_t v) { spi.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LORA_CS, LOW); spi.transfer(a); uint8_t r = spi.transfer(v); digitalWrite(PIN_LORA_CS, HIGH); spi.endTransaction(); return r; }
  uint8_t rd(uint8_t a) { return xfer(a & 0x7F, 0); }
  void wr(uint8_t a, uint8_t v) { xfer(a | 0x80, v); }
  void mode(uint8_t m) { wr(0x01, 0x80 | m); }
  void tune(int ch) { uint32_t f = (uint32_t)((uint64_t)hop::khz(ch) * 16384 / 1000); wr(0x06, f >> 16); wr(0x07, f >> 8); wr(0x08, f); }
  // No two crystals run equally fast, and what the other one sends slowly slides out of step with our own chirps: up to 19 of the
  // 4096 steps of a symbol by the end of the longest LONG text, at 20 ppm.
  // The chip measures the difference with every packet and can allow for it in the next one (RegFei and RegPpmCorrection). hz: that difference on air, for the test on the bench
  int hz = 0; int8_t ppm = 0; uint32_t ppmAt = 0;
  void drift(hop::Speed s) { int32_t r = (rd(0x28) & 15) << 16 | rd(0x29) << 8 | rd(0x2A); if (r & 0x80000) r -= 0x100000; int e = (int)((int64_t)r * 16777216 / 32000000 * hop::BW_KHZ[s] / 500), now = e * 95 / 100 / 915; hz = e; if (abs(now) > 40) return; ppm = ppmAt && millis() - ppmAt < 600000 && abs(now - ppm) < 8 ? (ppm + now) / 2 : now; ppmAt = millis(); }
  void speed(hop::Speed s, bool sending = false) {
    if (sending) drive();
    wr(0x27, sending || !ppmAt || millis() - ppmAt > 600000 ? 0 : (uint8_t)ppm);
    wr(0x1D, (hop::BW_KHZ[s] == 125 ? 0x70 : hop::BW_KHZ[s] == 250 ? 0x80 : 0x90) | 0x02); wr(0x1E, hop::SF[s] << 4 | 0x04); wr(0x26, s == hop::LONG ? 0x0C : 0x04);   // width, 4/5 with header; checksum; slow-symbol mode for LONG
    wr(0x20, 0); wr(0x21, hop::PREAMBLE[s]); wr(0x24, s == hop::CLEAR ? 0 : hop::HOP_SYMBOLS[s]);
    bool wide = s == hop::CLEAR; wr(0x36, wide ? 0x02 : 0x03); if (wide) wr(0x3A, 0x64); wr(0x31, wide ? 0xC3 : 0x43); if (!wide) { wr(0x2F, 0x40); wr(0x30, 0x00); }      // Semtech's fixes: sensitivity at 500 kHz, false signals at 125 and 250 kHz
  }
  // The receiver also hears a mirror image of what is a little beside its channel. The chip measures how to cancel that (the chip's maker does it at every
  // start too). By itself it only does so for the 434 MHz band when it gets power, and it shifts with the temperature, so it is measured again from time to time. About 10 ms
  uint32_t calibratedAt = 0; bool calibrated = false;
  void calibrate() {
    wr(0x01, 0x80); delay(1); wr(0x01, 0x00); delay(1); wr(0x01, 0x01); delay(1); tune(hop::CHANNELS / 2); uint8_t was = rd(0x09); wr(0x09, 0);
    wr(0x3B, (rd(0x3B) & 0x3F) | 0x40); uint32_t t0 = millis(); delay(1); while (rd(0x3B) & 0x20 && millis() - t0 < 30) delay(1); calibrated = !(rd(0x3B) & 0x20); wr(0x09, was);
    wr(0x01, 0x00); delay(1); wr(0x01, 0x80); delay(1); basics(); calibratedAt = millis();
  }
  Ease ease{BOARD >= 18 ? 3200 : 3600};                   // less power when that pulls the battery down
  void drive() { int d = ease.of(chipDbm); wr(0x09, 0x80 | (constrain(d, 2, 17) - 2)); }
  void basics() { drive(); wr(0x4D, 0x84); wr(0x0B, 0x2B); wr(0x0C, 0x23); wr(0x0E, 0); wr(0x0F, 0); wr(0x39, SYNC); }
  void amplifier() { sending = true; light(false); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_5V_EN, HIGH); vTaskDelay(pdMS_TO_TICKS(4)); digitalWrite(PIN_TXEN, HIGH); delayMicroseconds(200); }
  // Plain chirps: start a packet with an endless warm-up, and cut it off again in endBurst
  void burst(int ch) override { mode(1); amplifier(); speed(hop::LONG, true); tune(ch); wr(0x20, 0xFF); wr(0x21, 0xFF); wr(0x24, 0); wr(0x12, 0xFF); wr(0x0E, 0); wr(0x0D, 0); wr(0x22, 1); wr(0x00, 0); wr(0x40, 0xF0); tx = false; mode(3); }
  void endBurst() override { mode(1); digitalWrite(PIN_TXEN, LOW); wr(0x12, 0xFF); }
  void listen(int ch, hop::Speed s) override {
    tx = false; digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_RXEN, HIGH); digitalWrite(PIN_5V_EN, weak || torch); sending = false; light(torch);
    mode(1); speed(s); tune(ch); wr(0x12, 0xFF); wr(0x0F, 0); wr(0x0D, 0); wr(0x40, 0x10); mode(5);        // DIO0 packet in, DIO1 change channel
  }
  void send(int ch, hop::Speed s, const uint8_t* p, size_t n) override {
    mode(1); amplifier();
    speed(s, true); tune(ch); wr(0x12, 0xFF); wr(0x0E, 0); wr(0x0D, 0); wr(0x22, n); for (size_t i = 0; i < n; i++) wr(0x00, p[i]); wr(0x40, 0x50); tx = true; mode(3);   // DIO0 packet out, DIO1 change channel
  }
  int hearing() override { if (rd(0x12) & 0x10) return 2; return rd(0x18) & 0x03 ? 1 : 0; }
  // attachInterrupt() sets up its interrupt in a system task with a very small stack. When another interrupt comes in at that moment the stack overflows, and
  // the chip restarts. It happened in about one of 80 starts on an emulated chip. So the interrupt of the two radio lines is set up here instead.
  void lines(bool on) { for (int p : {PIN_LORA_DIO0, PIN_LORA_DIO1}) { gpio_intr_disable((gpio_num_t)p); if (on) { gpio_set_intr_type((gpio_num_t)p, GPIO_INTR_POSEDGE); gpio_ll_clear_intr_status_high(&GPIO, 1u << (p - 32)); gpio_intr_enable((gpio_num_t)p); } } }
  static void isr(void* me) { uint32_t s; gpio_ll_get_intr_status_high(&GPIO, xPortGetCoreID(), &s); gpio_ll_clear_intr_status_high(&GPIO, s); BaseType_t w = pdFALSE; vTaskNotifyGiveFromISR(((Radio*)me)->task, &w); if (w) portYIELD_FROM_ISR(); }
  static void run(void* me) { ((Radio*)me)->work(); }
  void work() {
    static Packet in; xSemaphoreTake(lock, portMAX_DELAY); link.begin(millis()); xSemaphoreGive(lock);
    while (!stop) {
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2)); xSemaphoreTake(lock, portMAX_DELAY); uint8_t f = rd(0x12);
      if (f & 0x02) { tune(link.hopChannel(rd(0x1C) & 0x3F)); wr(0x12, 0x02); }                              // the next piece goes here
      if (tx) { if (f & 0x08) { wr(0x12, 0xFF); link.sent(millis()); } }
      else if (f & 0x40) {
        size_t n = rd(0x13); bool good = !(f & 0x20) && rd(0x1C) & 0x40, fits = n <= sizeof in.d; int rs = rd(0x1A) - 157; int8_t snr = rd(0x19); if (snr < 0) rs += snr / 4; uint32_t at = millis();
        if (good && link.airSpeed() != hop::CLEAR) drift(link.airSpeed());
        if (fits) {                                                                                       // a damaged packet stays in the chip too, and is mostly right
          wr(0x0D, rd(0x10)); for (size_t i = 0; i < n; i++) in.d[i] = rd(0x00);
          if ((n = good ? link.received(at, in.d, n) : link.damaged(at, in.d, n))) { in.n = n; in.mode = link.heardAs | (good || !link.torn ? 0 : 0x80); in.rssi = rs; xQueueSend(inbox, &in, 0); }
        } else link.broken(at);
      }
      { uint32_t now = millis(); if (!tx) ease.quiet(now); else if (ease.due(now) && ease.sending(now, batteryMv(), chipDbm)) drive(); }
      link.tick(millis()); if (!tx && millis() - noiseAt >= 97) { noiseAt = millis(); listenIn(); }
      if (!tx && millis() - calibratedAt > 600000 && !link.busy() && link.airSpeed() == hop::FAR && !hearing()) { calibrate(); link.listenNowPublic(); }
      xSemaphoreGive(lock);
    }
    mode(0); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_5V_EN, LOW); task = nullptr; vTaskDelete(nullptr);
  }
  bool begin() {
    pinMode(PIN_LORA_CS, OUTPUT); digitalWrite(PIN_LORA_CS, HIGH); pinMode(PIN_RXEN, OUTPUT); pinMode(PIN_TXEN, OUTPUT); pinMode(PIN_5V_EN, OUTPUT); pinMode(PIN_LORA_DIO0, INPUT); pinMode(PIN_LORA_DIO1, INPUT);
    digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_5V_EN, LOW); spi.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, -1);
    delay(20); if (rd(0x42) != 0x12) return ok = false;
    wr(0x01, 0x00); delay(5); wr(0x01, 0x80); delay(5);  // LoRa can only be chosen while asleep
    calibrate(); speed(hop::FAR);
    lock = xSemaphoreCreateMutex(); inbox = xQueueCreate(6, sizeof(Packet)); if (!lock || !inbox || xTaskCreatePinnedToCore(run, "radio", 6144, this, 20, &task, 0) != pdPASS) return ok = false;
    if (!alarm && esp_intr_alloc(ETS_GPIO_INTR_SOURCE, 0, isr, this, &alarm) != ESP_OK) Serial.println("Radio interrupt failed");      // then the task looks by itself every 2 ms
    lines(true); return ok = true;
  }
  // Standby. The ESP32 and the radio both sleep. Every 0.3 s the radio listens for two chirps (66 ms) on the agreed channel, every third time
  // also on the spare one. The ESP32 sleeps through that too, and the radio's DIO0 line wakes it. After a hit it listens for the call.
  void checkBattery(uint32_t mV) { if (mV < 3600) weak = true; else if (mV > 3700) weak = false; }
  enum Woken { BUTTON, CALL, TIME_UP };
  uint32_t sniffs = 0, hits = 0;
  static void napPins() { for (int p : {PIN_LORA_CS, PIN_RXEN, PIN_TXEN, PIN_5V_EN, PIN_PER_EN, PIN_LCD_BL, PIN_VIB, PIN_AMP_EN, 15, PIN_POWER, PIN_TALK, PIN_LORA_DIO0}) gpio_sleep_sel_dis((gpio_num_t)p); }
  static bool pressed() { return !digitalRead(PIN_POWER) || !digitalRead(PIN_TALK) || digitalRead(PIN_VBUS); }          // or a charger was plugged in
  static void nap(uint32_t ms, bool untilRadio) {
    if (!ms) return;
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL); gpio_wakeup_enable((gpio_num_t)PIN_POWER, GPIO_INTR_LOW_LEVEL); gpio_wakeup_enable((gpio_num_t)PIN_TALK, GPIO_INTR_LOW_LEVEL);
    if (untilRadio) gpio_wakeup_enable((gpio_num_t)PIN_LORA_DIO0, GPIO_INTR_HIGH_LEVEL); else gpio_wakeup_disable((gpio_num_t)PIN_LORA_DIO0);
    esp_sleep_enable_gpio_wakeup(); esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000); esp_light_sleep_start();
  }
  void boost(bool on) { if (!weak) return; digitalWrite(PIN_5V_EN, on); if (on) delay(3); }
  bool sniff(int ch) {
    boost(true); mode(1); speed(hop::LONG); tune(ch); wr(0x12, 0xFF); wr(0x40, 0xA0); digitalWrite(PIN_RXEN, HIGH); mode(7); sniffs++;                      // DIO0: listening done
    uint32_t t0 = millis(); while (!(rd(0x12) & 0x04) && millis() - t0 < 120 && !pressed()) nap(100, true);
    bool hit = rd(0x12) & 0x01; wr(0x12, 0xFF); mode(0); digitalWrite(PIN_RXEN, LOW); boost(false); return hit;
  }
  // Listens for the call that follows a burst. True when a whole packet came in.
  bool hearCall(int wake, Packet& in) {
    boost(true); digitalWrite(PIN_RXEN, HIGH); mode(1); speed(hop::LONG); tune(hop::callChannel(wake, 0)); wr(0x12, 0xFF); wr(0x0F, 0); wr(0x0D, 0); wr(0x40, 0x10); mode(5);
    uint32_t t0 = millis(); bool got = false, coming = false;
    while (millis() - t0 < (coming ? 5000u : (uint32_t)hop::CALL_WAIT_MS)) {
      uint8_t f = rd(0x12); if (f & 0x02) { tune(hop::callChannel(wake, rd(0x1C) & 0x3F)); wr(0x12, 0x02); }
      if (f & 0x10 || rd(0x18) & 0x03) coming = true; else if (coming && millis() - t0 > 2500) break;
      if (f & 0x40) { size_t n = rd(0x13); if (!(f & 0x20) && rd(0x1C) & 0x40 && n <= sizeof in.d) { in.rssi = rd(0x1A) - 157; wr(0x0D, rd(0x10)); for (size_t i = 0; i < n; i++) in.d[i] = rd(0x00); in.n = n; in.mode = hop::LONG; got = true; } break; }
      delay(1);
    }
    wr(0x12, 0xFF); mode(0); digitalWrite(PIN_RXEN, LOW); boost(false); return got;
  }
  // wanted(packet, length) decides whether a call is for us. in then holds the call, already without its time stamp.
  template <class F> Woken standby(uint8_t agreed, uint8_t spare, uint32_t maxMs, Packet& in, F wanted) {
    xSemaphoreTake(lock, portMAX_DELAY); lines(false); napPins(); mode(0); digitalWrite(PIN_TXEN, LOW); digitalWrite(PIN_RXEN, LOW); digitalWrite(PIN_5V_EN, LOW); calibrate();
    Woken why = TIME_UP; uint32_t start = millis(), next = start; size_t n = 0;
    for (uint32_t i = 1; millis() - start < maxMs; i++) {
      if (pressed()) { why = BUTTON; break; }
      if (i % 1000 == 0) { checkBattery(batteryMv()); calibrate(); }                      // every 5 minutes
      int ch = agreed; bool hit = sniff(ch); if (!hit && i % hop::SPARE_EVERY == 0) hit = sniff(ch = spare);
      if (hit) { hits++; if (hearCall(ch, in) && in.n > hop::STAMP && wanted(in.d + hop::STAMP, in.n - hop::STAMP, hop::Link::stamped(in.d))) { why = CALL; break; } next = millis(); }
      next += hop::SNIFF_EVERY_MS; int32_t left = next - millis(); if (left > 0) nap(left, false); else next = millis();
    }
    uint32_t at = millis(); esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL); for (int p : {PIN_POWER, PIN_TALK, PIN_LORA_DIO0}) gpio_wakeup_disable((gpio_num_t)p);
    link.slept(at); if (why == CALL) { n = link.receivedCall(at, in.d, in.n); in.n = n; }
    link.listenNowPublic(); lines(true); xSemaphoreGive(lock); return why;
  }
  void end() { if (!ok) { mode(0); return; } lines(false); stop = true; while (task) delay(2); ok = false; }
  // From the main program:
  bool get(Packet& p) { return ok && xQueueReceive(inbox, &p, 0) == pdTRUE; }
  template <class F> void with(F f) { if (!ok) return; xSemaphoreTake(lock, portMAX_DELAY); f(link); xSemaphoreGive(lock); }
};
