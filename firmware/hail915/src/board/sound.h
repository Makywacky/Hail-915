// Microphone (T3902, PDM) and speaker amplifier (NS4168, I2S). They share the clock line, so it is one or the other.
// A task of its own records, compresses, unpacks and plays. The main program only passes small frames back and forth.
#pragma once
#include <Arduino.h>
#include <driver/i2s_std.h>
#include <driver/i2s_pdm.h>
#include <vector>
#include "pins.h"
#include "../core/talk.h"
struct Sound {
  struct Frame { uint8_t q, quiet, d[45]; };
  enum Doing : uint8_t { NOTHING, RECORD, LIVE, CLIP, BEEP };
  volatile speech::Quality quality = speech::FARQ; volatile int volume = 0; volatile bool ready = false; volatile uint32_t slow = 0;     // slow: frames that took longer to compress than to say
  msg::Incoming in;
  bool begin() {
    if (!hw && !(hw = (int16_t*)ps_malloc(1280 * 2 * sizeof(int16_t)))) return false; lock = xSemaphoreCreateMutex(); recorded = xQueueCreate(40, sizeof(Frame));
    return lock && recorded && xTaskCreatePinnedToCore(run, "sound", 40960, this, 2, &task, 1) == pdPASS;
  }
  // recording
  void record() { xQueueReset(recorded); want = RECORD; }
  void stop() { want = NOTHING; }
  bool recording() const { return want == RECORD || now == RECORD; }
  bool get(Frame& f) { return xQueueReceive(recorded, &f, 0) == pdTRUE; }
  // playing
  void live() { take(); in.start(); give(); want = LIVE; }
  void add(speech::Quality q, uint16_t at, const uint8_t* d) { take(); in.add(millis(), q, at, d); give(); }
  void liveEnd() { take(); in.ended = true; give(); }
  void play(const uint8_t* p, size_t n) { want = NOTHING; for (int i = 0; i < 100 && now != NOTHING; i++) delay(2); clip.assign(p, p + n); turn = turn + 1; want = CLIP; }
  bool playing() const { return want == LIVE || want == CLIP || now == LIVE || now == CLIP; }
  // A short tone, when nothing else uses the sound. The speaker stays ready for a second and a half, for the next one
  void beep(int hz, int ms, int vol) { if (want != NOTHING && want != BEEP) return; tone_ = (uint32_t)hz << 16 | ms << 4 | vol; want = BEEP; }
 private:
  volatile uint32_t tone_ = 0;
  static constexpr int HW = 16000;                         // the chips run at 16 kHz, speech at 8
  SemaphoreHandle_t lock = nullptr; QueueHandle_t recorded = nullptr; TaskHandle_t task = nullptr; volatile Doing want = NOTHING, now = NOTHING; volatile int turn = 0; i2s_chan_handle_t ch = nullptr; std::vector<uint8_t> clip; speech::Coder coder;
  int16_t pcm[640], *hw = nullptr;      // hw: 2560 samples, in the large external memory
  void take() { xSemaphoreTake(lock, portMAX_DELAY); } void give() { xSemaphoreGive(lock); }
  static void run(void* me) { ((Sound*)me)->work(); }
  void close() { if (!ch) return; i2s_channel_disable(ch); i2s_del_channel(ch); ch = nullptr; digitalWrite(PIN_AMP_EN, LOW); for (int p : {PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_DOUT}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); } }
  bool openMic() {
    i2s_chan_config_t c = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER); c.dma_desc_num = 6; c.dma_frame_num = 320; if (i2s_new_channel(&c, nullptr, &ch) != ESP_OK) return false;
    i2s_pdm_rx_config_t p = {}; p.clk_cfg = I2S_PDM_RX_CLK_DEFAULT_CONFIG(HW); p.clk_cfg.dn_sample_mode = I2S_PDM_DSR_16S;       // 2.05 MHz on the clock line
    p.slot_cfg = I2S_PDM_RX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO); p.gpio_cfg.clk = (gpio_num_t)PIN_I2S_BCLK; p.gpio_cfg.din = (gpio_num_t)PIN_MIC;
    if (i2s_channel_init_pdm_rx_mode(ch, &p) == ESP_OK && i2s_channel_enable(ch) == ESP_OK) return true; close(); return false;
  }
  bool openSpeaker() {
    i2s_chan_config_t c = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER); c.dma_desc_num = 6; c.dma_frame_num = 320; c.auto_clear = true; if (i2s_new_channel(&c, &ch, nullptr) != ESP_OK) return false;
    i2s_std_config_t s = { .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(HW), .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO), .gpio_cfg = {} };
    s.gpio_cfg.mclk = I2S_GPIO_UNUSED; s.gpio_cfg.bclk = (gpio_num_t)PIN_I2S_BCLK; s.gpio_cfg.ws = (gpio_num_t)PIN_I2S_WS; s.gpio_cfg.dout = (gpio_num_t)PIN_I2S_DOUT; s.gpio_cfg.din = I2S_GPIO_UNUSED;
    if (i2s_channel_init_std_mode(ch, &s) == ESP_OK && i2s_channel_enable(ch) == ESP_OK) { digitalWrite(PIN_AMP_EN, HIGH); before = 0; return true; } close(); return false;
  }
  // 16 to 8 kHz with a small low-pass, without the constant part, and with automatic loudness
  float dc = 0, gain = 8; int16_t tail[6] = {0}; float floor_ = 200;
  bool listen(int16_t* out, int n, bool& quiet) {
    size_t got = 0; static int16_t raw[640 + 6]; int done = 0; float loud = 0; 
    while (done < n) {
      int k = min(n - done, 320); size_t have = 0; while (have < (size_t)k * 4) { if (i2s_channel_read(ch, (uint8_t*)(raw + 6) + have, k * 4 - have, &got, pdMS_TO_TICKS(200)) != ESP_OK) return false; have += got; }
      memcpy(raw, tail, sizeof tail); memcpy(tail, raw + k * 2, sizeof tail);
      for (int i = 0; i < k; i++) { const int16_t* r = raw + i * 2; float x = (-r[0] + 9.f * r[2] + 16.f * r[3] + 9.f * r[4] - r[6]) / 32; dc += (x - dc) * .01f; x -= dc; loud += x * x; x *= gain; out[done + i] = constrain(x, -32000.f, 32000.f); }
      done += k;
    }
    loud = sqrtf(loud / n); floor_ = loud < floor_ ? loud : floor_ * 1.01f; quiet = loud < floor_ * 2 + 5; if (!quiet) { float w = 5000 / (loud + 1); gain += (constrain(w, 1.f, 40.f) - gain) * (w < gain ? .5f : .1f); } return true;
  }
  int16_t before = 0;
  void speak(const int16_t* in_, int n) {
    int v = volume; for (int i = 0; i < n; i++) { int16_t x = in_[i] >> v, m = (before + x) / 2; hw[i * 4] = hw[i * 4 + 1] = m; hw[i * 4 + 2] = hw[i * 4 + 3] = x; before = x; }
    size_t put; i2s_channel_write(ch, hw, n * 8, &put, pdMS_TO_TICKS(400));
  }
  void work() {
    pinMode(PIN_I2S_WS, OUTPUT); ready = coder.begin(); if (!ready) { task = nullptr; vTaskDelete(nullptr); return; }
    while (true) {
      Doing d = want; if (d == NOTHING) { now = NOTHING; vTaskDelay(pdMS_TO_TICKS(5)); continue; }
      int mine = turn; now = d; coder.fresh();
      if (d == RECORD) {
        if (openMic()) { bool quiet; listen(pcm, 640, quiet); }                             // the first 80 ms: the microphone is still waking up
        while (ch && want == RECORD) { speech::Quality q = quality; Frame f; bool quiet = false; if (!listen(pcm, speech::SAMPLES[q], quiet)) break; uint32_t t = millis(); coder.encode(q, pcm, f.d); if ((int)(millis() - t) > speech::UNITS[q] * 20) slow = slow + 1; f.q = q; f.quiet = quiet; xQueueSend(recorded, &f, 0); }
        close(); if (want == RECORD) want = NOTHING;
      } else if (d == LIVE) {
        while (want == LIVE) {
          speech::Quality q = speech::FARQ; uint8_t f[45]; take(); auto g = in.next(millis(), q, f); give(); if (g == msg::Incoming::DONE) break; if (g == msg::Incoming::NOTHING) { vTaskDelay(pdMS_TO_TICKS(5)); continue; }
          if (!ch && !openSpeaker()) break; coder.decode(q, g == msg::Incoming::SOUND ? f : nullptr, pcm); speak(pcm, speech::SAMPLES[q]);
        }
        finish(LIVE, mine);
      } else if (d == BEEP) {
        uint32_t last = millis(); while (want == BEEP && millis() - last < 1500) {
          uint32_t t = tone_; if (!t) { vTaskDelay(pdMS_TO_TICKS(5)); continue; } tone_ = 0; last = millis(); if (!ch && !openSpeaker()) break; int all = HW / 1000 * (t >> 4 & 0xFFF), hz = t >> 16, loud = 22000 >> (t & 15); float a = 0, step = 6.2831853f * hz / HW;
          for (int i = 0; i < all && want == BEEP;) { int k = min(all - i, 320); for (int j = 0; j < k; j++, i++) { float e = min(1.f, min(i, all - i) / 64.f); a += step; if (a > 6.2831853f) a -= 6.2831853f; hw[2 * j] = hw[2 * j + 1] = (int16_t)(loud * e * sinf(a)); } size_t put; i2s_channel_write(ch, hw, k * 4, &put, pdMS_TO_TICKS(400)); }
        }
        close(); if (want == BEEP) want = NOTHING;
      } else {
        if (openSpeaker()) for (size_t i = 0; i + 13 <= clip.size() && want == CLIP; i += 13) { coder.decode(speech::FARQ, &clip[i], pcm); speak(pcm, 640); }
        finish(CLIP, mine);
      }
    }
  }
  // a new clip may have been asked for while the last bit of the old one was still sounding: that request stays
  void finish(Doing d, int mine) { if (ch) { memset(pcm, 0, sizeof pcm); speak(pcm, 640); speak(pcm, 640); } close(); take(); if (want == d && turn == mine && !(d == LIVE && in.on)) want = NOTHING; give(); }
};
