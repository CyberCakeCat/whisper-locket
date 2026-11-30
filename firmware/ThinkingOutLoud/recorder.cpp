// Microphone → 16 kHz mono 16-bit WAV on the microSD card, while BOOT is held.
// The board's microphone sits on I2S: BCK 15, WS 2, DATA 39 (Waveshare demo, MIC_MSM.h).
//
// v1.1, 27.11.2026: the microphone is read in 32-bit slots, the way Waveshare's ESP-IDF demo does it
// (I2S_DATA_BIT_WIDTH_32BIT, right slot, voice in the top bits). v1 read 16-bit slots: that gives a
// clock of about 0.5 MHz, too slow for a MEMS microphone, and the first real recording was only noise.
// A DC blocker removes the microphone's offset. After each thought the Serial Monitor prints how loud
// each channel was, so a wrong channel is easy to spot.
#include "app.h"
#include "config.h"
#include <ESP_I2S.h>
#include "SD_MMC.h"
#include <time.h>

#define MIC_BCK  15
#define MIC_WS    2
#define MIC_DIN  39

// Which half of the I2S frame carries the voice: 1 = right (as in Waveshare's ESP-IDF demo), 0 = left.
// If the Serial Monitor shows the other channel much louder after a recording, change this.
#ifndef TOL_MIC_CHANNEL
#define TOL_MIC_CHANNEL 1
#endif

static I2SClass mic;
static File wav;
static TaskHandle_t recTask = nullptr;
static SemaphoreHandle_t doneSem = nullptr;
static volatile bool stopReq = false;
static volatile uint32_t dataBytes = 0, startMs = 0;
static volatile uint8_t level = 0;
static volatile uint32_t avgL = 0, avgR = 0;     // mean loudness of each channel in the last thought
static char path[48];

static void put16(uint8_t* p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void put32(uint8_t* p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

static void writeHeader(File& f, uint32_t data) {
  uint8_t h[44];
  memcpy(h, "RIFF", 4); put32(h + 4, 36 + data); memcpy(h + 8, "WAVEfmt ", 8);
  put32(h + 16, 16); put16(h + 20, 1); put16(h + 22, 1);                     // PCM, mono
  put32(h + 24, TOL_SAMPLE_RATE); put32(h + 28, TOL_SAMPLE_RATE * 2);
  put16(h + 32, 2); put16(h + 34, 16); memcpy(h + 36, "data", 4); put32(h + 40, data);
  f.seek(0); f.write(h, 44);
}

// Reads stereo frames of 32-bit slots and keeps one channel as 16-bit mono
static void recLoop(void*) {
  static int32_t in[512 * 2];
  static int16_t out[512];
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    float xPrev = 0, yPrev = 0;                     // DC blocker state
    uint64_t sumL = 0, sumR = 0, count = 0;
    int skip = TOL_SAMPLE_RATE / 20;                // drop the first 50 ms while the microphone wakes up
    while (!stopReq) {
      size_t n = mic.readBytes((char*)in, sizeof(in));
      int frames = n / 8;
      if (frames <= 0) continue;
      int peak = 0, k = 0;
      for (int i = 0; i < frames; i++) {
        int32_t l = in[2 * i] >> 16, r = in[2 * i + 1] >> 16;   // top 16 bits of each slot
        if (skip > 0) { skip--; continue; }
        sumL += (uint32_t)abs(l); sumR += (uint32_t)abs(r); count++;
        float x = (float)(TOL_MIC_CHANNEL ? in[2 * i + 1] : in[2 * i]) * (TOL_MIC_GAIN / 65536.0f);
        float y = x - xPrev + 0.995f * yPrev;       // removes the steady offset, keeps the voice
        xPrev = x; yPrev = y;
        int32_t v = (int32_t)y;
        if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
        out[k++] = (int16_t)v;
        if (abs(v) > peak) peak = abs(v);
      }
      if (k > 0) { wav.write((uint8_t*)out, k * 2); dataBytes += k * 2; }
      int lv = peak * 100 / 16384; level = lv > 100 ? 100 : lv;
    }
    avgL = count ? (uint32_t)(sumL / count) : 0;
    avgR = count ? (uint32_t)(sumR / count) : 0;
    writeHeader(wav, dataBytes); wav.close();
    mic.end(); level = 0;
    xSemaphoreGive(doneSem);
  }
}

bool rec_init() {
  doneSem = xSemaphoreCreateBinary();
  xTaskCreatePinnedToCore(recLoop, "rec", 6144, nullptr, 6, &recTask, 0);
  return SD_MMC.cardType() != CARD_NONE;
}

bool rec_start() {
  if (SD_MMC.cardType() == CARD_NONE) return false;
  if (!SD_MMC.exists("/queue")) SD_MMC.mkdir("/queue");
  struct tm t;
  if (local_now(&t)) strftime(path, sizeof(path), "/queue/%Y%m%d-%H%M%S.wav", &t);
  else snprintf(path, sizeof(path), "/queue/n%010lu.wav", (unsigned long)millis());
  wav = SD_MMC.open(path, FILE_WRITE);
  if (!wav) return false;
  uint8_t zero[44] = {0}; wav.write(zero, 44);
  mic.setPins(MIC_BCK, MIC_WS, -1, MIC_DIN);
  mic.setTimeout(200);
  if (!mic.begin(I2S_MODE_STD, TOL_SAMPLE_RATE, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO)) { wav.close(); SD_MMC.remove(path); return false; }
  dataBytes = 0; stopReq = false; startMs = millis(); g_recording = true;
  xTaskNotifyGive(recTask);
  return true;
}

uint32_t rec_stop() {
  if (!g_recording) return 0;
  uint32_t ms = millis() - startMs;
  stopReq = true;
  xSemaphoreTake(doneSem, pdMS_TO_TICKS(3000));
  g_recording = false;
  Serial.printf("rec %lu ms, mic loudness L %lu R %lu (using %s)\n", (unsigned long)ms,
                (unsigned long)avgL, (unsigned long)avgR, TOL_MIC_CHANNEL ? "R" : "L");
  if (ms < TOL_MIN_REC_MS) { SD_MMC.remove(path); return 0; }
  return ms;
}

uint32_t rec_ms() { return g_recording ? millis() - startMs : 0; }
uint8_t rec_level() { return level; }
