// Hail 915 listen-only test, v2. For boards v12 to v18 (same radio pins). It NEVER transmits: TXEN and the 5 V booster stay low,
// and the radio is only ever put in sleep, standby or receive.
// Arduino IDE: ESP32S3 Dev Module, USB CDC On Boot = Enabled, Flash Size = 16MB, PSRAM = OPI PSRAM.
// Serial monitor at 115200. Compare the "loudest" numbers with and without the antenna on the radio.
#include <SPI.h>
constexpr int BOOST = 5, RXEN = 9, TXEN = 10, CS = 11, SCK_ = 12, MOSI_ = 14, MISO_ = 21, BAT = 7, VBUS = 2, PER_EN = 6;
SPIClass radio(HSPI);
uint8_t xfer(uint8_t a, uint8_t v) {
  radio.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); digitalWrite(CS, LOW);
  radio.transfer(a); uint8_t r = radio.transfer(v); digitalWrite(CS, HIGH); radio.endTransaction(); return r;
}
uint8_t rd(uint8_t a) { return xfer(a & 0x7F, 0); }
void wr(uint8_t a, uint8_t v) { xfer(a | 0x80, v); }
bool found = false;
void setup() {
  for (int p : {BOOST, TXEN, RXEN}) { digitalWrite(p, LOW); pinMode(p, OUTPUT); digitalWrite(p, LOW); }   // transmitter off, first of all
  pinMode(PER_EN, OUTPUT); digitalWrite(PER_EN, HIGH);                                                    // screen and GPS power off
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  Serial.begin(115200); delay(2000);
  radio.begin(SCK_, MISO_, MOSI_, -1); delay(20);
  found = rd(0x42) == 0x12;
  if (!found) return;
  wr(0x01, 0x00); delay(5); wr(0x01, 0x80); delay(5);      // asleep, then LoRa
  wr(0x1D, 0x92); wr(0x1E, 0x74); wr(0x0C, 0x23);          // 500 kHz wide, SF7, receive gain
  wr(0x01, 0x81);                                          // standby
  digitalWrite(RXEN, HIGH);                                // receive path on, TXEN stays low
}
void loop() {
  Serial.printf("battery %.2f V, USB %.2f V, radio %s\n", analogReadMilliVolts(BAT) * 2 / 1000.0, analogReadMilliVolts(VBUS) * 2 / 1000.0, found ? "ok" : "NOT FOUND");
  if (!found) { Serial.printf("version register reads 0x%02X, should be 0x12\n", rd(0x42)); delay(2000); return; }
  int top = -200, topCh = 0; long sum = 0, n = 0; uint32_t t0 = millis();
  while (millis() - t0 < 10000) for (int ch = 0; ch < 50; ch++) {                                         // 902.75 to 927.25 MHz
    uint32_t f = (uint32_t)((uint64_t)(902750 + 500 * ch) * 16384 / 1000);
    wr(0x01, 0x81); wr(0x06, f >> 16); wr(0x07, f >> 8); wr(0x08, f); wr(0x01, 0x85); delay(2);           // 0x85 = receive
    for (int i = 0; i < 10; i++) { int r = rd(0x1B) - 157; sum += r; n++; if (r > top) { top = r; topCh = ch; } delayMicroseconds(300); }
  }
  Serial.printf("10 s: average %ld dBm, loudest %d dBm at %.2f MHz\n", sum / n, top, 902.75 + 0.5 * topCh);
}
