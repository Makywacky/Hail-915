// Writes what has to survive to flash, in a task of its own and in small pieces. All messages together are 26 kB, and that takes about half a second:
// done in the main program, the screen would stand still and miss what you type. Each file goes under another name first, so a power cut never loses the old one.
#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <atomic>
struct Keeper {
  enum { STATE, LOOK, TRACK, MAGNET, COUNT };
  void begin() { lock = xSemaphoreCreateMutex(); if (lock && xTaskCreatePinnedToCore(run, "keep", 6144, this, 1, &task, 0) != pdPASS) task = nullptr; }
  // Only the newest version of each file counts: one that was still waiting is dropped
  void put(int k, const void* p, size_t n) {
    uint8_t* c = task ? (uint8_t*)ps_malloc(n) : nullptr; if (!c) { settle(); write(k, (const uint8_t*)p, n, false); return; }
    memcpy(c, p, n); take(); uint8_t* old = job[k].p; job[k] = {c, n}; give(); free(old); xTaskNotifyGive(task);
  }
  // Waits until everything is written: before the power goes, and before the chip sleeps
  void settle() { if (!task) return; hurry = true; while (true) { take(); bool b = busy; for (Job& j : job) b |= j.p != nullptr; give(); if (!b) break; delay(2); } hurry = false; }
 private:
  struct Job { uint8_t* p; size_t n; }; Job job[COUNT] = {}; SemaphoreHandle_t lock = nullptr; TaskHandle_t task = nullptr; bool busy = false; std::atomic<bool> hurry{false};
  void take() { xSemaphoreTake(lock, portMAX_DELAY); } void give() { xSemaphoreGive(lock); }
  static void run(void* me) { ((Keeper*)me)->work(); }
  void work() {
    while (true) {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      for (int k = 0; k < COUNT; k++) { take(); Job j = job[k]; job[k] = {}; busy = j.p != nullptr; give(); if (!j.p) continue; write(k, j.p, j.n, true); free(j.p); take(); busy = false; give(); }
    }
  }
  // While flash is being erased neither processor core can run the program, so leave them a moment after every block
  void write(int k, const uint8_t* p, size_t n, bool gently) {
    static const char *const FRESH[] = {"/new.bin", "/look.new", "/track.new", "/magnet.new"}, *const NAME[] = {"/state.bin", "/look.bin", "/track.bin", "/magnet.bin"};
    File f = LittleFS.open(FRESH[k], "w"); if (!f) return; bool ok = true;
    for (size_t i = 0; i < n && ok; i += 4096) { size_t m = min(n - i, (size_t)4096); ok = f.write(p + i, m) == m; if (gently && !hurry) vTaskDelay(pdMS_TO_TICKS(20)); }
    f.close(); if (ok) LittleFS.rename(FRESH[k], NAME[k]);
  }
};
