// A soft two-note chime on the speaker: PCM5101 on I2S, BCK 48, LRCK 38, DIN 47 (Waveshare demo, Audio_PCM5101.h).
#include "app.h"
#include "config.h"
#include <ESP_I2S.h>

#define SPK_BCK  48
#define SPK_WS   38
#define SPK_DOUT 47

void chime_play() {
  const int sr = 16000, n = sr * 42 / 100;                 // 0.42 s
  int16_t* buf = (int16_t*)malloc(n * 4);
  if (!buf) return;
  const float amp = 32767.0f * TOL_CHIME_VOLUME / 100.0f * 0.5f;
  for (int i = 0; i < n; i++) {
    float t = (float)i / sr, f = t < 0.16f ? 880.0f : 1318.5f, t0 = t < 0.16f ? t : t - 0.16f;
    float env = (t0 < 0.005f ? t0 / 0.005f : 1.0f) * expf(-t0 * 9.0f);
    int16_t v = (int16_t)(amp * env * sinf(2.0f * PI * f * t));
    buf[2 * i] = v; buf[2 * i + 1] = v;
  }
  I2SClass spk;
  spk.setPins(SPK_BCK, SPK_WS, SPK_DOUT);
  if (spk.begin(I2S_MODE_STD, sr, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    spk.write((uint8_t*)buf, n * 4);
    memset(buf, 0, 4 * 1600); spk.write((uint8_t*)buf, 4 * 1600);   // 0.1 s of silence so the end isn't cut
    spk.end();
  }
  free(buf);
}
